# 生成 Xbox 360 端使用的 GBK -> Unicode 小端映射表（gbk_map.dat，47880 字节）
param([string]$OutDir = "")

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($OutDir)) {
    $OutDir = Join-Path $Root "assets\db"
}
if (-not (Test-Path $OutDir)) {
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
}

$enc = [Text.Encoding]::GetEncoding(936)
$count = 126 * 190
$buf = New-Object byte[] ($count * 2)

for ($lead = 0x81; $lead -le 0xFE; $lead++) {
    for ($trail = 0x40; $trail -le 0xFE; $trail++) {
        if ($trail -eq 0x7F) { continue }
        $ti = if ($trail -lt 0x80) { $trail - 0x40 } else { $trail - 0x41 }
        $idx = ($lead - 0x81) * 190 + $ti
        $bytes = [byte[]]($lead, $trail)
        $s = $enc.GetString($bytes)
        $u = 0
        if ($s.Length -eq 1) {
            $cp = [int][char]$s[0]
            if ($cp -ne 0x3F -and $cp -ne 0xFFFD) { $u = $cp }
        }
        $buf[$idx * 2] = [byte]($u -band 0xFF)
        $buf[$idx * 2 + 1] = [byte](($u -shr 8) -band 0xFF)
    }
}

$path = Join-Path $OutDir "gbk_map.dat"
[IO.File]::WriteAllBytes($path, $buf)
Write-Host ("written " + $path + " bytes=" + $buf.Length)
