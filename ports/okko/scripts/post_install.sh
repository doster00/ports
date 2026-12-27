# Okko: sourced by the setup after the install ($GAMEDIR = the port folder, $GD = gamedata/).
# The game's sound is FMOD Studio 2.03.11. FMOD's licence keeps its libraries out of the port: the
# player downloads "FMOD Engine 2.03.11 for Android" (fmodstudioapi20311android.tar.gz, free FMOD
# account at fmod.com) into gamedata/, and this step takes the armeabi-v7a libraries from it into
# fmod-lib/ (kept) and lib/ (beside libunity.so, where ua_host uses them instead of its silent FMOD).
# Loose libfmod.so / libfmodstudio.so (/ libresonanceaudio.so) in gamedata/ work too. Without them the game runs silent.
ok_keep="$GAMEDIR/fmod-lib"
ok_tar=$(ls "$GD"/fmodstudioapi20*android*.tar.gz "$GD"/*/fmodstudioapi20*android*.tar.gz 2>/dev/null | head -1)
ok_abi=armeabi-v7a; grep -qs "arm64-v8a" "$GAMEDIR/patchlog.txt" && ok_abi=arm64-v8a
echo "Okko: FMOD ABI $ok_abi"
if [ -n "$ok_tar" ]; then
  rm -rf "$GAMEDIR/.fmodtmp"; mkdir -p "$GAMEDIR/.fmodtmp" "$ok_keep"
  if tar -xzf "$ok_tar" -C "$GAMEDIR/.fmodtmp" --wildcards "*/$ok_abi/libfmod.so" "*/$ok_abi/libfmodstudio.so" "*/$ok_abi/libresonanceaudio.so" 2>/dev/null \
     || tar -xzf "$ok_tar" -C "$GAMEDIR/.fmodtmp" 2>/dev/null; then
    find "$GAMEDIR/.fmodtmp" -path "*/$ok_abi/*" \( -name libfmod.so -o -name libfmodstudio.so -o -name libresonanceaudio.so \) -exec cp -f {} "$ok_keep/" \;
  fi
  rm -rf "$GAMEDIR/.fmodtmp"
  case "$ok_tar" in *20311*) ;; *) echo "Okko: $(basename "$ok_tar") is not FMOD 2.03.11, the game's version: sound may fail";; esac
fi
for ok_f in libfmod.so libfmodstudio.so libresonanceaudio.so; do
  [ -f "$GD/$ok_f" ] && { mkdir -p "$ok_keep"; cp -f "$GD/$ok_f" "$ok_keep/"; }
done
if [ -f "$ok_keep/libfmod.so" ] && [ -f "$ok_keep/libfmodstudio.so" ]; then
  cp -f "$ok_keep"/*.so "$GAMEDIR/lib/" && echo "Okko: FMOD libraries installed ($(ls "$ok_keep" | tr '\n' ' '))"
else
  echo "Okko: no FMOD 2.03.11 for Android in gamedata/: the game will be silent"
fi
unset ok_abi ok_keep ok_tar ok_f
