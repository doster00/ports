# Doador donor-2022.3.62f3-mono-armv7.apk (30/11/2026)

sha256 b8b69d4f36524996aa1725b434452c6560fb3590147ae3a4330e517225104169 (20,6 MB). Não vai para git; vai no zip do port.
lib/armeabi-v7a: libunity.so (18,3 MB), libmain.so, libmonobdwgc-2.0.so, libmono-native.so, libMonoPosixHelper.so.

Sem Unity Hub no PC. Editor e módulo vieram da API pública da Unity
(`services.api.unity.com/unity/editor/release/v1/releases?version=2022.3.62f3`, changeset 96770f904ca7):
`UnitySetup64-2022.3.62f3.exe` e `UnitySetup-Android-Support-for-Editor-2022.3.62f3.exe`, instalados com `/S /D=C:\Program
Files\Unity\Hub\Editor\2022.3.62f3` (pedem UAC; o 7-Zip 26 NÃO abre esses NSIS). O módulo Android não traz JDK/SDK/NDK:

- JDK 11 (Temurin 11.0.14.1, zip da Unity) → `donors/jdk11`
- SDK = cópia do SDK do 6000.0.67f1 → `donors/sdk`, trocando `cmdline-tools` por **6.0** em `cmdline-tools/latest`
  (o 16.0 do Unity 6 exige Java 17: "Command-line Tools (6.0) not found" / "Platform Tools version 0.0")
- NDK **r23b** (`android-ndk-r23b-windows.zip` do Google) → `donors/android-ndk-r23b` (o r27c é recusado)

Projeto = `tools/donor/Assets` do pmunity 0962e17 sem alteração. Licença Personal em C:\ProgramData\Unity. ~3 min.

Comando (Git Bash):
  D=D:/Projetos/ports/infinitevania/donors; H=$D/android-home
  DONOR_SDK="$D/sdk" DONOR_JDK="$D/jdk11" DONOR_NDK="$D/android-ndk-r23b" TZ=UTC ANDROID_SDK_HOME=$H ANDROID_PREFS_ROOT=$H \
  ANDROID_USER_HOME=$H/.android "/c/Program Files/Unity/Hub/Editor/2022.3.62f3/Editor/Unity.exe" -batchmode -nographics \
  -quit -projectPath $D/projeto -executeMethod DonorBuild.MonoArmv7 -logFile $D/projeto/build.log
