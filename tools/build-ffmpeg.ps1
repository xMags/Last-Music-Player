#requires -Version 7
<#
.SYNOPSIS
    Builds the sound decoders of FFmpeg the app is linked with, into
    .build\ffmpeg\<version>. Does nothing when they are already there.
.DESCRIPTION
    FFmpeg reads the music files Windows has no decoder for. Only its sound
    decoders and the containers they come in are built: no video, no encoders,
    no network, no programs, nothing under the non-free option. Four libraries
    are built into it, by vcpkg: libopenmpt reads tracker music, libgme the
    music of old game consoles, liblc3 and codec2 speech from Bluetooth and
    radio (third_party/ffmpeg/vcpkg).

    The source is the release from ffmpeg.org, checked against a fixed SHA-256.
    Small corrections keep damaged files from stopping the app
    (third_party/ffmpeg/patches).
    Its build needs a POSIX shell, make, pkgconf and nasm: install MSYS2 and run
    "pacman -S make diffutils pkgconf nasm", or point -MsysRoot and -Nasm at
    them. vcpkg comes with Visual Studio; -Vcpkg names another copy.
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
    [string]$Vcpkg = $env:LMP_VCPKG,
    [switch]$Force
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'BuildEnvironment.ps1')

$Version = '9.1'
$ArchiveHash = '1a4d394ae63d190a526cd052eb4415c156b5c5e2df37efab41a7de0b8fde2433'

# Everything FFmpeg can make sound of. Left out are its second versions of a
# decoder, what holds no sound, and what leads to other files or the network.
$Decoders = 'aac,aac_latm,ac3,acelp_kelvin,adpcm_*,ahx,alac,als,amrnb,amrwb,apac,ape,aptx,aptx_hd,atrac1,atrac3',
'atrac3al,atrac3p,atrac3pal,atrac9,binkaudio_dct,binkaudio_rdft,bmv_audio,bonk,cbd2_dpcm,comfortnoise,cook',
'dca,derf_dpcm,dfpwm,dolby_e,dsd_lsbf,dsd_lsbf_planar,dsd_msbf,dsd_msbf_planar,dsicinaudio,dss_sp,dst',
'dvaudio,eac3,eightsvx_exp,eightsvx_fib,evrc,fastaudio,ffwavesynth,flac,ftr,g723_1,g728,g729,gremlin_dpcm',
'gsm,gsm_ms,hca,hcom,iac,ilbc,imc,interplay_acm,interplay_dpcm,libcodec2,liblc3,mace3,mace6,metasound',
'misc4,mlp,mp1float,mp2float,mp3adufloat,mp3float,mp3on4float,mpc7,mpc8,msnsiren,nellymoser,on2avc,opus',
'osq,paf_audio,pcm_*,qcelp,qdm2,qdmc,qoa,ra_144,ra_288,ralf,rka,roq_dpcm,s302m,sbc,sdx2_dpcm,shorten,sipr',
'siren,smackaud,sol_dpcm,speex,tak,truehd,truespeech,tta,twinvq,vmdaudio,vorbis,wady_dpcm,wavarc,wavpack',
'wmalossless,wmapro,wmav1,wmav2,wmavoice,ws_snd1,xan_dpcm,xma1,xma2' -join ','
$Demuxers = 'aa,aac,aax,ac3,ac4,ace,acm,act,adp,ads,adx,aea,afc,aiff,aix,alp,amr,amrnb,amrwb,apac,apc,ape,apm,aptx',
'aptx_hd,argo_asf,argo_brp,argo_cvg,asf,ast,au,avi,avr,avs,bethsoftvid,bfi,bfstm,bink,binka,bit,bmv,boa',
'bonk,brstm,c93,caf,cdxl,codec2,codec2raw,daud,dcstr,derf,dfa,dfpwm,dhav,dsf,dsicin,dss,dts,dtshd,dv,dxa',
'ea,ea_cdata,eac3,epaf,flac,flv,fourxm,fsb,fwse,g722,g723_1,g726,g726le,g728,g729,gdv,genh,gsm,gxf,hca',
'hcom,hnm,hxvs,iamf,idcin,iff,ifv,ilbc,ipmovie,ircam,iss,ivr,jv,kux,kvag,laf,lc3,libgme,libopenmpt,lmlm4',
'loas,lvf,lxf,matroska,mca,mgsts,mlp,mlv,mm,mmf,mods,moflex,mov,mp3,mpc,mpc8,mpegps,mpegts,msf,mtaf,mtv',
'musx,mv,mvi,mxf,mxg,nistsphere,nsp,nsv,nut,nuv,ogg,oma,osq,paf,pcm_alaw,pcm_f32be,pcm_f32le,pcm_f64be',
'pcm_f64le,pcm_mulaw,pcm_s16be,pcm_s16le,pcm_s24be,pcm_s24le,pcm_s32be,pcm_s32le,pcm_s8,pcm_u16be',
'pcm_u16le,pcm_u24be,pcm_u24le,pcm_u32be,pcm_u32le,pcm_u8,pcm_vidc,pmp,pp_bnk,pva,pvf,qcp,qoa,r3d,redspark',
'rka,rl2,rm,roq,rpl,rsd,rso,s337m,sbc,sbg,scd,sdns,sds,sdx,segafilm,sga,shorten,siff,simbiosis_imx,sln',
'smacker,smjpeg,smush,sol,sox,spdif,str,svag,svs,swf,tak,thp,threedostr,tiertexseq,tmv,truehd,tta,txd,ty',
'usm,vag,vividas,vivo,vmd,voc,vpk,vqf,w64,wady,wav,wavarc,wc3,wsaud,wsd,wsvqa,wtv,wv,wve,xa,xmd,xmv,xvag',
'xwma,yop' -join ','
$Parsers = 'aac,aac_latm,ac3,adx,ahx,amr,cook,dca,dolby_e,dvaudio,flac,ftr,g723_1,g729,gsm,misc4,mlp,mpegaudio,opus',
'sbc,sipr,tak,vorbis,xma' -join ','

