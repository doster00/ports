# Haiku the Robot: sourced by the setup after the install ($GAMEDIR = the port folder, $GD = gamedata/).
# The game's sound is FMOD Studio 2.00.09. FMOD's licence keeps its libraries out of the port: the
# player downloads "FMOD Engine 2.00.09 for Android" (fmodstudioapi20009android*.tar.gz, free FMOD
# account at fmod.com) into gamedata/, and this step takes the armeabi-v7a libraries from it into
# fmod-lib/ (kept) and lib/ (beside libunity.so, where ua_host uses them instead of its silent FMOD).
# Loose libfmod.so / libfmodstudio.so in gamedata/ work too. Without them the game runs silent.
hk_keep="$GAMEDIR/fmod-lib"
hk_tar=$(ls "$GD"/fmodstudioapi2*android*.tar.gz 2>/dev/null | head -1)
if [ -n "$hk_tar" ]; then
  rm -rf "$GAMEDIR/.fmodtmp"; mkdir -p "$GAMEDIR/.fmodtmp" "$hk_keep"
  if tar -xzf "$hk_tar" -C "$GAMEDIR/.fmodtmp" --wildcards '*/armeabi-v7a/libfmod.so' '*/armeabi-v7a/libfmodstudio.so' '*/armeabi-v7a/libresonanceaudio.so' 2>/dev/null \
     || tar -xzf "$hk_tar" -C "$GAMEDIR/.fmodtmp" 2>/dev/null; then
    find "$GAMEDIR/.fmodtmp" -path '*/armeabi-v7a/*' \( -name libfmod.so -o -name libfmodstudio.so -o -name libresonanceaudio.so \) -exec cp -f {} "$hk_keep/" \;
  fi
  rm -rf "$GAMEDIR/.fmodtmp"
  case "$hk_tar" in *20009*) ;; *) echo "Haiku: $(basename "$hk_tar") is not FMOD 2.00.09, the game's version: sound may fail";; esac
fi
for hk_f in libfmod.so libfmodstudio.so libresonanceaudio.so; do
  [ -f "$GD/$hk_f" ] && { mkdir -p "$hk_keep"; cp -f "$GD/$hk_f" "$hk_keep/"; }
done
if [ -f "$hk_keep/libfmod.so" ] && [ -f "$hk_keep/libfmodstudio.so" ]; then
  cp -f "$hk_keep"/*.so "$GAMEDIR/lib/" && echo "Haiku: FMOD libraries installed ($(ls "$hk_keep" | tr '\n' ' '))"
else
  echo "Haiku: no FMOD 2.00.09 for Android in gamedata/: the game will be silent"
fi
unset hk_keep hk_tar hk_f
