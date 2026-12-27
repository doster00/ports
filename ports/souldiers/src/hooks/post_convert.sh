# One small change to the game's own code, same size, only in the known assembly (GOG build 85858):
# GOG Galaxy's client does not exist on the handheld, and without its library every unlocked achievement would
# throw on every frame (AchievementsManager.Update). GOGManager.Awake, UnlockAchievement and ClearAchievement
# return at once; the game keeps its own achievement list. Nothing else in the game uses that client.
# first IL byte -> ret (0x2a) at 1162476, 1163136 and 1163264 (found with src/findmethods.cs)
_dll="$D/Managed/Assembly-CSharp.dll"
_orig=3cd0d12b5cea03d5cb0486653ba5df7b5e539ed6c7410089149f289a1fadfeb1
_new=75223226393d9ee7eef9711cf5f55f31f7366bd5a9f35e05fda63356acbeb22d
_sum=$(sha256sum "$_dll" | cut -d' ' -f1)
case "$_sum" in
  "$_new") echo "game code: already prepared" ;;
  "$_orig")
    cp "$_dll" "$W/Assembly-CSharp.new" || nowrite "the game's code"
    for _o in 1162476 1163136 1163264; do
      printf '\052' | dd of="$W/Assembly-CSharp.new" bs=1 seek=$_o conv=notrunc 2>/dev/null
    done
    [ "$(sha256sum "$W/Assembly-CSharp.new" | cut -d' ' -f1)" = "$_new" ] || fail "Could not prepare the game's code."
    mv -f "$W/Assembly-CSharp.new" "$_dll" || nowrite "the game's code"
    echo "game code: prepared (store achievements off)" ;;
  *) fail "This copy of the game is not the supported one (GOG Windows, build 85858)." ;;
esac
