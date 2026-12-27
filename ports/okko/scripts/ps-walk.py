# Percorre o PlayerSettings campo a campo com a árvore de uma versão do tpk, mostrando posição e valor
# (para achar onde o layout do 6000.3.26f1 diverge). Uso: ps-walk.py <globalgamemanagers> <versão> [pular campo ...]
import sys, UnityPy
from UnityPy.helpers import Tpk, TypeTreeHelper
from UnityPy.helpers.Tpk import UnityVersion
from UnityPy.streams import EndianBinaryReader

env = UnityPy.load(sys.argv[1])
raw = [o for o in env.objects if o.type.name == "PlayerSettings"][0].get_raw_data()
n = Tpk.get_typetree_node(129, UnityVersion.from_str(sys.argv[2]))
skip = set(sys.argv[3:])
cfg = TypeTreeHelper.TypeTreeConfig(as_dict=True)
r = EndianBinaryReader(raw, endian="<")
for c in n.m_Children:
    if c.m_Name in skip:
        continue
    p = r.Position
    try:
        v = TypeTreeHelper.read_value(c, r, cfg)
    except Exception as e:
        print(f"{p:5} {c.m_Type} {c.m_Name}: FALHA {str(e)[:50]}")
        break
    s = repr(v)
    print(f"{p:5} {c.m_Type} {c.m_Name} = {s[:70]}")
print("fim", r.Position, "de", len(raw))
