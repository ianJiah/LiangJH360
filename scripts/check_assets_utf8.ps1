# 校验 LiangJH360 外部文本资产是否为严格 UTF-8。
# 覆盖：i18n 语言文件、两端 games_index.dat。
# ROM 文件名由 FatX/NTFS 文件名接口提供，不属于字节流资产；渲染层按 IsValidUtf8 自动分流。
# 用法：powershell -NoProfile -ExecutionPolicy Bypass -File tools\check_assets_utf8.ps1
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$files = @()

foreach ($dir in @("assets\i18n", "Distro360\assets\i18n", "DistroWin\assets\i18n")) {
    $full = Join-Path $root $dir
    if (Test-Path $full) {
        $files += Get-ChildItem $full -File -ErrorAction SilentlyContinue |
                  Where-Object { $_.Extension -match '^\.(ini|json|csv|txt)$' }
    }
}

foreach ($rel in @(
    "assets\db\games_index.dat",
    "Distro360\assets\db\games_index.dat",
    "DistroWin\assets\db\games_index.dat"
)) {
    $full = Join-Path $root $rel
    if (Test-Path $full) {
        $files += Get-Item $full
    }
}

$strictUtf8 = New-Object System.Text.UTF8Encoding($false, $true)
$failed = 0
foreach ($file in $files) {
    try {
        $bytes = [System.IO.File]::ReadAllBytes($file.FullName)
        [void]$strictUtf8.GetString($bytes)
    }
    catch {
        Write-Output ("FAIL " + $file.FullName)
        $failed++
    }
}

Write-Output ("checked " + $files.Count + " file(s), fail=" + $failed)
exit $failed