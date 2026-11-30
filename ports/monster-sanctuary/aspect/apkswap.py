# apkswap.py <apk> <entry> <new file> <out apk>: copy the APK, replacing one entry, keeping every
# entry's data 4-byte aligned (zipalign style padding in the local header extra field).
import sys, zipfile, shutil
src, entry, newf, out = sys.argv[1:5]
zi = zipfile.ZipFile(src)
with zipfile.ZipFile(out, "w", allowZip64=True) as zo:
    for i in zi.infolist():
        n = zipfile.ZipInfo(i.filename, i.date_time)
        n.compress_type = i.compress_type; n.external_attr = i.external_attr; n.create_system = i.create_system
        off = zo.fp.tell(); hl = 30 + len(i.filename.encode())
        n.extra = b"\0" * ((-(off + hl)) % 4)
        data_src = open(newf, "rb") if i.filename == entry else zi.open(i)
        with data_src as r, zo.open(n, "w", force_zip64=False) as w:
            shutil.copyfileobj(r, w, 1 << 20)
zo2 = zipfile.ZipFile(out); bad = zo2.testzip(); print("testzip:", bad)
print("entries", len(zo2.infolist()), "replaced", zo2.getinfo(entry).file_size)
