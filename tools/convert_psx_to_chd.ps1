<#
.SYNOPSIS
    将 PS1 的 .cue / .ccd / .iso 镜像批量无损压缩为单文件 .chd（FATX 42 字符短名规范）。
.DESCRIPTION
    依赖 MAME 自带工具 chdman.exe：
    - 将传统“1 个 .cue + 多个 .bin 音轨”合并压缩为单个 .chd（体积通常缩减 40%~60%）。
    - 输出到 Roms\psx\<ascii_short_name>.chd，避免 Xbox 360 FATX 文件名超长或孤立 .bin 杂乱。
    - 多碟游戏（如 2CD/3CD）建议压缩后新建同名 .m3u 文本，逐行列出各碟 .chd 文件名，前端将自动合并展示一张封面并在游戏内支持【换盘】。
.EXAMPLE
    powershell -ExecutionPolicy Bypass -File tools\convert_psx_to_chd.ps1 -InputDir "F:\PS1_ISOs" -OutputDir "build\bin\Xbox360\Release\Roms\psx"
#>
param(
    [Parameter(Mandatory = $true)]
    [string]$InputDir,
    [string]$OutputDir = "",
    [string]$ChdmanPath = ""
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($OutputDir)) {
    $OutputDir = Join-Path $Root "build\bin\Xbox360\Release\Roms\psx"
}

function Find-Chdman([string]$ExplicitPath) {
    if (-not [string]::IsNullOrWhiteSpace($ExplicitPath) -and (Test-Path $ExplicitPath)) {
        return (Resolve-Path $ExplicitPath).Path
    }
    $cmd = Get-Command chdman -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $candidates = @(
        (Join-Path $Root "third_party\tools\chdman.exe"),
        (Join-Path $Root "tools\chdman.exe")
    )
    foreach ($c in $candidates) {
        if (Test-Path $c) { return $c }
    }
    return $null
}

$chdman = Find-Chdman $ChdmanPath
if (-not $chdman) {
    Write-Host "[ERR] 未找到 chdman.exe。请从 MAME 官方发布包提取 chdman.exe 并放到 tools\chdman.exe 或加入 PATH，或通过 -ChdmanPath 指定。"
    exit 1
}
if (-not (Test-Path $InputDir)) {
    Write-Host "[ERR] 输入目录不存在: $InputDir"
    exit 1
}

New-Item -ItemType Directory -Path $OutputDir -Force | Out-Null
$sources = Get-ChildItem -Path $InputDir -Recurse -File -Include "*.cue", "*.ccd", "*.iso" | Sort-Object FullName
if ($sources.Count -eq 0) {
    Write-Host "[INFO] 未在 $InputDir 找到 .cue / .ccd / .iso 文件。"
    exit 0
}

$idx = 0
foreach ($src in $sources) {
    $idx++
    $base = [IO.Path]::GetFileNameWithoutExtension($src.Name)
    # 过滤非 ASCII 字符：若源名含中文，回退 psx_game_NNN，建议后续重命名为短英文并在 games_index.dat 映射中文标题
    $safe = ($base -replace '[^A-Za-z0-9._-]', '_').Trim('_')
    while ($safe.Contains('__')) { $safe = $safe.Replace('__', '_') }
    if ([string]::IsNullOrWhiteSpace($safe)) {
        $safe = ("psx_disc_{0:D3}" -f $idx)
    }
    if ($safe.Length -gt 38) {
        $safe = $safe.Substring(0, 38)
    }
    $dst = Join-Path $OutputDir ($safe + ".chd")
    Write-Host "[$idx/$($sources.Count)] $($src.Name) -> $dst"
    & $chdman createcd -i $src.FullName -o $dst
    if ($LASTEXITCODE -ne 0) {
        throw "chdman failed on $($src.FullName) (exit=$LASTEXITCODE)"
    }
}

Write-Host ""
Write-Host "转换完成！若存在多碟合集（例如 ff7_cd1.chd / ff7_cd2.chd），可在 $OutputDir 新建 ff7.m3u，每行写一个文件名。"
