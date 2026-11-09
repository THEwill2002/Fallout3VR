param([string]$SdkRoot = (Join-Path (Split-Path $PSScriptRoot -Parent) 'third_party\openxr'),[ValidateSet(512,1024,1536,2160)][int]$EyeSize=512,[string]$OutputRoot='')
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'C++ build tools not found.' }
$package = if($OutputRoot){$OutputRoot}else{Split-Path $PSScriptRoot -Parent}
foreach ($arch in @('x86','x64')) {
    $sdkArch = if ($arch -eq 'x86') { 'Win32' } else { 'x64' }
    $output = Join-Path $package $arch
    New-Item -ItemType Directory -Force -Path $output | Out-Null
    $cmdPath = Join-Path $output 'compile.cmd'
    $commands = @"
@echo off
call "$vs\VC\Auxiliary\Build\vcvarsall.bat" $arch >nul
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /EHsc /std:c++17 /O2 /MT /I"$SdkRoot\include" "$PSScriptRoot\probe.cpp" /Fo"$output\probe.obj" /Fe"$output\Fallout3VR-Diagnostic.exe" /link /LIBPATH:"$SdkRoot\$sdkArch\lib" openxr_loader.lib d3d11.lib dxgi.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /EHsc /std:c++17 /O2 /MT /DVR_SCENE /I"$SdkRoot\include" "$PSScriptRoot\probe.cpp" "$PSScriptRoot\scene.cpp" /Fo"$output\\" /Fe"$output\Fallout3VR-Scene-Menu.exe" /link /LIBPATH:"$SdkRoot\$sdkArch\lib" openxr_loader.lib d3d11.lib dxgi.lib d3dcompiler.lib user32.lib
"@
    Set-Content -LiteralPath $cmdPath -Value $commands -Encoding ascii
    & $env:ComSpec /d /c $cmdPath
    if ($LASTEXITCODE -ne 0) { throw "Build failed: $arch" }
    Copy-Item -LiteralPath "$SdkRoot\$sdkArch\bin\openxr_loader.dll" -Destination $output
}

