$ErrorActionPreference = 'Stop'
$port = Split-Path -Parent $PSScriptRoot
$donors = Join-Path $port 'donors'
$gradle = "$donors/project/Library/Bee/Android/Prj/Mono2x/Gradle"
$sdk = "$donors/sdk-api30"
$toolchain = 'D:/Projetos/ports/infinitevania/donors'
$jar = "$donors/unity-2022.3.0f1/Editor/Data/PlaybackEngines/AndroidPlayer/Tools/gradle/lib/gradle-launcher-7.2.jar"

# Use Unity's existing Gradle export. AGP 7.1.2's D8 cannot read android-36/android.jar.
foreach ($module in @('launcher', 'unityLibrary')) {
    $file = "$gradle/$module/build.gradle"
    $text = [IO.File]::ReadAllText("$file.before-api30").Replace('compileSdkVersion 36','compileSdkVersion 30').Replace('targetSdkVersion 36','targetSdkVersion 30')
    [IO.File]::WriteAllText($file, $text, [Text.UTF8Encoding]::new($false))
}
$sdkProperty = $sdk.Replace('\','/')
$file = "$gradle/local.properties"
$text = [IO.File]::ReadAllText("$file.before-api30") -replace '(?m)^sdk\.dir=.*$', "sdk.dir=$sdkProperty"
[IO.File]::WriteAllText($file, $text, [Text.UTF8Encoding]::new($false))

$env:JAVA_HOME = "$toolchain/jdk11"
$env:ANDROID_USER_HOME = "$donors/android-home/.android"
$env:ANDROID_SDK_ROOT = $sdk
$env:ANDROID_HOME = $sdk
$ErrorActionPreference = 'Continue'
& "$env:JAVA_HOME/bin/java.exe" -classpath $jar org.gradle.launcher.GradleMain --offline "-Pandroid.aapt2FromMavenOverride=$donors/aapt2/aapt2.exe" --console=plain -p $gradle ':launcher:assembleRelease' -x ':unityLibrary:extractReleaseAnnotations' -x ':launcher:lintVitalRelease' 2>&1 | Tee-Object -FilePath "$port/experiments/donor-gradle-api30.log"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$apk = "$gradle/launcher/build/outputs/apk/release/launcher-release.apk"
if (-not (Test-Path $apk)) { throw "Gradle terminou sem produzir $apk" }
Copy-Item $apk "$donors/donor-2022.3.0f1-mono-armv7.apk" -Force
Get-FileHash "$donors/donor-2022.3.0f1-mono-armv7.apk"
