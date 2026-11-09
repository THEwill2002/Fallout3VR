# Preserve each launched session before a later HD/UHD run overwrites game logs.
function Save-SessionGameLogs([string]$Game,[string]$StateRoot,[string]$Session,[DateTime]$NotBefore=[DateTime]::MinValue){
 if($Session -notmatch '^[a-fA-F0-9]{32}$'){throw 'Invalid diagnostic session identifier.'}
 foreach($kind in @('render','loader','bootstrap')){
  $source=Join-Path $Game ("Fallout3VR-$kind.log")
  if([IO.File]::Exists($source) -and [IO.File]::GetLastWriteTimeUtc($source) -ge $NotBefore){
   $destination=Join-Path $StateRoot ("game-$Session-$kind.log")
   Copy-Item -LiteralPath $source -Destination $destination -Force
  }
 }
}
