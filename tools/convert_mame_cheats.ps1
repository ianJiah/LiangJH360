param(
    [Parameter(Mandatory=$true)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Game,
    [string]$Database = "$PSScriptRoot\..\third_party\libretro\mame-2003-plus\metadata\cheat.dat",
    [string]$OutputDir = "$PSScriptRoot\..\build\cheats\core_mame",
    [switch]$Force
)
$ErrorActionPreference = 'Stop'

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

# Old MAME type 000 freezes one byte. 500 extends the preceding group.
# Never approximate conditions, timers, ROM patches or mixed linked groups.
$groups = [Collections.Generic.List[object]]::new()
$current = $null
$prefix = $Game + ':'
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
    if (!$line.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) { continue }
    $stats.MatchedLines++
    $fields = $line.Split(':')
    if ($fields.Count -lt 5) {
        $stats.InvalidField++
        if ($current -and $current.Valid) {
            $current.Valid = $false
            $current.Reason = 'InvalidField'
        }
        continue
    }
    $type = $fields[4]
    if ($type -notmatch '^[56]\d\d$') {
        $current = $null
        if ($type -ne '000' -or $fields.Count -lt 6) {
            if ($type -ne '000') { $stats.UnsupportedType++ } else { $stats.InvalidField++ }
            continue
        }
        $current = [pscustomobject]@{ Name = $fields[5].Trim(); Writes = @(); Valid = $true; Reason = '' }
        $groups.Add($current)
    } elseif (!$current) {
        $stats.UnsupportedType++
        continue
    } elseif ($type -ne '500') {
        $current.Valid = $false
        $current.Reason = 'MixedGroup'
        continue
    }
    # Support multi-digit decimal CPU numbers and convert to hex for byte_cheats.h.
    if ($fields[1] -notmatch '^[0-9]{1,2}$' -or $fields[2] -notmatch '^[0-9a-fA-F]{1,8}$' -or
        $fields[3] -notmatch '^[0-9a-fA-F]{1,2}$') {
        $current.Valid = $false
        if (!$current.Reason) { $current.Reason = 'InvalidField' }
        continue
    }
    if ($current.Writes.Count -ge 32) {
        $current.Valid = $false
        if (!$current.Reason) { $current.Reason = 'TooManyWrites' }
        continue
    }
    $cpuHex = '{0:X}' -f [int]$fields[1]
    $current.Writes += "$cpuHex`:$($fields[2].ToUpperInvariant()):$($fields[3].ToUpperInvariant())"
}
$seen = @{}
$entries = @(foreach ($entry in $groups) {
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
$summary = "matched=$($stats.MatchedLines), exported=$($entries.Count), unsupportedType=$($stats.UnsupportedType), mixedGroup=$($stats.MixedGroup), invalidField=$($stats.InvalidField), tooManyWrites=$($stats.TooManyWrites), duplicates=$($stats.Duplicates)"
if (!$entries.Count) {
    throw "No supported continuous byte cheats for $Game ($summary)"
}
$lines = @("cheats = $($entries.Count)")
for ($i = 0; $i -lt $entries.Count; $i++) {
    $lines += 'cheat{0}_desc = "{1}"' -f $i, $entries[$i].Name.Replace('"', "'")
    $lines += 'cheat{0}_code = "{1}"' -f $i, ($entries[$i].Writes -join '+')
}
$folder = New-Item -ItemType Directory -Force -Path $OutputDir
$path = Join-Path $folder.FullName "$Game.cht"
$fileMode = if ($Force) { [IO.FileMode]::Create } else { [IO.FileMode]::CreateNew }
$stream = [IO.File]::Open($path, $fileMode)
try {
    $writer = [IO.StreamWriter]::new($stream, [Text.UTF8Encoding]::new($false))
    try { foreach ($line in $lines) { $writer.WriteLine($line) } }
    finally { $writer.Dispose() }
} finally { $stream.Dispose() }
Write-Output "$($entries.Count) cheats -> $path ($summary)"
