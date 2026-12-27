"""Lista os elementos de controle (botao/eixo do Unity) de cada perfil do Souldiers. uso: controls.py <Souldiers_Data>"""
import sys, glob, os
import UnityPy
from concurrent.futures import ProcessPoolExecutor

KEYS = ("m_sAxisName", "m_eControlSetType", "m_eInputCommandSel", "m_cInputElementDef")

def scan(f):
    out = []
    raw = open(f, "rb").read()
    try:
        env = UnityPy.load(raw)
    except Exception as e:
        return [f"{os.path.basename(f)} ERRO {e}"]
    for o in env.objects:
        if o.type.name != "MonoBehaviour" or not o.serialized_type or not o.serialized_type.node:
            continue
        names = {n.m_Name for n in o.serialized_type.node.traverse()} if hasattr(o.serialized_type.node, "traverse") else None
        if names is not None and not names & set(KEYS):
            continue
        t = o.read_typetree()
        if "m_sAxisName" in t:
            k = t.get("m_KeyCodeSel") or {}
            e = t.get("m_InputDeviceElementSel") or {}
            go = t["m_GameObject"]["m_PathID"]
            name = next((x.read_typetree()["m_Name"] for x in o.assets_file.objects.values() if x.path_id == go), "?")
            out.append(f"{os.path.basename(f)[:8]} ELEM {name} elem={e.get('referencedEnumValue')} key={k.get('referencedEnumValue')} axis={t['m_sAxisName']} sign={t['m_eAxisSign']}")
        elif "m_eControlSetType" in t:
            out.append(f"{os.path.basename(f)[:8]} SET id={t.get('m_sID')} type={t['m_eControlSetType']} default={t.get('m_bDefaultController')} tags={t.get('m_vControllerTag')}")
    return out

if __name__ == "__main__":
    fs = sorted(glob.glob(sys.argv[1] + "/StreamingAssets/aa/StandaloneWindows64/*.bundle"), key=os.path.getsize)
    with ProcessPoolExecutor(4) as p:
        for r in p.map(scan, fs, chunksize=16):
            for l in r: print(l)
