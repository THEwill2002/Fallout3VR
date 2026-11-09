$ErrorActionPreference='Stop'
Add-Type @"
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class VrProfileIni {
 public static bool SetValue(string section,string key,string value,string path,bool remove){return WritePrivateProfileString(section,key,remove ? null : value,path);}
 [DllImport("kernel32", CharSet=CharSet.Unicode)] public static extern uint GetPrivateProfileString(string s,string k,string d,StringBuilder b,uint n,string p);
 [DllImport("kernel32", CharSet=CharSet.Unicode)] [return:MarshalAs(UnmanagedType.Bool)] public static extern bool WritePrivateProfileString(string s,string k,string v,string p);
}
"@
function Get-VrIni([string]$path,[string]$key){
 $b=[Text.StringBuilder]::new(256)
 [void][VrProfileIni]::GetPrivateProfileString('Display',$key,'__missing__',$b,256,$path)
 if($b.ToString() -eq '__missing__'){return $null};return $b.ToString()
}
function Set-VrIni([string]$path,[string]$key,$value){
 $attributes=[IO.File]::GetAttributes($path)
 $readOnly=($attributes -band [IO.FileAttributes]::ReadOnly) -ne 0
 try {
  if($readOnly){[IO.File]::SetAttributes($path,($attributes -band (-bnot [IO.FileAttributes]::ReadOnly)))}
  if(![VrProfileIni]::SetValue('Display',$key,$value,$path,($null -eq $value))){throw "Cannot write Display/$key"}
  if((Get-VrIni $path $key) -ne $value){throw "Verification failed for Display/$key"}
 } finally {
  if($readOnly){[IO.File]::SetAttributes($path,$attributes)}
 }
}
