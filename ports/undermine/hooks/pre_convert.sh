# UnderMine: sourced by the setup before the conversion ($D = the game's data folder in gamedata/).
# The game's load sets its clock from Steam without checking that Steam is running; without Steam
# the load stops on the loading screen. umpatch.py (python3) turns that call into NOPs and skips the
# title's "Unable to initialize Steam!" label, in the copy of UnderMine.dll the setup converts.
if command -v python3 >/dev/null && [ -f "$GAMEDIR/umpatch.py" ] && [ -f "$D/Managed/UnderMine.dll" ]; then
  python3 "$GAMEDIR/umpatch.py" "$D/Managed/UnderMine.dll" || fail "Could not patch UnderMine.dll for playing without Steam (see patchlog.txt)."
else
  echo "UnderMine: python3 or umpatch.py missing: the game will stop on its loading screen without Steam"
fi
