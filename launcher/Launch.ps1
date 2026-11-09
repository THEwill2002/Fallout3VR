param([switch]$CheckOnly,[switch]$RecoverOnly,[string]$StateRoot,[ValidateSet('Normal','HD','UHD')][string]$Profile)
$ErrorActionPreference='Stop'
. (Join-Path $PSScriptRoot 'Launcher.Core.ps1')
. (Join-Path $PSScriptRoot 'Profile.Ini.ps1')
. (Join-Path $PSScriptRoot 'Session.Logs.ps1')
if(!$StateRoot){$StateRoot=Join-Path $env:LOCALAPPDATA 'Fallout3VR'}
New-Item -ItemType Directory -Path $StateRoot -Force | Out-Null
$mutex=[Threading.Mutex]::new($false,'Local\Fallout3VR.Alpha.Launcher')
$locked=$false;$scene=$null;$gameProcess=$null;$form=$null;$failure=$null
$session=[guid]::NewGuid().ToString('N')
$launchLog=Join-Path $StateRoot ("launch-$session.log")
function Journal($Text){Add-Content -LiteralPath $launchLog -Value ("{0:o} {1}" -f [DateTime]::UtcNow,$Text) -Encoding UTF8}
$previousRuntime=$env:XR_RUNTIME_JSON;$previousAuto=$env:FALLOUT3VR_AUTO_START
function Status($Text){
 Write-Output $Text
 if($script:form){$script:label.Text=$Text;[Windows.Forms.Application]::DoEvents();if($script:form.IsDisposed){throw 'Launch cancelled.'}}
}
try{
 try{$locked=$mutex.WaitOne(0)}catch [Threading.AbandonedMutexException]{$locked=$true}
 if(!$locked){throw 'Fallout3VR is already running.'}
 Journal 'Launcher entered; alpha.6-rc.25 input release, pistol alignment, Pip-Boy passes and UHD readback; scene 0.78 hook 0.98'
 $configPath=Join-Path $PSScriptRoot 'settings.json'
 $config=Read-Json $configPath
 if($Profile){$config.Profile=$Profile}
 Journal "Profile=$($config.Profile) Runtime=$($config.Runtime)"
 if($config.Profile -notin @('Normal','HD','UHD') -or $config.Runtime -notin @('Auto','SteamVR','VirtualDesktop')){throw 'Invalid settings.json: check Profile and Runtime.'}
 $eyePixels=@{Normal=512;HD=1024;UHD=2160}[$config.Profile]
 Journal "RenderProfile=$($config.Profile) EyeTransport=$($eyePixels)x$($eyePixels) NativeCanvas=$(if($config.Profile -eq 'UHD'){'2880x2160'}else{'2048x1536'}) GameMSAA=$(if($config.Profile -eq 'UHD'){'0 (temporary)'}else{'existing preference'})"
 $libraries=@(Get-SteamLibraries)
 $game=Find-Game $config.GamePath $PSScriptRoot $libraries
 if(!$game -and !$CheckOnly -and !$RecoverOnly){
  Add-Type -AssemblyName System.Windows.Forms
  $dialog=[Windows.Forms.FolderBrowserDialog]::new();$dialog.Description='Select your Fallout 3 folder (containing Fallout3.exe)'
  if($dialog.ShowDialog() -ne 'OK'){throw 'No game selected.'}
  $game=Find-Game $dialog.SelectedPath $PSScriptRoot @();$dialog.Dispose()
  if(!$game){throw 'Fallout3.exe not found in that folder.'}
  $config.GamePath=$game;Write-Json $configPath $config
 }
 if($RecoverOnly){Restore-Transaction $StateRoot;Write-Output 'Recovery complete.';return}
 if(!$game){throw 'Fallout 3 was not detected. Set GamePath in settings.json.'}
 Journal "GamePath=$game"
 Assert-Game $game
 Assert-Payload $PSScriptRoot
 $runtimes=@(Choose-Runtimes @(Find-Runtimes $libraries) $config.Runtime ([bool](Get-Process vrserver -ErrorAction SilentlyContinue)))
 if(!$runtimes.Count){throw 'No supported OpenXR runtime found. Install Virtual Desktop Streamer or SteamVR, connect the headset, then retry.'}
 $prefs=Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'My Games/Fallout3/FalloutPrefs.ini'
 if(!(Test-Path -LiteralPath $prefs)){throw 'Run Fallout 3 normally once to create FalloutPrefs.ini, then close it.'}
 if($CheckOnly){[pscustomobject]@{Game=$game;Profile=$config.Profile;Runtimes=@($runtimes.Name);Prefs=$prefs;Package='verified'}|ConvertTo-Json;return}
 if(Get-Process Fallout3,Fallout3VR-Scene-Menu -ErrorAction SilentlyContinue){throw 'Close Fallout 3 and any previous VR scene first.'}
 Restore-Transaction $StateRoot
 Add-Type -AssemblyName System.Windows.Forms
 $form=[Windows.Forms.Form]::new();$form.Text='THEwill Fallout 3 VR - Alpha';$form.Width=520;$form.Height=180;$form.StartPosition='CenterScreen'
 $label=[Windows.Forms.Label]::new();$label.Dock='Fill';$label.Padding=[Windows.Forms.Padding]::new(18);$form.Controls.Add($label);$form.Show()
 $scenePath=Join-Path $PSScriptRoot "payload/$($config.Profile)/scene/Fallout3VR-Scene-Menu.exe"
 $ready=$false
 foreach($runtime in $runtimes){
  Status "Connecting to $($runtime.Name) — $($config.Profile), $eyePixels px/eye... Put on the headset and wake both controllers."
  if($runtime.Name -eq 'SteamVR' -and !(Get-Process vrserver -ErrorAction SilentlyContinue)){
   $monitor=Join-Path (Split-Path $runtime.Manifest -Parent) 'bin/win64/vrmonitor.exe'
   if(Test-Path -LiteralPath $monitor){Start-Process -FilePath $monitor -WindowStyle Hidden | Out-Null}
  }
  $env:XR_RUNTIME_JSON=$runtime.Manifest
  $log=Join-Path $StateRoot ("scene-$session-$($runtime.Name).log")
  $scene=Start-Process -FilePath $scenePath -WorkingDirectory (Split-Path $scenePath -Parent) -WindowStyle Hidden -RedirectStandardOutput $log -RedirectStandardError ($log+'.errors') -PassThru
  Journal "Scene started PID=$($scene.Id) Runtime=$($runtime.Name) Log=$log"
  $deadline=[DateTime]::UtcNow.AddSeconds(45)
  while(!$scene.HasExited -and [DateTime]::UtcNow -lt $deadline){
   [Windows.Forms.Application]::DoEvents();if($form.IsDisposed){throw 'Launch cancelled.'}
   if((Test-Path -LiteralPath $log) -and (Select-String -LiteralPath $log -Pattern '^Frame \d+: left eye' -Quiet)){$ready=$true;break}
   Start-Sleep -Milliseconds 150;$scene.Refresh()
  }
  if($ready){break}
  if(!$scene.HasExited){$scene.Kill();$scene.WaitForExit()}
  $scene.Dispose();$scene=$null
 }
 if(!$ready){throw "Headset not ready with the detected runtimes. Connect it in Virtual Desktop or SteamVR, then retry. Logs: $StateRoot"}
 Status 'Preparing the game. Existing files and display settings are backed up...'
 $payload=Join-Path $PSScriptRoot "payload/$($config.Profile)/loader"
 $null=Start-Transaction $game $payload $prefs $StateRoot $session $config.Profile
 Status 'Starting Fallout 3 directly in VR...'
 $env:FALLOUT3VR_AUTO_START='1'
 $gameStartedUtc=[DateTime]::UtcNow
 $gameProcess=Start-Process -FilePath (Join-Path $game 'Fallout3.exe') -WorkingDirectory $game -PassThru
 Journal "Game started PID=$($gameProcess.Id)"
 $form.Hide()
 $telemetryAt=[DateTime]::MinValue
 while(!$gameProcess.HasExited){
  Start-Sleep -Milliseconds 500;$gameProcess.Refresh()
  if(!$gameProcess.HasExited -and [DateTime]::UtcNow -ge $telemetryAt){
   $telemetryAt=[DateTime]::UtcNow.AddSeconds(5)
   try {
   Journal ("Game memory PrivateMB={0:F1} VirtualMB={1:F1} WorkingMB={2:F1} Responding={3}" -f ($gameProcess.PrivateMemorySize64/1MB),($gameProcess.VirtualMemorySize64/1MB),($gameProcess.WorkingSet64/1MB),$gameProcess.Responding)
   } catch { Journal ("Memory sample unavailable: "+$_.Exception.Message) }
  }
 }
 $gameProcess.WaitForExit()
 Journal "Game exited PID=$($gameProcess.Id) ExitCode=$($gameProcess.ExitCode)"
 # Steam may hand off to another process. Keep the VR scene and DLLs alive
 # until the replacement from this launch has also exited.
 Start-Sleep -Milliseconds 1500
 $replacement=@(Get-Process Fallout3 -ErrorAction SilentlyContinue | Where-Object {$_.Path -eq (Join-Path $game 'Fallout3.exe')})
 foreach($runningGame in $replacement){
  Journal "Waiting for replacement game PID=$($runningGame.Id)"
  $runningGame.WaitForExit()
  Journal "Replacement exited PID=$($runningGame.Id) ExitCode=$($runningGame.ExitCode)"
 }
 if($gameProcess.ExitCode -ne 0){throw "Fallout 3 exited with code $($gameProcess.ExitCode). See the game logs."}
}catch{$failure=$_.Exception.Message;Journal "Failure: $failure"}
finally{
 if($gameProcess -and $game){try{Save-SessionGameLogs $game $StateRoot $session $gameStartedUtc;Journal 'Session game logs preserved.'}catch{Journal "Game log preservation: $($_.Exception.Message)"}}
 $env:XR_RUNTIME_JSON=$previousRuntime;$env:FALLOUT3VR_AUTO_START=$previousAuto
 if($scene){try{if(!$scene.HasExited){$scene.Kill()};$scene.WaitForExit();Journal "Scene stopped PID=$($scene.Id) ExitCode=$($scene.ExitCode)"}catch{Journal "Scene cleanup: $($_.Exception.Message)"};$scene.Dispose()}
 if($locked -and !$CheckOnly){try{Restore-Transaction $StateRoot}catch{$failure="$failure`nRecovery: $($_.Exception.Message)"}}
 Journal "Cleanup complete. Error=$failure"
 if($form -and !$form.IsDisposed){$form.Dispose()}
 if($locked){$mutex.ReleaseMutex()};$mutex.Dispose()
}
if($failure){
 $failure | Set-Content -LiteralPath (Join-Path $StateRoot 'last-error.txt') -Encoding UTF8
 if(!$CheckOnly){Add-Type -AssemblyName System.Windows.Forms;[void][Windows.Forms.MessageBox]::Show($failure,'THEwill Fallout 3 VR - Alpha','OK','Error')}
 Write-Error $failure -ErrorAction Continue;exit 1
}






