$ErrorActionPreference='Stop'
function Read-Json($Path){Get-Content -LiteralPath $Path -Raw | ConvertFrom-Json}
function Write-Json($Path,$Value){
 $temp=$Path+'.tmp'
 $Value | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $temp -Encoding UTF8
 Move-Item -LiteralPath $temp -Destination $Path -Force
}
function Get-Hash($Path){if(![IO.File]::Exists($Path)){return $null}; $stream=[IO.File]::OpenRead($Path); $sha=[Security.Cryptography.SHA256]::Create(); try{[BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','')}finally{$sha.Dispose();$stream.Dispose()}}
function Get-SteamLibraries {
 $roots=[Collections.Generic.List[string]]::new()
 foreach($key in @('HKCU:\Software\Valve\Steam','HKLM:\SOFTWARE\WOW6432Node\Valve\Steam')){
  $entry=Get-ItemProperty -LiteralPath $key -ErrorAction SilentlyContinue
  if($entry.SteamPath){$roots.Add($entry.SteamPath)}
  if($entry.InstallPath){$roots.Add($entry.InstallPath)}
 }
 foreach($steam in @($roots.ToArray())){
  if(![IO.Directory]::Exists($steam)){continue}
  $vdf=Join-Path $steam 'steamapps/libraryfolders.vdf'
  if(Test-Path -LiteralPath $vdf){
   foreach($m in [regex]::Matches((Get-Content -LiteralPath $vdf -Raw),'"path"\s+"([^"]+)"')){$roots.Add($m.Groups[1].Value.Replace('\\','\'))}
  }
 }
 $roots | Where-Object {[IO.Directory]::Exists($_)} | Select-Object -Unique
}
function Find-Game($Configured,$PackageRoot,$Libraries){
 $candidates=@($Configured,$PackageRoot,(Split-Path $PackageRoot -Parent))
 foreach($library in $Libraries){
  if(![IO.Directory]::Exists($library)){continue}
  foreach($id in @('22300','22370')){
   $acf=Join-Path $library "steamapps/appmanifest_$id.acf"
   if(Test-Path -LiteralPath $acf){
    $m=[regex]::Match((Get-Content -LiteralPath $acf -Raw),'"installdir"\s+"([^"]+)"')
    if($m.Success){$candidates+=Join-Path $library ('steamapps/common/'+$m.Groups[1].Value)}
   }
  }
 }
 foreach($candidate in $candidates){
  # .NET existence checks return false for an absent drive; Join-Path can
  # throw before Test-Path runs when PowerShell cannot resolve that drive.
  if(![IO.Directory]::Exists($candidate)){continue}
  if([IO.File]::Exists([IO.Path]::Combine($candidate,'Fallout3.exe'))){return [IO.Path]::GetFullPath($candidate)}
 }
 return $null
}
function Test-Runtime($Manifest){
 if(!$Manifest -or ![IO.File]::Exists($Manifest)){return $false}
 try{
  $library=(Read-Json $Manifest).runtime.library_path
  if(!$library){return $false}
  if(![IO.Path]::IsPathRooted($library)){$library=Join-Path (Split-Path $Manifest -Parent) $library}
  return (Test-Path -LiteralPath $library -PathType Leaf)
 }catch{return $false}
}
function Find-Runtimes($Libraries){
 $found=@()
 $active=(Get-ItemProperty 'HKLM:\SOFTWARE\Khronos\OpenXR\1' -ErrorAction SilentlyContinue).ActiveRuntime
 if((Test-Runtime $active) -and $active -match 'virtualdesktop|steamxr'){
  $found+=[pscustomobject]@{Name=$(if($active -match 'virtualdesktop'){'VirtualDesktop'}else{'SteamVR'});Manifest=$active;Active=$true}
 }
 $vd=Join-Path ([Environment]::GetFolderPath('ProgramFiles')) 'Virtual Desktop Streamer/OpenXR/virtualdesktop-openxr.json'
 if(Test-Runtime $vd){$found+=[pscustomobject]@{Name='VirtualDesktop';Manifest=$vd;Active=$false}}
 foreach($library in $Libraries){
  if(![IO.Directory]::Exists($library)){continue}
  $steam=Join-Path $library 'steamapps/common/SteamVR/steamxr_win64.json'
  if(Test-Runtime $steam){$found+=[pscustomobject]@{Name='SteamVR';Manifest=$steam;Active=$false}}
 }
 $found | Sort-Object -Property @{Expression='Active';Descending=$true} | Group-Object Name | ForEach-Object {$_.Group[0]}
}
function Choose-Runtimes($Found,$Preference,$SteamRunning){
 if($Preference -ne 'Auto'){return @($Found | Where-Object Name -eq $Preference)}
 @($Found | Sort-Object @{Expression={if($_.Name -eq 'SteamVR' -and $SteamRunning){0}elseif($_.Active){1}elseif($_.Name -eq 'VirtualDesktop'){2}else{3}}})
}
function Assert-Game($Game){
 $expected='C3F97C2255FA041A851C17CF372D69AAADD8694E2DC4230BA556001BBFBD2F3E'
 if((Get-Hash (Join-Path $Game 'Fallout3.exe')) -ne $expected){throw 'Unsupported Fallout3.exe. This alpha requires the tested Steam 1.7.0.4 executable. No game files have been patched.'}
}
function Assert-Payload($Root){
 $manifest=Read-Json (Join-Path $Root 'payload-manifest.json')
 foreach($entry in $manifest){
  $path=[IO.Path]::GetFullPath((Join-Path $Root $entry.path))
  if(!$path.StartsWith([IO.Path]::GetFullPath($Root).TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)){throw 'Invalid package path.'}
  if((Get-Hash $path) -ne $entry.sha256){throw "Incomplete or modified package: $($entry.path). Extract the complete ZIP again."}
 }
}
function Start-Transaction($Game,$Payload,$Prefs,$StateRoot,$SessionId,$Profile='HD'){
 $statePath=Join-Path $StateRoot 'pending.json'
 if(Test-Path -LiteralPath $statePath){throw 'Restore the pending session first.'}
 $names=@('dinput8.dll','Fallout3VR-Bootstrap.dll')
 $manifestPath=Join-Path $Game 'Fallout3VR-loader-install.json'
 $installed=if(Test-Path -LiteralPath $manifestPath){Read-Json $manifestPath}else{$null}
 foreach($name in $names){
  $existing=Get-Hash (Join-Path $Game $name)
  if($existing -and (!$installed -or $existing -ne $installed.files.$name)){throw "Another or modified mod owns $name. Nothing was replaced."}
 }
 $backup=Join-Path $StateRoot ('backup-'+$SessionId)
 New-Item -ItemType Directory -Path $backup -Force | Out-Null
 $entries=@()
 foreach($name in $names){
  $old=Get-Hash (Join-Path $Game $name)
  if($old){Copy-Item -LiteralPath (Join-Path $Game $name) -Destination (Join-Path $backup $name)}
  $entries+=[pscustomobject]@{name=$name;before=$old;after=(Get-Hash (Join-Path $Payload $name))}
  if(!$entries[-1].after){throw "Missing payload: $name"}
 }
 # Keep the native 4:3 canvas: a square backbuffer crops Fallout menus. UHD still avoids the MSAA resolve.
 $applied=@{'iSize W'='2048';'iSize H'='1536';'bFull Screen'='0'}
 if($Profile -eq 'UHD'){$applied['iSize W']='2880';$applied['iSize H']='2160';$applied['iMultiSample']='0'}
 $values=@{}
 foreach($key in $applied.Keys){$values[$key]=Get-VrIni $Prefs $key}
 Copy-Item -LiteralPath $Prefs -Destination (Join-Path $backup 'FalloutPrefs.ini')
 $state=[pscustomobject]@{game=$Game;prefs=$Prefs;backup=$backup;files=$entries;display=$values;session=$SessionId;intel=(Get-Hash (Join-Path $Game 'd3d9.dll'));appliedDisplay=$applied}
 Write-Json $statePath $state
 foreach($entry in $entries){Copy-Item -LiteralPath (Join-Path $Payload $entry.name) -Destination (Join-Path $Game $entry.name) -Force;if((Get-Hash (Join-Path $Game $entry.name)) -ne $entry.after){throw 'DLL copy verification failed.'}}
 foreach($key in $state.appliedDisplay.Keys){Set-VrIni $Prefs $key $state.appliedDisplay[$key]}
 if((Get-Hash (Join-Path $Game 'd3d9.dll')) -ne $state.intel){throw 'Graphics patch changed unexpectedly.'}
 return $state
}
function Restore-Transaction($StateRoot){
 $path=Join-Path $StateRoot 'pending.json'
 if(!(Test-Path -LiteralPath $path)){return}
 if(Get-Process -Name Fallout3,Fallout3VR-Scene-Menu -ErrorAction SilentlyContinue){throw 'Close Fallout 3 and the VR scene before recovery.'}
 $state=Read-Json $path
 # Complete preflight: never overwrite a DLL altered outside this session.
 foreach($entry in $state.files){
  $current=Get-Hash (Join-Path $state.game $entry.name)
  if($current -ne $entry.after -and $current -ne $entry.before){throw "Recovery stopped: $($entry.name) was modified. Backup: $($state.backup)"}
  if($entry.before -and (Get-Hash (Join-Path $state.backup $entry.name)) -ne $entry.before){throw 'Recovery backup missing or changed.'}
 }
 foreach($entry in $state.files){
  $target=Join-Path $state.game $entry.name
  if((Get-Hash $target) -eq $entry.before){continue}
  if($entry.before){Copy-Item -LiteralPath (Join-Path $state.backup $entry.name) -Destination $target -Force}
  elseif(Test-Path -LiteralPath $target){Remove-Item -LiteralPath $target}
 }
 foreach($entry in $state.display.PSObject.Properties){
  $current=Get-VrIni $state.prefs $entry.Name
  if($current -eq $state.appliedDisplay.($entry.Name)){Set-VrIni $state.prefs $entry.Name $entry.Value}
 }
 Remove-Item -LiteralPath $path
}
