cd ~/gk/olija/decomp/all
sed -n '4800,4920p' MRuntime.cs
echo =====
grep -n "c2webGL_texture\|UnloadUnusedAssets\|Destroy(.*texture\|unloadTexture\|LoadImageIntoTexture" MRuntime.cs MLayout.cs MLoader.cs *.cs 2>/dev/null | head -50
