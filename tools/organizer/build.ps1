param([switch]$Preview)
$ErrorActionPreference='Stop'
$dir=Join-Path $PSScriptRoot '..\..\build\release\Organizer'
if($Preview){$dir+='-Preview'}
[IO.Directory]::CreateDirectory($dir) | Out-Null
$exe=Join-Path $dir 'LiangJH360-Organizer.exe'
$srcMain=Join-Path $PSScriptRoot 'Organizer.cs'
$srcTrans=Join-Path $PSScriptRoot 'CheatTranslator.cs'
$dict=Join-Path $PSScriptRoot 'cheat_zh_dict.txt'
& "$env:WINDIR\Microsoft.NET\Framework\v4.0.30319\csc.exe" /nologo /codepage:65001 /target:winexe /optimize+ "/out:$exe" "/resource:$dict,cheat_zh_dict.txt" /r:System.Drawing.dll /r:System.Windows.Forms.dll $srcMain $srcTrans
if($LASTEXITCODE){throw 'Build failed'}
Write-Output $exe
Copy-Item $dict (Join-Path $dir 'cheat_zh_dict.txt') -Force
Copy-Item (Join-Path $PSScriptRoot 'README.md') (Join-Path $dir 'README.txt') -Force
Compress-Archive -Path "$dir\*" -DestinationPath "$dir.zip" -Force
