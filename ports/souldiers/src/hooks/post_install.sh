# The game's controller plugin (XInput) has no ARM build: the port's stand-in, so vibration calls return.
for _f in libXInputInterface.so; do
  [ -f "$GAMEDIR/$_f" ] && { mkdir -p "$GAMEDIR/lib" && cp -f "$GAMEDIR/$_f" "$GAMEDIR/lib/$_f" || nowrite "$_f"; }
done
# The methods of the game's own scripts (enemies, items, state machine actions), listed from the player's own copy and compiled ahead by ua_host
# behind the loading screens (data/jitwarm-seed.txt): the first fights no longer stop to compile (25/12/2026). Not fatal: without it the game learns as it plays.
mkdir -p "$GAMEDIR/data"
"$S/pmu" jitwarm-seed "$GAMEDIR/Souldiers.apk" "$GAMEDIR/data/jitwarm-seed.txt" UnityEngine.MonoBehaviour HutongGames.PlayMaker.FsmStateAction UnityEngine.ScriptableObject \
  || { rm -f "$GAMEDIR/data/jitwarm-seed.txt"; echo "no list of methods to compile ahead"; }
