# One test round on a built folder, and the fix brief written from it.
#
#   tools\test_round.ps1 -Repo <built folder> -Range <range> [-Preset <preset>]
#
# It asks the folder's own hydra_precheck which tests the range needs, runs
# exactly the lines it prints, and writes every failure, whole, into one file.
# docs/superpowers/plans/2026-12-13-test-loop.md, task B2, says why.
#
# The steps:
#   1. hydra_precheck --repo <folder> --tests <range>. Its lines are the round:
#      nobody types a list. Which line runs which program is Get-RoundPlan's.
#   2. Every program runs to its end, whatever the ones before it did. Each
#      one's whole output, stdout and stderr in the order printed, goes to its
#      own file in the test_round folder inside the preset's build folder. No
#      output is filtered, shortened or shown on the console.
#   3. fix_brief.md, in that folder, holds the precheck's lines, each command
#      with its exit code and wall time, and the whole output of every command
#      that failed. A failed command's output is its failures: each program
#      prints only failed cases (tests/test_main.cpp) or a failed test's whole
#      log (tests/ui/uitest_engine.cpp). It also holds the last build's
#      errors from the build folder's build_log folder; Add-BuildErrors says
#      which files.
#   4. One line is appended to test_results.jsonl in the folder's git common
#      dir. Write-RoundRecord owns the file's name and fields.
#   5. The console gets the brief's path and line count and one line per
#      program, and nothing else. Read the brief and the output files with the
#      Read tool, in slices.
# It exits 1 when any program failed, or when the precheck printed no line for
# a program, and 0 otherwise.
#
# The programs are the preset's own builds, in <build folder>\<config>\, the
# folders tools/cmake_presets.ps1 names. -Programs replaces any of them with
# another file, so tools/test_test_round.ps1 can run stand-ins; a real round
# names none.

param(
    [Parameter(Mandatory)][string]$Repo,
    [Parameter(Mandatory)][string]$Range,
    # The build preset whose build folder holds the programs. build_cpp.ps1's
    # own default preset is the default here too.
    [string]$Preset = 'default',
    [hashtable]$Programs = @{}
)

$ErrorActionPreference = 'Stop'

# The record's file, in the folder's git common dir, beside the build record
# tools/build_slot.ps1 writes. This script owns its name and fields; the hooks
# only read it.
$TestResultsName = 'test_results.jsonl'
$ProgramNames = @('hydra_precheck', 'hydra_tests', 'hydra_uitest', 'hydra_pathbuilder_uitest')

. (Join-Path $PSScriptRoot 'cmake_presets.ps1')

# The words of one precheck line after its label. A double-quoted span is one
# word, its quotes dropped, as the precheck prints a -sf= filter so a shell
# passes it whole (tools/precheck/test_pick.cpp, pick_lines).
function Split-RoundWords([string]$Text) {
    $words = [System.Collections.Generic.List[string]]::new()
    $word = [System.Text.StringBuilder]::new()
    $inQuote = $false
    $any = $false
    foreach ($c in $Text.ToCharArray()) {
        if ($c -eq '"') { $inQuote = -not $inQuote; $any = $true; continue }
        if (-not $inQuote -and [char]::IsWhiteSpace($c)) {
            if ($any) { $words.Add($word.ToString()); [void]$word.Clear(); $any = $false }
            continue
        }
        [void]$word.Append($c)
        $any = $true
    }
    if ($inQuote) { throw "the precheck line '$Text' has an unclosed quote" }
    if ($any) { $words.Add($word.ToString()) }
    , $words.ToArray()
}

