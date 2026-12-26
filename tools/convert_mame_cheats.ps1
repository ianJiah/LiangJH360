param(
    [ValidatePattern('^[A-Za-z0-9_-]*$')][string]$Game = '',
    [switch]$All,
    [string]$RomsDir = '',
    [string]$Database = "$PSScriptRoot\..\third_party\libretro\mame-2003-plus\metadata\cheat.dat",
    [string]$OutputDir = "$PSScriptRoot\..\build\cheats\core_mame",
    [switch]$Force,
    [switch]$Translate
)
$ErrorActionPreference = 'Stop'

if (!$All -and !$Game) {
    throw "Please specify -Game <romset> or -All (optionally with -RomsDir <Roms\mame>)."
}

# Read cheat database with BOM detection, strict UTF-8, and GBK fallback.
function Read-CheatLines {
    param([string]$Path)
    $bytes = [IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB -and $bytes[2] -eq 0xBF) {
        $text = [Text.Encoding]::UTF8.GetString($bytes, 3, $bytes.Length - 3)
    } elseif ($bytes.Length -ge 2 -and $bytes[0] -eq 0xFF -and $bytes[1] -eq 0xFE) {
        $text = [Text.Encoding]::Unicode.GetString($bytes, 2, $bytes.Length - 2)
    } elseif ($bytes.Length -ge 2 -and $bytes[0] -eq 0xFE -and $bytes[1] -eq 0xFF) {
        $text = [Text.Encoding]::BigEndianUnicode.GetString($bytes, 2, $bytes.Length - 2)
    } else {
        $strictUtf8 = [Text.UTF8Encoding]::new($false, $true)
        try {
            $text = $strictUtf8.GetString($bytes)
        } catch [Text.DecoderFallbackException] {
            try {
                $text = [Text.Encoding]::GetEncoding(936).GetString($bytes)
            } catch {
                $text = [Text.Encoding]::Default.GetString($bytes)
            }
        }
    }
    return $text -split "`r?`n"
}

$targetGames = $null
if ($All -and $RomsDir) {
    $targetGames = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
    Get-ChildItem -LiteralPath $RomsDir -Filter '*.zip' -File | ForEach-Object {
        [void]$targetGames.Add($_.BaseName)
    }
    if (!$targetGames.Count) {
        throw "No .zip ROMs found in $RomsDir"
    }
}

# Single pass over cheat.dat supporting both single-game and batch export.
$groupsByGame = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::OrdinalIgnoreCase)
$currentByGame = [Collections.Generic.Dictionary[string, object]]::new([StringComparer]::OrdinalIgnoreCase)
$stats = [ordered]@{
    MatchedLines    = 0
    UnsupportedType = 0
    MixedGroup      = 0
    InvalidField    = 0
    TooManyWrites   = 0
    Duplicates      = 0
}
$dbPath = (Get-Item -LiteralPath $Database).FullName
foreach ($line in (Read-CheatLines -Path $dbPath)) {
    if (!$line -or $line[0] -eq ';' -or $line[0] -eq '#') { continue }
    $colon = $line.IndexOf(':')
    if ($colon -le 0) { continue }
    $gameName = $line.Substring(0, $colon)
    if ($All) {
        if ($targetGames -and !$targetGames.Contains($gameName)) { continue }
        if ($gameName -notmatch '^[A-Za-z0-9_-]+$') { continue }
    } elseif (![string]::Equals($gameName, $Game, [StringComparison]::OrdinalIgnoreCase)) {
        continue
    }
    $stats.MatchedLines++
    $fields = $line.Split(':')
    if ($fields.Count -lt 5) {
        $stats.InvalidField++
        if ($currentByGame.ContainsKey($gameName) -and $currentByGame[$gameName].Valid) {
            $currentByGame[$gameName].Valid = $false
            $currentByGame[$gameName].Reason = 'InvalidField'
        }
        continue
    }
    $type = $fields[4]
    if ($type -notmatch '^[56]\d\d$') {
        [void]$currentByGame.Remove($gameName)
        if ($type -ne '000' -or $fields.Count -lt 6) {
            if ($type -ne '000') { $stats.UnsupportedType++ } else { $stats.InvalidField++ }
            continue
        }
        if (!$groupsByGame.ContainsKey($gameName)) {
            $groupsByGame[$gameName] = [Collections.Generic.List[object]]::new()
        }
        $cur = [pscustomobject]@{ Name = $fields[5].Trim(); Writes = @(); Valid = $true; Reason = '' }
        $groupsByGame[$gameName].Add($cur)
        $currentByGame[$gameName] = $cur
    } elseif (!$currentByGame.ContainsKey($gameName)) {
        $stats.UnsupportedType++
        continue
    } elseif ($type -ne '500') {
        $currentByGame[$gameName].Valid = $false
        $currentByGame[$gameName].Reason = 'MixedGroup'
        continue
    }
    $curEntry = $currentByGame[$gameName]
    if ($fields[1] -notmatch '^[0-9]{1,2}$' -or $fields[2] -notmatch '^[0-9a-fA-F]{1,8}$' -or
        $fields[3] -notmatch '^[0-9a-fA-F]{1,2}$') {
        $curEntry.Valid = $false
        if (!$curEntry.Reason) { $curEntry.Reason = 'InvalidField' }
        continue
    }
    if ($curEntry.Writes.Count -ge 32) {
        $curEntry.Valid = $false
        if (!$curEntry.Reason) { $curEntry.Reason = 'TooManyWrites' }
        continue
    }
    $cpuHex = '{0:X}' -f [int]$fields[1]
    $curEntry.Writes += "$cpuHex`:$($fields[2].ToUpperInvariant()):$($fields[3].ToUpperInvariant())"
}

