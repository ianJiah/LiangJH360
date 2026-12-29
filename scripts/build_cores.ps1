param(
    [ValidateSet('Win32','Xbox 360','Both')][string]$Platform='Both',
    [string[]]$Core,
    [switch]$Rebuild,
    [switch]$LibrariesOnly,
    [switch]$SkipBuild,
    [switch]$Deploy
)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\core_manifest.ps1"
$root = Split-Path -Parent $PSScriptRoot
$lib = "$root\third_party\libretro"
$ms = $env:MSBUILD
if (!$ms -and !$SkipBuild) {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $ms = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\Current\Bin\MSBuild.exe' | Select-Object -First 1
    }
    if (!$ms) { $ms = (Get-Command MSBuild.exe -ErrorAction Stop).Source }
}
$jobs = @(Get-LiangJHCore | Where-Object { !$Core -or $_.Key -in $Core })
if (!$jobs.Count -or ($Core -and $jobs.Count -ne $Core.Count)) { throw 'Invalid core selection' }
function Invoke-LiangBuild([string]$Project,[string]$Config='Release',[string]$Solution) {
    $opts = @('/m','/nologo','/v:q','/p:DeployOnBuild=false',"/p:Configuration=$Config","/p:Platform=$plat")
    if ($Solution) { $opts += "/p:SolutionDir=$lib\$Solution/" }
    if ($Rebuild) { $opts += '/t:Rebuild' }
    Write-Host "[$plat] $Project $Config"
    & $ms $Project @opts
    if ($LASTEXITCODE) { throw "Build failed: $Project $Config $plat" }
}
$targets = if ($Platform -eq 'Both') { 'Win32','Xbox 360' } else { $Platform }
foreach ($plat in $targets) {
    $xbox = $plat -eq 'Xbox 360'
    if (!$SkipBuild) {
        $shared = "$root\third_party\libs"
        Invoke-LiangBuild "$shared\zlib\zlib.vcxproj"
        Invoke-LiangBuild "$shared\minizip\minizip.vcxproj"
        Invoke-LiangBuild "$shared\wolfssl\IDE\XBOX360\wolfssl.vcxproj"
        Invoke-LiangBuild "$shared\curl\projects\Windows\VC10\lib\libcurl.vcxproj"
        if ($xbox) {
            Invoke-LiangBuild "$shared\libSDLx360\libSDLx360.vcxproj"
            Invoke-LiangBuild "$shared\SDL_ttf360\SDL_ttf360.vcxproj"
            Invoke-LiangBuild "$shared\SDL_image-1.2.12\libjpeg\jpeg.vcxproj"
            Invoke-LiangBuild "$shared\SDL_image-1.2.12\lpng1513\projects\vstudio\libpng\libpng.vcxproj"
            Invoke-LiangBuild "$shared\SDL_image-1.2.12\VisualC\SDL_image.vcxproj"
        }
        foreach ($job in $jobs) {
            if ($job.Key -eq 'psx') { Invoke-LiangBuild "$lib\pcsxr-360\360\Xdk\cdrom\cdrom.vcxproj" Release $job.Solution }
            Invoke-LiangBuild "$lib\$($job.Project)" Release $job.Solution
        }
        if (!$LibrariesOnly) {
            Invoke-LiangBuild "$root\src\frontend\LiangJH360.vcxproj"
            foreach ($job in $jobs) { Invoke-LiangBuild "$root\src\salvia\Salvia.vcxproj" $job.Configuration }
        }
    }
    if ($Deploy -and !$LibrariesOnly) {
        $base = "$root\build\bin\$plat"
        $dest = "$root\build\bin\$($plat.Replace(' ',''))\Release"
        New-Item -ItemType Directory -Force $dest | Out-Null
        $ext = if ($xbox) { 'xex' } else { 'exe' }
        if ($xbox) { Copy-Item -LiteralPath "$base\Release\default.xex" -Destination $dest }
        foreach ($job in $jobs) {
            $file = Get-Item -LiteralPath "$base\$($job.Configuration)\core_$($job.Key).$ext"
            if ($file.DirectoryName -ne $dest) { Copy-Item -LiteralPath $file.FullName -Destination $dest }
        }
    }
}
