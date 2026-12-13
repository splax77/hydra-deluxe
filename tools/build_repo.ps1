# How a build or test record names a folder and what git says about it. The
# one owner of these reads, shared by tools/build_slot.ps1 (the build record)
# and tools/test_round.ps1 (the test record), so both write the same spelling
# and the same changed paths. Dot-source it:
#   . (Join-Path $PSScriptRoot 'build_repo.ps1')

# A folder as a full path with backslashes and no trailing one, so two
# spellings of one folder read the same.
function Get-BuildRepoPath([string]$Path) {
    [IO.Path]::GetFullPath($Path.Replace('/', '\')).TrimEnd('\')
}

# The paths `git status --porcelain` reports in $Repo. It reads the -z form,
# which never quotes a path; a rename or copy lists both its paths. Every
# untracked file is named, not just its new folder, as the hooks' reader does.
function Get-BuildDirtyPaths([string]$Repo) {
    $raw = (& git -C $Repo status --porcelain -z --untracked-files=all 2>$null) -join "`n"
    if ($LASTEXITCODE) { throw "git status failed in $Repo" }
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

# What git says about $Repo as a build or test round starts: its commit, its
# changed paths and its git common dir (where the records go). Throws when
# $Repo is not a git worktree.
function Get-BuildGitState([string]$Repo) {
    $commit = "$(& git -C $Repo rev-parse --verify HEAD 2>$null)".Trim()
    if ($LASTEXITCODE -or -not $commit) { throw "$Repo has no git commit to record" }
    $common = "$(& git -C $Repo rev-parse --path-format=absolute --git-common-dir 2>$null)".Trim()
    if ($LASTEXITCODE -or -not $common) { throw "git cannot name the common dir of $Repo" }
    [pscustomobject]@{
        Commit = $commit
        Dirty = @(Get-BuildDirtyPaths $Repo)
        CommonDir = $common
    }
}
