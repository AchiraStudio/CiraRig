# Builds and runs the engine-independent solver tests with the Visual Studio compiler.
$ErrorActionPreference = 'Stop'

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw 'Visual Studio with the C++ tools was not found.' }
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'

$out = Join-Path $env:TEMP 'CiraRigTests'
New-Item -ItemType Directory -Force $out | Out-Null

$source = Join-Path $PSScriptRoot 'CoreTests.cpp'
$include = Join-Path $PSScriptRoot '..\Source\CiraRig\Public'
$exe = Join-Path $out 'CoreTests.exe'

cmd /c "`"$vcvars`" >nul && cl /nologo /std:c++20 /EHsc /W4 /WX /I `"$include`" /Fo`"$out\\`" /Fe`"$exe`" `"$source`""
if ($LASTEXITCODE -ne 0) { throw 'Compile failed.' }

& $exe
exit $LASTEXITCODE
