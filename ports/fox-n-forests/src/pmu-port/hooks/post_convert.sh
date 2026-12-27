# Two small changes to the game's own code, same size, only in the known assembly (GOG Linux, build 77365):
# 1. The save manager stops on platforms it does not know ("Platform not supported" on Android): its constructor
#    is given LinuxPlayer (13), the build's own platform, so it keeps its desktop save files.
#    call Application.get_platform -> ldc.i4.s 13, nop, nop, nop (offset 424873)
# 2. CRenderTargetBackBufferAdjuster draws the world at 1920x1080 or more on any screen (Max(1, scale)): the floor
#    becomes 0.1, so it draws at the size the screen shows (640x360 on a 640x480 panel). ldc.r4 1 -> 0.1 (offset 433970)
_dll="$D/Managed/Assembly-CSharp.dll"
_orig=424a1fb44f030f8ff40916450e325f410287e5afb4e7d54eff2e540a5649bee2
_new=2f6c080feedc192804b2b6da7f8e20c210994027f1ea40720b033014060a1464
_sum=$(sha256sum "$_dll" | cut -d' ' -f1)
case "$_sum" in
  "$_new") echo "game code: already prepared" ;;
  "$_orig")
    cp "$_dll" "$W/Assembly-CSharp.new" || nowrite "the game's code"
    printf '\037\015\000\000\000' | dd of="$W/Assembly-CSharp.new" bs=1 seek=424873 conv=notrunc 2>/dev/null
    printf '\315\314\314\075' | dd of="$W/Assembly-CSharp.new" bs=1 seek=433971 conv=notrunc 2>/dev/null
    [ "$(sha256sum "$W/Assembly-CSharp.new" | cut -d' ' -f1)" = "$_new" ] || fail "Could not prepare the game's code."
    mv -f "$W/Assembly-CSharp.new" "$_dll" || nowrite "the game's code"
    echo "game code: prepared (save manager, render size)" ;;
  *) fail "This copy of the game is not the supported one (GOG Linux, build 77365)." ;;
esac
