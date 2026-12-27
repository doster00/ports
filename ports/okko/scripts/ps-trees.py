# Lê o PlayerSettings do globalgamemanagers (Unity 6000.3.26f1, sem type tree) com as árvores do tpk
# de várias versões e diz qual consome exatamente o objeto (15/12/2026, falha read_str no android-data).
import sys, UnityPy
from UnityPy.helpers import Tpk, TypeTreeHelper
from UnityPy.helpers.Tpk import UnityVersion
from UnityPy.streams import EndianBinaryReader

env = UnityPy.load(sys.argv[1])
obj = [o for o in env.objects if o.type.name == "PlayerSettings"][0]
raw = obj.get_raw_data()
print("bytes", len(raw))
for v in sys.argv[2:]:
    node = Tpk.get_typetree_node(129, UnityVersion.from_str(v))
    r = EndianBinaryReader(raw, endian="<")
    try:
        TypeTreeHelper.read_typetree(node, r, as_dict=True)
        print(v, "consumiu", r.Position, "de", len(raw))
    except Exception as e:
        print(v, "FALHA", str(e)[:60], "pos", r.Position)