# The runs the precheck's lines ask for, in the order they are printed, and
# the labels a round needs that the precheck did not print. A line's label
# names its program:
#   tests:      hydra_tests; "whole suite" runs it with no filter
#   always:     hydra_tests, one run per line
#   uitest:     hydra_uitest
#   pb_uitest:  hydra_pathbuilder_uitest
# "(none)" after a label runs nothing. tests:, uitest: and pb_uitest: are each
# needed exactly once; tools/precheck/test_pick.cpp owns what they hold.
function Get-RoundPlan([string[]]$Lines) {
    $labels = [ordered]@{ 'tests' = 'hydra_tests'; 'always' = 'hydra_tests'; 'uitest' = 'hydra_uitest'; 'pb_uitest' = 'hydra_pathbuilder_uitest' }
    $once = @('tests', 'uitest', 'pb_uitest')
    $seen = @{}
    $runs = [System.Collections.Generic.List[object]]::new()
    $problems = [System.Collections.Generic.List[string]]::new()
    foreach ($line in $Lines) {
        if ($line -notmatch '^([a-z_]+): (.*)$') { continue }
        $label = $Matches[1]
        $value = $Matches[2].Trim()
        if (-not $labels.Contains($label)) { continue }
        $seen[$label] = 1 + [int]$seen[$label]
        if ($value -eq '(none)') { continue }
        $words = if ($label -eq 'tests' -and $value -eq 'whole suite') { @() } else { Split-RoundWords $value }
        $runs.Add([pscustomobject]@{ Program = $labels[$label]; Args = @($words) })
    }
    foreach ($label in $once) {
        if (-not $seen.Contains($label)) { $problems.Add("the precheck printed no '${label}:' line, so $($labels[$label]) did not run for it") }
        elseif ($seen[$label] -gt 1) { $problems.Add("the precheck printed $($seen[$label]) '${label}:' lines; a round reads one") }
    }
    [pscustomobject]@{ Runs = $runs.ToArray(); Problems = $problems.ToArray() }
}

# A command line as cmd.exe and the program will read it: every word in
# double quotes. cmd expands %name% even inside quotes, so a word holding a
# % is refused rather than changed.
function Format-RoundCommand([string]$Exe, [string[]]$Words) {
    foreach ($w in @($Exe) + $Words) {
        if ($w.Contains('"') -or $w.Contains('%')) { throw "cannot pass the word '$w' through cmd.exe unchanged" }
    }
    (@($Exe) + $Words | ForEach-Object { '"' + $_ + '"' }) -join ' '
}

# Runs one command with its stdout and stderr both written to $OutFile, as
# one stream in the order printed, byte for byte. cmd.exe's redirection hands
# the program the file itself, so nothing here reads or decodes its output.
function Invoke-RoundCommand([string]$Command, [string]$OutFile, [string]$WorkDir) {
    $info = [System.Diagnostics.ProcessStartInfo]::new($env:ComSpec)
    $info.Arguments = '/d /v:off /s /c "' + $Command + ' > "' + $OutFile + '" 2>&1"'
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.WorkingDirectory = $WorkDir
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    $process = [System.Diagnostics.Process]::Start($info)
    $process.WaitForExit()
    $clock.Stop()
    [pscustomobject]@{ ExitCode = $process.ExitCode; Seconds = $clock.Elapsed.TotalSeconds }
}

# A Markdown fence longer than any run of backticks in $Text, so the text
# sits inside it whole.
function Get-RoundFence([string]$Text) {
    $longest = 0
    foreach ($m in [regex]::Matches($Text, '`+')) { if ($m.Length -gt $longest) { $longest = $m.Length } }
    '`' * [Math]::Max(3, $longest + 1)
}

function Format-RoundSeconds([double]$Seconds) {
    $Seconds.ToString('0.0', [Globalization.CultureInfo]::InvariantCulture) + ' s'
}

# The paths `git status --porcelain` reports in $Folder, read the same way as
# Get-BuildDirtyPaths in tools/build_slot.ps1, which cannot be dot-sourced.
function Get-RoundDirtyPaths([string]$Folder) {
    $raw = (& git -C $Folder status --porcelain -z --untracked-files=all 2>$null) -join "`n"
    if ($LASTEXITCODE) { throw "git status failed in $Folder" }
    $paths = [System.Collections.Generic.List[string]]::new()
    $entries = @($raw -split "`0" | Where-Object { $_ -ne '' })
    for ($i = 0; $i -lt $entries.Count; $i++) {
        $entry = $entries[$i]
        $paths.Add($entry.Substring(3))
        if (($entry[0] -in 'R', 'C' -or $entry[1] -in 'R', 'C') -and $i + 1 -lt $entries.Count) {
            $i++
            $paths.Add($entries[$i])
        }
    }
    $paths.ToArray()
}

# What the folder holds as the round starts: its commit, its changed paths and
# where its record goes. Throws when git cannot say.
function Get-RoundStart([string]$Folder) {
    $commit = "$(& git -C $Folder rev-parse --verify HEAD 2>$null)".Trim()
    if ($LASTEXITCODE -or -not $commit) { throw "$Folder has no git commit to record" }
    $common = "$(& git -C $Folder rev-parse --path-format=absolute --git-common-dir 2>$null)".Trim()
    if ($LASTEXITCODE -or -not $common) { throw "git cannot name the common dir of $Folder" }
    [pscustomobject]@{
        Commit = $commit
        Dirty = @(Get-RoundDirtyPaths $Folder)
        RecordPath = Join-Path $common $TestResultsName
    }
}

