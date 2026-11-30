# Infinitevania: sourced by the setup after the install ($GAMEDIR = the port folder, $GD = gamedata/).
# The game's sound is FMOD Studio 2.02.04. FMOD's licence keeps its libraries out of the port: the
# player downloads "FMOD Engine 2.02.04 for Android" (fmodstudioapi20204android.tar.gz, free FMOD
# account at fmod.com) into gamedata/, and this step takes the armeabi-v7a libraries from it into
# fmod-lib/ (kept) and lib/ (beside libunity.so, where ua_host uses them instead of its silent FMOD).
# Loose libfmod.so / libfmodstudio.so (/ libresonanceaudio.so) in gamedata/ work too. Without them the game runs silent.
iv_keep="$GAMEDIR/fmod-lib"
iv_tar=$(ls "$GD"/fmodstudioapi202*android*.tar.gz 2>/dev/null | head -1)
if [ -n "$iv_tar" ]; then
  rm -rf "$GAMEDIR/.fmodtmp"; mkdir -p "$GAMEDIR/.fmodtmp" "$iv_keep"
  if tar -xzf "$iv_tar" -C "$GAMEDIR/.fmodtmp" --wildcards '*/armeabi-v7a/libfmod.so' '*/armeabi-v7a/libfmodstudio.so' '*/armeabi-v7a/libresonanceaudio.so' 2>/dev/null \
     || tar -xzf "$iv_tar" -C "$GAMEDIR/.fmodtmp" 2>/dev/null; then
    find "$GAMEDIR/.fmodtmp" -path '*/armeabi-v7a/*' \( -name libfmod.so -o -name libfmodstudio.so -o -name libresonanceaudio.so \) -exec cp -f {} "$iv_keep/" \;
  fi
  rm -rf "$GAMEDIR/.fmodtmp"
  case "$iv_tar" in *20204*) ;; *) echo "Infinitevania: $(basename "$iv_tar") is not FMOD 2.02.04, the game's version: sound may fail";; esac
fi
for iv_f in libfmod.so libfmodstudio.so libresonanceaudio.so; do
  [ -f "$GD/$iv_f" ] && { mkdir -p "$iv_keep"; cp -f "$GD/$iv_f" "$iv_keep/"; }
done
if [ -f "$iv_keep/libfmod.so" ] && [ -f "$iv_keep/libfmodstudio.so" ]; then
  cp -f "$iv_keep"/*.so "$GAMEDIR/lib/" && echo "Infinitevania: FMOD libraries installed ($(ls "$iv_keep" | tr '\n' ' '))"
else
  echo "Infinitevania: no FMOD 2.02.04 for Android in gamedata/: the game will be silent"
fi
unset iv_keep iv_tar iv_f
