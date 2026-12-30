#requires -Version 7
# Shared by build.ps1, test.ps1 and run.ps1. Dot-source it, then call
# Enter-BuildEnvironment once.

Set-StrictMode -Version Latest

# The Qt kit this project is built with: Qt 6.10.3 with the text and resize
# fixes from the qt-fixes patches, built shared (see docs/BUILDING.md). Override the
# location by setting LMP_QT_ROOT before running any tool script.
$script:DefaultQtRoot = 'C:\Qt\6.10.3-fixes'
# Written into a kit built with the fixes; a kit without it is stock Qt.
$script:QtFixesMarkerName = 'qt-fixes.txt'

function Get-RepoRoot {
    return (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
}

function Get-QtRoot {
    $qtRoot = if ($env:LMP_QT_ROOT) { $env:LMP_QT_ROOT } else { $script:DefaultQtRoot }
    if (-not (Test-Path -LiteralPath (Join-Path $qtRoot 'bin\qmake.exe'))) {
        throw "Qt was not found at '$qtRoot'. Build the patched kit there (docs/BUILDING.md) or set LMP_QT_ROOT."
    }
    if (-not (Test-Path -LiteralPath (Join-Path $qtRoot $script:QtFixesMarkerName))) {
        Write-Warning "$qtRoot is not built with the Qt fixes: text will draw heavier and less clear than in release builds."
    }
    return $qtRoot
}

# Loads the MSVC x64 compiler environment into this process and puts the
# CMake and Ninja that ship with Visual Studio, and Qt, on the PATH.
function Enter-BuildEnvironment {
    if ($env:LMP_BUILD_ENVIRONMENT_READY -eq '1') {
        return
    }

    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path -LiteralPath $vswhere)) {
        throw 'Visual Studio was not found (vswhere.exe is missing).'
    }

    $vsRoot = & $vswhere -latest -products * `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath
    if (-not $vsRoot) {
        throw 'No Visual Studio installation with the C++ x64 tools was found.'
    }

    $vcvars = Join-Path $vsRoot 'VC\Auxiliary\Build\vcvars64.bat'
    if (-not (Test-Path -LiteralPath $vcvars)) {
        throw "vcvars64.bat was not found under '$vsRoot'."
    }

    # Run the batch file in cmd and copy the environment it produces.
    $lines = & cmd.exe /d /c "`"$vcvars`" >nul 2>&1 && set"
    if ($LASTEXITCODE -ne 0) {
        throw 'Loading the MSVC environment failed.'
    }
    foreach ($line in $lines) {
        $separator = $line.IndexOf('=')
        if ($separator -gt 0) {
            Set-Item -LiteralPath "Env:$($line.Substring(0, $separator))" -Value $line.Substring($separator + 1)
        }
    }

    $cmakeRoot = Join-Path $vsRoot 'Common7\IDE\CommonExtensions\Microsoft\CMake'
    $cmakeBin = Join-Path $cmakeRoot 'CMake\bin'
    $ninjaBin = Join-Path $cmakeRoot 'Ninja'
    if (-not (Test-Path -LiteralPath (Join-Path $cmakeBin 'cmake.exe'))) {
        throw 'The Visual Studio "C++ CMake tools for Windows" component is not installed.'
    }

    $qtRoot = Get-QtRoot
    $env:LMP_QT_ROOT = $qtRoot.Replace('\', '/')
    $env:PATH = "$cmakeBin;$ninjaBin;$(Join-Path $qtRoot 'bin');$env:PATH"
    $env:LMP_BUILD_ENVIRONMENT_READY = '1'
}

function Invoke-Checked {
    param(
        [Parameter(Mandatory)][string]$FilePath,
        [Parameter(ValueFromRemainingArguments)][string[]]$Arguments
    )
    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$FilePath $($Arguments -join ' ') failed with exit code $LASTEXITCODE"
    }
}

# Configures on first use, then builds one configuration: everything, or one target.
# Builds FFmpeg's sound decoders the first time; later it only looks for them.
function Confirm-Ffmpeg {
    & (Join-Path $PSScriptRoot 'build-ffmpeg.ps1')
}

function Invoke-Build {
    param(
        [ValidateSet('Debug', 'Release')][string]$Config = 'Debug',
        [string]$Target = 'all'
    )

    Enter-BuildEnvironment
    Confirm-Ffmpeg
    Push-Location (Get-RepoRoot)
    try {
        $cache = '.build\qt\CMakeCache.txt'
        # A build tree configured against another Qt kit is configured again
        # from scratch: CMake keeps the first kit's paths in its cache.
        $wantedQtDir = "$env:LMP_QT_ROOT/lib/cmake/Qt6"
        $configuredQtDir = if (Test-Path -LiteralPath $cache) {
            (Select-String -LiteralPath $cache -Pattern '^Qt6_DIR:PATH=(.*)$' |
                Select-Object -First 1).Matches.Groups[1].Value
        }
        if (-not (Test-Path -LiteralPath $cache)) {
            Invoke-Checked cmake --preset windows
        }
        elseif ($configuredQtDir -ne $wantedQtDir) {
            Write-Host "Reconfiguring: the build tree was set up for $configuredQtDir"
            # windeployqt adds and updates the Qt files next to the exe but
            # never removes any, so plugins of the previous kit would stay and
            # load with this one (a leftover TLS plugin left the app with no
            # working HTTPS backend). x64\<Config> holds only build output.
            foreach ($outputDir in 'x64\Debug', 'x64\Release') {
                if (Test-Path -LiteralPath $outputDir) {
                    Remove-Item -LiteralPath $outputDir -Recurse -Force
                }
            }
            Invoke-Checked cmake --preset windows --fresh
        }
        Invoke-Checked cmake --build --preset $Config.ToLowerInvariant() --target $Target
    }
    finally {
        Pop-Location
    }
}

function Get-AppPath {
    param([ValidateSet('Debug', 'Release')][string]$Config = 'Debug')
    return Join-Path (Get-RepoRoot) "x64\$Config\Last_Music_Player.exe"
}
