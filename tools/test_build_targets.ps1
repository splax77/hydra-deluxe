#Requires -Version 7.0
<#
Self-test for tools/build_targets.ps1, the build loop build_cpp.ps1 runs.

    pwsh -NoProfile -File tools/test_build_targets.ps1

It never starts cmake, MSBuild or Ninja. Each case hands the loop script blocks
that only record what they were given and set an exit code; the Ninja case runs
cmd.exe to print lines. The project files the compile-only pass reads are
written by this test, in a temporary fixture. Whether the real build tools do
what these arguments ask is checked by a real build, which only the main
session runs.
#>
[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'build_targets.ps1')
$script:Failures = [System.Collections.Generic.List[string]]::new()
$script:Passes = 0

function Check([bool]$Ok, [string]$What) {
    if ($Ok) { $script:Passes++ } else { $script:Failures.Add($What) }
}

# Runs one build and splits what it printed from what it returned.
function Invoke-Captured([scriptblock]$Run) {
    $all = @(& $Run 6>&1)
    $info = [System.Management.Automation.InformationRecord]
    $results = @($all | Where-Object { $_ -isnot $info })
    if ($results.Count -ne 1) { throw "the build returned $($results.Count) objects, not one" }
    [pscustomobject]@{
        Result  = $results[0]
        Printed = @($all | Where-Object { $_ -is $info } | ForEach-Object { "$_" })
    }
}

# The value of one logger switch's logfile parameter, or $null.
function Get-LogFileOf([string[]]$NativeArgs, [string]$Switch) {
    $hits = @($NativeArgs | Where-Object { $_ -like "${Switch}:*" })
    if ($hits.Count -ne 1) { return $null }
    if ($hits[0] -match 'logfile=([^;]+)') { return $Matches[1] }
    $null
}

