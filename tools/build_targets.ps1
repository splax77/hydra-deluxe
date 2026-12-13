# The build loop build_cpp.ps1 runs: one cmake call per target, carried on
# past a failed one, with each target's output kept in a file, and for a
# Visual Studio preset a compile-only pass over everything a failed target
# needs. build_cpp.ps1 dot-sources this file and hands in script blocks that
# call cmake; tools/test_build_targets.ps1 hands in script blocks that call
# no build tool, so the loop is tested without compiling.
#
# Why one call per target: given several --target names, cmake --build under a
# Visual Studio generator runs one MSBuild per target and gives up at the first
# that fails, so the targets after it never start. MSBuild has no switch that
# changes this.
#
# Why the compile-only pass: MSBuild skips a project whose referenced project
# failed, so that project's own compile errors stay hidden until the reference
# is fixed. MSBuild's -t:ClCompile runs only the compile step, and
# -p:BuildProjectReferences=false builds no reference, so each project's own
# sources get compiled even behind a broken library.

# Other tools read the build's log folder (tools/test_round.ps1 writes its fix
# brief from it), so the functions down to Get-BuildErrorsFiles are the one
# home of the folder's name, its files' names and which errors-only files hold
# an error.

# The log folder inside a preset's build folder, as one plain Windows path for
# MSBuild and for the console.
function Get-BuildLogDir([string]$BuildDir) { [IO.Path]::GetFullPath((Join-Path $BuildDir 'build_log')) }

# The end of an errors-only file's name. Get-BuildLogPaths names each file
# with it, and Get-BuildErrorsFiles finds them by it.
function Get-BuildErrorsSuffix { '.errors.log' }

# The files one cmake call writes into the build's log folder. A compile-only
# call gets its own names, so it never replaces the per-target files.
function Get-BuildLogPaths([string]$LogDir, [string]$Name, [switch]$CompileOnly) {
    $stem = if ($CompileOnly) { "$Name.compile_only" } else { $Name }
    [pscustomobject]@{
        Whole  = Join-Path $LogDir "$stem.log"
        Errors = Join-Path $LogDir "$stem$(Get-BuildErrorsSuffix)"
    }
}

# The file that lists the build's failed targets, one name per line.
function Get-FailedTargetsFile([string]$LogDir) { Join-Path $LogDir 'failed_targets.txt' }

# Whether an errors-only file holds an error. MSBuild's errors-only logger
# writes its file for every call, and a call with no error leaves it holding
# only the UTF-8 byte order mark. So a file that holds no text once the byte
# order mark and white space are set aside holds no error, as does a missing
# file.
function Test-BuildErrorsFile([string]$Path) {
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return $false }
    # ReadAllText reads the byte order mark as the file's encoding, not as text.
    -not [string]::IsNullOrWhiteSpace([IO.File]::ReadAllText($Path))
}

# Every errors-only file in the log folder that holds an error
# (Test-BuildErrorsFile), whichever call wrote it, as file items.
function Get-BuildErrorsFiles([string]$LogDir) {
    $suffix = Get-BuildErrorsSuffix
    @(Get-ChildItem -LiteralPath $LogDir -File | Where-Object {
            $_.Name.EndsWith($suffix, [StringComparison]::OrdinalIgnoreCase) -and (Test-BuildErrorsFile $_.FullName)
        })
}

# What goes after cmake's own arguments for one target: the "--" and the
# native build tool's switches. MSBuild writes its whole log and its own
# errors-only log through two file loggers; Ninja keeps going past failed jobs
# and has no errors-only log of its own, so it gets no errors file.
function Get-NativeBuildArgs {
    param(
        [string]$LogDir,
        [string]$Name,
        [switch]$Ninja,
        [switch]$LowPriority,
        [switch]$CompileOnly
    )
    $logs = Get-BuildLogPaths $LogDir $Name -CompileOnly:$CompileOnly
    if ($Ninja) {
        if ($CompileOnly) { throw "the compile-only pass uses MSBuild's switches; a Ninja build has none" }
        # -k 0: keep going however many jobs fail (Ninja's own help text).
        return [pscustomobject]@{ Args = @('--', '-k', '0'); Whole = $logs.Whole; Errors = $null }
    }
    $nativeArgs = @('--')
    # Several full-width builds can run at once under the build gate, and low
    # priority keeps the machine answering.
    if ($LowPriority) { $nativeArgs += '-lowPriority' }
    $nativeArgs += "-flp1:logfile=$($logs.Whole);verbosity=normal;encoding=UTF-8"
    $nativeArgs += "-flp2:logfile=$($logs.Errors);errorsonly;encoding=UTF-8"
    if ($CompileOnly) { $nativeArgs += @('-t:ClCompile', '-p:BuildProjectReferences=false') }
    [pscustomobject]@{ Args = $nativeArgs; Whole = $logs.Whole; Errors = $logs.Errors }
}

