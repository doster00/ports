# Envia o port e o APK para o console por SSH (PuTTY). Uso:  .\deploy.ps1 [-Apk caminho] [-NoApk]
param(
  [string]$Apk = "$env:USERPROFILE\Downloads\Cuphead-DLC-v1.0.2-full-apkvision.apk",
  [string]$Target = $env:CONSOLE_IP, [string]$User = "ark", [string]$Pass = "ark",
  [string]$Dest = "/roms/ports", [switch]$NoApk
)
$ErrorActionPreference = 'Stop'
$pk = "C:\Program Files\PuTTY"; $here = $PSScriptRoot
& "$pk\plink.exe" -batch -ssh -pw $Pass "$User@$Target" "mkdir -p '$Dest/CupheadDelta'"
& "$pk\pscp.exe" -batch -pw $Pass -r "$here\CupheadDelta\*" "$User@${Target}:$Dest/CupheadDelta/"
& "$pk\pscp.exe" -batch -pw $Pass "$here\Cuphead Delta.sh" "$User@${Target}:$Dest/"
if (-not $NoApk) { & "$pk\pscp.exe" -batch -pw $Pass $Apk "$User@${Target}:$Dest/CupheadDelta/cuphead-delta.apk" }
& "$pk\plink.exe" -batch -ssh -pw $Pass "$User@$Target" "cd $Dest; sed -i 's/\r$//' 'Cuphead Delta.sh' CupheadDelta/*.sh CupheadDelta/*.py; chmod +x 'Cuphead Delta.sh' CupheadDelta/*.sh CupheadDelta/*.py CupheadDelta/smq-loader CupheadDelta/runtime/ld-linux-aarch64.so.1"