$target = Join-Path (Get-RepoRoot) ".build\ffmpeg\$Version"
# The last file to be put there.
$finished = Join-Path $target 'COPYING.GPLv3'
if ((Test-Path -LiteralPath $finished) -and -not $Force) {
    return
}

$make = Join-Path $MsysRoot 'usr\bin\make.exe'
$bash = Join-Path $MsysRoot 'usr\bin\bash.exe'
foreach ($tool in $make, $bash) {
    if (-not (Test-Path -LiteralPath $tool)) {
        throw "'$tool' was not found. FFmpeg's build needs MSYS2 with make, diffutils, pkgconf and nasm (docs/BUILDING.md)."
    }
}
if (-not $Nasm) {
    $Nasm = Join-Path $MsysRoot 'usr\bin\nasm.exe'
}
if (-not (Test-Path -LiteralPath $Nasm)) {
    throw "nasm was not found at '$Nasm' (docs/BUILDING.md)."
}

function Find-Vcpkg {
    $candidates = $Vcpkg, "$env:VCPKG_ROOT\vcpkg.exe", 'C:\vcpkg\vcpkg.exe', "$env:VCINSTALLDIR\vcpkg\vcpkg.exe"
    $found = $candidates | Where-Object { $_ -and (Test-Path -LiteralPath $_) } | Select-Object -First 1
    if (-not $found) {
        throw 'vcpkg was not found. Add it in the Visual Studio Installer, or set LMP_VCPKG to vcpkg.exe (docs/BUILDING.md).'
    }
    return $found
}

# Builds the libraries FFmpeg uses and what they need, and says where they are.
function Build-MusicLibraries([string]$Work) {
    $recipes = Join-Path (Get-RepoRoot) 'third_party\ffmpeg\vcpkg'
    $triplet = 'x64-windows-static-md'
    $vcpkgExe = Find-Vcpkg
    $options = @(
        "--triplet=$triplet", "--overlay-ports=$recipes\ports", "--x-manifest-root=$recipes"
        "--x-install-root=$Work\libraries", "--x-buildtrees-root=$Work\trees", "--x-packages-root=$Work\packages"
    )
    Write-Host 'Building the libraries FFmpeg uses'
    $output = & $vcpkgExe install @options 2>&1
    if ($LASTEXITCODE -ne 0) {
        $output | Select-Object -Last 30 | Write-Host
        throw "vcpkg could not build the libraries (exit code $LASTEXITCODE)."
    }
    return Join-Path $Work "libraries\$triplet"
}

