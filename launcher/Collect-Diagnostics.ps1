param([string]$SourceRoot=(Join-Path $env:LOCALAPPDATA 'Fallout3VR'),[string]$DestinationRoot=$PSScriptRoot)
$ErrorActionPreference='Stop'
if(![IO.Directory]::Exists($SourceRoot)){throw "Aucun journal trouve dans $SourceRoot. Lance le mod sur ce PC d'abord."}
$id=[DateTime]::Now.ToString('yyyyMMdd-HHmmss')+'-'+[guid]::NewGuid().ToString('N').Substring(0,6)
$stage=Join-Path $DestinationRoot "Fallout3VR-Diagnostic-$id"
New-Item -ItemType Directory -Path $stage -Force | Out-Null
# Only diagnostic text files. No saves, game assets, dumps or calibration data.
$files=@()
foreach($pattern in @('scene-*.log','launch-*.log','scene-*.log.errors','game-*-render.log','game-*-loader.log','game-*-bootstrap.log')){
 $files+=@(Get-ChildItem -LiteralPath $SourceRoot -Filter $pattern -File | Sort-Object LastWriteTime -Descending | Select-Object -First 3)
}
if(!$files.Count){throw 'Aucun journal de session trouve.'}
foreach($file in $files){Copy-Item -LiteralPath $file.FullName -Destination $stage}
# New launchers record the resolved game directory. Collect rendering evidence,
# not saves, textures or captured meshes. This archive is for private diagnosis.
$gameFolder=$null
foreach($file in ($files | Where-Object Name -like 'launch-*.log')){
 foreach($line in (Get-Content -LiteralPath $file.FullName)){
  if($line -match ' GamePath=(.+)$'){$candidate=$Matches[1].Trim();if([IO.File]::Exists((Join-Path $candidate 'Fallout3.exe'))){$gameFolder=$candidate;break}}
 }
 if($gameFolder){break}
}
if($gameFolder){
 foreach($name in @('Fallout3VR-render.log','Fallout3VR-loader.log','Fallout3VR-bootstrap.log')){
  $source=Join-Path $gameFolder $name;if([IO.File]::Exists($source)){Copy-Item -LiteralPath $source -Destination $stage}
 }
 $captures=@(Get-ChildItem -LiteralPath $gameFolder -Directory -Filter 'Fallout3VR-capture-*' | Sort-Object LastWriteTime -Descending | Select-Object -First 6)
 foreach($capture in $captures){
  $target=Join-Path $stage $capture.Name;New-Item -ItemType Directory -Path $target | Out-Null
  $total=0
  foreach($file in (Get-ChildItem -LiteralPath $capture.FullName -File)){
   if($file.Name -notlike 'Fallout3VR-state-*.bin' -and $file.Name -notlike 'Fallout3VR-shader-*.bin' -and $file.Name -notlike 'Fallout3VR-pixel-*.bin' -and $file.Name -notlike 'Fallout3VR-draw-*.txt'){continue}
   if($file.Length -gt 65536 -or $total+$file.Length -gt 8388608){continue}
   Copy-Item -LiteralPath $file.FullName -Destination $target;$total+=$file.Length
  }
 }
}
$renderer=Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games/Fallout3/RendererInfo.txt'
if([IO.File]::Exists($renderer)){Copy-Item -LiteralPath $renderer -Destination (Join-Path $stage 'RendererInfo.txt')}
if($gameFolder){
 $proxy=Join-Path $gameFolder 'd3d9.dll'
 $proxyInfo=if([IO.File]::Exists($proxy)){'d3d9.dll SHA256='+ (Get-FileHash -LiteralPath $proxy -Algorithm SHA256).Hash}else{'No game-local d3d9.dll found.'}
 $proxyInfo | Set-Content -LiteralPath (Join-Path $stage 'RendererProxy.txt') -Encoding UTF8
}
function Optional-Report($Name,[scriptblock]$Query){
 try { & $Query | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $stage $Name) -Encoding UTF8 }
 catch { Add-Content -LiteralPath (Join-Path $stage 'collection-errors.txt') -Value ($Name+': '+$_.Exception.Message) }
}
Optional-Report 'system.json' {
 $os=Get-CimInstance Win32_OperatingSystem -OperationTimeoutSec 10
 [pscustomobject]@{CollectedUtc=[DateTime]::UtcNow.ToString('o');Windows=$os.Caption;Version=$os.Version;Build=$os.BuildNumber;RamGB=[math]::Round($os.TotalVisibleMemorySize/1MB,1);CPU=@(Get-CimInstance Win32_Processor -OperationTimeoutSec 10 | Select-Object Name,NumberOfCores,NumberOfLogicalProcessors);GPU=@(Get-CimInstance Win32_VideoController -OperationTimeoutSec 10 | Select-Object Name,DriverVersion,DriverDate);ActiveOpenXR=(Get-ItemProperty 'HKLM:\SOFTWARE\Khronos\OpenXR\1' -ErrorAction SilentlyContinue).ActiveRuntime}
}
Optional-Report 'package.json' {
 $settings=Get-Content (Join-Path $PSScriptRoot 'settings.json') -Raw | ConvertFrom-Json
 $lastLaunch=$files | Where-Object Name -like 'launch-*.log' | Sort-Object LastWriteTime -Descending | Select-Object -First 1
 $sessionProfile=$null
 if($lastLaunch){$profileMatch=[regex]::Match((Get-Content -LiteralPath $lastLaunch.FullName -Raw),'Profile=(Normal|HD|UHD) Runtime=');if($profileMatch.Success){$sessionProfile=$profileMatch.Groups[1].Value}}
 [pscustomobject]@{Build='v0.1.0-alpha.6-rc.25';Profile=$sessionProfile;ConfiguredProfile=$settings.Profile;SessionLog=if($lastLaunch){$lastLaunch.Name}else{$null};RuntimePreference=$settings.Runtime;ManifestSHA256=(Get-FileHash (Join-Path $PSScriptRoot 'payload-manifest.json')).Hash;GameDetected=[bool]$gameFolder}
}
Optional-Report 'game-files.json' {
 if($gameFolder){foreach($name in @('Fallout3.exe','d3d9.dll','dinput8.dll','Fallout3VR-Bootstrap.dll','Fallout3VR.dll','openxr_loader.dll')){
  $path=Join-Path $gameFolder $name
  if([IO.File]::Exists($path)){$file=Get-Item -LiteralPath $path;[pscustomobject]@{Name=$name;Size=$file.Length;Version=$file.VersionInfo.FileVersion;SHA256=(Get-FileHash -LiteralPath $path).Hash}}
 }}
}
Optional-Report 'graphics-settings.json' {
 $docs=Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games/Fallout3'
 foreach($name in @('FALLOUT.INI','FalloutPrefs.ini')){
  $path=Join-Path $docs $name
  if([IO.File]::Exists($path)){
   $section=''
   foreach($line in (Get-Content -LiteralPath $path)){
    if($line -match '^\[(.+)\]'){$section=$Matches[1]}
    elseif($section -in @('Display','Water','Grass','LOD','Controls') -and $line -match '^\s*([^;=]+)=(.*)$'){
     $key=$Matches[1].Trim();$value=$Matches[2].Trim()
     if($value -match '^[0-9a-fA-F., +\-]+$'){[pscustomobject]@{File=$name;Section=$section;Key=$key;Value=$value}}
    }
   }
  }
 }
}
Optional-Report 'fallout-crashes.json' {
 $reports=Get-ChildItem -LiteralPath (Join-Path $env:ProgramData 'Microsoft/Windows/WER/ReportArchive') -Directory -Filter '*Fallout3*' -ErrorAction Stop | Sort-Object LastWriteTime -Descending | Select-Object -First 3
 foreach($report in $reports){
  $path=Join-Path $report.FullName 'Report.wer'
  if([IO.File]::Exists($path)){[pscustomobject]@{Time=$report.LastWriteTimeUtc.ToString('o');Fields=@(Get-Content -LiteralPath $path | Where-Object {$_ -match '^(EventType|Sig\[\d+\]\.(Name|Value))='} | Select-Object -First 64 | ForEach-Object {([string]$_).Substring(0,[math]::Min(2048,([string]$_).Length))})}}
 }
}
@'
Please include this information in your message:
Discord nickname:
Headset / connection (Virtual Desktop, Link, etc.):
Location / quest / equipped weapon:
What happened, and what should have happened:
Steps to reproduce:
Does it affect one eye or both? Still visible with one eye closed?
Which F8 capture shows which problem (in capture order):
Installed compatibility patches / other mods:
'@ | Set-Content -LiteralPath (Join-Path $stage 'REPORT-TO-FILL-IN.txt') -Encoding UTF8
@'
Fallout3VR diagnostic bundle
Contains recent scene/launcher logs, RendererInfo and a local d3d9.dll hash when
available, game rendering logs when located, and up to
six F8 vertex/pixel shader and constant/state captures, hardware/driver information, numeric graphics/input
settings, binary hashes and available Fallout crash summaries. No captured meshes,
textures, game binaries, memory dumps or saved games.
Logs can contain local folder names. Nothing is uploaded automatically.
No game settings have been changed. Send this ZIP privately in the development chat.
'@ | Set-Content -LiteralPath (Join-Path $stage 'README.txt') -Encoding UTF8
$zip=$stage+'.zip'
Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip
Write-Host "ZIP a envoyer dans le chat : $zip" -ForegroundColor Green


