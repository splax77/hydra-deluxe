param(
    [Parameter(Mandatory=$true)][string]$Path
)

$ErrorActionPreference = 'Stop'

try {
    [Windows.Media.Ocr.OcrEngine, Windows.Foundation, ContentType=WindowsRuntime] | Out-Null
    [Windows.Storage.StorageFile, Windows.Storage, ContentType=WindowsRuntime] | Out-Null
    [Windows.Graphics.Imaging.BitmapDecoder, Windows.Foundation, ContentType=WindowsRuntime] | Out-Null
    [Windows.Storage.Streams.RandomAccessStream, Windows.Storage.Streams, ContentType=WindowsRuntime] | Out-Null
} catch {
    Write-Host "WINRT_TYPE_LOAD_ERROR:"
    Write-Host $_.Exception.ToString()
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

if (-not (Test-Path -LiteralPath $Path)) {
    Write-Host "FILE_NOT_FOUND: $Path"
    exit 1
}

$fullPath = (Resolve-Path -LiteralPath $Path).Path

$sw = [System.Diagnostics.Stopwatch]::StartNew()

try {
    $storageFile = Await ([Windows.Storage.StorageFile]::GetFileFromPathAsync($fullPath)) ([Windows.Storage.StorageFile])
    $stream = Await ($storageFile.OpenAsync([Windows.Storage.FileAccessMode]::Read)) ([Windows.Storage.Streams.IRandomAccessStream])
    $decoder = Await ([Windows.Graphics.Imaging.BitmapDecoder]::CreateAsync($stream)) ([Windows.Graphics.Imaging.BitmapDecoder])
    $softwareBitmap = Await ($decoder.GetSoftwareBitmapAsync()) ([Windows.Graphics.Imaging.SoftwareBitmap])

    $engine = [Windows.Media.Ocr.OcrEngine]::TryCreateFromUserProfileLanguages()
    $engineSource = "UserProfileLanguages"
    if ($null -eq $engine) {
        $lang = [Windows.Globalization.Language]::new("en-US")
        $engine = [Windows.Media.Ocr.OcrEngine]::TryCreateFromLanguage($lang)
        $engineSource = "en-US fallback"
    }

    if ($null -eq $engine) {
        Write-Host "NO_OCR_ENGINE_AVAILABLE"
        exit 1
    }

    Write-Host "OCR engine source: $engineSource"

    $ocrResult = Await ($engine.RecognizeAsync($softwareBitmap)) ([Windows.Media.Ocr.OcrResult])

    $sw.Stop()

    Write-Host "ElapsedMs: $($sw.ElapsedMilliseconds)"
    Write-Host "FullText:"
    Write-Host $ocrResult.Text
    Write-Host "---LINES---"
    foreach ($line in $ocrResult.Lines) {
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
} catch {
    Write-Host "RUNTIME_ERROR:"
    Write-Host $_.Exception.ToString()
    exit 1
}
