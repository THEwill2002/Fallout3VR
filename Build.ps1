param(
 [string]$SdkRoot=(Join-Path $PSScriptRoot 'third_party\openxr'),
 [ValidateSet('Normal','HD','UHD')][string[]]$Profiles=@('Normal','HD','UHD')
)
$ErrorActionPreference='Stop'
$SdkRoot=(Resolve-Path -LiteralPath $SdkRoot).Path
foreach($rel in @('include\openxr\openxr.h','Win32\lib\openxr_loader.lib','x64\lib\openxr_loader.lib','Win32\bin\openxr_loader.dll','x64\bin\openxr_loader.dll')){
 if(!(Test-Path -LiteralPath (Join-Path $SdkRoot $rel))){throw "Missing OpenXR SDK file: $rel"}
}
$dist=Join-Path $PSScriptRoot 'dist\Fallout3VR-Alpha'
New-Item -ItemType Directory -Force -Path $dist | Out-Null
Copy-Item -Path (Join-Path $PSScriptRoot 'launcher\*') -Destination $dist -Recurse -Force
foreach($profile in $Profiles){
 $eye=@{Normal=512;HD=1024;UHD=2160}[$profile]
 $out=Join-Path $PSScriptRoot "build\$profile"
 & (Join-Path $PSScriptRoot 'src\build-loader.ps1') -EyeSize $eye -OutputRoot $out
 & (Join-Path $PSScriptRoot 'src\build.ps1') -EyeSize $eye -OutputRoot $out -SdkRoot $SdkRoot
 foreach($part in @('loader','scene')){New-Item -ItemType Directory -Force -Path (Join-Path $dist "payload\$profile\$part") | Out-Null}
 foreach($name in @('dinput8.dll','Fallout3VR-Bootstrap.dll')){Copy-Item -LiteralPath (Join-Path $out "loader\$name") -Destination (Join-Path $dist "payload\$profile\loader") -Force}
 foreach($name in @('Fallout3VR-Scene-Menu.exe','openxr_loader.dll')){Copy-Item -LiteralPath (Join-Path $out "x64\$name") -Destination (Join-Path $dist "payload\$profile\scene") -Force}
 foreach($test in @('hooks','draw-camera','head','swing','controller-keys','stereo','aim','input-release')){
  & (Join-Path $out "loader\test-$test.exe")
  if($LASTEXITCODE -ne 0){throw "Test failed: $profile / $test"}
 }
}
$vs=& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$vs){throw 'Visual Studio C++ tools missing'}
$build=Join-Path $PSScriptRoot 'build'
$cmd=Join-Path $build 'launcher.cmd'
@"
@echo off
call "$vs\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /W4 /WX /O2 /MT /EHsc "$PSScriptRoot\src\alpha-launcher.cpp" /Fo"$build\alpha-launcher.obj" /Fe"$dist\THEwill_Fallout3_VR.exe" /link /SUBSYSTEM:WINDOWS user32.lib shell32.lib
"@ | Set-Content -LiteralPath $cmd -Encoding ascii
& $env:ComSpec /d /c $cmd
if($LASTEXITCODE -ne 0){throw 'Launcher build failed'}
$manifest=@(Get-ChildItem -LiteralPath $dist -Recurse -File | Where-Object {$_.Name -ne 'payload-manifest.json'} | Sort-Object FullName | ForEach-Object {
 [pscustomobject]@{path=$_.FullName.Substring($dist.Length+1).Replace('\','/');sha256=(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash}
})
ConvertTo-Json -InputObject $manifest -Depth 5 | Set-Content -LiteralPath (Join-Path $dist 'payload-manifest.json') -Encoding UTF8
Write-Host "Build and unit checks complete: $dist"
Write-Host 'Use all three profiles for a distributable package. A partial build is for development only.'

