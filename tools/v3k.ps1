# Vita3K propio del proyecto. v3k.ps1 -Vpk ruta (instala) o -Seg N (ejecuta N segundos, captura la ventana y cierra SOLO su proceso)
param([string]$Vpk, [int]$Seg = 40, [string]$Id = 'DEST00001', [string]$Out = 'build\cap\v3k')
$b = (Resolve-Path "$PSScriptRoot\..").Path; $e = "$b\build\vita3k\emu"
$al = if ($Vpk) { "-c `"$e\config.yml`" --frontend sdl `"$((Resolve-Path $Vpk).Path)`"" } else { "-c `"$e\config.yml`" --frontend sdl -r $Id" }
$p = Start-Process "$e\Vita3K.exe" -ArgumentList $al -WorkingDirectory $e -PassThru -RedirectStandardOutput "$b\build\vita3k\s.txt" -RedirectStandardError "$b\build\vita3k\e.txt"
Add-Type -AssemblyName System.Drawing
Add-Type @'
using System; using System.Runtime.InteropServices;
public class VW { [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr d, uint f); [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r); public struct R { public int l, t, r, b; } }
'@
$t = 0; while ($t -lt $Seg -and -not $p.HasExited) { Start-Sleep 5; $t += 5; $p.Refresh(); $h = $p.MainWindowHandle
  if ($h -ne 0 -and -not $Vpk) { $r = New-Object VW+R; [void][VW]::GetWindowRect($h, [ref]$r); $w = $r.r - $r.l; $a = $r.b - $r.t
    if ($w -gt 50 -and $a -gt 50) { $m = New-Object Drawing.Bitmap $w, $a; $g = [Drawing.Graphics]::FromImage($m); $d = $g.GetHdc(); [void][VW]::PrintWindow($h, $d, 2); $g.ReleaseHdc($d); $m.Save("$b\${Out}_$t.png"); $g.Dispose(); $m.Dispose() } } }
if ($p.HasExited) { "salio solo: $($p.ExitCode)" } else { Stop-Process -Id $p.Id; "cerrado tras $t s (pid $($p.Id))" }
