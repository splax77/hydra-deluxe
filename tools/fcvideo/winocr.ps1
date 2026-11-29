# Windows' own text recogniser, run on pictures.
#
# One picture: -Path <file>. It is read at its own size and the output is one
# block (see Write-OcrResult).
#
# Many pictures in one start: -ListPath <file> -Scales <a>,<b>,... The list
# file holds one picture path per line, UTF-8. Each picture is read once at
# each scale, a multiple of its own width and height, and each read prints one
# block between a BEGIN_PICTURE line and an END_PICTURE line. A picture that
# cannot be read prints its failure line inside its block and the run goes on.
# tools/fcvideo/ocr.h names the batch marks and is the one reader of them.
#
# Every failure line goes through Write-Failure, so a reader of this file can
# find them all.
[CmdletBinding(DefaultParameterSetName = 'One')]
param(
    [Parameter(Mandatory=$true, ParameterSetName='One')][string]$Path,
    [Parameter(Mandatory=$true, ParameterSetName='Many')][string]$ListPath,
    [Parameter(Mandatory=$true, ParameterSetName='Many')][double[]]$Scales
)

$ErrorActionPreference = 'Stop'

function Write-Failure([string]$Code, [string]$Detail) {
    if ($Detail) { Write-Host "${Code}: $Detail" } else { Write-Host $Code }
}

try {
    [Windows.Media.Ocr.OcrEngine, Windows.Foundation, ContentType=WindowsRuntime] | Out-Null
    [Windows.Storage.StorageFile, Windows.Storage, ContentType=WindowsRuntime] | Out-Null
    [Windows.Graphics.Imaging.BitmapDecoder, Windows.Foundation, ContentType=WindowsRuntime] | Out-Null
    [Windows.Storage.Streams.RandomAccessStream, Windows.Storage.Streams, ContentType=WindowsRuntime] | Out-Null
} catch {
    Write-Failure 'WINRT_TYPE_LOAD_ERROR' $_.Exception.ToString()
    exit 1
}

Add-Type -AssemblyName System.Runtime.WindowsRuntime

$asTaskGeneric = ([System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
    $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.IsGenericMethod
})[0]

function Await($WinRtTask, $ResultType) {
    $asTask = $asTaskGeneric.MakeGenericMethod($ResultType)
    $task = $asTask.Invoke($null, @($WinRtTask))
    $task.Wait(-1) | Out-Null
    return $task.Result
}

function AwaitAction($WinRtAction) {
    $asTaskMethods = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object {
        $_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and -not $_.IsGenericMethod
    }
    $asTask = $asTaskMethods[0]
    $task = $asTask.Invoke($null, @($WinRtAction))
    $task.Wait(-1) | Out-Null
}

# The recogniser for the user's own languages, or US English when they have
# none it can use. Gives the engine and which of the two it is, or $null.
function Get-OcrEngine {
    $engine = [Windows.Media.Ocr.OcrEngine]::TryCreateFromUserProfileLanguages()
    $source = "UserProfileLanguages"
    if ($null -eq $engine) {
        $lang = [Windows.Globalization.Language]::new("en-US")
        $engine = [Windows.Media.Ocr.OcrEngine]::TryCreateFromLanguage($lang)
        $source = "en-US fallback"
    }
    if ($null -eq $engine) { return $null }
    return @{ Engine = $engine; Source = $source }
}

# The block a read prints, after the engine's line: the time, the whole text
# and each line with where its first word sits. fcvideo::parse_winocr_output
# (tools/fcvideo/endscreen.h) is the one reader of this layout.
function Write-OcrResult($OcrResult, $ElapsedMs) {
    Write-Host "ElapsedMs: $ElapsedMs"
    Write-Host "FullText:"
    Write-Host $OcrResult.Text
    Write-Host "---LINES---"
    foreach ($line in $OcrResult.Lines) {
        $x = "?"; $y = "?"
        if ($line.Words.Count -gt 0) {
            # The first word's box is the line's own left edge and top. Read the
            # struct's properties straight off it: going through reflection
            # (GetType().GetProperty('X')) fails on most lines here, which is
            # what used to leave the coordinates showing as "err".
            $r = $line.Words[0].BoundingRect
            try {
                $x = [math]::Round([double]$r.X, 1)
                $y = [math]::Round([double]$r.Y, 1)
            } catch {
                $x = "err"; $y = "err"
            }
        }
        Write-Host "[$x,$y] $($line.Text)"
    }
}