# Runs one step (a script block that runs one native command), prints what it
# printed, and returns the command's exit code. With -TeeFile, every line it
# printed, standard error too, also goes to that file, uncut. Code is $null
# when the step threw or ran no native command; Note then says which.
function Invoke-NativeStep([scriptblock]$Step, [string]$Name, [string[]]$NativeArgs, [string]$TeeFile) {
    # A native tool's standard error is output here, not a PowerShell error.
    $ErrorActionPreference = 'Continue'
    $global:LASTEXITCODE = $null
    try {
        if ($TeeFile) {
            & $Step $Name $NativeArgs 2>&1 | ForEach-Object { "$_" } | Tee-Object -FilePath $TeeFile | Out-Host
        } else {
            & $Step $Name $NativeArgs | Out-Host
        }
    } catch {
        return [pscustomobject]@{ Code = $null; Note = "could not run: $_" }
    }
    $code = $global:LASTEXITCODE
    if ($null -eq $code) { return [pscustomobject]@{ Code = $null; Note = 'ran no command, so it has no exit code' } }
    [pscustomobject]@{ Code = [int]$code; Note = '' }
}

function Format-FailedStep([string]$Prefix, $Step) {
    $why = if ($null -eq $Step.Code) { $Step.Note } else { "exit code $($Step.Code)" }
    $line = "${Prefix}: $($Step.Name) ($why)"
    # A call with no error leaves its errors-only file holding no error, so it is not named.
    if ($Step.Errors -and (Test-BuildErrorsFile $Step.Errors)) { $line += "; errors in $($Step.Errors)" }
    $line + "; whole log in $($Step.Whole)"
}

# A1: every target in order, each with its own cmake call, never stopping at a
# failed one. BuildOne gets the target's name and its native arguments.
function Invoke-TargetLoop {
    param(
        [string[]]$Targets,
        [string]$LogDir,
        [switch]$Ninja,
        [switch]$LowPriority,
        [scriptblock]$BuildOne
    )
    $steps = @(foreach ($t in $Targets) {
        $call = Get-NativeBuildArgs -LogDir $LogDir -Name $t -Ninja:$Ninja -LowPriority:$LowPriority
        Write-Host "== Building target $t"
        $tee = if ($Ninja) { $call.Whole } else { '' }
        $run = Invoke-NativeStep $BuildOne $t $call.Args $tee
        [pscustomobject]@{ Name = $t; Code = $run.Code; Note = $run.Note; Whole = $call.Whole; Errors = $call.Errors }
    })
    $failed = @($steps | Where-Object { $_.Code -ne 0 })
    # Written every build, empty when nothing failed, so a reader of the folder
    # never needs the console to know which targets failed.
    [IO.File]::WriteAllLines((Get-FailedTargetsFile $LogDir), [string[]]@($failed | ForEach-Object Name))
    if ($failed.Count) {
        Write-Host "$($failed.Count) of $($steps.Count) targets failed:"
        foreach ($f in $failed) { Write-Host (Format-FailedStep 'build failed' $f) }
    }
    [pscustomobject]@{ Steps = $steps; Failed = $failed }
}

# The projects a generated project file references, as full paths. Only
# ProjectReference items with an Include count: CMake also writes a
# ProjectReference element with no Include inside each ItemDefinitionGroup,
# which sets defaults and names no project.
function Get-ProjectReferences([xml]$Project, [string]$ProjectFile) {
    $dir = Split-Path -Parent $ProjectFile
    foreach ($node in $Project.SelectNodes("//*[local-name()='ItemGroup']/*[local-name()='ProjectReference'][@Include]")) {
        $include = $node.GetAttribute('Include')
        if ([IO.Path]::IsPathRooted($include)) { [IO.Path]::GetFullPath($include) }
        else { [IO.Path]::GetFullPath((Join-Path $dir $include)) }
    }
}

