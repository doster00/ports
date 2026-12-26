"""Copy of a package without the port menu. usage: package_nomenu.py <in.zip> <out.zip> <version>"""
import sys, re, zipfile
src, dst, ver = sys.argv[1:]
with zipfile.ZipFile(src) as a, zipfile.ZipFile(dst, 'w', zipfile.ZIP_DEFLATED) as z:
    for n in a.namelist():
        d = a.read(n)
        if n.startswith('kynseed/menu/') or n == 'kynseed/licenses/DejaVu.txt': continue
        if n == 'Kynseed.sh':
            t, k = re.subn(r'# Menu: start the game.*?\nfi\n\n', '', d.decode(), flags=re.S); assert k == 1 and 'portmenu' not in t and 'NOMENU' not in t; d = t.encode()
        if n == 'kynseed/README.md':
            t, k = re.subn(r'\n## [^\n]*[Mm]enu[^\n]*\n.*?(?=\n## |\Z)', '', d.decode(), flags=re.S); t = t.replace(', `setup.txt` and `menu.txt`', ' and `setup.txt`').replace(', DejaVu fonts (menu)', ''); d = t.encode(); print('README sections removed:', k, '| still mentions menu:', 'menu' in t.lower())
        if n == 'kynseed/tools/version.txt': d = (ver + '\n').encode()
        z.writestr(a.getinfo(n), d)
