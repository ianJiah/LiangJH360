param(
    [Parameter(Mandatory=$true)][ValidatePattern('^[A-Za-z0-9_-]+$')][string]$Game,
    [string]$Database = "$PSScriptRoot\..\third_party\libretro\mame-2003-plus\metadata\cheat.dat",
    [string]$OutputDir = "$PSScriptRoot\..\build\cheats\core_mame"
)
$ErrorActionPreference = 'Stop'
# Old MAME type 000 freezes one byte. 500 extends the preceding group.
# Never approximate conditions, timers, ROM patches or mixed linked groups.
$groups = [Collections.Generic.List[object]]::new()
$current = $null
$prefix = $Game + ':'
foreach ($line in [IO.File]::ReadLines((Get-Item -LiteralPath $Database).FullName)) {
    if (!$line.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) { continue }
    $fields = $line.Split(':')
    if ($fields.Count -lt 5) {
        if ($current) { $current.Valid = $false }
        continue
    }
    $type = $fields[4]
    if ($type -notmatch '^[56]\d\d$') {
        $current = $null
        if ($type -ne '000' -or $fields.Count -lt 6) { continue }
        $current = [pscustomobject]@{ Name = $fields[5].Trim(); Writes = @(); Valid = $true }
        $groups.Add($current)
    } elseif (!$current) {
        continue
    } elseif ($type -ne '500') {
        $current.Valid = $false
    }
    if ($fields[1] -notmatch '^[0-9]$' -or $fields[2] -notmatch '^[0-9a-f]{1,8}$' -or
        $fields[3] -notmatch '^[0-9a-f]{1,2}$' -or $current.Writes.Count -ge 32) {
        $current.Valid = $false
        continue
    }
    $current.Writes += $fields[1..3] -join ':'
}
$seen = @{}
$entries = @(foreach ($entry in $groups) {
    if (!$entry.Valid) { continue }
    $code = $entry.Writes -join '+'
    if (!$seen.ContainsKey($code)) {
        $seen[$code] = $true
        $entry
    }
})
if (!$entries.Count) { throw "No supported continuous byte cheats for $Game" }
$lines = @("cheats = $($entries.Count)")
for ($i = 0; $i -lt $entries.Count; $i++) {
    $lines += 'cheat{0}_desc = "{1}"' -f $i, $entries[$i].Name.Replace('"', "'")
    $lines += 'cheat{0}_code = "{1}"' -f $i, ($entries[$i].Writes -join '+')
}
$folder = New-Item -ItemType Directory -Force -Path $OutputDir
$path = Join-Path $folder.FullName "$Game.cht"
$stream = [IO.File]::Open($path, [IO.FileMode]::CreateNew)
try {
    $writer = [IO.StreamWriter]::new($stream, [Text.UTF8Encoding]::new($false))
    try { foreach ($line in $lines) { $writer.WriteLine($line) } }
    finally { $writer.Dispose() }
} finally { $stream.Dispose() }
Write-Output "$($entries.Count) cheats -> $path"
