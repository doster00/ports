# Lista Texture2D grandes (formato, readable) e TMP_FontAsset (modo de população do atlas) dos assets do Olija.
import UnityPy, sys, os
src = sys.argv[1]
import glob
files = [f for f in glob.glob(os.path.join(src, "*")) if os.path.isfile(f) and not f.endswith((".resS", ".resource", ".json", ".config", ".info"))]
env = UnityPy.load(*files)
for obj in env.objects:
    if obj.type.name == "Texture2D":
        d = obj.read_typetree()
        w, h = d.get("m_Width"), d.get("m_Height")
        if w * h >= 512 * 512:
            print("tex", obj.assets_file.name, obj.path_id, d.get("m_Name"), w, h, "fmt", d.get("m_TextureFormat"), "readable", d.get("m_IsReadable"))
    elif obj.type.name == "MonoBehaviour":
        try:
            d = obj.read_typetree()
        except Exception:
            continue
        if "m_AtlasPopulationMode" in d or "m_AtlasTextures" in d:
            print("font", obj.assets_file.name, obj.path_id, d.get("m_Name"), "mode", d.get("m_AtlasPopulationMode"), "multi", d.get("m_IsMultiAtlasTexturesEnabled"), "clearDyn", d.get("m_ClearDynamicDataOnBuild"), "fallbacks", len(d.get("m_FallbackFontAssetTable") or []))
