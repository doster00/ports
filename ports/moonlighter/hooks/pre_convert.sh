# Moonlighter: sourced by the setup before the conversion ($S = setup folder).
# Handhelds with more than 1.5 GB of RAM (RG52 Mini: 1968 MB) keep the game's original textures: the
# textures step (ASTC 4x4, a quarter of the memory) is taken out of convert.json there. 1 GB handhelds
# need it: the game holds ~460 MB with ASTC on the RG43H Pro.
ml_ram=$(awk '/MemTotal/{print int($2/1024)}' /proc/meminfo 2>/dev/null)
if [ "${ml_ram:-0}" -gt 1536 ]; then
  echo "Moonlighter: ${ml_ram} MB of RAM: original textures (no ASTC step)"
  # convert.json's steps list, one per line: "quality", then "textures" (last); drop it and the comma
  sed -i -e '/^ *"quality",$/{N;s/"quality",\n *"textures"/"quality"/}' "$S/convert.json"
  if grep -q '"textures"' "$S/convert.json"; then
    echo 'Moonlighter: could not remove the ASTC step from convert.json'
    return 1
  fi
else
  echo "Moonlighter: ${ml_ram:-?} MB of RAM: textures as ASTC 4x4"
fi
unset ml_ram
