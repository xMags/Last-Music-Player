#requires -Version 7
<#
.SYNOPSIS
    Builds the sound decoders of FFmpeg the app is linked with, into
    .build\ffmpeg\<version>. Does nothing when they are already there.
.DESCRIPTION
    FFmpeg reads the music files Windows has no decoder for. Only its sound
    decoders and the containers they come in are built: no video, no encoders,
    no network, no programs, nothing under the GPL-only or non-free options.

    The source is the release from ffmpeg.org, checked against a fixed SHA-256.
    Its build needs a POSIX shell, make and nasm: install MSYS2 and run
    "pacman -S make diffutils nasm", or point -MsysRoot and -Nasm at them.
.PARAMETER Archive
    The source archive, when it was downloaded before.
.PARAMETER Force
    Builds again even when the result is there.
#>
[CmdletBinding()]
param(
    [string]$Archive,
    [string]$MsysRoot = $(if ($env:LMP_MSYS_ROOT) { $env:LMP_MSYS_ROOT } else { 'C:\msys64' }),
    [string]$Nasm = $env:LMP_NASM,
    [switch]$Force
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'BuildEnvironment.ps1')

$Version = '9.0.2'
$ArchiveHash = '8c3850283eb25fa026482078a04051e0be17347b09ef81a0849bec15a96e002e'

# What a music file can be. A container brings the parsers it needs itself.
$Demuxers = 'aa,aac,ac3,aea,aiff,adx,amr,amrnb,amrwb,apc,ape,apm,asf,au,bfstm,bonk,brstm,caf,dsf,dss,dts,dtshd',
'eac3,flac,g722,g729,gsm,hca,iamf,iff,ircam,loas,matroska,mlp,mov,mp3,mpc,mpc8,mtaf,nistsphere,ogg,oma,osq,pvf',
'qcp,qoa,rka,rm,rso,sbc,shorten,sol,sox,tak,truehd,tta,vag,voc,vqf,w64,wav,wavarc,wsd,wv,xa,xvag,xwma' -join ','
$Decoders = 'aac,aac_latm,ac3,eac3,alac,als,amrnb,amrwb,ape,atrac1,atrac3,atrac3al,atrac3p,atrac3pal,atrac9,bonk,cook',
'dca,dsd_lsbf,dsd_lsbf_planar,dsd_msbf,dsd_msbf_planar,dss_sp,dst,eightsvx_exp,eightsvx_fib,flac,g723_1,g729,gsm',
'gsm_ms,hca,ilbc,imc,mace3,mace6,metasound,mlp,mp1float,mp2float,mp3float,mp3adufloat,mp3on4float,mpc7,mpc8',
'nellymoser,opus,osq,qcelp,qdm2,qdmc,qoa,ra_144,ra_288,ralf,rka,sbc,shorten,sipr,speex,tak,truehd,truespeech,tta',
'twinvq,vorbis,wavarc,wavpack,wmalossless,wmapro,wmav1,wmav2,wmavoice,xma1,xma2,pcm_*,adpcm_*,sdx2_dpcm,sol_dpcm',
'xan_dpcm,cbd2_dpcm,derf_dpcm' -join ','
$Parsers = 'aac,aac_latm,ac3,adx,amr,cook,dca,flac,g723_1,g729,gsm,mlp,mpegaudio,opus,sbc,sipr,tak,vorbis,xma'

$target = Join-Path (Get-RepoRoot) ".build\ffmpeg\$Version"
if ((Test-Path -LiteralPath (Join-Path $target 'lib\avcodec.lib')) -and -not $Force) {
    return
}