# Decodes a picture, at its own size when $Scale is 1, or enlarged (or shrunk)
# by $Scale with cubic smoothing. Throws as the decoder does.
function Read-Bitmap([string]$FullPath, [double]$Scale, $MaxDimension) {
    $storageFile = Await ([Windows.Storage.StorageFile]::GetFileFromPathAsync($FullPath)) ([Windows.Storage.StorageFile])
    $stream = Await ($storageFile.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
    $decoder = Await ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($stream)) ([Windows.Graphics.Imaging.BitmapDecoder])
    if ($Scale -eq 1) {
        return Await ($decoder.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])
    }
    $w = [math]::Round($decoder.PixelWidth * $Scale)
    $h = [math]::Round($decoder.PixelHeight * $Scale)
    if ($w -lt 1 -or $h -lt 1 -or $w -gt $MaxDimension -or $h -gt $MaxDimension) {
        throw "scaled to ${w}x${h}, outside 1 to $MaxDimension pixels a side"
    }
    $transform = [Windows.Graphics.Imaging.BitmapTransform]::new()
    $transform.ScaledWidth = [uint32]$w
    $transform.ScaledHeight = [uint32]$h
    $transform.InterpolationMode = [Windows.Graphics.Imaging.BitmapInterpolationMode]::Cubic
    return Await ($decoder.GetSoftwareBitmapAsync(
        [Windows.Graphics.Imaging.BitmapPixelFormat]::Bgra8,
        [Windows.Graphics.Imaging.BitmapAlphaMode]::Premultiplied,
        $transform,
        [Windows.Graphics.Imaging.ExifOrientationMode]::IgnoreExifOrientation,
        [Windows.Graphics.Imaging.ColorManagementMode]::DoNotColorManage)) ([Windows.Graphics.Imaging.SoftwareBitmap])
}

if ($PSCmdlet.ParameterSetName -eq 'Many') {
    if (-not (Test-Path -LiteralPath $ListPath)) {
        Write-Failure 'LIST_NOT_FOUND' $ListPath
        exit 1
    }
    foreach ($s in $Scales) {
        if (-not ($s -gt 0)) {
            Write-Failure 'BAD_SCALE' "$s"
            exit 1
        }
    }
    try {
        $made = Get-OcrEngine
    } catch {
        Write-Failure 'RUNTIME_ERROR' $_.Exception.ToString()
        exit 1
    }
    if ($null -eq $made) {
        Write-Failure 'NO_OCR_ENGINE_AVAILABLE'
        exit 1
    }
    $maxDimension = [Windows.Media.Ocr.OcrEngine]::MaxImageDimension
    $pictures = @(Get-Content -LiteralPath $ListPath -Encoding UTF8 | Where-Object { $_ -ne '' })
    foreach ($picture in $pictures) {
        foreach ($scale in $Scales) {
            Write-Host "BEGIN_PICTURE"
            Write-Host "Picture: $picture"
            Write-Host "Scale: $scale"
            if (-not (Test-Path -LiteralPath $picture)) {
                Write-Failure 'FILE_NOT_FOUND' $picture
            } else {
                try {
                    $sw = [System.Diagnostics.Stopwatch]::StartNew()
                    $bitmap = Read-Bitmap (Resolve-Path -LiteralPath $picture).Path $scale $maxDimension
                    Write-Host "OCR engine source: $($made.Source)"
                    $ocrResult = Await ($made.Engine.RecognizeAsync($bitmap)) ([Windows.Media.Ocr.OcrResult])
                    $sw.Stop()
                    Write-OcrResult $ocrResult $sw.ElapsedMilliseconds
                } catch {
                    Write-Failure 'RUNTIME_ERROR' $_.Exception.Message
                }
            }
            Write-Host "END_PICTURE"
        }
    }
    exit 0
}

if (-not (Test-Path -LiteralPath $Path)) {
    Write-Failure 'FILE_NOT_FOUND' $Path
    exit 1
}

$fullPath = (Resolve-Path -LiteralPath $Path).Path

$sw = [System.Diagnostics.Stopwatch]::StartNew()

try {
    $softwareBitmap = Read-Bitmap $fullPath 1 0

    $made = Get-OcrEngine
    if ($null -eq $made) {
        Write-Failure 'NO_OCR_ENGINE_AVAILABLE'
        exit 1
    }

    Write-Host "OCR engine source: $($made.Source)"

    $ocrResult = Await ($made.Engine.RecognizeAsync($softwareBitmap)) ([Windows.Media.Ocr.OcrResult])

    $sw.Stop()

    Write-OcrResult $ocrResult $sw.ElapsedMilliseconds
} catch {
    Write-Failure 'RUNTIME_ERROR' $_.Exception.ToString()
    exit 1
}
