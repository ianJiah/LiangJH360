param([string]$Runner = "$PSScriptRoot\..\build\bin\Win32\Release\core_nes.exe")
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$dir = (New-Item -ItemType Directory "$root\build\options-$([guid]::NewGuid().ToString('N'))").FullName
$dir
New-Item -ItemType Directory "$dir\assets","$dir\data","$dir\system","$dir\tmp" | Out-Null
Copy-Item $Runner "$dir\core_nes.exe"
Copy-Item "$root\build\bin\Win32\Release\*.dll" $dir
foreach ($sub in 'fonts','db','i18n','extra','shaders') { Copy-Item "$root\assets\$sub" "$dir\assets" -Recurse }
Copy-Item "$root\third_party\libretro\nestopia\source\nes_ntsc\tests\1.line_phase.nes" "$dir\loop.nes"
$ctx = New-Object byte[] 512
[BitConverter]::GetBytes(0x4c4a3336).CopyTo($ctx,0)
$ctx[4] = 1
[Text.Encoding]::ASCII.GetBytes("$dir\loop.nes").CopyTo($ctx,8)
[Text.Encoding]::ASCII.GetBytes('zh_CN').CopyTo($ctx,268)
$ctx[278] = 255
[IO.File]::WriteAllBytes("$dir\test.bin",$ctx)
if (!('OverlayTestWindow' -as [type])) {
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class OverlayTestWindow {
    delegate bool Callback(IntPtr window, IntPtr param);
    [DllImport("user32.dll")] static extern bool EnumThreadWindows(int tid,Callback cb, IntPtr p);
    [DllImport("user32.dll")] static extern bool PostMessage(IntPtr window,int msg,int key,int flags);
    public static void Send(int tid,int msg,int key) {
        EnumThreadWindows(tid, delegate(IntPtr w,IntPtr p){PostMessage(w,msg,key,1); return true;},IntPtr.Zero);
    }
}
"@
}
function Send-OverlayTestKeys([string]$keys) {
    foreach ($key in $keys.ToCharArray()) {
        if ($p.HasExited) { throw 'Unexpected exit' }
        foreach ($msg in 256,257) {
            $p.Refresh()
            foreach ($thread in $p.Threads) { [OverlayTestWindow]::Send($thread.Id,$msg,[int]$key) }
            Start-Sleep -Milliseconds 100
        }
    }
}
$previous = $env:LIANGJH_NO_RELAUNCH
try {
    $env:LIANGJH_NO_RELAUNCH = '1'
    $p = Start-Process "$dir\core_nes.exe" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -ArgumentList '--launch-context test.bin --overlay-test'
    for ($i=0; $i -lt 100 -and !(Test-Path "$dir\quick_overlay.bmp"); ++$i) { Start-Sleep -Milliseconds 100 }
    if (!(Test-Path "$dir\quick_overlay.bmp")) { throw 'Menu failed to open' }
    Send-OverlayTestKeys 'DDDXSSXDSDSD'
    $settings = "$dir\data\advanced.cfg"
    if ((Get-Content $settings -Raw) -ne 'V1 1 40 1 0 1 2 3 4 5 6 7 8 9') { throw 'Scale, speed or FPS failed' }
    Send-OverlayTestKeys 'SSXD'
    if ((Get-Content $settings -Raw) -ne 'V1 1 40 1 1 0 2 3 4 5 6 7 8 9') { throw 'Hotkey swap failed' }
    Send-OverlayTestKeys ('ZWXD' + 'E' * 26)
    # Navigate to the last row, then save the preceding game-specific row.
    Send-OverlayTestKeys 'WX'
    if (!(Test-Path "$dir\loop.opt")) { throw 'Core option save failed' }
    Send-OverlayTestKeys 'ZZZAAXEEEX'
    Start-Sleep -Seconds 1
    $state = Get-Item "$dir\data\states\core_nes\loop.state9"
    if (!$state.Length) { throw 'Empty slot 10' }
    $p.Kill()
    $p.WaitForExit()
    $ctx[278] = 9
    [IO.File]::WriteAllBytes("$dir\test.bin",$ctx)
    Rename-Item "$dir\quick_overlay.bmp" 'first.bmp'
    $p = Start-Process "$dir\core_nes.exe" -WorkingDirectory $dir -WindowStyle Hidden -PassThru -ArgumentList '--launch-context test.bin --overlay-test'
    for ($i=0; $i -lt 100 -and !(Test-Path "$dir\quick_overlay.bmp"); ++$i) { Start-Sleep -Milliseconds 100 }
    if (!(Test-Path "$dir\quick_overlay.bmp")) { throw 'Menu failed on restart' }
    Send-OverlayTestKeys 'DDDXSSXSD'
    if ((Get-Content $settings -Raw) -ne 'V1 1 50 1 1 0 2 3 4 5 6 7 8 9') { throw 'Settings did not persist' }
    # Reopen the save picker. The autoloaded slot must require overwrite confirmation.
    $lastWrite = $state.LastWriteTimeUtc
    Send-OverlayTestKeys 'ZZAAXXX'
    Start-Sleep -Seconds 1
    $state.Refresh()
    if ($state.LastWriteTimeUtc -le $lastWrite -or (Test-Path "$dir\data\states\core_nes\loop.state")) {
        throw 'Incorrect slot after direct launch'
    }
    'PASS scaling, speed, FPS, hotkeys, core options, settings reload, slot 10 and direct launch'
} finally {
    if ($p -and !$p.HasExited) { $p.Kill(); $p.WaitForExit() }
    $env:LIANGJH_NO_RELAUNCH = $previous
}
