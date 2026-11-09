param([string]$SdkRoot=(Join-Path (Split-Path $PSScriptRoot -Parent) 'third_party\openxr'))
& (Join-Path (Split-Path $PSScriptRoot -Parent) 'Build.ps1') -SdkRoot $SdkRoot -Profiles UHD
