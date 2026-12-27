# WSL: lê Hidden/VideoDecodeAndroid do unity_builtin_extra (extraído do APK) e mostra propriedades
import sys, zipfile, io, UnityPy
apk = sys.argv[1]
data = zipfile.ZipFile(apk).read("assets/bin/Data/Resources/unity_builtin_extra")
env = UnityPy.load(io.BytesIO(data))
for o in env.objects:
    if o.type.name != "Shader": continue
    t = o.read_typetree()
    name = t.get("m_ParsedForm", {}).get("m_Name") or t.get("m_Name")
    if "Video" not in str(name): continue
    pf = t["m_ParsedForm"]
    print(o.path_id, name)
    for p in pf["m_PropInfo"]["m_Props"]:
        print("  prop", p["m_Name"], p.get("m_DefValue[0]"), p.get("m_DefValue[1]"), p.get("m_DefValue[2]"), p.get("m_DefValue[3]"), p.get("m_Type"))
    for sub in pf["m_SubShaders"]:
        for ps in sub["m_Passes"]:
            print("  pass", ps["m_State"]["m_Name"], "blend", ps["m_State"]["rtBlend0"]["srcBlend"]["val"] if "rtBlend0" in ps["m_State"] else "?")
