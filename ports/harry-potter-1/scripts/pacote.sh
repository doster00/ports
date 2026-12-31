#!/bin/bash
# pacote.sh VERSAO [push]: monta dist/hp1ss-VERSAO.zip (sem arquivos do disco) e, com push, instala no R36S (nao toca em gamedata/saves)
# VERSAO: testNN (build NN), ALPHA-N (build 100+N) ou X.Y.Z (build X*10000+Y*100+Z), sempre acima dos ja instalados
# ATENCAO: o binario hp1ss leva o codigo do jogo traduzido. O pacote e de uso proprio; publicar so com decisao do doster00 (STATUS.md).
set -e; cd /d/Projetos/ports/hp1-xbox; V=$1; [ -n "$V" ]; T=dist/stage
MENU=${PORTMENU:-/d/Projetos/claude/tools/device/portmenu}
rm -rf $T; mkdir -p $T; cp -r port/. $T/; mkdir -p $T/hp1ss/{menu,gamedata,saves,licenses}
cp build/hp1 $T/hp1ss/hp1ss; cp build/licenses/* $T/hp1ss/licenses/
cp "$MENU/portmenu.py" "$MENU/font.bin" $T/hp1ss/menu/; cp "$MENU/DejaVu-LICENSE.txt" $T/hp1ss/licenses/DejaVu.txt
sed -i "s/@VERSION@/$V/" "$T/Harry Potter and the Sorcerers Stone.sh"
python - "$V" <<'P'
import sys,json,zipfile,pathlib,re
V=sys.argv[1]; m=re.fullmatch(r'(test|ALPHA-)(\d+)', V); n=re.fullmatch(r'(\d+)\.(\d+)\.(\d+)', V); assert m or n, 'versao: testNN, ALPHA-N ou X.Y.Z'
B=int(m.group(2))+(100 if m.group(1)=='ALPHA-' else 0) if m else int(n.group(1))*10000+int(n.group(2))*100+int(n.group(3))
T=pathlib.Path('dist/stage'); r=T/'hp1ss/README.md'; s=pathlib.Path('dist/screens.md')
r.write_text(r.read_text(encoding='utf-8').replace('@VERSION@', V).replace('@SCREENS@', s.read_text(encoding='utf-8').strip() if s.exists() else 'Not tested yet.'),encoding='utf-8',newline='\n')
menu={"port":"hp1ss","title":"Harry Potter 1","version":V,"build":B,"folder":"hp1ss","accent":"#8c1f28",
      "feed":"https://raw.githubusercontent.com/doster00/ports/main/updates/hp1ss.json","log_url":"https://port-logs.doster00.workers.dev/log",
      "logs":["log.txt","log.1.txt","log.2.txt","menu.txt","port.env"],"keep":["gamedata","saves","port.env","keepes","shcache.bin","menu.cfg"]}
json.dump(menu,open(T/'hp1ss/menu/menu.json','w',newline='\n'),indent=1)
(T/'hp1ss/menu/files.txt').write_text('')
names=[]
for f in sorted(T.rglob('*')):
    n=f.relative_to(T).as_posix()
    if f.is_dir(): continue
    assert f.suffix.lower() not in ('.iso','.xbe','.hog','.xmv','.wma','.cpp') and (f.suffix!='.bin' or n=='hp1ss/menu/font.bin'), n
    if f.suffix in ('.sh','.py'): assert b'\r' not in f.read_bytes(), n+': CRLF'
    names.append(n)
(T/'hp1ss/menu/files.txt').write_text('\n'.join(sorted(names))+'\n',newline='\n')
out=pathlib.Path(f'dist/hp1ss-{V}.zip')
with zipfile.ZipFile(out,'w',zipfile.ZIP_DEFLATED) as z:
    for f in sorted(T.rglob('*')):
        n=f.relative_to(T).as_posix()
        if f.is_dir():
            if n.endswith(('gamedata','saves')): z.writestr(n+'/','')
            continue
        i=zipfile.ZipInfo(n); i.compress_type=zipfile.ZIP_DEFLATED; i.external_attr=(0o755 if n.endswith(('.sh','.py','/hp1ss')) else 0o644)<<16
        z.writestr(i,f.read_bytes())
print(out,out.stat().st_size,'build',B,len(names),'files')
P
if [ "$2" = push ]; then H=ark@${IP:-$CONSOLE_IP}
  tar c -C $T --exclude=gamedata --exclude=saves . | ssh $H 'pgrep -x hp1ss && { echo jogo aberto; exit 1; }; cd /roms/ports && tar x --no-same-owner --no-same-permissions; mkdir -p hp1ss/saves hp1ss/gamedata; ls -la hp1ss; sha1sum hp1ss/hp1ss'
fi