# Whether a project has any source of its own to compile. A utility project
# such as ALL_BUILD or ZERO_CHECK has none; its references are still followed.
function Test-ProjectHasSources([xml]$Project) {
    $Project.SelectNodes("//*[local-name()='ItemGroup']/*[local-name()='ClCompile'][@Include]").Count -gt 0
}

# A4: for each failed target, and each project its generated project file
# references, followed down through their own references, one compile-only
# call. Each project is visited once; CMake target names are unique in one
# build folder, and each project file is named for its target. The list comes
# from the project files alone. A Hydra target's project file sits at the top
# of the build folder, because Hydra has one CMakeLists.txt; a referenced
# project is found by the full path its referrer gives.
function Invoke-CompileOnlyPass {
    param(
        [string[]]$FailedTargets,
        [string]$BuildDir,
        [string]$LogDir,
        [switch]$LowPriority,
        [scriptblock]$CompileOne
    )
    $seen = @{}
    $queue = [System.Collections.Generic.Queue[string]]::new()
    foreach ($t in $FailedTargets) { $queue.Enqueue((Join-Path $BuildDir "$t.vcxproj")) }
    Write-Host "== Compile-only pass: each failed target's own sources and those of every project it needs, with no reference built and nothing linked"
    $steps = [System.Collections.Generic.List[object]]::new()
    while ($queue.Count) {
        $file = $queue.Dequeue()
        $name = [IO.Path]::GetFileNameWithoutExtension($file)
        if ($seen.ContainsKey($name)) { continue }
        $seen[$name] = $true
        $logs = Get-BuildLogPaths $LogDir $name -CompileOnly
        if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
            $steps.Add([pscustomobject]@{ Name = $name; Code = $null; Note = "no project file $file, so its own sources were not compiled"; Whole = $logs.Whole; Errors = $null })
            continue
        }
        [xml]$project = Get-Content -LiteralPath $file -Raw
        foreach ($ref in Get-ProjectReferences $project $file) { $queue.Enqueue($ref) }
        if (-not (Test-ProjectHasSources $project)) { continue }
        $call = Get-NativeBuildArgs -LogDir $LogDir -Name $name -LowPriority:$LowPriority -CompileOnly
        Write-Host "== Compiling only the sources of $name"
        $run = Invoke-NativeStep $CompileOne $name $call.Args ''
        $steps.Add([pscustomobject]@{ Name = $name; Code = $run.Code; Note = $run.Note; Whole = $call.Whole; Errors = $call.Errors })
    }
    $failed = @($steps | Where-Object { $_.Code -ne 0 })
    Write-Host "Compile-only pass: $($steps.Count) projects, $($failed.Count) with errors."
    foreach ($f in $failed) { Write-Host (Format-FailedStep 'compile-only failed' $f) }
    [pscustomobject]@{ Steps = @($steps); Failed = $failed }
}

# The whole build after the regeneration check: the log folder emptied, the
# target loop, then, when a target failed under MSBuild, the compile-only pass.
# Ok is true only when every target passed; the compile-only pass never
# changes it. Ninja has no compile-only pass: under -k 0 it already compiles
# every source whose own inputs exist.
function Invoke-BuildTargets {
    param(
        [string[]]$Targets,
        [string]$BuildDir,
        [string]$LogDir,
        [switch]$Ninja,
        [switch]$LowPriority,
        [scriptblock]$BuildOne,
        [scriptblock]$CompileOne
    )
    # Each build replaces the folder, so no file in it is left from an earlier build.
    if (Test-Path -LiteralPath $LogDir) { Remove-Item -LiteralPath $LogDir -Recurse -Force }
    New-Item -ItemType Directory -Path $LogDir -Force | Out-Null
    $loop = Invoke-TargetLoop -Targets $Targets -LogDir $LogDir -Ninja:$Ninja -LowPriority:$LowPriority -BuildOne $BuildOne
    $pass = $null
    if ($loop.Failed.Count -and -not $Ninja) {
        $pass = Invoke-CompileOnlyPass -FailedTargets @($loop.Failed.Name) -BuildDir $BuildDir -LogDir $LogDir -LowPriority:$LowPriority -CompileOne $CompileOne
    }
    [pscustomobject]@{ Ok = ($loop.Failed.Count -eq 0); Loop = $loop; CompileOnly = $pass }
}
