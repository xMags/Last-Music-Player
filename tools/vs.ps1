#requires -Version 7
<#
.SYNOPSIS
    Generates a Visual Studio solution for the project and opens it.

.DESCRIPTION
    This script puts the solution at the repository root (LastMusicPlayer.slnx,
    or .sln with Visual Studio 2022). CMake writes the projects it opens to
    %LOCALAPPDATA%\LastMusicPlayer-build\vs-<id>, outside the repository: Git
    marks every file in an ignored folder, so projects inside .build would all
    show as ignored in Solution Explorer. The id tells clones apart. It has Debug and Release configurations and
    the app (lmp_app) as the startup project, so F5 builds and starts
    Last_Music_Player.exe from x64\<Config>. The projects re-run CMake by
    themselves when a CMakeLists.txt changes; run this script again after
    adding or renaming a target, switching Qt kits or Visual Studio versions,
    or changing cmake\private-config.local.cmake.

.PARAMETER NoOpen
    Generates the solution without opening it.

.PARAMETER Fresh
    Discards the solution's CMake cache and generates it from scratch.
#>
[CmdletBinding()]
param(
    [switch]$NoOpen,
    [switch]$Fresh
)

$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'BuildEnvironment.ps1')

# CMake names each Visual Studio generator after the product's major version.
$generators = @{
    17 = 'Visual Studio 17 2022'
    18 = 'Visual Studio 18 2026'
}

Enter-BuildEnvironment

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsVersion = & $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationVersion
$vsMajor = [int]($vsVersion -split '\.')[0]
$generator = $generators[$vsMajor]
if (-not $generator) {
    throw "Visual Studio $vsVersion has no known CMake generator. Add it to `$generators in tools\vs.ps1."
}

$repoRoot = Get-RepoRoot
$repoHash = [Convert]::ToHexString(
    [Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($repoRoot.ToLowerInvariant())))
$buildDir = Join-Path $env:LOCALAPPDATA "LastMusicPlayer-build\vs-$($repoHash.Substring(0, 8).ToLowerInvariant())"
$cache = Join-Path $buildDir 'CMakeCache.txt'
$wantedQtDir = "$env:LMP_QT_ROOT/lib/cmake/Qt6"

$configureArgs = @(
    '-S', $repoRoot,
    '-B', $buildDir,
    '-G', $generator,
    '-A', 'x64',
    "-DCMAKE_PREFIX_PATH=$env:LMP_QT_ROOT",
    '-DCMAKE_CONFIGURATION_TYPES=Debug;Release'
)

if (Test-Path -LiteralPath $cache) {
    $cacheText = Get-Content -LiteralPath $cache -Raw
    $configuredGenerator = [regex]::Match($cacheText, '(?m)^CMAKE_GENERATOR:INTERNAL=(.*)$').Groups[1].Value.Trim()
    $configuredQtDir = [regex]::Match($cacheText, '(?m)^Qt6_DIR:PATH=(.*)$').Groups[1].Value.Trim()
    if ($configuredGenerator -ne $generator) {
        Write-Host "Regenerating: the solution was made for $configuredGenerator"
        $Fresh = $true
    }
    elseif ($configuredQtDir -ne $wantedQtDir) {
        # Same reason as in Invoke-Build: windeployqt never removes the files
        # of the previous kit from x64\<Config>.
        Write-Host "Regenerating: the solution was set up for $configuredQtDir"
        foreach ($outputDir in 'x64\Debug', 'x64\Release') {
            $path = Join-Path $repoRoot $outputDir
            if (Test-Path -LiteralPath $path) {
                Remove-Item -LiteralPath $path -Recurse -Force
            }
        }
        $Fresh = $true
    }
}

if ($Fresh) {
    $configureArgs += '--fresh'
}
Confirm-Ffmpeg
Invoke-Checked cmake @configureArgs

$generatedSolution = @('LastMusicPlayer.slnx', 'LastMusicPlayer.sln') |
    ForEach-Object { Join-Path $buildDir $_ } |
    Where-Object { Test-Path -LiteralPath $_ } |
    Select-Object -First 1
if (-not $generatedSolution) {
    throw "CMake finished but no solution was found in $buildDir."
}

# A copy at the repository root, so the solution opens from there. Its
# project paths point at the projects in the build folder.
# The copy lists the targets as they are now: run this script again after
# adding or renaming a target (a new test, for example).
$solutionName = Split-Path -Leaf $generatedSolution
$solution = Join-Path $repoRoot $solutionName
$text = Get-Content -LiteralPath $generatedSolution -Raw
$projectRoot = $buildDir.TrimEnd('\') + '\'
if ($solutionName.EndsWith('.slnx')) {
    $text = [regex]::Replace($text, '(\b(?:Path|Project)=")([^"]+\.vcxproj")',
        { param($m) $m.Groups[1].Value + $projectRoot + $m.Groups[2].Value.Replace('/', '\') })
}
else {
    $text = [regex]::Replace($text, '(", ")([^"]+\.vcxproj")',
        { param($m) $m.Groups[1].Value + $projectRoot + $m.Groups[2].Value })
}
Set-Content -LiteralPath $solution -Value $text -NoNewline -Encoding utf8NoBOM
# Only one copy may exist, or the two would be opened by mistake.
foreach ($other in 'LastMusicPlayer.sln', 'LastMusicPlayer.slnx') {
    $otherPath = Join-Path $repoRoot $other
    if ($other -ne $solutionName -and (Test-Path -LiteralPath $otherPath)) {
        Remove-Item -LiteralPath $otherPath
    }
}

Write-Host "Solution: $solution" -ForegroundColor Green
if (-not $NoOpen) {
    Start-Process -FilePath $solution
}
