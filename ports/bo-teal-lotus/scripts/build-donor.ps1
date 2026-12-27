param([switch]$BuildOnly)

$ErrorActionPreference = 'Stop'
$port = Split-Path -Parent $PSScriptRoot
$donors = Join-Path $port 'donors'
$editor = Join-Path $donors 'unity-2022.3.0f1'
$toolchain = 'D:/Projetos/ports/infinitevania/donors'
$project = Join-Path $donors 'project'

function Install-UnityComponent($name, $destination) {
    $installer = Join-Path $donors "installers/$name"
    $signature = Get-AuthenticodeSignature -LiteralPath $installer
    if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'CN=Unity Technologies ApS,') {
        throw "Assinatura inesperada no instalador $name"
    }
    $process = Start-Process -FilePath $installer -ArgumentList '/S', "/D=$destination" -Verb RunAs -WindowStyle Hidden -Wait -PassThru
    if ($process.ExitCode -ne 0) { throw "Instalador $name retornou $($process.ExitCode)" }
}

if (-not $BuildOnly) {
    if (-not (Test-Path "$editor/Editor/Unity.exe")) {
        Install-UnityComponent 'UnitySetup64-2022.3.0f1.exe' $editor
    }
    if (-not (Test-Path "$editor/Editor/Data/PlaybackEngines/AndroidPlayer")) {
        Install-UnityComponent 'UnitySetup-Android-Support-for-Editor-2022.3.0f1.exe' $editor
    }
}

New-Item -ItemType Directory -Path $project, "$donors/android-home" -Force | Out-Null
Copy-Item "$toolchain/projeto/Assets" $project -Recurse -Force
$env:DONOR_SDK = "$toolchain/sdk"
$env:DONOR_JDK = "$toolchain/jdk11"
$env:DONOR_NDK = "$toolchain/android-ndk-r23b"
$env:ANDROID_SDK_HOME = "$donors/android-home"
$env:ANDROID_PREFS_ROOT = $env:ANDROID_SDK_HOME
$env:ANDROID_USER_HOME = "$env:ANDROID_SDK_HOME/.android"
$env:TZ = 'UTC'
$process = Start-Process -FilePath "$editor/Editor/Unity.exe" -ArgumentList '-batchmode','-nographics','-quit','-projectPath',$project,'-executeMethod','DonorBuild.MonoArmv7','-logFile',"$port/experiments/donor-build.log" -WindowStyle Hidden -Wait -PassThru
if ($process.ExitCode -ne 0) { throw "Unity retornou $($process.ExitCode). Consulte experiments/donor-build.log." }
$apk = Join-Path $project 'out/donor-2022.3.0f1-mono-armv7.apk'
if (-not (Test-Path $apk)) { throw "Unity não gravou $apk" }
Copy-Item $apk $donors -Force
Get-FileHash (Join-Path $donors (Split-Path -Leaf $apk))