# Appends the round's line to test_results.jsonl. Its fields:
#   repo      the folder, spelled as the build record spells it
#             (Get-BuildRepoPath in tools/build_slot.ps1)
#   commit    the commit checked out when the round started
#   dirty     the paths git status --porcelain reported at that moment
#   programs  each command the round ran, in order, the precheck first:
#             { command, exit_code }
#   failed    true when any exit code was not 0, or the precheck printed no
#             line for a program
#   time      when the round ended, UTC, ISO 8601
# Returns '' when the line was written, else one line saying why not. A
# record that cannot be written never changes the round's result.
function Write-RoundRecord($Start, [string]$Folder, $Ran, [bool]$Failed) {
    if ($Start -is [string]) { return "test record: not written: $Start" }
    $record = [ordered]@{
        repo = $Folder
        commit = $Start.Commit
        dirty = @($Start.Dirty)
        programs = @($Ran | ForEach-Object { [ordered]@{ command = $_.Command; exit_code = $_.ExitCode } })
        failed = $Failed
        time = [DateTime]::UtcNow.ToString('o')
    }
    $line = ($record | ConvertTo-Json -Compress -Depth 4) + "`n"
    foreach ($try in 1..10) {
        try {
            [IO.File]::AppendAllText($Start.RecordPath, $line)
            return ''
        } catch {
            if ($try -eq 10) { return "test record: could not write $($Start.RecordPath): $_" }
            Start-Sleep -Milliseconds 200
        }
    }
}

# ------------------------------------------------------------------ the round

