"""Comando do jogo -> elemento do controle, no perfil PC_XBOX. uso: entries.py <bundle 65cc6e45...>"""
import sys, UnityPy
env = UnityPy.load(sys.argv[1]); T = {}
for o in env.objects:
    if o.type.name in ("MonoBehaviour", "GameObject", "Transform", "RectTransform"): T[o.path_id] = (o.type.name, o.read_typetree())
go = lambda t: T[t["m_GameObject"]["m_PathID"]][1]["m_Name"]
root = {}
for i, (n, t) in T.items():
    if n == "Transform": root[t["m_GameObject"]["m_PathID"]] = i
def top(g):
    i = root.get(g); 
    while i and T[i][1]["m_Father"]["m_PathID"] in T: i = T[i][1]["m_Father"]["m_PathID"]
    return T[T[i][1]["m_GameObject"]["m_PathID"]][1]["m_Name"] if i else "?"
for i, (n, t) in T.items():
    if n == "MonoBehaviour" and "m_cInputElementDef" in t:
        e = T.get(t["m_cInputElementDef"]["m_PathID"])
        print(top(t["m_GameObject"]["m_PathID"]), go(t), "->", go(e[1]) if e else t["m_cInputElementDef"], {k: v for k, v in t.items() if "ommand" in k})
