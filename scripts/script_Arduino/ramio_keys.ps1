# ramio_keys.ps1 - game keyboard for the MKR RAMIO demo (sketchTest4), default COM34, 115200 baud.
#
# Direct key feed: a low-level Windows keyboard hook (user32 SetWindowsHookEx, WH_KEYBOARD_LL; no
# libraries) reports every key down and up the moment it happens and keeps the state of all 256 keys.
# Every pass (about every 16 ms) the script sends what is held:
#   left arrow or [   held  -> '['  (the sketch moves him left at once)
#   right arrow or ]  held  -> ']'  (moves him right at once)
#   space             pressed -> ' ' (one jump per press)
# Held keys are sent on every pass, also while another key (space) is pressed: this is what the
# Windows key repeat cannot do. Other keys are sent once per press as their character (t, r, i, h,
# ESC, text in the sketch terminal mode). The sketch switches the game keys off in its terminal mode
# and on again with ESC ] G K 0/1 BEL (these codes are not shown).
# The key state is read for the whole system, so keys held in another window also count.
# Ctrl-C ends the script and closes the port.
param(
    [string]$Port = 'COM34',
    [int]$Baud = 115200
)
Add-Type -TypeDefinition @'
using System;
using System.Threading;
using System.Runtime.InteropServices;
namespace RamioKeys {
public static class KeyFeed {
    // direct key feed: a low-level keyboard hook (WH_KEYBOARD_LL) gets every key down / up from Windows
    // the moment it happens; Held[] is the state of all 256 keys, Down() gives the new presses in order
    delegate IntPtr HookProc(int nCode, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] static extern IntPtr SetWindowsHookEx(int idHook, HookProc fn, IntPtr hMod, uint threadId);
    [DllImport("user32.dll")] static extern bool UnhookWindowsHookEx(IntPtr hHook);
    [DllImport("user32.dll")] static extern IntPtr CallNextHookEx(IntPtr hHook, int nCode, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] static extern int GetMessage(out MSG msg, IntPtr hWnd, uint min, uint max);
    [DllImport("user32.dll")] static extern bool PostThreadMessage(uint threadId, uint msg, IntPtr w, IntPtr l);
    [DllImport("kernel32.dll")] static extern IntPtr GetModuleHandle(string name);
    [DllImport("kernel32.dll")] static extern uint GetCurrentThreadId();
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern short VkKeyScan(char ch);
    [StructLayout(LayoutKind.Sequential)] struct MSG { public IntPtr hwnd; public uint message; public IntPtr wParam, lParam; public uint time; public int x, y; }

    public static readonly bool[] Held = new bool[256];
    static readonly int[] queue = new int[256];
    static int head, tail;
    static readonly object gate = new object();
    static HookProc proc;                          // kept referenced: the hook calls it
    static IntPtr hook;
    static uint threadId;

    public static void Start() {
        var t = new Thread(Run); t.IsBackground = true; t.Start();
        for (int i = 0; i < 200 && hook == IntPtr.Zero; i++) Thread.Sleep(5);
        if (hook == IntPtr.Zero) throw new Exception("keyboard hook not installed");
    }
    public static void Stop() { if (threadId != 0) PostThreadMessage(threadId, 0x0012, IntPtr.Zero, IntPtr.Zero); }   // WM_QUIT
    public static int Down() { lock (gate) { if (head == tail) return -1; int vk = queue[tail]; tail = (tail + 1) & 255; return vk; } }

    static void Run() {
        threadId = GetCurrentThreadId();
        proc = Callback;
        hook = SetWindowsHookEx(13, proc, GetModuleHandle(null), 0);         // WH_KEYBOARD_LL
        MSG m;
        while (GetMessage(out m, IntPtr.Zero, 0, 0) > 0) { }                 // the hook needs this loop
        UnhookWindowsHookEx(hook);
        hook = IntPtr.Zero; threadId = 0;                                    // a next run starts a new hook
    }
    static IntPtr Callback(int nCode, IntPtr wParam, IntPtr lParam) {
        if (nCode >= 0) {
            int vk = Marshal.ReadInt32(lParam) & 0xFF;
            int msg = (int)wParam;
            if (msg == 0x100 || msg == 0x104) {                              // key down
                if (!Held[vk]) lock (gate) { queue[head] = vk; head = (head + 1) & 255; }
                Held[vk] = true;
            } else if (msg == 0x101 || msg == 0x105) Held[vk] = false;      // key up
        }
        return CallNextHookEx(hook, nCode, wParam, lParam);              // the key goes on as normal
    }
}
}
'@
$VK_LEFT = 0x25; $VK_RIGHT = 0x27; $VK_SPACE = 0x20
$VK_BRL = [RamioKeys.KeyFeed]::VkKeyScan('[') -band 0xFF  # [ and ] keys of the current layout
$VK_BRR = [RamioKeys.KeyFeed]::VkKeyScan(']') -band 0xFF
$ORD = [StringComparison]::Ordinal
$GK_ON = [string][char]27 + ']GK1' + [char]7
$GK_OFF = [string][char]27 + ']GK0' + [char]7

