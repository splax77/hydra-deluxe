#Requires -Version 7.0
<#
Self-test for tools/test_round.ps1.

    pwsh -NoProfile -File tools/test_test_round.ps1

It makes a tiny git repository with a CMakePresets.json in a temp folder, and
small .cmd files that stand in for hydra_precheck and the three test programs.
Each stand-in writes the arguments it got to a file, prints a payload file the
test wrote and exits with the code the test chose. The real tool runs on that
repository in its own pwsh, through -Programs. No real test program and no
build ever runs. The fixture is deleted at the end; this repository is never
touched.

The cases: a round whose second test program fails; a round where every
program passes and two lines run a whole suite or nothing; a round whose
precheck printed no line for one program; a build_log folder with errors-only
files (some empty, some holding only a byte order mark), whole logs and a
failed-target list; the same folder with no list; a round with a short time
limit where one test program outlives it, and a second one starts a child
process that outlives it too; a precheck that outlives the limit.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
$script:Failures = [System.Collections.Generic.List[string]]::new()
$script:Passes = 0
$tool = Join-Path $PSScriptRoot 'test_round.ps1'
$range = 'main...HEAD'

function Check([bool]$Ok, [string]$What) {
    if ($Ok) { $script:Passes++ } else { $script:Failures.Add($What) }
}

$fixture = Join-Path ([IO.Path]::GetTempPath()) ("test_round_fixture_" + [guid]::NewGuid().ToString('N').Substring(0, 8))
$repo = Join-Path $fixture 'repo'
$standIns = Join-Path $fixture 'standins'
$roundDir = Join-Path $repo 'build-cpp\test_round'
$recordPath = Join-Path $repo '.git\test_results.jsonl'
New-Item -ItemType Directory -Path $repo, $standIns | Out-Null
$utf8 = [System.Text.UTF8Encoding]::new($false)

function Invoke-FixtureGit([string[]]$GitArgs) {
    $out = & git -C $repo -c user.name=probe -c user.email=probe@example.invalid -c core.autocrlf=false @GitArgs 2>&1
    if ($LASTEXITCODE -ne 0) { throw "git $($GitArgs -join ' '): $($out | Out-String)" }
    $out
}

