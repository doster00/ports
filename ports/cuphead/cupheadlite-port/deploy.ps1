# Envia o port para o console por SSH e (opcional) roda setup. Uso:
#   .\deploy.ps1 -Apk "C:\Users\bruno\Downloads\Cuphead-LITE-beta-9.1.apk" [-Setup]
param(
  [string]$Apk = "$env:USERPROFILE\Downloads\Cuphead-LITE-beta-9.1.apk",
  [string]$Target = "192.168.1.8", [string]$User = "ark", [string]$Pass = "ark",
  [string]$Dest = "/roms/ports", [switch]$Setup
)
$ErrorActionPreference = 'Stop'
$pk = "C:\Program Files\PuTTY"; $here = $PSScriptRoot
& "$pk\plink.exe" -batch -ssh -pw $Pass "$User@$Target" "mkdir -p '$Dest/CupheadLite'"
& "$pk\pscp.exe" -batch -pw $Pass -r "$here\CupheadLite\*" "$User@${Target}:$Dest/CupheadLite/"
& "$pk\pscp.exe" -batch -pw $Pass "$here\Cuphead Lite.sh" "$User@${Target}:$Dest/"
if (Test-Path $Apk) { & "$pk\pscp.exe" -batch -pw $Pass $Apk "$User@${Target}:$Dest/CupheadLite/cuphead-lite.apk" }
& "$pk\plink.exe" -batch -ssh -pw $Pass "$User@$Target" "chmod +x '$Dest/Cuphead Lite.sh' $Dest/CupheadLite/*.sh $Dest/CupheadLite/*.py; sed -i 's/\r$//' '$Dest/Cuphead Lite.sh' $Dest/CupheadLite/*.sh $Dest/CupheadLite/*.py"
if ($Setup) { & "$pk\plink.exe" -batch -ssh -pw $Pass "$User@$Target" "cd $Dest/CupheadLite && python3 setup.py cuphead-lite.apk" }
