<#
.SYNOPSIS
    同步并自动补全 assets\db\games_index.dat，然后部署到 Win32 / Xbox360 运行目录。
.DESCRIPTION
    1. 读取现有 assets\db\games_index.dat（保留已人工校对的中文标题）。
    2. 扫描指定 Roms 目录下的 NES/MD/GBA/SFC ROM 并计算 CRC32。
    3. 对索引中缺失的新 ROM，按 CRC32 对照 resource\roms 提取中文名称；
       同时自动回填已有条目的 CRC32，写出无 BOM UTF-8 格式。
    4. 同步 games_index.dat 到 Win32 与 Xbox360 部署目录并执行 UTF-8 校验。
#>
param(
    [string]$RomDir = "",
    [string]$ResourceRomDir = ""
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($RomDir)) {
    $RomDir = Join-Path $Root "build\bin\Xbox360\Release\Roms"
}
if ([string]::IsNullOrWhiteSpace($ResourceRomDir)) {
    $ResourceRomDir = Join-Path $Root "resource\roms"
}

$IndexPath = Join-Path $Root "assets\db\games_index.dat"
$DeployTargets = @(
    (Join-Path $Root "build\bin\Xbox360\Release\assets\db\games_index.dat"),
    (Join-Path $Root "build\bin\Win32\Release\assets\db\games_index.dat")
)

Add-Type -TypeDefinition @"
using System;
using System.IO;
public class LjCrc32 {
    static uint[] table = new uint[256];
    static LjCrc32() {
        for (uint i = 0; i < 256; i++) {
            uint c = i;
            for (int k = 0; k < 8; k++)
                c = ((c & 1) != 0) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
            table[i] = c;
        }
    }
    public static uint Compute(string path) {
        uint crc = 0xFFFFFFFFu;
        byte[] buf = new byte[65536];
        using (var fs = File.OpenRead(path)) {
            int n;
            while ((n = fs.Read(buf, 0, buf.Length)) > 0) {
                for (int i = 0; i < n; i++)
                    crc = table[(crc ^ buf[i]) & 0xFF] ^ (crc >> 8);
            }
        }
        return crc ^ 0xFFFFFFFFu;
    }
}
"@

function Format-EnglishTitle([string]$shortName) {
    $words = ($shortName -replace '_', ' ').Split(' ', [System.StringSplitOptions]::RemoveEmptyEntries)
    $formatted = foreach ($w in $words) {
        if ($w.Length -gt 1) { $w.Substring(0, 1).ToUpper() + $w.Substring(1) }
        else { $w.ToUpper() }
    }
    return ($formatted -join ' ') -replace ',', ''
}

function Extract-ZhFromResourceName([string]$baseName) {
    $clean = ($baseName -split '[\[\(]')[0].Trim()
    $clean = $clean -replace ',', ' '
    return $clean
}

$utf8NoBom = New-Object System.Text.UTF8Encoding($false)
$records = New-Object System.Collections.Generic.List[object]
$byName = @{}

if (Test-Path $IndexPath) {
    $lines = [System.IO.File]::ReadAllLines($IndexPath, $utf8NoBom)
    foreach ($line in $lines) {
        $trimmed = $line.Trim()
        if ([string]::IsNullOrWhiteSpace($trimmed) -or $trimmed.StartsWith("#")) { continue }
        $parts = $trimmed.Split(',')
        if ($parts.Count -lt 4) { continue }
        $obj = [PSCustomObject]@{
            crc32      = $parts[0].Trim()
            short_name = $parts[1].Trim()
            title_zh   = $parts[2].Trim()
            title_en   = $parts[3].Trim()
        }
        $records.Add($obj)
        $byName[$obj.short_name.ToLower()] = $obj
    }
}

$resByCrc = @{}
if (Test-Path $ResourceRomDir) {
    Get-ChildItem $ResourceRomDir -Recurse -File | ForEach-Object {
        $crc = [LjCrc32]::Compute($_.FullName)
        if (-not $resByCrc.ContainsKey($crc)) {
            $resByCrc[$crc] = $_.BaseName
        }
    }
}

$added = 0
$updatedCrc = 0
$unresolved = New-Object System.Collections.Generic.List[string]

if (Test-Path $RomDir) {
    $exts = @(".nes", ".md", ".bin", ".gen", ".smd", ".gba", ".sfc", ".smc", ".fig", ".swc", ".zip")
    $roms = Get-ChildItem $RomDir -Recurse -File |
            Where-Object { $exts -contains $_.Extension.ToLower() } |
            Sort-Object { $_.Directory.Name }, { $_.BaseName }

    foreach ($rom in $roms) {
        $shortName = $rom.BaseName.Trim()
        $key = $shortName.ToLower()
        $crcStr = [LjCrc32]::Compute($rom.FullName).ToString()

        if ($byName.ContainsKey($key)) {
            if ($byName[$key].crc32 -eq "0" -or [string]::IsNullOrWhiteSpace($byName[$key].crc32)) {
                $byName[$key].crc32 = $crcStr
                $updatedCrc++
            }
            continue
        }

        $crcVal = [uint32]$crcStr
        $titleEn = Format-EnglishTitle $shortName
        $titleZh = ""
        if ($resByCrc.ContainsKey($crcVal)) {
            $titleZh = Extract-ZhFromResourceName $resByCrc[$crcVal]
        }
        if ([string]::IsNullOrWhiteSpace($titleZh)) {
            $titleZh = $titleEn
            $unresolved.Add("$($rom.Directory.Name)/$($rom.Name)")
        }

        $newRec = [PSCustomObject]@{
            crc32      = $crcStr
            short_name = $shortName
            title_zh   = $titleZh
            title_en   = $titleEn
        }
        $records.Add($newRec)
        $byName[$key] = $newRec
        $added++
    }
}

$outLines = New-Object System.Collections.Generic.List[string]
$outLines.Add("# crc32,short_name,title_zh,title_en")
foreach ($rec in $records) {
    $outLines.Add("$($rec.crc32),$($rec.short_name),$($rec.title_zh),$($rec.title_en)")
}
[System.IO.File]::WriteAllLines($IndexPath, $outLines, $utf8NoBom)

foreach ($dst in $DeployTargets) {
    $dstDir = Split-Path -Parent $dst
    if (Test-Path (Split-Path -Parent $dstDir)) {
        if (-not (Test-Path $dstDir)) { New-Item -ItemType Directory -Path $dstDir -Force | Out-Null }
        Copy-Item -Path $IndexPath -Destination $dst -Force
    }
}

Write-Output "games_index.dat synced: total=$($records.Count), added=$added, crc_backfilled=$updatedCrc, unresolved=$($unresolved.Count)"
if ($unresolved.Count -gt 0) {
    Write-Output ("Unresolved (fallback to English): " + ($unresolved -join ", "))
}

$checkScript = Join-Path $Root "scripts\check_assets_utf8.ps1"
if (Test-Path $checkScript) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File $checkScript
}
