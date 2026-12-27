# Doador Unity 5.6.4p2 (Mono armv7) com o editor extraido em donors/unity-5.6.4p2 (sem instalar).
$ErrorActionPreference = 'Stop'
$port = Split-Path -Parent $PSScriptRoot
$donors = Join-Path $port 'donors'
$project = Join-Path $donors 'projeto'
if (Get-Process adb -ErrorAction SilentlyContinue) { throw 'Ha um adb rodando: o editor o encerraria. Feche-o antes.' }
New-Item -ItemType Directory -Force $project, "$donors/android-home" | Out-Null
$env:DONOR_SDK = 'D:/Projetos/tools/android-sdk-2018'
$env:DONOR_JDK = 'C:/Program Files/Unity/Hub/Editor/2018.4.30f1/Editor/Data/PlaybackEngines/AndroidPlayer/OpenJDK'
$env:JAVA_HOME = $env:DONOR_JDK
$env:ANDROID_SDK_HOME = "$donors/android-home"
$env:TZ = 'UTC'
$p = Start-Process -FilePath "$donors/unity-5.6.4p2/Editor/Unity.exe" -ArgumentList '-batchmode','-nographics','-quit','-projectPath',$project,'-executeMethod','DonorBuild.MonoArmv7','-logFile',"$port/experiments/donor-build.log" -WindowStyle Hidden -PassThru
if (-not $p.WaitForExit(540000)) { Stop-Process -Id $p.Id -Force; throw 'Unity passou de 9 min e foi encerrado' }
"exit $($p.ExitCode)"
Get-ChildItem "$project/out" -ErrorAction SilentlyContinue | ForEach-Object { Copy-Item $_.FullName $donors -Force; Get-FileHash "$donors/$($_.Name)" | Format-List }
