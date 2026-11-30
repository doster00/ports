# Haiku the Robot: sourced by the setup after the conversion ($D = the game's converted data folder).
# Two shaders that read the screen's copy (Custom/Scanlines, Blendmodes/Subtract) come out of the Direct3D 11
# translation with Direct3D's vertical flip, so on OpenGL ES the top of the picture shows mirrored at the
# bottom. grabfix-apply.py (python3, standard library only) changes those bytes in the converted files when
# they are the ones grabfix.json expects (same game build and converter); otherwise it leaves them and says why.
if command -v python3 >/dev/null && [ -f grabfix-apply.py ] && [ -f grabfix.json ]; then
  python3 grabfix-apply.py grabfix.json "$D" || echo "Haiku: grabfix failed: the bottom of the screen may mirror the top"
else
  echo "Haiku: python3 or grabfix files missing: the bottom of the screen may mirror the top"
fi
