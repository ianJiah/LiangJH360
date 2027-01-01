# Preserve category order. SystemKey is a separate, stable C++ enum.
function Get-LiangJHPlatform {
    $platforms = @()
    $cores = @{}
    $names = @{}
    $source = "$PSScriptRoot\..\include\liangjh\platforms.inc"
    foreach ($line in Get-Content -LiteralPath $source -Encoding UTF8) {
        if ($line -match '^LJ_PLATFORM\((\w+),\s*"(\w+)",\s*"core_(\w+)",\s*"(\|[^"]+\|)"') {
            $name = $Matches[2]
            if (-not [regex]::IsMatch($Matches[4], '^(\|\.[a-z0-9]+)+\|$')) { throw "Invalid extension list: $line" }
            if ($names.ContainsKey($name)) { throw "Duplicate platform $name" }
            $names[$name] = $true
            $platforms += [pscustomobject]@{
                Category = $platforms.Count
                System = $Matches[1]
                Name = $name
                Key = $Matches[3]
                Extensions = $Matches[4].Trim('|').Split('|')
            }
        } elseif ($line -match '^LJ_CORE\((\w+),\s*(\w+),\s*"([^"]+)",\s*"([^"]+)"\)') {
            $key = $Matches[1]
            if ($cores.ContainsKey($key)) { throw "Duplicate core $key" }
            $cores[$key] = [pscustomobject]@{ Key=$key; Configuration=$Matches[2]; Project=$Matches[3]; Solution=$Matches[4] }
        } elseif ($line -match '^LJ_') { throw "Malformed entry: $line" }
    }
    if ($cores.Count -ne 11 -or $platforms.Count -ne 19 -or
        @($platforms.Key | Select-Object -Unique).Count -ne $cores.Count) { throw 'Incomplete platform table' }
    foreach ($platform in $platforms) {
        if (!$cores.ContainsKey($platform.Key)) { throw "Unknown core $($platform.Key)" }
        $platform | Add-Member -NotePropertyName Core -NotePropertyValue $cores[$platform.Key]
    }
    $platforms
}

function Get-LiangJHCore {
    $table = Get-LiangJHPlatform
    foreach ($key in ($table.Key | Select-Object -Unique)) {
        ($table | Where-Object { $_.Key -eq $key } | Select-Object -First 1).Core
    }
}
