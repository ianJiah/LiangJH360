<#
.SYNOPSIS
    同步并自动补全 assets\db\games_index.dat，支持 6 主机 ROM 增量整理（FATX 短名化）与双端部署。
.DESCRIPTION
    1. 读取现有 games_index.dat（保留已人工校对的中文标题）。
    2. 扫描指定 Roms 目录下的 NES/MD/GBA/SFC/Arcade/PS1 ROM 并计算 CRC32
       （PS1 仅扫描 .chd/.m3u/.pbp/.cue，自动跳过 .bin 及被 .m3u 引用的单盘镜像）。
    3. 支持可选 -OrganizeFrom <源ROM目录> -System <nes|md|gba|gb|gbc|snes|arcade|psx>：
       将含中文或超长文件名的 ROM 规范化为 <= 32 字符纯 ASCII FATX 安全短名，
       自动提取原文件名中的中文标题写入 games_index.dat，并按需匹配裁剪 256x256 PNG 封面。
    4. 同步 games_index.dat 到 Win32 与 Xbox360 部署目录并执行 UTF-8 校验。
#>
param(
    [string]$RomDir = "",
    [string]$ResourceRomDir = "",
    [string]$OrganizeFrom = "",
    [string]$System = "",
    [string]$CoverSourceDir = "",
    [string]$CoverOutDir = "",
    [string]$IndexPath = "",
    [switch]$NoDeploy,
    [switch]$DryRun
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($RomDir)) {
    $RomDir = Join-Path $Root "build\bin\Xbox360\Release\Roms"
}
if ([string]::IsNullOrWhiteSpace($ResourceRomDir)) {
    $ResourceRomDir = Join-Path $Root "resource\roms"
}
if ([string]::IsNullOrWhiteSpace($IndexPath)) {
    $IndexPath = Join-Path $Root "assets\db\games_index.dat"
}
if ([string]::IsNullOrWhiteSpace($CoverOutDir) -and -not [string]::IsNullOrWhiteSpace($System)) {
    $CoverOutDir = Join-Path $Root ("assets\covers\" + $System.ToLower())
}

$DeployTargets = @()
if (-not $NoDeploy) {
    $DeployTargets = @(
        (Join-Path $Root "build\bin\Xbox360\Release\assets\db\games_index.dat"),
        (Join-Path $Root "build\bin\Win32\Release\assets\db\games_index.dat")
    )
}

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

function New-FatxShortStem([string]$rawStem, [System.Collections.Generic.HashSet[string]]$usedStems) {
    $clean = ([regex]::Replace($rawStem, '[^A-Za-z0-9]+', '_')).Trim('_').ToLower()
    if ([string]::IsNullOrWhiteSpace($clean)) {
        $bytes = [System.Text.Encoding]::UTF8.GetBytes($rawStem)
        $sha = [System.Security.Cryptography.MD5]::Create().ComputeHash($bytes)
        $hex = ([BitConverter]::ToString($sha) -replace '-', '').ToLower().Substring(0, 8)
        $clean = "game_$hex"
    }
    if ($clean.Length -gt 28) { $clean = $clean.Substring(0, 28).TrimEnd('_') }
    if (-not $usedStems.Contains($clean)) {
        [void]$usedStems.Add($clean)
        return $clean
    }
    $bytes2 = [System.Text.Encoding]::UTF8.GetBytes($rawStem)
    $sha2 = [System.Security.Cryptography.MD5]::Create().ComputeHash($bytes2)
    $tag = ([BitConverter]::ToString($sha2) -replace '-', '').ToLower().Substring(0, 4)
    $idx = 1
    while ($true) {
        $prefix = if ($clean.Length -gt 20) { $clean.Substring(0, 20) } else { $clean }
        $cand = "${prefix}_${tag}_${idx}"
        if ($cand.Length -gt 32) { $cand = $cand.Substring(0, 32) }
        if (-not $usedStems.Contains($cand)) {
            [void]$usedStems.Add($cand)
            return $cand
        }
        $idx++
    }
}

function Resize-CoverSquarePng([string]$srcImgPath, [string]$dstPngPath, [int]$targetSize = 256) {
    Add-Type -AssemblyName System.Drawing
    $img = [System.Drawing.Image]::FromFile($srcImgPath)
    try {
        $scale = [Math]::Max([double]$targetSize / $img.Width, [double]$targetSize / $img.Height)
        $srcCropW = [int][Math]::Round($targetSize / $scale)
        $srcCropH = [int][Math]::Round($targetSize / $scale)
        if ($srcCropW -gt $img.Width) { $srcCropW = $img.Width }
        if ($srcCropH -gt $img.Height) { $srcCropH = $img.Height }
        $srcX = [int](($img.Width - $srcCropW) / 2)
        $srcY = [int](($img.Height - $srcCropH) / 2)

        $bmp = New-Object System.Drawing.Bitmap($targetSize, $targetSize)
        try {
            $g = [System.Drawing.Graphics]::FromImage($bmp)
            try {
                $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                $dstRect = New-Object System.Drawing.Rectangle(0, 0, $targetSize, $targetSize)
                $srcRect = New-Object System.Drawing.Rectangle($srcX, $srcY, $srcCropW, $srcCropH)
                $g.DrawImage($img, $dstRect, $srcRect, [System.Drawing.GraphicsUnit]::Pixel)
            } finally {
                $g.Dispose()
            }
            $dir = Split-Path -Parent $dstPngPath
            if (-not [string]::IsNullOrWhiteSpace($dir) -and -not (Test-Path $dir)) {
                New-Item -ItemType Directory -Path $dir -Force | Out-Null
            }
            $bmp.Save($dstPngPath, [System.Drawing.Imaging.ImageFormat]::Png)
        } finally {
            $bmp.Dispose()
        }
    } finally {
        $img.Dispose()
    }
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
$maxCrcBytes = 64MB
if (Test-Path $ResourceRomDir) {
    Get-ChildItem $ResourceRomDir -Recurse -File | Where-Object { $_.Length -le $maxCrcBytes } | ForEach-Object {
        $crc = [LjCrc32]::Compute($_.FullName)
        if (-not $resByCrc.ContainsKey($crc)) {
            $resByCrc[$crc] = $_.BaseName
        }
    }
}

$added = 0
$updatedCrc = 0
$organizedCount = 0
$unresolved = New-Object System.Collections.Generic.List[string]
$organizedZhByShort = @{}

$exts = @(".nes", ".md", ".bin", ".gen", ".smd", ".gba", ".gb", ".gbc", ".sfc", ".smc", ".fig", ".swc", ".zip", ".chd", ".m3u", ".pbp", ".cue")
$psxExts = @(".chd", ".m3u", ".pbp", ".cue")

# 可选：从源目录批量规范化 ROM 为 FATX <=32 字符 ASCII 短名，并匹配标准化封面。
if (-not [string]::IsNullOrWhiteSpace($OrganizeFrom) -and (Test-Path $OrganizeFrom)) {
    $sysLower = if ([string]::IsNullOrWhiteSpace($System)) { "nes" } else { $System.ToLower() }
    $targetSysDir = Join-Path $RomDir $sysLower
    if (-not $DryRun -and -not (Test-Path $targetSysDir)) {
        New-Item -ItemType Directory -Path $targetSysDir -Force | Out-Null
    }

    $usedStems = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::OrdinalIgnoreCase)
    if (Test-Path $targetSysDir) {
        Get-ChildItem $targetSysDir -File -ErrorAction SilentlyContinue | ForEach-Object {
            [void]$usedStems.Add($_.BaseName)
        }
    }

    $coverLookup = @{}
    if (-not [string]::IsNullOrWhiteSpace($CoverSourceDir) -and (Test-Path $CoverSourceDir)) {
        $imgExts = @(".jpg", ".jpeg", ".png", ".webp", ".bmp")
        Get-ChildItem $CoverSourceDir -File -ErrorAction SilentlyContinue |
            Where-Object { $imgExts -contains $_.Extension.ToLower() } |
            ForEach-Object {
                $coverLookup[$_.BaseName.ToLower()] = $_.FullName
            }
    }

    $srcFiles = Get-ChildItem $OrganizeFrom -File | Where-Object {
        $extL = $_.Extension.ToLower()
        if ($sysLower -eq "psx") { $psxExts -contains $extL } else { $exts -contains $extL }
    } | Sort-Object Name

    foreach ($sf in $srcFiles) {
        $shortStem = New-FatxShortStem $sf.BaseName $usedStems
        $dstPath = Join-Path $targetSysDir ($shortStem + $sf.Extension.ToLower())
        $zhCandidate = Extract-ZhFromResourceName $sf.BaseName
        if ($zhCandidate -match '[\u4e00-\u9fff]') {
            $organizedZhByShort[$shortStem.ToLower()] = $zhCandidate
        }
        Write-Output "Organize ROM: $($sf.Name) -> $sysLower/$shortStem$($sf.Extension.ToLower())"
        if (-not $DryRun) {
            Copy-Item -LiteralPath $sf.FullName -Destination $dstPath -Force
            if ($coverLookup.ContainsKey($sf.BaseName.ToLower()) -and -not [string]::IsNullOrWhiteSpace($CoverOutDir)) {
                $dstPng = Join-Path $CoverOutDir ($shortStem + ".png")
                Resize-CoverSquarePng $coverLookup[$sf.BaseName.ToLower()] $dstPng 256
                Write-Output "  Matched Cover -> $dstPng"
            }
        }
        $organizedCount++
    }
}

if (Test-Path $RomDir) {
    $allCandidates = Get-ChildItem $RomDir -Recurse -File | Where-Object {
        $extL = $_.Extension.ToLower()
        if ($_.Directory.Name -ieq "psx") { $psxExts -contains $extL } else { $exts -contains $extL }
    }

    # 收集同目录下 .m3u 所引用的分盘镜像，避免重复生成孤立卡片索引。
    $m3uRefs = New-Object 'System.Collections.Generic.HashSet[string]' ([System.StringComparer]::OrdinalIgnoreCase)
    foreach ($f in $allCandidates) {
        if ($f.Extension.ToLower() -eq ".m3u") {
            foreach ($line in (Get-Content -LiteralPath $f.FullName -Encoding UTF8 -ErrorAction SilentlyContinue)) {
                $t = $line.Trim()
                if ([string]::IsNullOrWhiteSpace($t) -or $t.StartsWith("#")) { continue }
                [void]$m3uRefs.Add((Join-Path $f.DirectoryName $t))
            }
        }
    }

    $roms = $allCandidates |
            Where-Object { -not $m3uRefs.Contains($_.FullName) } |
            Sort-Object { $_.Directory.Name }, { $_.BaseName }

    foreach ($rom in $roms) {
        $shortName = $rom.BaseName.Trim()
        $key = $shortName.ToLower()
        $crcStr = if ($rom.Length -le $maxCrcBytes) { [LjCrc32]::Compute($rom.FullName).ToString() } else { "0" }

        if ($byName.ContainsKey($key)) {
            if (($byName[$key].crc32 -eq "0" -or [string]::IsNullOrWhiteSpace($byName[$key].crc32)) -and $crcStr -ne "0") {
                $byName[$key].crc32 = $crcStr
                $updatedCrc++
            }
            continue
        }

        $crcVal = [uint32]$crcStr
        $titleEn = Format-EnglishTitle $shortName
        $titleZh = ""
        if ($organizedZhByShort.ContainsKey($key)) {
            $titleZh = $organizedZhByShort[$key]
        } elseif ($crcVal -ne 0 -and $resByCrc.ContainsKey($crcVal)) {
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
if (-not $DryRun) {
    $idxDir = Split-Path -Parent $IndexPath
    if (-not [string]::IsNullOrWhiteSpace($idxDir) -and -not (Test-Path $idxDir)) {
        New-Item -ItemType Directory -Path $idxDir -Force | Out-Null
    }
    [System.IO.File]::WriteAllLines($IndexPath, $outLines, $utf8NoBom)
}

foreach ($dst in $DeployTargets) {
    if ($DryRun) { continue }
        if (-not [string]::IsNullOrWhiteSpace($dstDir) -and (Test-Path (Split-Path -Parent $dstDir))) {
            if (-not (Test-Path $dstDir)) { New-Item -ItemType Directory -Path $dstDir -Force | Out-Null }
            Copy-Item -LiteralPath $IndexPath -Destination $dst -Force
        }
}

Write-Output "games_index.dat synced: total=$($records.Count), organized=$organizedCount, added=$added, crc_backfilled=$updatedCrc, unresolved=$($unresolved.Count)"
if ($unresolved.Count -gt 0) {
    Write-Output ("Unresolved (fallback to English): " + ($unresolved -join ", "))
}

if (-not $NoDeploy -and -not $DryRun) {
    $checkScript = Join-Path $Root "scripts\check_assets_utf8.ps1"
    if (Test-Path $checkScript) {
        & powershell -NoProfile -ExecutionPolicy Bypass -File $checkScript
    }
}
