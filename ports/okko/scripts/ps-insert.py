# Testa a árvore 6000.3.0f1 do PlayerSettings com campos int extras inseridos depois de um campo
# Uso: ps-insert.py <globalgamemanagers> <campo-âncora> <n-ints>
import sys, copy, UnityPy
from UnityPy.helpers import Tpk, TypeTreeHelper
from UnityPy.helpers.Tpk import UnityVersion
from UnityPy.streams import EndianBinaryReader

env = UnityPy.load(sys.argv[1])
raw = [o for o in env.objects if o.type.name == "PlayerSettings"][0].get_raw_data()
n = Tpk.get_typetree_node(129, UnityVersion.from_str("6000.3.0f1"))
anchor, k = sys.argv[2], int(sys.argv[3])
tmpl = [c for c in n.m_Children if c.m_Type == "int"][0]
i = [j for j, c in enumerate(n.m_Children) if c.m_Name == anchor][0]
for x in range(k):
    n.m_Children.insert(i + 1 + x, tmpl)
if len(sys.argv) > 4:
    stmpl = [c for c in n.m_Children if c.m_Name == "tvOSBundleVersion"][0]
    j = [j for j, c in enumerate(n.m_Children) if c.m_Name == sys.argv[4]][0]
    n.m_Children.insert(j, stmpl)
cfg = TypeTreeHelper.TypeTreeConfig(as_dict=True)
r = EndianBinaryReader(raw, endian="<")
d = {}
for c in n.m_Children:
    p = r.Position
    try:
        v = TypeTreeHelper.read_value(c, r, cfg)
        if 700 <= p <= 1076: print(f"{p:5} {c.m_Type} {c.m_Name} = {repr(v)[:60]}")
        d[c.m_Name if c is not tmpl or c.m_Name not in d else f"novo@{p}"] = v
    except Exception as e:
        print("FALHA em", c.m_Name, p); break
print("fim", r.Position, "de", len(raw))
for f in [k for k in d if k.startswith("novo")] + ["androidDisplayOptions", "androidBlitType", "androidDefaultWindowWidth",
          "androidDefaultWindowHeight", "macAppStoreCategory", "bundleVersion", "visionOSBundleVersion",
          "metroInputSource", "xboxOneResolution", "vulkanNumSwapchainBuffers"]:
    if f in d: print(f, "=", repr(d[f])[:60])
print("ultimos", list(d)[-5:])
