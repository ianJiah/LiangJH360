# 校验 LiangJH360 外部文本资产是否为严格 UTF-8。
# 覆盖：i18n 语言文件、两端 games_index.dat。
# 用法：powershell -NoProfile -ExecutionPolicy Bypass -File scripts\check_assets_utf8.ps1 [assets_dir]
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$targetRoots = @()
if ($args.Count -gt 0 -and -not [string]::IsNullOrWhiteSpace($args[0])) {
    $targetRoots += $args[0]
} else {
    $targetRoots += @(
        (Join-Path $root "assets"),
        (Join-Path $root "build\bin\Xbox360\Release\assets"),
        (Join-Path $root "build\bin\Win32\Release\assets")
    )
}

$files = @()
foreach ($assetRoot in $targetRoots) {
    if (-not (Test-Path $assetRoot)) { continue }
    $i18nDir = Join-Path $assetRoot "i18n"
    if (Test-Path $i18nDir) {
        $files += Get-ChildItem $i18nDir -File -ErrorAction SilentlyContinue |
                  Where-Object { $_.Extension -match '^\.(ini|json|csv|txt)$' }
    }
    $files += Get-ChildItem (Join-Path $assetRoot "db\*.tsv") -File -ErrorAction SilentlyContinue
    $dbFile = Join-Path $assetRoot "db\games_index.dat"
    if (Test-Path $dbFile) {
        $files += Get-Item $dbFile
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