$game = $true                                     # game keys on (the sketch switches them)
$held = [RamioKeys.KeyFeed]::Held                 # state of all 256 keys, kept up to date by the hook
$rx = ''
$sp = New-Object System.IO.Ports.SerialPort $Port, $Baud, 'None', 8, 'One'
$sp.DtrEnable = $true                             # the MKR (USB serial) only sends while DTR is set
$sp.RtsEnable = $true
try {
    $sp.Open()
    [RamioKeys.KeyFeed]::Start()                  # direct key feed from Windows
    Write-Host "RAMIO keys on $Port`: arrows or [ ] walk, space jumps, t terminal, r restart, h help; Ctrl-C quits." -ForegroundColor Cyan
    while ($true) {
        # ---- output of the MKR, without the game-key codes
        $rx += $sp.ReadExisting()
        while ($true) {
            $i1 = $rx.IndexOf($GK_ON, $ORD); $i0 = $rx.IndexOf($GK_OFF, $ORD)
            if ($i1 -lt 0 -and $i0 -lt 0) { break }
            $on = $i0 -lt 0 -or ($i1 -ge 0 -and $i1 -lt $i0)
            $i = if ($on) { $i1 } else { $i0 }
            [Console]::Write($rx.Substring(0, $i).Replace("`n", "`r`n").Replace("`r`r`n", "`r`n"))
            $rx = $rx.Substring($i + $GK_ON.Length)
            if ($game -ne $on) { $game = $on; Write-Host ("`r`n[game keys " + $(if ($on) { 'on' } else { 'off: typing goes to the screen' }) + ']') -ForegroundColor Cyan }
        }
        $keep = 0; $e = $rx.LastIndexOf([char]27)        # a code may arrive in two parts: keep its start
        if ($e -ge 0) { $tail = $rx.Substring($e); if ($tail.Length -lt $GK_ON.Length -and ($GK_ON.StartsWith($tail, $ORD) -or $GK_OFF.StartsWith($tail, $ORD))) { $keep = $tail.Length } }
        if ($rx.Length -gt $keep) { [Console]::Write($rx.Substring(0, $rx.Length - $keep).Replace("`n", "`r`n").Replace("`r`r`n", "`r`n")); $rx = $rx.Substring($rx.Length - $keep) }

        # ---- keyboard: the key feed (new presses in order) and the state of all keys
        $out = ''
        while (($vk = [RamioKeys.KeyFeed]::Down()) -ge 0) {
            if ($game -and $vk -eq $VK_SPACE) { $out += ' ' }                                # pressed: once
        }
        if ($game) {
            $l = $held[$VK_LEFT] -or $held[$VK_BRL]; $r = $held[$VK_RIGHT] -or $held[$VK_BRR]
            if ($l -and -not $r) { $out += '[' } elseif ($r -and -not $l) { $out += ']' }   # held: every pass
        }
        # typed characters (commands, terminal text); in game mode the game keys are not sent twice
        while ([Console]::KeyAvailable) {
            $ch = [Console]::ReadKey($true).KeyChar
            if ($ch -eq [char]0) { continue }
            if ($game -and ($ch -eq ' ' -or $ch -eq '[' -or $ch -eq ']')) { continue }
            $out += $ch
        }
        if ($out.Length) { $sp.Write($out) }
        Start-Sleep -Milliseconds 10
    }
} finally {
    [RamioKeys.KeyFeed]::Stop()
    if ($sp.IsOpen) { $sp.Close() }
    $sp.Dispose()
    Write-Host "`r`n$Port closed." -ForegroundColor Cyan
}
