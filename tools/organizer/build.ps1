param([switch]$Preview)
$ErrorActionPreference='Stop'
$dir=Join-Path $PSScriptRoot '..\..\build\release\Organizer'
if($Preview){$dir+='-Preview'}
[IO.Directory]::CreateDirectory($dir) | Out-Null
$exe=Join-Path $dir 'LiangJH360-Organizer.exe'
& "$env:WINDIR\Microsoft.NET\Framework\v4.0.30319\csc.exe" /nologo /codepage:65001 /target:winexe /optimize+ "/out:$exe" /r:System.Drawing.dll /r:System.Windows.Forms.dll (Join-Path $PSScriptRoot 'Organizer.cs')
if($LASTEXITCODE){throw 'Build failed'}
Write-Output $exe
Copy-Item (Join-Path $PSScriptRoot 'README.md') (Join-Path $dir 'README.txt') -Force
Compress-Archive -Path "$dir\*" -DestinationPath "$dir.zip" -Force