$folder = [IO.Path]::GetFullPath($Repo.Replace('/', '\')).TrimEnd('\')
foreach ($key in $Programs.Keys) {
    if ($key -notin $ProgramNames) { throw "-Programs names '$key'; it takes only $($ProgramNames -join ', ')" }
}
$buildDir = Get-PresetBuildDir $folder $Preset
$config = Get-PresetBuildConfig $folder $Preset
$exe = @{}
foreach ($name in $ProgramNames) {
    $exe[$name] = if ($Programs.ContainsKey($name)) { [IO.Path]::GetFullPath($Programs[$name]) } else { Join-Path $buildDir "$config\$name.exe" }
}

# Read before anything runs, so the record names the commit the round tested.
$start = try { Get-RoundStart $folder } catch { "$_" }

$roundDir = Join-Path $buildDir 'test_round'
if (Test-Path -LiteralPath $roundDir) { Remove-Item -LiteralPath $roundDir -Recurse -Force }
[void](New-Item -ItemType Directory -Path $roundDir -Force)

$ran = [System.Collections.Generic.List[object]]::new()
function Invoke-RoundStep([string]$Name, [string[]]$Words) {
    $command = Format-RoundCommand $exe[$Name] $Words
    $out = Join-Path $roundDir ('{0:00}_{1}.txt' -f $ran.Count, $Name)
    $result = Invoke-RoundCommand $command $out $buildDir
    $step = [pscustomobject]@{ Command = $command; ExitCode = $result.ExitCode; Seconds = $result.Seconds; Output = $out }
    $ran.Add($step)
    $step
}

$precheck = Invoke-RoundStep 'hydra_precheck' @('--repo', $folder, '--tests', $Range)
$precheckText = [IO.File]::ReadAllText($precheck.Output)
$problems = @()
if ($precheck.ExitCode -eq 0) {
    $plan = Get-RoundPlan @($precheckText -split "\r?\n")
    $problems = @($plan.Problems)
    foreach ($run in $plan.Runs) { [void](Invoke-RoundStep $run.Program $run.Args) }
}

$failedSteps = @($ran | Where-Object { $_.ExitCode -ne 0 })
$failed = $failedSteps.Count -gt 0 -or $problems.Count -gt 0

# ------------------------------------------------------------------ the brief

$brief = [System.Text.StringBuilder]::new()
function Add-Line([string]$Text = '') { [void]$brief.Append($Text).Append("`n") }
function Add-Whole([string]$Text) {
    $fence = Get-RoundFence $Text
    Add-Line $fence
    [void]$brief.Append($Text)
    if ($Text.Length -gt 0 -and -not $Text.EndsWith("`n")) { [void]$brief.Append("`n") }
    Add-Line $fence
}

# The last build's errors, whole, from the build_log folder build_cpp.ps1
# writes (tools/build_targets.ps1 owns its file names). Every non-empty
# errors-only file goes in. A failed target with no non-empty errors-only file
# (a Ninja build writes none) gives its whole log instead. A missing folder,
# list or log is one line, and the brief carries on.
function Add-BuildErrors([string]$LogDir) {
    Add-Line '## Build errors'
    Add-Line
    if (-not (Test-Path -LiteralPath $LogDir -PathType Container)) {
        Add-Line "No build_log folder at $LogDir, so no build error is shown."
        Add-Line
        return
    }
    $files = @(Get-ChildItem -LiteralPath $LogDir -File | Sort-Object Name -CaseSensitive)
    $shown = 0
    $errorsOnly = @{}
    foreach ($f in $files) {
        if (-not $f.Name.EndsWith('.errors.log', [StringComparison]::OrdinalIgnoreCase)) { continue }
        if ($f.Length -eq 0) { continue }
        $errorsOnly[$f.Name.Substring(0, $f.Name.Length - '.errors.log'.Length)] = $true
        Add-Line "### $($f.FullName)"
        Add-Line
        Add-Whole ([IO.File]::ReadAllText($f.FullName))
        Add-Line
        $shown++
    }
    $listPath = Join-Path $LogDir 'failed_targets.txt'
    if (-not (Test-Path -LiteralPath $listPath -PathType Leaf)) {
        Add-Line "No failed_targets.txt in $LogDir, so no failed target's whole log is shown."
        Add-Line
    } else {
        $failedTargets = @([IO.File]::ReadAllLines($listPath) | ForEach-Object { $_.Trim() } | Where-Object { $_ })
        foreach ($t in $failedTargets) {
            if ($errorsOnly.ContainsKey($t)) { continue }
            $log = Join-Path $LogDir "$t.log"
            if (-not (Test-Path -LiteralPath $log -PathType Leaf)) {
                Add-Line "The failed target $t has no $t.log in $LogDir."
                Add-Line
                continue
            }
            Add-Line "### $log"
            Add-Line
            Add-Whole ([IO.File]::ReadAllText($log))
            Add-Line
            $shown++
        }
    }
    if ($shown -eq 0) {
        Add-Line 'No build error.'
        Add-Line
    }
}

Add-Line '# Test round fix brief'
Add-Line
Add-Line "Folder: $folder"
Add-Line "Commit: $(if ($start -is [string]) { "unknown ($start)" } else { $start.Commit })"
Add-Line "Range: $Range"
Add-Line "Result: $(if ($failed) { 'failed' } else { 'passed' })"
Add-Line
Add-Line '## What the precheck printed'
Add-Line
Add-Whole $precheckText
Add-Line
Add-Line '## What ran'
Add-Line
foreach ($s in $ran) {
    Add-Line "- exit $($s.ExitCode), $(Format-RoundSeconds $s.Seconds): ``$($s.Command)``"
    Add-Line "  output: $($s.Output)"
}
foreach ($p in $problems) { Add-Line "- not run: $p" }
Add-Line
Add-Line '## Failures'
Add-Line
if ($failedSteps.Count -eq 0) { Add-Line 'No command failed.' }
foreach ($s in $failedSteps) {
    Add-Line "### exit $($s.ExitCode): ``$($s.Command)``"
    Add-Line
    Add-Whole ([IO.File]::ReadAllText($s.Output))
    Add-Line
}

Add-BuildErrors (Join-Path $buildDir 'build_log')

$briefPath = Join-Path $roundDir 'fix_brief.md'
$briefText = $brief.ToString()
[IO.File]::WriteAllText($briefPath, $briefText, [System.Text.UTF8Encoding]::new($false))
$briefLines = ([regex]::Matches($briefText, "`n")).Count

$recordProblem = Write-RoundRecord $start $folder $ran $failed

Write-Output "brief: $briefPath ($briefLines lines)"
foreach ($s in $ran) { Write-Output "exit $($s.ExitCode)  $(Format-RoundSeconds $s.Seconds)  $($s.Command)" }
foreach ($p in $problems) { Write-Output "not run: $p" }
if ($recordProblem) { Write-Output $recordProblem }
exit $(if ($failed) { 1 } else { 0 })