$folder = New-Item -ItemType Directory -Force -Path $OutputDir
$exportedGames = 0
$exportedCheats = 0
$skippedExisting = 0

foreach ($gameName in ($groupsByGame.Keys | Sort-Object)) {
    $seen = @{}
    $entries = @(foreach ($entry in $groupsByGame[$gameName]) {
        if (!$entry.Valid) {
            if ($entry.Reason -and $stats.Contains($entry.Reason)) { $stats[$entry.Reason]++ }
            continue
        }
        $code = $entry.Writes -join '+'
        if (!$seen.ContainsKey($code)) {
            $seen[$code] = $true
            $entry
        } else {
            $stats.Duplicates++
        }
    })
    if (!$entries.Count) { continue }
    $path = Join-Path $folder.FullName "$gameName.cht"
    if ((Test-Path -LiteralPath $path) -and !$Force) {
        $skippedExisting++
        continue
    }
    $lines = @("cheats = $($entries.Count)")
    for ($i = 0; $i -lt $entries.Count; $i++) {
        $lines += 'cheat{0}_desc = "{1}"' -f $i, $entries[$i].Name.Replace('"', "'")
        $lines += 'cheat{0}_code = "{1}"' -f $i, ($entries[$i].Writes -join '+')
    }
    $fileMode = if ($Force) { [IO.FileMode]::Create } else { [IO.FileMode]::CreateNew }
    $stream = [IO.File]::Open($path, $fileMode)
    try {
        $writer = [IO.StreamWriter]::new($stream, [Text.UTF8Encoding]::new($false))
        try { foreach ($line in $lines) { $writer.WriteLine($line) } }
        finally { $writer.Dispose() }
    } finally { $stream.Dispose() }
    $exportedGames++
    $exportedCheats += $entries.Count
}

$summary = "games=$exportedGames, cheats=$exportedCheats, skippedExisting=$skippedExisting, matched=$($stats.MatchedLines), unsupportedType=$($stats.UnsupportedType), mixedGroup=$($stats.MixedGroup), invalidField=$($stats.InvalidField), tooManyWrites=$($stats.TooManyWrites), duplicates=$($stats.Duplicates)"
if (!$exportedGames -and !$skippedExisting) {
    throw "No supported continuous byte cheats exported ($summary)"
}
Write-Output "Exported $summary -> $($folder.FullName)"
if ($Translate -and $exportedGames -gt 0) {
    $translator = Join-Path $PSScriptRoot '..\build\release\Organizer\LiangJH360-Organizer.exe'
    if (!(Test-Path -LiteralPath $translator)) {
        & (Join-Path $PSScriptRoot 'organizer\build.ps1') | Out-Null
    }
    & $translator --translate-cheats $folder.FullName | Out-Host
    if ($LASTEXITCODE -ne 0) {
        throw "Cheat translation failed with exit code $LASTEXITCODE"
    }
}