# vcpkg's own .pc files leave out what a static link needs.
function Write-PkgConfigFiles([string]$Libraries, [string]$Folder) {
    New-Item -ItemType Directory -Path $Folder | Out-Null
    $root = $Libraries.Replace('\', '/')
    $needs = @{
        zlib       = '1.3.2', '-lzs'
        lc3        = '1.1.3', '-llc3'
        libgme     = '0.6.6', '-lgme -lzs'
        libopenmpt = '0.8.7', '-lopenmpt -lvorbisfile -lvorbis -logg -lmpg123 -lzs -lshlwapi -lrpcrt4'
    }
    foreach ($name in $needs.Keys) {
        $version, $libs = $needs[$name]
        Set-Content -LiteralPath (Join-Path $Folder "$name.pc") -Value @(
            "Name: $name", "Description: $name", "Version: $version"
            "Libs: -L$root/lib $libs", "Cflags: -I$root/include"
        )
    }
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
    foreach ($patch in Get-ChildItem (Join-Path (Get-RepoRoot) 'third_party\ffmpeg\patches') -Filter *.patch) {
        Invoke-Checked git -C (Join-Path $work "ffmpeg-$Version") apply --whitespace=nowarn $patch.FullName
    }

    Enter-BuildEnvironment
    # The compiler's folder first: MSYS2 has a link.exe of its own.
    $compiler = Split-Path (Get-Command cl.exe).Source
    $env:PATH = "$compiler;$(Split-Path $Nasm);$(Join-Path $MsysRoot 'usr\bin');$env:PATH"

    $libraries = Build-MusicLibraries $work
    $pkgConfig = Join-Path $work 'pkgconfig'
    Write-PkgConfigFiles $libraries $pkgConfig
    $env:PKG_CONFIG_LIBDIR = $pkgConfig

    $libraryRoot = $libraries.Replace('\', '/')
    $prefix = "$work/out".Replace('\', '/')
    $options = @(
        "--prefix=$prefix", '--toolchain=msvc', '--arch=x86_64', '--target-os=win64'
        # The runtime the app and Qt use.
        '--extra-cflags=-MD'
        # Where codec2 is; the others are found through pkg-config.
        "--extra-cflags=-I$libraryRoot/include", "--extra-ldflags=-libpath:$libraryRoot/lib"
        '--enable-static', '--disable-shared', '--disable-debug'
        '--disable-autodetect', '--disable-everything', '--disable-programs', '--disable-doc', '--disable-network'
        # The app is under the GPL 3 as well.
        '--enable-gpl', '--enable-version3', '--enable-zlib', '--pkg-config=pkgconf'
        '--enable-libopenmpt', '--enable-libgme', '--enable-liblc3', '--enable-libcodec2'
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
    foreach ($kind in 'lib', 'debug\lib') {
        $folder = Join-Path $target "music\$kind"
        New-Item -ItemType Directory -Path $folder | Out-Null
        foreach ($name in 'gme', 'lc3', 'codec2', 'openmpt', 'mpg123', 'vorbisfile', 'vorbis', 'ogg', 'zs*') {
            Copy-Item -Path (Join-Path $libraries "$kind\$name.lib") -Destination $folder
        }
    }
    Copy-Item -Path (Join-Path $work "ffmpeg-$Version\COPYING.GPLv3") -Destination $target
}
finally {
    $env:PATH = $savedPath
    Remove-Item Env:PKG_CONFIG_LIBDIR -ErrorAction SilentlyContinue
    if (Test-Path -LiteralPath $finished) {
        Remove-Item -LiteralPath $work -Recurse -Force
    }
}
Write-Host "FFmpeg $Version is ready in $target" -ForegroundColor Green
