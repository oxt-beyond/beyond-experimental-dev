# Builds screen_check.cpp with Visual Studio and runs it
param([string] $Out)
New-Item -ItemType Directory -Force $Out | Out-Null
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$here = $PSScriptRoot
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && cd /d `"$Out`" && cl /nologo /EHsc /std:c++17 /O1 /w /I`"$here`" `"$here\screen_check.cpp`" /Fe:screen_check.exe dwrite.lib gdi32.lib user32.lib ole32.lib"
if ($LASTEXITCODE -ne 0) { exit 1 }
& "$Out\screen_check.exe"
exit 0
