# Doador donor-6000.0.67f1-mono-armv7.apk (29/11/2026)

sha256 50a5c75ed1828c2087ede3e6ba9f75796432893d69907e0921224b9871849fb5 (23 MB). Não vai para git; vai no zip do port.
lib/armeabi-v7a: libunity.so (19,9 MB), libmain.so, libmonobdwgc-2.0.so, libmono-native.so, libMonoPosixHelper.so,
libc++_shared.so, libswappywrapper.so.

Windows, Unity Hub, editor 6000.0.67f1 em `C:\Program Files\Unity\Hub\Editor\6000.0.67f1` com Android Build Support +
OpenJDK + SDK/NDK (SDK traz build-tools 36, platforms 34–36, cmake 3.22.1). Licença Personal em C:\ProgramData\Unity.

Projeto = `tools/donor/Assets` do pmunity 0962e17 (`~/gk/portmaster-unity`) **sem nenhuma alteração** e sem
Packages/manifest.json (o Unity 6 cria o padrão e compila). O DonorBuild.cs upstream já trata 2021.2+/Unity 6
(.NET 4.8, Gradle, API 23, GLES3, entrada Activity). Uma pasta `.android` própria (android-home) evitou o keystore antigo.
Levou ~10 min (primeiro import incluso). Log: `projeto/build.log` ("Build Finished, Result: Success").

Comando (Git Bash):
  A="C:/Program Files/Unity/Hub/Editor/6000.0.67f1/Editor/Data/PlaybackEngines/AndroidPlayer"
  H=D:/Projetos/ports/raiderkid/donors/android-home
  DONOR_SDK="$A/SDK" DONOR_JDK="$A/OpenJDK" DONOR_NDK="$A/NDK" TZ=UTC ANDROID_SDK_HOME=$H ANDROID_PREFS_ROOT=$H \
  ANDROID_USER_HOME=$H/.android "/c/Program Files/Unity/Hub/Editor/6000.0.67f1/Editor/Unity.exe" -batchmode -nographics \
  -quit -projectPath D:/Projetos/ports/raiderkid/donors/projeto -executeMethod DonorBuild.MonoArmv7 \
  -logFile D:/Projetos/ports/raiderkid/donors/projeto/build.log
Antes: nenhum adb rodando (o editor mata adb de outro SDK).