$make = Join-Path $MsysRoot 'usr\bin\make.exe'
$bash = Join-Path $MsysRoot 'usr\bin\bash.exe'
foreach ($tool in $make, $bash) {
    if (-not (Test-Path -LiteralPath $tool)) {
        throw "'$tool' was not found. FFmpeg's build needs MSYS2 with make, diffutils and nasm (docs/BUILDING.md)."
    }
}
if (-not $Nasm) {
    $Nasm = Join-Path $MsysRoot 'usr\bin\nasm.exe'
}
if (-not (Test-Path -LiteralPath $Nasm)) {
    throw "nasm was not found at '$Nasm' (docs/BUILDING.md)."
}

# FFmpeg does not build in a folder with a space in its path.
$work = Join-Path ([System.IO.Path]::GetTempPath()) "lmp-ffmpeg-$([guid]::NewGuid().ToString('N').Substring(0, 8))"
if ($work -match '\s') {
    throw "FFmpeg cannot be built in '$work': its path has a space. Set TEMP to a folder without one."
}
New-Item -ItemType Directory -Path $work | Out-Null

$savedPath = $env:PATH
try {
    if (-not $Archive) {
        $Archive = Join-Path $work 'ffmpeg.tar.xz'
        Write-Host "Downloading FFmpeg $Version"
        Invoke-WebRequest "https://ffmpeg.org/releases/ffmpeg-$Version.tar.xz" -OutFile $Archive
    }
    $hash = (Get-FileHash -LiteralPath $Archive -Algorithm SHA256).Hash
    if ($hash -ne $ArchiveHash) {
        throw "'$Archive' is not the FFmpeg $Version source this app is built with (SHA-256 $hash)."
    }
    Invoke-Checked (Join-Path $env:SystemRoot 'System32\tar.exe') -xf $Archive -C $work

    Enter-BuildEnvironment
    # The compiler's folder first: MSYS2 has a link.exe of its own.
    $compiler = Split-Path (Get-Command cl.exe).Source
    $env:PATH = "$compiler;$(Split-Path $Nasm);$(Join-Path $MsysRoot 'usr\bin');$env:PATH"

    $prefix = "$work/out".Replace('\', '/')
    $options = @(
        "--prefix=$prefix", '--toolchain=msvc', '--arch=x86_64', '--target-os=win64'
        # The runtime the app and Qt use.
        '--extra-cflags=-MD'
        '--enable-static', '--disable-shared', '--disable-debug'
        '--disable-autodetect', '--disable-everything', '--disable-programs', '--disable-doc', '--disable-network'
        '--disable-avdevice', '--disable-avfilter', '--disable-swscale', '--enable-swresample'
        "--enable-demuxer=$Demuxers", "--enable-decoder=$Decoders", "--enable-parser=$Parsers"
    )
    Push-Location (Join-Path $work "ffmpeg-$Version")
    try {
        $log = Join-Path $work 'build.log'
        $quoted = ($options | ForEach-Object { "'$_'" }) -join ' '
        $jobs = [Environment]::ProcessorCount
        Write-Host "Building FFmpeg $Version (log: $log)"
        & $bash -c "(./configure $quoted && make -j$jobs && make install) > ../build.log 2>&1"
        if ($LASTEXITCODE -ne 0) {
            Get-Content -LiteralPath $log -Tail 30 | Write-Host
            throw "FFmpeg could not be built (exit code $LASTEXITCODE)."
        }
    }
    finally {
        Pop-Location
    }

    if (Test-Path -LiteralPath $target) {
        Remove-Item -LiteralPath $target -Recurse -Force
    }
    New-Item -ItemType Directory -Path $target | Out-Null
    Copy-Item -Path (Join-Path $work 'out\include'), (Join-Path $work 'out\lib') -Destination $target -Recurse
    Copy-Item -Path (Join-Path $work "ffmpeg-$Version\COPYING.LGPLv2.1") -Destination $target
}
finally {
    $env:PATH = $savedPath
    if (Test-Path -LiteralPath (Join-Path $target 'lib\avcodec.lib')) {
        Remove-Item -LiteralPath $work -Recurse -Force
    }
}
Write-Host "FFmpeg $Version is ready in $target" -ForegroundColor Green
