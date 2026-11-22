import io
import json
import pathlib
import sys
import urllib.request
import urllib.error
import uuid
import zipfile

ROOT=pathlib.Path(__file__).resolve().parent
SHA='574678c7d44be490d874fbed2d0ae6211feec4d9'
SERVER='https://build.defold.com'
platform=sys.argv[1]
jobfile=ROOT/'engine'/('build-'+platform+'.json')
if len(sys.argv)>2 and sys.argv[2]=='poll':
    job=json.loads(jobfile.read_text())
    jobid=job['id']
    status=urllib.request.urlopen(SERVER+'/job_status?jobId='+jobid,timeout=30).read().decode()
    print('status',status)
    if status.strip()!='0':
        data=urllib.request.urlopen(SERVER+'/job_result?jobId='+jobid,timeout=60).read()
        path=ROOT/'engine'/('custom-'+platform+('.zip' if status.strip()=='1' else '.log'))
        path.write_bytes(data)
        print(path,len(data))
        if status.strip()!='1': print(data.decode(errors='replace')[-7000:])
        else:
            with zipfile.ZipFile(io.BytesIO(data)) as z:
                print(z.namelist())
                for n in z.namelist():
                    if n=='dmengine':
                        target=ROOT/'engine'/('custom-'+platform)
                        target.write_bytes(z.read(n));target.chmod(0o755)
    sys.exit()
manifest='''context:
  baseVariant: debug
platforms:
  common:
    context:
      symbols: [ScriptFont]
'''
if platform=='x86_64-linux':
    manifest=manifest.replace('baseVariant: debug','baseVariant: headless')
(ROOT/'engine'/('app-'+platform+'.manifest')).write_text(manifest)
boundary='----apkport'+uuid.uuid4().hex
body=(f'--{boundary}\r\nContent-Disposition: form-data; name="app.manifest"; filename="app.manifest"\r\nContent-Type: application/octet-stream\r\n\r\n'+manifest+f'\r\n--{boundary}--\r\n').encode()
req=urllib.request.Request(SERVER+'/build_async/'+platform+'/'+SHA,data=body,headers={'Content-Type':'multipart/form-data; boundary='+boundary,'User-Agent':'apkport-study'})
try:
    with urllib.request.urlopen(req,timeout=60) as r:
        jobid=r.read().decode().strip()
    jobfile.write_text(json.dumps({'id':jobid,'platform':platform,'sha':SHA}))
    print('submitted',jobid)
except urllib.error.HTTPError as e:
    print(e,e.read().decode(errors='replace')[:4000])
