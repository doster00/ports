# Compila o doador 2019.2.17f1 Mono armv7. Editor extraido com 7-Zip (sem instalar); SDK = copia do 2019.2.15f1 do Hub + build-tools 29.0.2 em donors/sdk; JDK do 2019.2.15f1; sem NDK (Mono nao usa).
$ErrorActionPreference='Stop'
$d='D:\Projetos\ports\arafell\donors'; $e="$d\unity-2019.2.17f1"; $log='D:\Projetos\ports\arafell\experiments\donor-build.log'
$t='C:\Program Files\Unity\Hub\Editor\2019.2.15f1\Editor\Data\PlaybackEngines\AndroidPlayer'
$env:DONOR_SDK="D:\Projetos\ports\souldiers\donors\sdk"; $env:DONOR_JDK="$t\OpenJDK"; $env:DONOR_NDK=''; $env:ANDROID_SDK_HOME="$d\android-home"; $env:ANDROID_PREFS_ROOT=$env:ANDROID_SDK_HOME; $env:TZ='UTC'
$p=Start-Process "$e\Editor\Unity.exe" -ArgumentList '-batchmode','-nographics','-quit','-projectPath',"$d\projeto",'-executeMethod','DonorBuild.MonoArmv7','-logFile',$log -WindowStyle Hidden -PassThru
$null=$p.Handle
if(-not $p.WaitForExit(560000)){ "ainda rodando pid $($p.Id)" } else { "unity rc=$($p.ExitCode)" }
Get-ChildItem "$d\projeto\out\*.apk" -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName $d -Force; "$($_.Name) $($_.Length) $((Get-FileHash $_.FullName).Hash)" }
Select-String -Path $log -Pattern 'Exception|error CS|Error building|Build completed|FAILED|requires|license' | Select-Object -Last 12 | ForEach-Object { $_.Line }