# A small project file in the shape CMake writes: a ProjectReference with no
# Include in an ItemDefinitionGroup (defaults, not a reference), source items
# unless -NoSources, and one ProjectReference item per reference.
function New-Project([string]$Path, [string[]]$References = @(), [switch]$NoSources) {
    $src = if ($NoSources) { '' } else { '    <ClCompile Include="C:\src\one.cpp" />' }
    $refs = ($References | ForEach-Object {
        "    <ProjectReference Include=`"$_`">`n      <Project>{00000000-0000-0000-0000-000000000000}</Project>`n    </ProjectReference>"
    }) -join "`n"
    $xml = @"
<?xml version="1.0" encoding="utf-8"?>
<Project DefaultTargets="Build" xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <ItemDefinitionGroup>
    <ProjectReference>
      <LinkLibraryDependencies>false</LinkLibraryDependencies>
    </ProjectReference>
  </ItemDefinitionGroup>
  <ItemGroup>
$src
  </ItemGroup>
  <ItemGroup>
$refs
  </ItemGroup>
</Project>
"@
    Set-Content -LiteralPath $Path -Value $xml
}

$fixture = Join-Path ([IO.Path]::GetTempPath()) ("build_targets_" + [guid]::NewGuid().ToString('N').Substring(0, 8))
New-Item -ItemType Directory -Path $fixture | Out-Null

try {
    # ---- A1: the second of three targets fails ----
    $buildDir = Join-Path $fixture 'a1'
    New-Item -ItemType Directory -Path $buildDir | Out-Null
    $logDir = Join-Path $buildDir 'build_log'
    $script:Built = [System.Collections.Generic.List[object]]::new()
    $script:Compiled = [System.Collections.Generic.List[string]]::new()
    $failSecond = { param($name, $nativeArgs)
        $script:Built.Add([pscustomobject]@{ Name = $name; Args = $nativeArgs })
        $global:LASTEXITCODE = if ($name -eq 'b') { 1 } else { 0 }
    }
    $compileRecord = { param($name, $nativeArgs) $script:Compiled.Add($name); $global:LASTEXITCODE = 0 }
    $run = Invoke-Captured { Invoke-BuildTargets -Targets 'a', 'b', 'c' -BuildDir $buildDir -LogDir $logDir -BuildOne $failSecond -CompileOne $compileRecord }
    Check (($script:Built.Name -join ',') -eq 'a,b,c') "every target is attempted in order after the second fails (got: $($script:Built.Name -join ','))"
    Check (-not $run.Result.Ok) 'a build with a failed target reports failure'
    Check ((@($run.Result.Loop.Failed.Name) -join ',') -eq 'b') "only the failed target is in the result (got: $(@($run.Result.Loop.Failed.Name) -join ','))"
    $summary = @($run.Printed | Where-Object { $_ -like 'build failed:*' })
    Check ($summary.Count -eq 1 -and $summary[0] -like 'build failed: b (exit code 1)*') "the summary names only the failed target (got: $($summary -join ' | '))"
    # b has no project file here, so the compile-only pass ran and said so.
    Check ($null -ne $run.Result.CompileOnly) 'the compile-only pass runs after a failed target'
    Check (@($run.Printed | Where-Object { $_ -like '*no project file*b.vcxproj*' }).Count -eq 1) 'a failed target with no project file is reported, not passed over'
    Check ($script:Compiled.Count -eq 0) 'no compile-only call runs for a project file that does not exist'
    $failedFile = Join-Path $logDir 'failed_targets.txt'
    Check ((Test-Path -LiteralPath $failedFile) -and ((@(Get-Content -LiteralPath $failedFile) -join ',') -eq 'b')) "build_log\failed_targets.txt lists only the failed target"

    # ---- A1: three passing targets; A2: their MSBuild logger arguments ----
    $script:Built.Clear(); $script:Compiled.Clear()
    $allPass = { param($name, $nativeArgs)
        $script:Built.Add([pscustomobject]@{ Name = $name; Args = $nativeArgs })
        $global:LASTEXITCODE = 0
    }
    $run = Invoke-Captured { Invoke-BuildTargets -Targets 'a', 'b', 'c' -BuildDir $buildDir -LogDir $logDir -BuildOne $allPass -CompileOne $compileRecord }
    Check ($run.Result.Ok) 'a build whose targets all pass reports success'
    Check (@($run.Printed | Where-Object { $_ -like 'build failed:*' }).Count -eq 0) 'a passing build prints no failed target'
    Check ($null -eq $run.Result.CompileOnly -and $script:Compiled.Count -eq 0) 'the compile-only pass does not run when every target passed'
    $failedFile = Join-Path $logDir 'failed_targets.txt'
    Check ((Test-Path -LiteralPath $failedFile) -and (Get-Item -LiteralPath $failedFile).Length -eq 0) 'build_log\failed_targets.txt is written, empty, when nothing failed'
    $files = [System.Collections.Generic.List[string]]::new()
    foreach ($b in $script:Built) {
        $whole = Get-LogFileOf $b.Args '-flp1'
        $errors = Get-LogFileOf $b.Args '-flp2'
        Check ($b.Args[0] -eq '--') "the MSBuild switches for $($b.Name) come after cmake's --"
        # The names test_round.ps1 reads, as the main session fixed them.
        Check ($whole -eq (Join-Path $logDir "$($b.Name).log")) "target $($b.Name)'s whole log is build_log\<target>.log (got: $whole)"
        Check ($errors -eq (Join-Path $logDir "$($b.Name).errors.log")) "target $($b.Name)'s errors-only log is build_log\<target>.errors.log (got: $errors)"
        Check (@($b.Args | Where-Object { $_ -like '-flp2:*' -and ($_ -split ';') -contains 'errorsonly' }).Count -eq 1) "target $($b.Name)'s second file logger writes errors only"
        Check (@($b.Args | Where-Object { $_ -like '-flp1:*' -and ($_ -split ';') -contains 'errorsonly' }).Count -eq 0) "target $($b.Name)'s first file logger writes the whole log"
        Check (-not ($b.Args -contains '-lowPriority')) 'no low-priority switch when none is asked for'
        $files.Add($whole); $files.Add($errors)
    }
    Check (@($files | Sort-Object -Unique).Count -eq 6) "three targets write six different files (got: $($files -join ', '))"

    $script:Built.Clear()
    $null = Invoke-Captured { Invoke-BuildTargets -Targets 'a' -BuildDir $buildDir -LogDir $logDir -LowPriority -BuildOne $allPass -CompileOne $compileRecord }
    Check ($script:Built[0].Args -contains '-lowPriority') 'the low-priority switch is passed when asked for'

    # ---- A1: a step that throws, and one that runs no command, both fail without stopping the loop ----
    $script:Built.Clear()
    $odd = { param($name, $nativeArgs)
        $script:Built.Add([pscustomobject]@{ Name = $name; Args = $nativeArgs })
        if ($name -eq 'thrower') { throw 'cmake not found' }
        if ($name -eq 'ok') { $global:LASTEXITCODE = 0 }
    }
    $run = Invoke-Captured { Invoke-BuildTargets -Targets 'thrower', 'silent', 'ok' -BuildDir $buildDir -LogDir $logDir -BuildOne $odd -CompileOne $compileRecord }
    Check (($script:Built.Name -join ',') -eq 'thrower,silent,ok') "a target that throws does not stop the next (got: $($script:Built.Name -join ','))"
    Check ((@($run.Result.Loop.Failed.Name) -join ',') -eq 'thrower,silent') "a throw and a step with no exit code both count as failed (got: $(@($run.Result.Loop.Failed.Name) -join ','))"

    # ---- The log folder is replaced by each build ----
    $stale = Join-Path $logDir 'old_target.errors.log'
    Set-Content -LiteralPath $stale -Value 'error from an earlier build'
    $null = Invoke-Captured { Invoke-BuildTargets -Targets 'a' -BuildDir $buildDir -LogDir $logDir -BuildOne $allPass -CompileOne $compileRecord }
    Check (-not (Test-Path -LiteralPath $stale)) 'a file left from an earlier build is gone after the next build'
    Check (Test-Path -LiteralPath $logDir -PathType Container) 'the log folder exists after a build'

    # ---- A4: the compile-only pass follows the project references ----
    # p1 references p2, p3 and util; p2 references p3 by a relative path;
    # util (no sources, like ALL_BUILD) references p4.
    $buildDir = Join-Path $fixture 'a4'
    New-Item -ItemType Directory -Path $buildDir | Out-Null
    $logDir = Join-Path $buildDir 'build_log'
    $sub = Join-Path $buildDir 'third_party\lib'
    New-Item -ItemType Directory -Path $sub | Out-Null
    $p4 = Join-Path $sub 'p4.vcxproj'
    New-Project (Join-Path $buildDir 'p1.vcxproj') @((Join-Path $buildDir 'p2.vcxproj'), (Join-Path $buildDir 'p3.vcxproj'), (Join-Path $buildDir 'util.vcxproj'))
    New-Project (Join-Path $buildDir 'p2.vcxproj') @('p3.vcxproj')
    New-Project (Join-Path $buildDir 'p3.vcxproj')
    New-Project (Join-Path $buildDir 'util.vcxproj') @($p4) -NoSources
    New-Project $p4
    $script:Built.Clear()
    $script:CompiledCalls = [System.Collections.Generic.List[object]]::new()
    $failP1 = { param($name, $nativeArgs)
        $script:Built.Add([pscustomobject]@{ Name = $name; Args = $nativeArgs })
        $global:LASTEXITCODE = if ($name -eq 'p1') { 1 } else { 0 }
    }
    $compileClean = { param($name, $nativeArgs)
        $script:CompiledCalls.Add([pscustomobject]@{ Name = $name; Args = $nativeArgs })
        $global:LASTEXITCODE = 0
    }
    $run = Invoke-Captured { Invoke-BuildTargets -Targets 'p1', 'other' -BuildDir $buildDir -LogDir $logDir -BuildOne $failP1 -CompileOne $compileClean }
    $names = @($script:CompiledCalls.Name)
    Check ((($names | Sort-Object) -join ',') -eq 'p1,p2,p3,p4') "the pass compiles the failed target and every project it needs, through a project with no sources (got: $($names -join ','))"
    Check (@($names | Sort-Object -Unique).Count -eq $names.Count) "each project is compiled once (got: $($names -join ','))"
    Check (-not ($names -contains 'util')) 'a project with no sources gets no compile-only call'
    Check (-not ($names -contains 'other')) 'a target that passed is not visited unless a failed one needs it'
    foreach ($c in $script:CompiledCalls) {
        Check ($c.Args[0] -eq '--') "the compile-only switches for $($c.Name) come after cmake's --"
        Check ($c.Args -contains '-t:ClCompile' -and $c.Args -contains '-p:BuildProjectReferences=false') "project $($c.Name) is compiled with only the compile target and no references built"
        $whole = Get-LogFileOf $c.Args '-flp1'
        $errors = Get-LogFileOf $c.Args '-flp2'
        Check ($whole -eq (Join-Path $logDir "$($c.Name).compile_only.log")) "project $($c.Name)'s whole log is build_log\<project>.compile_only.log (got: $whole)"
        Check ($errors -eq (Join-Path $logDir "$($c.Name).compile_only.errors.log")) "project $($c.Name)'s errors-only log is build_log\<project>.compile_only.errors.log (got: $errors)"
    }
    $p1Target = @($script:Built | Where-Object Name -eq 'p1')[0]
    $p1Compile = @($script:CompiledCalls | Where-Object Name -eq 'p1')[0]
    Check ((Get-LogFileOf $p1Target.Args '-flp1') -ne (Get-LogFileOf $p1Compile.Args '-flp1')) "the compile-only files never replace the target's own files"
    Check (-not $run.Result.Ok) 'a clean compile-only pass never turns a failed build into a passed one'

    # ---- A5: Ninja keeps going, and its whole output is kept in a file ----
    $buildDir = Join-Path $fixture 'a5'
    New-Item -ItemType Directory -Path $buildDir | Out-Null
    $logDir = Join-Path $buildDir 'build_log'
    $script:Built.Clear(); $script:Compiled.Clear()
    $ninjaStep = { param($name, $nativeArgs)
        $script:Built.Add([pscustomobject]@{ Name = $name; Args = $nativeArgs })
        $code = if ($name -eq 'n2') { 2 } else { 0 }
        cmd.exe /d /c "(echo $name out one)&(echo $name out two)&(echo $name err one)1>&2&(echo $name out three)&exit /b $code"
    }
    $run = Invoke-Captured { Invoke-BuildTargets -Targets 'n1', 'n2' -BuildDir $buildDir -LogDir $logDir -Ninja -LowPriority -BuildOne $ninjaStep -CompileOne $compileRecord }
    foreach ($b in $script:Built) {
        Check (($b.Args -join ' ') -eq '-- -k 0') "Ninja gets -k 0 after cmake's --, and no MSBuild switch (got: $($b.Args -join ' '))"
    }
    $names = @(Get-ChildItem -LiteralPath $logDir -File | ForEach-Object Name | Sort-Object)
    Check (($names -join ',') -eq 'failed_targets.txt,n1.log,n2.log') "a Ninja build writes one <target>.log per target and no errors-only file (got: $($names -join ','))"
    foreach ($n in 'n1', 'n2') {
        $log = Join-Path $logDir "$n.log"
        if (-not (Test-Path -LiteralPath $log)) { continue }
        $lines = @(Get-Content -LiteralPath $log)
        $out = @($lines | Where-Object { $_ -like "$n out *" })
        Check (($out -join '|') -eq "$n out one|$n out two|$n out three") "the whole-log file holds every line printed to standard output, in order (got: $($lines -join '|'))"
        Check ($lines -contains "$n err one") "the whole-log file holds the line printed to standard error (got: $($lines -join '|'))"
        Check ($lines.Count -eq 4) "the whole-log file holds nothing but what was printed (got: $($lines -join '|'))"
    }
    Check ((@($run.Result.Loop.Failed.Name) -join ',') -eq 'n2') "a Ninja target's exit code survives the copy to the file (got: $(@($run.Result.Loop.Failed.Name) -join ','))"
    Check ($null -eq $run.Result.CompileOnly -and $script:Compiled.Count -eq 0) 'a failed Ninja build runs no compile-only pass'
    $summary = @($run.Printed | Where-Object { $_ -like 'build failed:*' })
    Check ($summary.Count -eq 1 -and $summary[0] -like 'build failed: n2 (exit code 2); whole log in *') "the Ninja summary names the failed target and its whole log (got: $($summary -join ' | '))"

    # ---- Which errors-only files hold an error ----
    # MSBuild's errors-only logger leaves the UTF-8 byte order mark alone in
    # the file of a call with no error; the bytes below are that file's.
    $buildDir = Join-Path $fixture 'errors'
    New-Item -ItemType Directory -Path $buildDir | Out-Null
    $logDir = Get-BuildLogDir ($buildDir.Replace('\', '/'))
    Check ((Split-Path -Parent $logDir) -eq [IO.Path]::GetFullPath($buildDir) -and -not $logDir.Contains('/')) "the log folder sits in the build folder, spelled with backslashes only (got: $logDir)"
    New-Item -ItemType Directory -Path $logDir | Out-Null
    $bom = [byte[]](0xEF, 0xBB, 0xBF)
    $realError = 'C:\src\one.cpp(3,1): error C2143: syntax error: missing '';'' before ''}'' [C:\build\real.vcxproj]'
    $cases = [ordered]@{
        bom_only     = @{ Bytes = $bom; Holds = $false }
        bom_newline  = @{ Bytes = $bom + [Text.Encoding]::UTF8.GetBytes("`r`n"); Holds = $false }
        empty        = @{ Bytes = [byte[]]@(); Holds = $false }
        bom_error    = @{ Bytes = $bom + [Text.Encoding]::UTF8.GetBytes("$realError`r`n"); Holds = $true }
        no_bom_error = @{ Bytes = [Text.Encoding]::UTF8.GetBytes("$realError`r`n"); Holds = $true }
    }
    foreach ($name in $cases.Keys) {
        [IO.File]::WriteAllBytes((Get-BuildLogPaths $logDir $name).Errors, $cases[$name].Bytes)
    }
    # A whole log with text in it is never an errors-only file.
    [IO.File]::WriteAllText((Get-BuildLogPaths $logDir 'whole_only').Whole, "$realError`r`n")
    foreach ($name in $cases.Keys) {
        $got = Test-BuildErrorsFile (Get-BuildLogPaths $logDir $name).Errors
        Check ($got -eq $cases[$name].Holds) "the errors-only file '$name' holds an error: expected $($cases[$name].Holds), got $got"
    }
    Check (-not (Test-BuildErrorsFile (Get-BuildLogPaths $logDir 'never_built').Errors)) 'a missing errors-only file holds no error'
    $holding = @(Get-BuildErrorsFiles $logDir | ForEach-Object FullName | Sort-Object)
    $expected = @($cases.Keys | Where-Object { $cases[$_].Holds } | ForEach-Object { (Get-BuildLogPaths $logDir $_).Errors } | Sort-Object)
    Check (($holding -join ',') -eq ($expected -join ',')) "the folder's errors-only files that hold an error are exactly those with error text (got: $($holding -join ', '))"
    # The console line names an errors-only file only when it holds an error.
    foreach ($name in 'bom_only', 'bom_error') {
        $logs = Get-BuildLogPaths $logDir $name
        $line = Format-FailedStep 'build failed' ([pscustomobject]@{ Name = $name; Code = 1; Note = ''; Whole = $logs.Whole; Errors = $logs.Errors })
        $named = $line.Contains("errors in $($logs.Errors)")
        Check ($named -eq ($name -eq 'bom_error')) "the failed-step line names the errors-only file of '$name' only if it holds an error (got: $line)"
        Check ($line.EndsWith("; whole log in $($logs.Whole)")) "the failed-step line for '$name' names the whole log"
    }
} finally {
    Remove-Item -LiteralPath $fixture -Recurse -Force -ErrorAction SilentlyContinue
}

if ($script:Failures.Count) {
    $script:Failures | ForEach-Object { Write-Host "FAIL: $_" }
    Write-Host "$($script:Passes) passed, $($script:Failures.Count) failed"
    exit 1
}
Write-Host "$($script:Passes) passed, 0 failed"
