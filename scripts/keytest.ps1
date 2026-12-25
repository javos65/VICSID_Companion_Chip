# keytest.ps1 - shows every key that Windows reports as held (the GetAsyncKeyState call that the game
# keys of com_term.ps1 use), with its virtual-key code. Runs 30 s; prints every change.
Add-Type -Namespace KeyTest -Name Kbd -MemberDefinition '[DllImport("user32.dll")] public static extern short GetAsyncKeyState(int vKey);'
Write-Host 'Press the left arrow, then the right arrow, then hold the right arrow and press space (30 s).' -ForegroundColor Cyan
$sw = [Diagnostics.Stopwatch]::StartNew(); $prev = $null
while ($sw.ElapsedMilliseconds -lt 30000) {
    $held = @()
    for ($vk = 8; $vk -lt 255; $vk++) {
        if ($vk -in 0x10, 0x11, 0x12) { continue }                  # generic Shift/Ctrl/Alt (the L/R codes show)
        if ([KeyTest.Kbd]::GetAsyncKeyState($vk) -band 0x8000) { $held += ('{0} (0x{1:X2})' -f [ConsoleKey]$vk, $vk) }
    }
    $st = if ($held.Count) { $held -join ' + ' } else { '-' }
    if ($st -ne $prev) { Write-Host ('{0,6} ms  {1}' -f $sw.ElapsedMilliseconds, $st); $prev = $st }
    while ([Console]::KeyAvailable) { $null = [Console]::ReadKey($true) }   # keep typed keys off the prompt
    Start-Sleep -Milliseconds 10
}
Write-Host 'done' -ForegroundColor Cyan
