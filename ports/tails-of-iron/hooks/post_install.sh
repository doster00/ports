# Tails of Iron: sourced by the setup after the install ($GAMEDIR = the port folder, $GD = gamedata/).
#
# 1. The PC build's own controller code: stub libraries built for this port (our own code, no game files).
#    (Sources: xinputstub/ in the port's repository.) XInputInterface reads the handheld's pad (evdev) and hands it to the game as an Xbox pad; hid/setupapi
#    answer "no HID device" (the PC build looks for DS4/DualSense through them and stops when they are missing).
# 2. Asset bundles: the game builds their folder from the platform's name, and on Android it asks for
#    AssetBundles/Android/Android; the PC build ships AssetBundles/WindowsPlayer/WindowsPlayer.
# 3. Sound: FMOD Studio 2.01.x (game: 2.01.05). FMOD's licence keeps its libraries out of the port: the
#    player downloads "FMOD Engine 2.01.xx for Android" (fmodstudioapi201*android.tar.gz, free FMOD account
#    at fmod.com) into gamedata/; its armeabi-v7a libraries go into fmod-lib/ (kept) and lib/.
#    Loose libfmod.so / libfmodstudio.so in gamedata/ work too. Without them the game runs silent.
for ti_f in libXInputInterface.so libhid.so libsetupapi.so; do
  # port.toml's extra puts them in the port folder itself (ports/tailsofiron/lib*.so)
  if [ -f "$GAMEDIR/$ti_f" ]; then cp -f "$GAMEDIR/$ti_f" "$GAMEDIR/lib/" || return 1
  else echo "Tails of Iron: $ti_f is missing from the port folder: unzip the port again"; return 1; fi
done
echo "Tails of Iron: controller stubs installed"

ti_ab="$GAMEDIR/Game_Data/StreamingAssets/AssetBundles"
if [ -d "$ti_ab/WindowsPlayer" ] && [ ! -d "$ti_ab/Android" ]; then
  mv "$ti_ab/WindowsPlayer" "$ti_ab/Android" || return 1
fi
if [ -f "$ti_ab/Android/WindowsPlayer" ]; then
  cp -f "$ti_ab/Android/WindowsPlayer" "$ti_ab/Android/Android" || return 1
  cp -f "$ti_ab/Android/WindowsPlayer.manifest" "$ti_ab/Android/Android.manifest" 2>/dev/null
  echo "Tails of Iron: asset bundles at AssetBundles/Android"
fi
# Videos inside bundles (the opening logo, the new game's loading screen): Unity's Android player plays a clip
# from a bundle only when the bundle is stored uncompressed ("could not translate archive:/CAB-... not
# compressed"); with LZ4 the new game's loading screen waits for its video for ever.
for ti_f in gamescenes/menus/bootflowassets gamescenes/loading/loadingassets; do
  [ -f "$ti_ab/Android/$ti_f" ] || continue
  python3 "$GAMEDIR/bundleunpack.py" "$ti_ab/Android/$ti_f" || { echo "Tails of Iron: could not unpack $ti_f"; return 1; }
done

# The PC build's URP pipeline, set for the handheld's GPU (urptweak.py: the 2D light textures at 0.15 of the
# picture as the game's Switch/PS4/Xbox One builds have them, a 16-step colour grading table; TI_RENDER_SCALE
# draws the world smaller, 1.0 = as the game, 0.75 by default: 13 -> 19 fps). Measured on the R36S: GPU 73 -> 47 ms a frame.
python3 "$GAMEDIR/urptweak.py" "$GAMEDIR/TailsofIron.apk" light=0.15 lut=16 scale="${TI_RENDER_SCALE:-0.75}" \
  || echo "Tails of Iron: the URP settings were left as the game has them"

ti_keep="$GAMEDIR/fmod-lib"
ti_tar=$(ls "$GD"/fmodstudioapi2*android*.tar.gz 2>/dev/null | head -1)
if [ -n "$ti_tar" ]; then
  rm -rf "$GAMEDIR/.fmodtmp"; mkdir -p "$GAMEDIR/.fmodtmp" "$ti_keep"
  if tar -xzf "$ti_tar" -C "$GAMEDIR/.fmodtmp" --wildcards '*/armeabi-v7a/libfmod.so' '*/armeabi-v7a/libfmodstudio.so' '*/armeabi-v7a/libresonanceaudio.so' 2>/dev/null \
     || tar -xzf "$ti_tar" -C "$GAMEDIR/.fmodtmp" 2>/dev/null; then
    find "$GAMEDIR/.fmodtmp" -path '*/armeabi-v7a/*' \( -name libfmod.so -o -name libfmodstudio.so -o -name libresonanceaudio.so \) -exec cp -f {} "$ti_keep/" \;
  fi
  rm -rf "$GAMEDIR/.fmodtmp"
  case "$ti_tar" in *201[0-9][0-9]*) ;; *) echo "Tails of Iron: $(basename "$ti_tar") is not FMOD 2.01.xx, the game's line: sound may fail";; esac
fi
for ti_f in libfmod.so libfmodstudio.so libresonanceaudio.so; do
  [ -f "$GD/$ti_f" ] && { mkdir -p "$ti_keep"; cp -f "$GD/$ti_f" "$ti_keep/"; }
done
if [ -f "$ti_keep/libfmod.so" ] && [ -f "$ti_keep/libfmodstudio.so" ]; then
  cp -f "$ti_keep"/*.so "$GAMEDIR/lib/" && echo "Tails of Iron: FMOD libraries installed ($(ls "$ti_keep" | tr '\n' ' '))"
else
  echo "Tails of Iron: no FMOD 2.01.xx for Android in gamedata/: the game will be silent"
fi
unset ti_keep ti_tar ti_f ti_ab
