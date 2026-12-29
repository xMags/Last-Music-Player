#requires -Version 7
# Closing and replacing a running player. Dot-sourced by run.ps1.

Set-StrictMode -Version Latest

$script:PlayerProcessName = 'Last_Music_Player'
# A copy started with one of these belongs to a check that is under way.
$script:CheckOptions = '--smoke-test', '--grab', '--unseen'
$script:QuitTimeoutMs = 5000

if (-not ('LastMusicPlayer.PlayerWindows' -as [type])) {
    Add-Type -Namespace LastMusicPlayer -Name PlayerWindows -MemberDefinition @'
[DllImport("user32.dll", CharSet = CharSet.Unicode)]
private static extern uint RegisterWindowMessageW(string name);

[DllImport("user32.dll", CharSet = CharSet.Unicode)]
private static extern IntPtr FindWindowExW(IntPtr parent, IntPtr after, string className, string title);

[DllImport("user32.dll")]
private static extern uint GetWindowThreadProcessId(IntPtr window, out uint processId);

[DllImport("user32.dll")]
private static extern bool PostMessageW(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);

// Asks through every window of the process, as one in the tray is hidden.
public static void AskToQuit(uint wantedProcessId)
{
    uint message = RegisterWindowMessageW("LastMusicPlayer.Quit");
    IntPtr window = IntPtr.Zero;
    while ((window = FindWindowExW(IntPtr.Zero, window, null, null)) != IntPtr.Zero)
    {
        uint processId;
        GetWindowThreadProcessId(window, out processId);
        if (processId == wantedProcessId)
        {
            PostMessageW(window, message, IntPtr.Zero, IntPtr.Zero);
        }
    }
}
'@
}

function Close-RunningPlayers {
    $players = @(Get-CimInstance Win32_Process -Filter "Name LIKE '$script:PlayerProcessName%'" |
        Where-Object { -not (Test-CheckCopy -CommandLine $_.CommandLine) } |
        ForEach-Object { Get-Process -Id $_.ProcessId -ErrorAction SilentlyContinue })

    foreach ($player in $players) {
        [LastMusicPlayer.PlayerWindows]::AskToQuit($player.Id)
    }
    foreach ($player in $players) {
        if (-not $player.WaitForExit($script:QuitTimeoutMs)) {
            Write-Warning "The player (process $($player.Id)) did not close when asked and was stopped."
            $player.Kill()
            $player.WaitForExit()
        }
    }
}

function Test-CheckCopy {
    param([AllowNull()][string]$CommandLine)

    foreach ($option in $script:CheckOptions) {
        if ("$CommandLine ".Contains(" $option ")) {
            return $true
        }
    }
    return $false
}

# Windows locks the file of a running program but lets it be renamed: the
# running player keeps the renamed file, and the build can replace the copy.
function Unlock-PlayerFile {
    param([Parameter(Mandatory)][string]$Path)

    if (-not (Test-Path -LiteralPath $Path)) {
        return
    }
    $isRunning = Get-Process -Name $script:PlayerProcessName -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -eq $Path }
    if (-not $isRunning) {
        return
    }
    $oldPath = Join-Path (Split-Path -Parent $Path) "$script:PlayerProcessName.old-$([guid]::NewGuid().ToString('N')).exe"
    Move-Item -LiteralPath $Path -Destination $oldPath
    Copy-Item -LiteralPath $oldPath -Destination $Path
}

function Remove-ReplacedPlayerFiles {
    param([Parameter(Mandatory)][string]$Folder)

    # One that a running copy still uses stays until the next time.
    Get-ChildItem -LiteralPath $Folder -Filter "$script:PlayerProcessName.old-*.exe" |
        Remove-Item -Force -ErrorAction SilentlyContinue
}