# The repository: a preset file the tool reads its build folder from, and a
# .gitignore so the build folder never shows as a changed path.
[IO.File]::WriteAllText((Join-Path $repo 'CMakePresets.json'), @'
{
  "version": 6,
  "configurePresets": [ { "name": "default", "binaryDir": "${sourceDir}/build-cpp" } ],
  "buildPresets": [ { "name": "default", "configurePreset": "default", "configuration": "Release" } ]
}
'@)
[IO.File]::WriteAllText((Join-Path $repo '.gitignore'), "build-cpp/`n")
[IO.File]::WriteAllText((Join-Path $repo 'a.txt'), "one`n")
Invoke-FixtureGit @('init', '-q', '-b', 'main') | Out-Null
Invoke-FixtureGit @('add', '-A') | Out-Null
Invoke-FixtureGit @('commit', '-q', '-m', 'fixture') | Out-Null
$head = "$(Invoke-FixtureGit @('rev-parse', 'HEAD'))".Trim()
$repoFull = [IO.Path]::GetFullPath($repo).TrimEnd('\')

$names = @('hydra_precheck', 'hydra_tests', 'hydra_uitest', 'hydra_pathbuilder_uitest')
function Get-ArgsFile([string]$Name) { Join-Path $standIns "$Name.args" }
function Get-StandIn([string]$Name) { Join-Path $standIns "$Name.cmd" }

# A stand-in: records each run's arguments, one per line after a '---' line,
# prints $Out to stdout and then $Err to stderr, byte for byte, runs the
# command line $Then if one is given, and exits $Exit.
function Write-StandIn([string]$Name, [int]$Exit, [string]$Out, [string]$Err = '', [string]$Then = '') {
    $outFile = Join-Path $standIns "$Name.out"
    $errFile = Join-Path $standIns "$Name.err"
    [IO.File]::WriteAllText($outFile, $Out, $utf8)
    [IO.File]::WriteAllText($errFile, $Err, $utf8)
    $argsFile = Get-ArgsFile $Name
    $lines = @(
        '@echo off'
        ">>`"$argsFile`" echo(---"
        ':next'
        'if "%~1"=="" goto done'
        ">>`"$argsFile`" echo(%~1"
        'shift'
        'goto next'
        ':done'
        "type `"$outFile`""
    )
    if ($Err) { $lines += "type `"$errFile`" 1>&2" }
    if ($Then) { $lines += $Then }
    $lines += "exit /b $Exit"
    [IO.File]::WriteAllText((Get-StandIn $Name), ($lines -join "`r`n") + "`r`n", [System.Text.Encoding]::ASCII)
}

# The arguments of each run a stand-in recorded, one list per run.
function Get-Runs([string]$Name) {
    $file = Get-ArgsFile $Name
    if (-not (Test-Path -LiteralPath $file)) { return , @() }
    $runs = [System.Collections.Generic.List[object]]::new()
    $current = $null
    foreach ($line in [IO.File]::ReadAllLines($file)) {
        if ($line -eq '---') { $current = [System.Collections.Generic.List[string]]::new(); $runs.Add($current); continue }
        $current.Add($line)
    }
    , @($runs | ForEach-Object { , @($_.ToArray()) })
}

function Same-Words([string[]]$A, [string[]]$B) { (@($A) -join "`n") -ceq (@($B) -join "`n") }

function Reset-StandIns {
    foreach ($n in $names) { Remove-Item -LiteralPath (Get-ArgsFile $n) -Force -ErrorAction SilentlyContinue }
}

# $Limit, when given, is passed as the tool's -RunLimitSeconds.
function Invoke-Round([int]$Limit = 0) {
    $table = ($names | ForEach-Object { "$_='$(Get-StandIn $_)'" }) -join '; '
    $limitArg = if ($Limit) { " -RunLimitSeconds $Limit" } else { '' }
    $command = "& '$tool' -Repo '$repo' -Range '$range' -Programs @{ $table }$limitArg; exit `$LASTEXITCODE"
    $out = @(& pwsh -NoProfile -Command $command 2>&1 | ForEach-Object { "$_" })
    [pscustomobject]@{ Code = $LASTEXITCODE; Lines = $out }
}

function Get-Records {
    if (-not (Test-Path -LiteralPath $recordPath)) { return , @() }
    , @([IO.File]::ReadAllLines($recordPath) | Where-Object { $_ } | ForEach-Object { $_ | ConvertFrom-Json })
}

function Read-Brief { [IO.File]::ReadAllText((Join-Path $roundDir 'fix_brief.md')) }

try {
    $testsOut = "[doctest] test cases: 4 | 4 passed`n"
    $pbOut = "[PASS] paste-refused-keeps-path`n1 of 1 passed`n"
    # The failing program: several lines on stdout, then more on stderr, with
    # a non-ASCII letter and a backtick fence inside, so a fence or an
    # encoding that changed the text would show.
    $uiOut = "[FAIL] paths-list`n  check failed: row count`n  ``````text inside`````` `n  caf" + [char]0x00E9 + " line`n"
    $uiErr = "child stderr line 1`nchild stderr line 2`n"
    $uiPassOut = "[PASS] paths-list`n1 of 1 passed`n"

    # --- Case 1: the second test program fails; every program still runs.
    $lines1 = @(
        'tests: "-sf=*test_a.cpp,*test_b.cpp"'
        'always: "-sf=*single_owner*"'
        'always: "-sf=*test_precheck*"'
        'names: foo (body)'
        'uitest: --test paths-list --test paste-refused'
        'pb_uitest: --all'
        'why: tests/test_a.cpp  foo'
    )
    Reset-StandIns
    Write-StandIn 'hydra_precheck' 0 (($lines1 -join "`n") + "`n")
    Write-StandIn 'hydra_tests' 0 $testsOut
    Write-StandIn 'hydra_uitest' 1 $uiOut $uiErr
    Write-StandIn 'hydra_pathbuilder_uitest' 0 $pbOut
    $r = Invoke-Round
    Check ($r.Code -eq 1) "case 1: the tool exits 1 when a program failed (got $($r.Code))"

    $pre = Get-Runs 'hydra_precheck'
    Check ($pre.Count -eq 1 -and (Same-Words $pre[0] @('--repo', $repoFull, '--tests', $range))) "case 1: the precheck ran once with --repo <folder> --tests <range> (got $($pre | ForEach-Object { $_ -join ' ' }))"
    $tests = Get-Runs 'hydra_tests'
    Check ($tests.Count -eq 3) "case 1: hydra_tests ran once for the tests: line and once per always: line (got $($tests.Count) runs)"
    if ($tests.Count -eq 3) {
        Check (Same-Words $tests[0] @('-sf=*test_a.cpp,*test_b.cpp')) "case 1: the tests: run got exactly the line's filter (got $($tests[0] -join ' | '))"
        Check (Same-Words $tests[1] @('-sf=*single_owner*')) "case 1: the first always: run got exactly its filter (got $($tests[1] -join ' | '))"
        Check (Same-Words $tests[2] @('-sf=*test_precheck*')) "case 1: the second always: run got exactly its filter (got $($tests[2] -join ' | '))"
    }
    $ui = Get-Runs 'hydra_uitest'
    Check ($ui.Count -eq 1 -and (Same-Words $ui[0] @('--test', 'paths-list', '--test', 'paste-refused'))) "case 1: hydra_uitest got exactly the uitest: line's words"
    $pb = Get-Runs 'hydra_pathbuilder_uitest'
    Check ($pb.Count -eq 1 -and (Same-Words $pb[0] @('--all'))) "case 1: the Path Builder runner ran after the failure, with exactly --all"

    # Each saved output equals what its program printed, byte for byte.
    $expected = [ordered]@{
        '00_hydra_precheck.txt' = (($lines1 -join "`n") + "`n")
        '01_hydra_tests.txt' = $testsOut
        '02_hydra_tests.txt' = $testsOut
        '03_hydra_tests.txt' = $testsOut
        '04_hydra_uitest.txt' = $uiOut + $uiErr
        '05_hydra_pathbuilder_uitest.txt' = $pbOut
    }
    foreach ($file in $expected.Keys) {
        $path = Join-Path $roundDir $file
        $same = (Test-Path -LiteralPath $path) -and
            ([Convert]::ToBase64String([IO.File]::ReadAllBytes($path)) -ceq [Convert]::ToBase64String($utf8.GetBytes($expected[$file])))
        Check $same "case 1: $file equals what its program printed, byte for byte"
    }

    $brief = Read-Brief
    $briefLines = @($brief -split "`n")
    Check ($brief.Contains($uiOut + $uiErr)) "case 1: the brief holds the failed program's whole output, stdout and stderr, as one block"
    foreach ($l in @(($uiOut + $uiErr) -split "`n" | Where-Object { $_ })) {
        Check ($briefLines -ccontains $l) "case 1: the brief holds the failed output's line '$l' whole"
    }
    Check (-not $brief.Contains($testsOut) -and -not $brief.Contains($pbOut)) "case 1: the brief holds no passing program's output"
    Check ($brief.Contains(($lines1 -join "`n") + "`n")) "case 1: the brief holds the precheck's lines as printed"
    $passing = @(
        @{ Name = 'hydra_tests'; Words = @('-sf=*test_a.cpp,*test_b.cpp') }
        @{ Name = 'hydra_tests'; Words = @('-sf=*single_owner*') }
        @{ Name = 'hydra_tests'; Words = @('-sf=*test_precheck*') }
        @{ Name = 'hydra_pathbuilder_uitest'; Words = @('--all') }
    )
    foreach ($p in $passing) {
        $hit = @($briefLines | Where-Object {
                $line = $_
                $line.Contains('exit 0,') -and $line.Contains((Get-StandIn $p.Name)) -and
                @($p.Words | Where-Object { -not $line.Contains($_) }).Count -eq 0
            })
        Check ($hit.Count -ge 1) "case 1: the brief names the passing command $($p.Name) $($p.Words -join ' ') with exit code 0"
    }
    $uiLine = @($briefLines | Where-Object { $_.Contains('exit 1,') -and $_.Contains((Get-StandIn 'hydra_uitest')) })
    Check ($uiLine.Count -ge 1) "case 1: the brief names the failed command with exit code 1"

    # The console: the brief's path and line count, then one line per program.
    $briefCount = ([regex]::Matches($brief, "`n")).Count
    Check ($r.Lines.Count -eq 7) "case 1: the console holds 7 lines, the brief's and one per program (got $($r.Lines.Count): $($r.Lines -join ' / '))"
    Check ($r.Lines.Count -ge 1 -and $r.Lines[0] -ceq "brief: $(Join-Path $roundDir 'fix_brief.md') ($briefCount lines)") "case 1: the first console line names the brief and its true line count (got '$($r.Lines[0])')"
    Check (@($r.Lines | Where-Object { $_.Contains('check failed') -or $_.Contains('[PASS]') }).Count -eq 0) "case 1: no program output reaches the console"

    $records = Get-Records
    Check ($records.Count -eq 1) "case 1: one record line was appended (got $($records.Count))"
    if ($records.Count -ge 1) {
        $rec = $records[-1]
        Check ($rec.failed -eq $true) 'case 1: the record says failed'
        Check ($rec.commit -ceq $head) "case 1: the record names the commit git names for the folder (got $($rec.commit))"
        Check ($rec.repo -ieq $repoFull) "case 1: the record names the folder (got $($rec.repo))"
        Check (@($rec.dirty).Count -eq 0) "case 1: a clean folder records no changed path (got $($rec.dirty -join ', '))"
        Check (((@($rec.programs) | ForEach-Object { $_.exit_code }) -join ',') -eq '0,0,0,0,1,0') "case 1: the record holds each command's exit code in order (got $((@($rec.programs) | ForEach-Object { $_.exit_code }) -join ','))"
        Check (@(@($rec.programs) | Where-Object { -not $_.command }).Count -eq 0) 'case 1: every program in the record has its command text'
        # ConvertFrom-Json turns the time into a date, so the raw line is read.
        $raw = @([IO.File]::ReadAllLines($recordPath))[-1]
        Check ($raw -match '"time":"\d{4}-\d\d-\d\dT[^"]*Z"') "case 1: the record has its UTC time (got $raw)"
    }

    # --- Case 2: every program passes; a whole-suite line runs hydra_tests
    # with no filter, and a (none) line runs nothing.
    [IO.File]::WriteAllText((Join-Path $repo 'a.txt'), "two`n")
    $lines2 = @('tests: whole suite', 'always: "-sf=*single_owner*"', 'uitest: --all', 'pb_uitest: (none)', 'why: CMakeLists.txt  build file')
    Reset-StandIns
    Write-StandIn 'hydra_precheck' 0 (($lines2 -join "`n") + "`n")
    Write-StandIn 'hydra_uitest' 0 $uiPassOut
    $r = Invoke-Round
    Check ($r.Code -eq 0) "case 2: the tool exits 0 when every program passed (got $($r.Code))"
    $tests = Get-Runs 'hydra_tests'
    Check ($tests.Count -eq 2 -and @($tests[0]).Count -eq 0) "case 2: 'tests: whole suite' runs hydra_tests with no argument"
    Check ((Get-Runs 'hydra_pathbuilder_uitest').Count -eq 0) "case 2: 'pb_uitest: (none)' runs nothing"
    # The precheck, the whole suite, the always: run and hydra_uitest.
    Check ($r.Lines.Count -eq 5) "case 2: the console holds the brief's line and one per program (got $($r.Lines.Count))"
    Check ((Read-Brief).Contains('No command failed.')) 'case 2: the brief says no command failed'
    $records = Get-Records
    Check ($records.Count -eq 2) "case 2: a second record line was appended (got $($records.Count))"
    if ($records.Count -eq 2) {
        Check ($records[1].failed -eq $false) 'case 2: the record says not failed'
        Check ((@($records[1].dirty) -join ',') -ceq 'a.txt') "case 2: the record names the changed path (got $($records[1].dirty -join ','))"
    }

    # --- Case 3: the precheck printed no pb_uitest: line. What it printed
    # still runs, and the round fails, because a program was never run.
    $lines3 = @('tests: (none)', 'always: "-sf=*single_owner*"', 'uitest: (none)')
    Reset-StandIns
    Write-StandIn 'hydra_precheck' 0 (($lines3 -join "`n") + "`n")
    $r = Invoke-Round
    Check ($r.Code -eq 1) "case 3: a missing line fails the round (got $($r.Code))"
    Check ((Get-Runs 'hydra_tests').Count -eq 1) 'case 3: the always: line still ran'
    Check (@($r.Lines | Where-Object { $_ -like 'not run:*pb_uitest*' }).Count -eq 1) 'case 3: the console says the pb_uitest: line is missing'
    Check ((Read-Brief).Contains("no 'pb_uitest:' line")) 'case 3: the brief says the pb_uitest: line is missing'
    $records = Get-Records
    Check ($records.Count -eq 3 -and $records[2].failed -eq $true) 'case 3: the record says failed'
    Check ((Read-Brief).Contains('No build_log folder at')) 'case 3: with no build_log folder the brief says so in one line'

    # --- Case 4: the build folder's build_log, under the names
    # tools/build_targets.ps1 writes. The three error lines are real MSBuild
    # lines from st-fx-join's rounds 1 and 3, quoted in the plan (task B2).
    $line1 = @'
C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\st-fx-join\tests\ui\uitest_preview.cpp(1693,9): error C2561: 'uitest::`anonymous-namespace'::open_preview_with_stem': function must return a value [C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\st-fx-join\build-cpp\hydra_uitest_harness.vcxproj]
'@
    $line23 = @'
C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\st-fx-join\tests\single_owner\game_fields.cpp(213,5): error C2678: binary '+': no operator found which takes a left-hand operand of type 'doctest::detail::MessageBuilder' (or there is no acceptable conversion) [C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\st-fx-join\build-cpp\hydra_tests.vcxproj]
C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\st-fx-join\tests\test_stage_tour_words.cpp(39,13): error C2374: '`anonymous-namespace'::kManifest': redefinition; multiple initialization [C:\Users\Patrick\Downloads\Hydra\hydra-test\.claude\worktrees\st-fx-join\build-cpp\hydra_tests.vcxproj]
'@
    $logDir = Join-Path $repo 'build-cpp\build_log'
    New-Item -ItemType Directory -Path $logDir -Force | Out-Null
    $logFiles = [ordered]@{
        'hydra_uitest_harness.errors.log' = $line1 + "`r`n"
        'hydra_uitest_harness.log' = "harness whole log, not wanted: its errors-only file is shown`r`n"
        'hydra_tests.compile_only.errors.log' = $line23 + "`r`n"
        'hydra_tests.compile_only.log' = "compile-only whole log, not wanted`r`n"
        'Hydra.errors.log' = ''
        'Hydra.log' = "Hydra whole log line 1`r`nHydra whole log line 2`r`n"
        'all.log' = "ninja: build stopped: subcommand failed.`r`nFAILED: tests/x.obj`r`n"
        'hydra_bench.log' = "passing target's whole log, not wanted`r`n"
        'hydra_bench.errors.log' = ''
        'hydra_core.log' = "hydra_core whole log line`r`n"
        'failed_targets.txt' = "hydra_uitest_harness`r`nHydra`r`nhydra_core`r`nall`r`nno_log_target`r`n"
    }
    foreach ($name in $logFiles.Keys) { [IO.File]::WriteAllText((Join-Path $logDir $name), $logFiles[$name], $utf8) }
    # What MSBuild's errors-only logger leaves for a call with no error: the
    # UTF-8 byte order mark and nothing else. One belongs to a failed target,
    # one to a passing one.
    $bomOnly = @('hydra_core.errors.log', 'hydra_batch.errors.log')
    foreach ($name in $bomOnly) { [IO.File]::WriteAllBytes((Join-Path $logDir $name), [byte[]](0xEF, 0xBB, 0xBF)) }
    Reset-StandIns
    Write-StandIn 'hydra_precheck' 0 (($lines2 -join "`n") + "`n")
    $r = Invoke-Round
    $brief = Read-Brief
    $briefLines = @($brief -split "\r?\n")
    Check ($r.Code -eq 0) "case 4: build errors in the brief never change the round's exit code (got $($r.Code))"
    foreach ($l in @(($line1 + "`n" + $line23) -split "\r?\n")) {
        Check ($briefLines -ccontains $l) "case 4: the brief holds the real MSBuild line '$($l.Substring(0, 80))...' whole"
    }
    Check ($brief.Contains("Hydra whole log line 1`r`nHydra whole log line 2")) 'case 4: a failed target whose errors-only file is empty gives its whole log'
    Check ($brief.Contains('ninja: build stopped: subcommand failed.')) 'case 4: a failed target with no errors-only file (Ninja) gives its whole log'
    foreach ($name in $bomOnly) {
        Check (-not $brief.Contains($name)) "case 4: the errors-only file $name, which holds only a byte order mark, is not shown as an error"
    }
    Check ($brief.Contains('hydra_core whole log line')) 'case 4: a failed target whose errors-only file holds only a byte order mark gives its whole log'
    Check (-not $brief.Contains('not wanted')) 'case 4: no whole log of a target with errors shown, and none of a passing target'
    Check (@($briefLines | Where-Object { $_.Contains('no_log_target') -and $_.Contains('no_log_target.log') }).Count -eq 1) 'case 4: a failed target with no log is named in one line'
    Check ($r.Lines.Count -eq 5) "case 4: the console stays one line per program (got $($r.Lines.Count))"

    # --- Case 5: build_log holds no failed_targets.txt.
    Remove-Item -LiteralPath (Join-Path $logDir 'failed_targets.txt') -Force
    Reset-StandIns
    $r = Invoke-Round
    $brief = Read-Brief
    Check ($brief.Contains('No failed_targets.txt in')) 'case 5: a missing failed_targets.txt is one line in the brief'
    Check ($brief.Contains($line1)) 'case 5: the errors-only files are still shown'
    Check ($r.Code -eq 0) "case 5: the round still passes (got $($r.Code))"

    # --- Case 6: a short time limit. hydra_tests prints a line and then
    # outlives the limit. hydra_uitest prints a line and starts a child
    # process, as its --all runner does, and both outlive the limit. Each is
    # stopped with every process it started, counts as failed and is named in
    # the brief with what it printed, and the Path Builder runner after them
    # still runs. A sleeper is a pwsh that writes its process id to a file and
    # sleeps $sleepSeconds; with a child file it first starts a second sleeper
    # that writes there. Each stand-in exits 0 if it is never stopped.
    $limit = 8
    $sleepSeconds = 120
    $sleeper = Join-Path $standIns 'sleeper.ps1'
    [IO.File]::WriteAllText($sleeper, @"
param([string]`$PidFile, [string]`$ChildPidFile = '')
if (`$ChildPidFile) {
    `$info = [System.Diagnostics.ProcessStartInfo]::new((Join-Path `$PSHOME 'pwsh.exe'))
    `$info.Arguments = '-NoProfile -File "' + `$PSCommandPath + '" "' + `$ChildPidFile + '"'
    `$info.UseShellExecute = `$false
    `$info.CreateNoWindow = `$true
    [void][System.Diagnostics.Process]::Start(`$info)
}
[IO.File]::WriteAllText(`$PidFile, "`$PID")
Start-Sleep -Seconds $sleepSeconds
"@, $utf8)
    $pwshExe = Join-Path $PSHOME 'pwsh.exe'
    function Get-SleeperLine([string]$PidFile, [string]$ChildPidFile = '') {
        $line = "`"$pwshExe`" -NoProfile -File `"$sleeper`" `"$PidFile`""
        if ($ChildPidFile) { $line += " `"$ChildPidFile`"" }
        $line
    }
    # True when the process whose id the file holds has ended, waiting up to
    # 5 s for one that was just stopped to finish ending.
    function Test-Gone([string]$PidFile) {
        $id = [int]([IO.File]::ReadAllText($PidFile).Trim())
        $p = Get-Process -Id $id -ErrorAction SilentlyContinue
        if (-not $p) { return $true }
        return $p.WaitForExit(5000)
    }
    $testsPid = Join-Path $standIns 'tests.pid'
    $uiPid = Join-Path $standIns 'uitest.pid'
    $uiChildPid = Join-Path $standIns 'uitest_child.pid'
    $testsPartial = "[doctest] running a slow case`n"
    $uiPartial = "[RUN] paths-list`n"
    $lines6 = @('tests: (none)', 'always: "-sf=*slow*"', 'uitest: --all', 'pb_uitest: --all')
    Reset-StandIns
    Write-StandIn 'hydra_precheck' 0 (($lines6 -join "`n") + "`n")
    Write-StandIn 'hydra_tests' 0 $testsPartial '' (Get-SleeperLine $testsPid)
    Write-StandIn 'hydra_uitest' 0 $uiPartial '' (Get-SleeperLine $uiPid $uiChildPid)
    Write-StandIn 'hydra_pathbuilder_uitest' 0 $pbOut
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    $r = Invoke-Round $limit
    $clock.Stop()
    Check ($r.Code -eq 1) "case 6: a run that ran out of time fails the round (got $($r.Code))"
    Check ($clock.Elapsed.TotalSeconds -lt $sleepSeconds) "case 6: the round ended before the stand-ins' $sleepSeconds s sleep did (took $([int]$clock.Elapsed.TotalSeconds) s)"
    foreach ($f in @($testsPid, $uiPid, $uiChildPid)) {
        $there = Test-Path -LiteralPath $f
        Check $there "case 6: $(Split-Path -Leaf $f) was written before the limit, so its process ran"
        if ($there) { Check (Test-Gone $f) "case 6: the process in $(Split-Path -Leaf $f) was stopped" }
    }
    Check ((Get-Runs 'hydra_tests').Count -eq 1) 'case 6: hydra_tests ran once'
    Check ((Get-Runs 'hydra_uitest').Count -eq 1) 'case 6: hydra_uitest ran after hydra_tests ran out of time'
    Check ((Get-Runs 'hydra_pathbuilder_uitest').Count -eq 1) 'case 6: the Path Builder runner ran after two runs ran out of time'
    foreach ($pair in @(@('01_hydra_tests.txt', $testsPartial), @('02_hydra_uitest.txt', $uiPartial))) {
        $path = Join-Path $roundDir $pair[0]
        Check ((Test-Path -LiteralPath $path) -and [IO.File]::ReadAllText($path).StartsWith($pair[1])) "case 6: $($pair[0]) keeps what the program printed before it was stopped"
    }
    $brief = Read-Brief
    $briefLines = @($brief -split "`n")
    foreach ($n in @('hydra_tests', 'hydra_uitest')) {
        $failHead = @($briefLines | Where-Object { $_.StartsWith("### ran out of time after $limit s: ") -and $_.Contains((Get-StandIn $n)) })
        Check ($failHead.Count -eq 1) "case 6: the brief's failures name $n's command as out of time after $limit s"
        $ranLine = @($briefLines | Where-Object { $_.StartsWith("- ran out of time after $limit s, ") -and $_.Contains((Get-StandIn $n)) })
        Check ($ranLine.Count -eq 1) "case 6: the brief's list of what ran says $n ran out of time after $limit s"
    }
    Check (@($briefLines | Where-Object { $_.StartsWith("It ran out of time after $limit s, so the round stopped it") }).Count -eq 2) 'case 6: the brief says of each stopped run that it ran out of time'
    Check ($brief.Contains($testsPartial) -and $brief.Contains($uiPartial)) "case 6: the brief holds each stopped run's output so far"
    Check (-not $brief.Contains($pbOut)) 'case 6: the brief holds no passing program output'
    Check ($r.Lines.Count -eq 5) "case 6: the console holds the brief's line and one per program (got $($r.Lines.Count))"
    Check (@($r.Lines | Where-Object { $_.StartsWith("ran out of time after $limit s") }).Count -eq 2) "case 6: the console says two runs ran out of time (got $($r.Lines -join ' / '))"
    $records = Get-Records
    if ($records.Count -ge 1) {
        $rec = $records[-1]
        Check ($rec.failed -eq $true) 'case 6: the record says failed'
        $codes = @(@($rec.programs) | ForEach-Object { $_.exit_code })
        Check ($codes.Count -eq 4 -and $codes[0] -eq 0 -and $codes[1] -ne 0 -and $codes[2] -ne 0 -and $codes[3] -eq 0) "case 6: the record gives each stopped run a non-zero exit code (got $($codes -join ','))"
    } else { Check $false 'case 6: a record line was appended' }

    # --- Case 7: the precheck itself outlives the limit. It is stopped, the
    # round fails, and nothing it printed so far is run.
    $prePid = Join-Path $standIns 'precheck.pid'
    Reset-StandIns
    Write-StandIn 'hydra_precheck' 0 "always: `"-sf=*slow*`"`n" '' (Get-SleeperLine $prePid)
    $clock = [System.Diagnostics.Stopwatch]::StartNew()
    $r = Invoke-Round $limit
    $clock.Stop()
    Check ($r.Code -eq 1) "case 7: a precheck that ran out of time fails the round (got $($r.Code))"
    Check ($clock.Elapsed.TotalSeconds -lt $sleepSeconds) "case 7: the round ended before the precheck's $sleepSeconds s sleep did (took $([int]$clock.Elapsed.TotalSeconds) s)"
    $there = Test-Path -LiteralPath $prePid
    Check $there 'case 7: precheck.pid was written before the limit, so its process ran'
    if ($there) { Check (Test-Gone $prePid) 'case 7: the precheck process was stopped' }
    Check ((Get-Runs 'hydra_tests').Count -eq 0) 'case 7: no line of a stopped precheck runs'
    $brief = Read-Brief
    Check (@(@($brief -split "`n") | Where-Object { $_.StartsWith("### ran out of time after $limit s: ") -and $_.Contains((Get-StandIn 'hydra_precheck')) }).Count -eq 1) 'case 7: the brief names the precheck as out of time'
    $records = Get-Records
    Check ($records.Count -ge 1 -and $records[-1].failed -eq $true) 'case 7: the record says failed'
} finally {
    # A sleeper a failed case left running is stopped here, so none outlives
    # the self-test.
    foreach ($f in @(Get-ChildItem -LiteralPath $standIns -Filter '*.pid' -ErrorAction SilentlyContinue)) {
        $id = [int]([IO.File]::ReadAllText($f.FullName).Trim())
        $p = Get-Process -Id $id -ErrorAction SilentlyContinue
        if ($p -and $p.ProcessName -eq 'pwsh') { Stop-Process -Id $id -Force -ErrorAction SilentlyContinue }
    }
    Remove-Item -LiteralPath $fixture -Recurse -Force -ErrorAction SilentlyContinue
}

if ($script:Failures.Count) {
    $script:Failures | ForEach-Object { Write-Host "FAIL: $_" }
    Write-Host "$($script:Passes) passed, $($script:Failures.Count) failed"
    exit 1
}
Write-Host "$($script:Passes) passed, 0 failed"
exit 0
