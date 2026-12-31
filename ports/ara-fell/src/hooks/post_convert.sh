# Three bytes of the game's own settings (class PlatformSettings), only in the known assembly (GOG Windows 1.0.3, build 37575):
#  GogEnabled 1 -> 0             GOG Galaxy (achievements only) does not exist here; its per-frame call would stop the game's loop
#  CanUseKeyboard 1 -> 0         Android's player also reports L1/R1/Start as Shift/Return, which the game would read as keys
#  DefaultDisplayButtons 3 -> 1  the hints show pad buttons (A B X Y), not keyboard keys
# offsets found with src/find_cctor.py of the port's sources
_dll="$D/Managed/Assembly-CSharp.dll"
_orig=ed3bee1dcce72e3f52edfba39002137ad3e56f82d886fedb4815e972af63e8da
_new=@NEW@
case "$(sha256sum "$_dll" | cut -d' ' -f1)" in
  "$_new") echo "game code: already prepared" ;;
  "$_orig")
    cp "$_dll" "$W/Assembly-CSharp.new" || nowrite "the game's code"
    printf '\026' | dd of="$W/Assembly-CSharp.new" bs=1 seek=88032 conv=notrunc 2>/dev/null
    printf '\026' | dd of="$W/Assembly-CSharp.new" bs=1 seek=88057 conv=notrunc 2>/dev/null
    printf '\027' | dd of="$W/Assembly-CSharp.new" bs=1 seek=87984 conv=notrunc 2>/dev/null
    [ "$(sha256sum "$W/Assembly-CSharp.new" | cut -d' ' -f1)" = "$_new" ] || fail "Could not prepare the game's code."
    mv -f "$W/Assembly-CSharp.new" "$_dll" || nowrite "the game's code"
    echo "game code: prepared" ;;
  *) fail "This copy of the game is not the supported one (GOG Windows, 1.0.3)." ;;
esac
# Unity 2019.2 counts 0 processors on these kernels and then draws from the game's own thread; its own switch for the render thread
grep -q '^force-gfx-mt=' "$D/boot.config" 2>/dev/null || { printf '\nforce-gfx-mt=1\n' >> "$D/boot.config" || nowrite "boot.config"; echo "boot.config: render thread on"; }
