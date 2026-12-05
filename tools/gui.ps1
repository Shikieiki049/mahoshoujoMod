# Test helper: focus the (single) Dredgers window and replay clicks/keys via SendInput.
# Usage: gui.ps1 "click 1140 345" "wait 2500" "key 0x31" "hold 0x57 800" ...
# Coordinates are in the 1389x868 screenshot frame; converted to physical 1920x1200.
param([Parameter(ValueFromRemainingArguments = $true)][string[]]$steps)
Add-Type @"
using System; using System.Runtime.InteropServices; using System.Threading;
public class G {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int x, int y, uint d, UIntPtr e);
  [DllImport("user32.dll")] public static extern void keybd_event(byte k, byte s, uint f, UIntPtr e);
  [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
  [DllImport("user32.dll")] public static extern int GetSystemMetrics(int i);
  public static void Click(int x, int y, uint down, uint up) { SetCursorPos(x, y); Thread.Sleep(60); mouse_event(down,0,0,0,UIntPtr.Zero); Thread.Sleep(120); mouse_event(up,0,0,0,UIntPtr.Zero); Thread.Sleep(60); }
  public static void Key(byte k, int ms) { keybd_event(k,0,0,UIntPtr.Zero); Thread.Sleep(ms); keybd_event(k,0,2,UIntPtr.Zero); Thread.Sleep(50); }
}
"@
[G]::SetProcessDPIAware() | Out-Null
$p = Get-Process Dredgers -ErrorAction Stop | Select-Object -First 1
[G]::keybd_event(0x12, 0, 0, [UIntPtr]::Zero); [G]::keybd_event(0x12, 0, 2, [UIntPtr]::Zero)
[G]::ShowWindow($p.MainWindowHandle, 9) | Out-Null
[G]::SetForegroundWindow($p.MainWindowHandle) | Out-Null
Start-Sleep -Milliseconds 300
$s = [G]::GetSystemMetrics(0) / 1389.0
foreach ($st in $steps) {
  $a = $st -split ' '
  switch ($a[0]) {
    'click'  { [G]::Click([int]([double]$a[1] * $s), [int]([double]$a[2] * $s), 2, 4) }
    'rclick' { [G]::Click([int]([double]$a[1] * $s), [int]([double]$a[2] * $s), 8, 16) }
    'move'   { [G]::SetCursorPos([int]([double]$a[1] * $s), [int]([double]$a[2] * $s)) | Out-Null }
    'wait'   { Start-Sleep -Milliseconds ([int]$a[1]) }
    'key'    { [G]::Key([byte][Convert]::ToInt32($a[1], 16), 120) }
    'hold'   { [G]::Key([byte][Convert]::ToInt32($a[1], 16), [int]$a[2]) }
  }
}
"done"
