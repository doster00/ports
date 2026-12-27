# Okko: sourced by the setup before the conversion ($GAMEDIR = the port folder, the working directory).
# The game is Unity 6000.3.26f1, whose PlayerSettings layout is newer than the class database built into
# pmu (UnityPy's lzma.tpk knows 6000.3 up to 6000.3.0f1/6000.3.11f1): pmu stopped with
# "read_str out of bounds" on globalgamemanagers. okko-pmu.tpk is that database plus the 6000.3.26f1
# PlayerSettings tree (3 ints after androidUseSwappy, 1 string before bundleVersion, 1 int at the end;
# measured on the game's file, scripts/tpk_ps6000326.py in the port's sources).
if [ -f "$PWD/okko-pmu.tpk" ]; then
  export PMU_TPK="$PWD/okko-pmu.tpk"
  echo "Okko: class database okko-pmu.tpk (PlayerSettings 6000.3.26f1)"
fi
