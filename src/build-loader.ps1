param([ValidateSet(512,1024,1536,2160)][int]$EyeSize=512,[string]$OutputRoot="")
$ErrorActionPreference='Stop'
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) {throw 'MSVC unavailable'}
if(!$OutputRoot){$OutputRoot=Split-Path $PSScriptRoot -Parent}
$output=Join-Path $OutputRoot 'loader'
$minhook=Join-Path (Split-Path $PSScriptRoot -Parent) 'third_party\minhook'
New-Item -ItemType Directory -Force -Path $output | Out-Null
$script = @"
@echo off
call "$vs\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT /LD "$PSScriptRoot\loader.cpp" /Fo"$output\loader.obj" /Fe"$output\dinput8.dll" /link /DEF:"$PSScriptRoot\loader.def"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /O2 /MT /c /I"$minhook\include" "$minhook\src\buffer.c" "$minhook\src\hook.c" "$minhook\src\trampoline.c" "$minhook\src\hde\hde32.c" /Fo"$output\\"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT /LD /I"$minhook\include" "$PSScriptRoot\bootstrap.cpp" "$PSScriptRoot\render-trace.cpp" /Fo"$output\\" /Fe"$output\Fallout3VR-Bootstrap.dll" /link /DEF:"$PSScriptRoot\bootstrap.def" "$output\buffer.obj" "$output\hook.obj" "$output\trampoline.obj" "$output\hde32.obj" user32.lib bcrypt.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-loader.cpp" /Fo"$output\test-loader.obj" /Fe"$output\test-loader.exe" /link dxguid.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-render.cpp" /Fo"$output\test-render.obj" /Fe"$output\test-render.exe" /link d3d9.lib dxguid.lib user32.lib bcrypt.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT /I"$minhook\include" "$PSScriptRoot\test-hooks.cpp" /Fo"$output\test-hooks.obj" /Fe"$output\test-hooks.exe" /link /OPT:NOICF "$output\buffer.obj" "$output\hook.obj" "$output\trampoline.obj" "$output\hde32.obj" user32.lib bcrypt.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-camera.cpp" /Fo"$output\test-camera.obj" /Fe"$output\test-camera.exe" /link bcrypt.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\disassemble.cpp" /Fo"$output\disassemble.obj" /Fe"$output\disassemble.exe" /link d3dcompiler.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-draw-camera.cpp" /Fo"$output\test-draw-camera.obj" /Fe"$output\test-draw-camera.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-head.cpp" /Fo"$output\test-head.obj" /Fe"$output\test-head.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-prepared-camera.cpp" /Fo"$output\test-prepared-camera.obj" /Fe"$output\test-prepared-camera.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-shader-cache.cpp" /Fo"$output\test-shader-cache.obj" /Fe"$output\test-shader-cache.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\benchmark-render-camera.cpp" /Fo"$output\benchmark-render-camera.obj" /Fe"$output\benchmark-render-camera.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-swing.cpp" /Fo"$output\test-swing.obj" /Fe"$output\test-swing.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\benchmark-camera.cpp" /Fo"$output\benchmark-camera.obj" /Fe"$output\benchmark-camera.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-resolution.cpp" /Fo"$output\test-resolution.obj" /Fe"$output\test-resolution.exe" /link d3d9.lib d3d11.lib user32.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-deferred-capture.cpp" /Fo"$output\test-deferred-capture.obj" /Fe"$output\test-deferred-capture.exe" /link d3d9.lib user32.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-capture.cpp" /Fo"$output\test-capture.obj" /Fe"$output\test-capture.exe" /link d3d9.lib user32.lib
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\benchmark-transport.cpp" /Fo"$output\benchmark-transport.obj" /Fe"$output\benchmark-transport.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-controller-keys.cpp" /Fo"$output\test-controller-keys.obj" /Fe"$output\test-controller-keys.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-water.cpp" /Fo"$output\test-water.obj" /Fe"$output\test-water.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-left-hand.cpp" /Fo"$output\test-left-hand.obj" /Fe"$output\test-left-hand.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-pipboy.cpp" /Fo"$output\test-pipboy.obj" /Fe"$output\test-pipboy.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-left-assembly.cpp" /Fo"$output\test-left-assembly.obj" /Fe"$output\test-left-assembly.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-captured-shaders.cpp" /Fo"$output\test-captured-shaders.obj" /Fe"$output\test-captured-shaders.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-stereo.cpp" /Fo"$output\test-stereo.obj" /Fe"$output\test-stereo.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-shot-ray.cpp" /Fo"$output\test-shot-ray.obj" /Fe"$output\test-shot-ray.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-shader-mvp.cpp" /Fo"$output\test-shader-mvp.obj" /Fe"$output\test-shader-mvp.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-pistol.cpp" /Fo"$output\test-pistol.obj" /Fe"$output\test-pistol.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-input-release.cpp" /Fo"$output\test-input-release.obj" /Fe"$output\test-input-release.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-aim.cpp" /Fo"$output\test-aim.obj" /Fe"$output\test-aim.exe"
if errorlevel 1 exit /b 1
cl /nologo /DVR_EYE_SIZE=$EyeSize /W4 /WX /EHsc /std:c++17 /O2 /MT "$PSScriptRoot\test-reticle.cpp" /Fo"$output\test-reticle.obj" /Fe"$output\test-reticle.exe"
"@
$cmdFile=Join-Path $output 'compile.cmd'
Set-Content -LiteralPath $cmdFile -Value $script -Encoding ascii
& $env:ComSpec /d /c $cmdFile
if($LASTEXITCODE) {throw 'Loader compilation failed'}




