# UnderMine: sourced by the setup after the install ($GAMEDIR = the port folder, $GD = gamedata/).
# The game's sound is FMOD Studio 2.01.07. FMOD's licence keeps its libraries out of the port: the
# player downloads "FMOD Engine 2.01.07 for Android" (fmodstudioapi20107android.tar.gz, free FMOD
# account at fmod.com) into gamedata/, and this step takes the armeabi-v7a libraries from it into
# fmod-lib/ (kept) and lib/ (beside libunity.so, where ua_host uses them instead of its silent FMOD).
# Loose libfmod.so / libfmodstudio.so in gamedata/ work too. Without them the game runs silent.
um_keep="$GAMEDIR/fmod-lib"
um_tar=$(ls "$GD"/fmodstudioapi2*android.tar.gz 2>/dev/null | head -1)
if [ -n "$um_tar" ]; then
  rm -rf "$GAMEDIR/.fmodtmp"; mkdir -p "$GAMEDIR/.fmodtmp" "$um_keep"
  if tar -xzf "$um_tar" -C "$GAMEDIR/.fmodtmp" --wildcards '*/armeabi-v7a/libfmod.so' '*/armeabi-v7a/libfmodstudio.so' '*/armeabi-v7a/libresonanceaudio.so' 2>/dev/null \
     || tar -xzf "$um_tar" -C "$GAMEDIR/.fmodtmp" 2>/dev/null; then
    find "$GAMEDIR/.fmodtmp" -path '*/armeabi-v7a/*' \( -name libfmod.so -o -name libfmodstudio.so -o -name libresonanceaudio.so \) -exec cp -f {} "$um_keep/" \;
  fi
  rm -rf "$GAMEDIR/.fmodtmp"
  case "$um_tar" in *20107*) ;; *) echo "UnderMine: $(basename "$um_tar") is not FMOD 2.01.07, the game's version: sound may fail";; esac
fi
for um_f in libfmod.so libfmodstudio.so libresonanceaudio.so; do
  [ -f "$GD/$um_f" ] && { mkdir -p "$um_keep"; cp -f "$GD/$um_f" "$um_keep/"; }
done
if [ -f "$um_keep/libfmod.so" ] && [ -f "$um_keep/libfmodstudio.so" ]; then
  cp -f "$um_keep"/*.so "$GAMEDIR/lib/" && echo "UnderMine: FMOD libraries installed ($(ls "$um_keep" | tr '\n' ' '))"
else
  echo "UnderMine: no FMOD 2.01.07 for Android in gamedata/: the game will be silent"
fi
unset um_keep um_tar um_f
