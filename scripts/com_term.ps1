# com_term.ps1 - minimal serial terminal (default: COM22, the XO4 FTDI UART, 115200 8N1).
# Shows what the port sends. Default (key mode): every key is sent at once, no local echo, Enter
# sends CR. -LineMode (or F2 while running) gives line mode: typed text is collected in a local line
# (shown in yellow, Backspace edits it) and sent with CR when you press Enter; ESC is sent at once.
#
# Game keys: typed characters cannot show that a key is still held (Windows repeats only the key
# pressed last), so in game-key mode the script reads the key state itself: about every 16 ms it sends
# [ while the left arrow or [ key is held and ] while the right arrow or ] key is held, and a space once per
# press of the space bar. The sketch switches
# this mode on and off with ESC ] G K 1 BEL / ESC ] G K 0 BEL (not shown); F3 switches it by hand.
# The key state is read for the whole system, so held arrow keys in another window also count while it is
# on. It is on from the start (the sketch switches it off in its terminal mode) and ends with the script.
# Ctrl-C closes the port.
param(
    [string]$Port = 'COM22',
    [int]$Baud = 115200,
    [switch]$LineMode                             # line mode instead of key mode
)
Add-Type -Namespace ComTerm -Name Kbd -MemberDefinition @'
[DllImport("user32.dll")] public static extern short GetAsyncKeyState(int vKey);
[DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern short VkKeyScan(char ch);
'@
function Get-Vk([char]$c) { $v = [ComTerm.Kbd]::VkKeyScan($c); if ($v -eq -1) { 0 } else { $v -band 0xFF } }
function Test-KeyDown([int]$vk) { $vk -and ([ComTerm.Kbd]::GetAsyncKeyState($vk) -band 0x8000) }
$vkLeft = 0x25; $vkRight = 0x27; $vkSpace = 0x20  # left arrow, right arrow, space
$vkBrL = Get-Vk '['; $vkBrR = Get-Vk ']'           # the [ and ] keys of the current layout
$GK_ON = [string][char]27 + ']GK1' + [char]7
$GK_OFF = [string][char]27 + ']GK0' + [char]7
$ORD = [StringComparison]::Ordinal                # plain char compare: the culture compare skips ESC and BEL

$Raw = -not $LineMode
$line = ''
$game = $true                                     # game-key mode: on from the start
$spaceWas = $true                                 # a space held when the mode starts does not jump
$rx = ''                                          # received text not shown yet (a marker may be split)
$poll = [Diagnostics.Stopwatch]::StartNew()
$sp = New-Object System.IO.Ports.SerialPort $Port, $Baud, 'None', 8, 'One'
$sp.ReadTimeout = 50
$sp.DtrEnable = $true                             # the MKR (USB serial) only sends while DTR is set
$sp.RtsEnable = $true

function Set-Game([bool]$on) {
    if ($script:game -eq $on) { return }
    $script:game = $on; $script:spaceWas = $true
    Write-Host ("`r`n[game keys " + $(if ($on) { 'on: arrows / [ ] and space are read from the keyboard state' } else { 'off' }) + ']') -ForegroundColor Cyan
}

try {
    $sp.Open()                                    # inside try: the port is always closed again
    $mode = if ($Raw) { 'key mode: every key is sent at once' } else { 'line mode: Enter sends the line' }
    Write-Host "Connected to $Port at $Baud baud ($mode; F2 switches, F3 game keys); Ctrl-C to quit." -ForegroundColor Cyan
    Write-Host "[game keys on: arrows / [ ] and space are read from the keyboard state]" -ForegroundColor Cyan
    while ($true) {
        $rx += $sp.ReadExisting()
        if ($rx.Length -gt 0) {
            # markers of the sketch: switch the game keys and take them out of the text
            while ($true) {
                $i1 = $rx.IndexOf($GK_ON, $ORD); $i0 = $rx.IndexOf($GK_OFF, $ORD)
                if ($i1 -lt 0 -and $i0 -lt 0) { break }
                if ($i0 -lt 0 -or ($i1 -ge 0 -and $i1 -lt $i0)) { $data = $rx.Substring(0, $i1); $on = $true; $rx = $rx.Substring($i1 + $GK_ON.Length) }
                else { $data = $rx.Substring(0, $i0); $on = $false; $rx = $rx.Substring($i0 + $GK_OFF.Length) }
                if ($data.Length) { [Console]::Write($data.Replace("`n", "`r`n").Replace("`r`r`n", "`r`n")) }
                Set-Game $on
            }
            # keep back a possible start of a marker at the end
            $keep = 0
            $e = $rx.LastIndexOf([char]27)
            if ($e -ge 0) {
                $tail = $rx.Substring($e)
                if ($tail.Length -lt $GK_ON.Length -and ($GK_ON.StartsWith($tail, $ORD) -or $GK_OFF.StartsWith($tail, $ORD))) { $keep = $tail.Length }
            }
            $data = $rx.Substring(0, $rx.Length - $keep); $rx = $rx.Substring($rx.Length - $keep)
            if ($data.Length) {
                if ($line.Length) { [Console]::Write("`r" + (' ' * $line.Length) + "`r") }   # hide the line being typed
                [Console]::Write($data.Replace("`n", "`r`n").Replace("`r`r`n", "`r`n"))
                if ($line.Length) { Write-Host -NoNewline $line -ForegroundColor Yellow }     # and show it again
            }
        }
        # game keys: the held keys, every pass (about 16 ms: faster than the sketch walks them off,
        # so he walks at an even speed while the key is held)
        if ($game -and $poll.ElapsedMilliseconds -ge 12) {
            $poll.Restart()
            $l = (Test-KeyDown $vkLeft) -or (Test-KeyDown $vkBrL); $r = (Test-KeyDown $vkRight) -or (Test-KeyDown $vkBrR); $s = Test-KeyDown $vkSpace
            $out = ''
            if ($l -and -not $r) { $out += '[' } elseif ($r -and -not $l) { $out += ']' }   # both: none
            if ($s -and -not $spaceWas) { $out += ' ' }                                       # one jump per press
            $spaceWas = [bool]$s
            if ($out.Length) { $sp.Write($out) }
        }
        while ([Console]::KeyAvailable) {
            $k = [Console]::ReadKey($true)
            if ($k.Key -eq [ConsoleKey]::F2) {       # F2: switch line mode <-> key mode
                if ($line.Length) { $sp.Write($line); $line = '' }
                $Raw = -not $Raw
                Write-Host ("`r`n[" + $(if ($Raw) { 'key mode: every key is sent at once' } else { 'line mode: Enter sends the line' }) + ']') -ForegroundColor Cyan
                continue
            }
            if ($k.Key -eq [ConsoleKey]::F3) { Set-Game (-not $game); continue }   # F3: game keys by hand
            $ch = $k.KeyChar
            if ($ch -eq [char]0) { continue }
            if ($game -and ($ch -eq ' ' -or $ch -eq '[' -or $ch -eq ']')) { continue }   # sent from the key state
            if ($Raw) { $sp.Write([string]$ch); continue }
            if ($ch -eq "`r" -or $ch -eq "`n") {
                [Console]::WriteLine()
                $sp.Write($line + "`r")
                $line = ''
            } elseif ($ch -eq "`b" -or $ch -eq [char]0x7F) {
                if ($line.Length) { $line = $line.Substring(0, $line.Length - 1); [Console]::Write("`b `b") }
            } elseif ($ch -eq [char]0x1B) {
                $sp.Write([string]$ch)                # ESC: at once (ends the sketch terminal mode)
            } elseif ([int]$ch -ge 0x20) {
                $line += $ch
                Write-Host -NoNewline $ch -ForegroundColor Yellow
            }
        }
        Start-Sleep -Milliseconds 10
    }
} finally {
    if ($sp.IsOpen) { $sp.Close() }
    $sp.Dispose()
    Write-Host "`r`n$Port closed." -ForegroundColor Cyan
}
