"""usage: gen_mg_csproj.py <MonoGame.Framework.definition> <MonoGame.Framework dir> <out.csproj>"""
import re, sys, os
d, src, out = sys.argv[1:]
SVC = {'OpenGLGraphics', 'OpenALAudio'}
files = []
for m in re.finditer(r'<Compile Include="([^"]+)"\s*(/>|>(.*?)</Compile>)', open(d, encoding='utf-8-sig').read(), re.S):
    f, body = m.group(1), m.group(3) or ''
    g = lambda t: [x.strip() for x in ((re.search('<%s>(.*?)</%s>' % (t, t), body, re.S) or [0, ''])[1]).split(',') if x.strip()]
    inc, exc, svc = g('Platforms'), g('ExcludePlatforms'), g('Services')
    if inc and 'Linux' not in inc: continue
    if 'Linux' in exc: continue
    if svc and not set(svc) & SVC: continue
    if 'OggStream' in f or 'NVorbis' in f: continue
    files.append(f.replace('\\', '/'))
rel = os.path.relpath(src, os.path.dirname(out)).replace('\\', '/')
miss = [f for f in files if not os.path.exists(os.path.join(src, f))]
print(len(files), 'files, missing', miss)
files = [f for f in files if f not in miss]
open(out, 'w', newline='\n').write('''<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net472</TargetFramework>
    <AssemblyName>MonoGame.Framework</AssemblyName>
    <RootNamespace>Microsoft.Xna.Framework</RootNamespace>
    <DefineConstants>TRACE;LINUX;OPENGL;GLES;OPENAL;DESKTOPGL;SUPPORTS_EFX;NET45$(KynDefs)</DefineConstants>
    <AllowUnsafeBlocks>true</AllowUnsafeBlocks>
    <EnableDefaultItems>false</EnableDefaultItems>
    <GenerateAssemblyInfo>false</GenerateAssemblyInfo>
    <LangVersion>latest</LangVersion>
    <Optimize>true</Optimize><DebugType>none</DebugType>
    <NoWarn>$(NoWarn);CS1591;CS0436;CS1570;CS1572;CS1573;CS1574;CS0169;CS0649;CS0414;CS0067;CS3021;CS3001;CS3002;CS3003;CS0618;CS0219;CS0168;CS0162;CS1587;CS0108;CS0109;CS0659;CS0661;SYSLIB0003</NoWarn>
  </PropertyGroup>
  <ItemGroup>
    <Reference Include="System.Runtime.Serialization" />
    <Compile Include="*.cs" />
    <EmbeddedResource Include="%s/MonoGame.bmp" LogicalName="MonoGame.bmp" />
    <EmbeddedResource Include="%s/Graphics/Effect/Resources/*.ogl.mgfxo" LogicalName="Microsoft.Xna.Framework.Graphics.Effect.Resources.%%(Filename)%%(Extension)" />
    <EmbeddedResource Include="%s/../ThirdParty/SDL_GameControllerDB/gamecontrollerdb.txt" LogicalName="gamecontrollerdb.txt" Condition="Exists('%s/../ThirdParty/SDL_GameControllerDB/gamecontrollerdb.txt')" />
''' % (rel, rel, rel, rel) + ''.join('    <Compile Include="%s/%s" Link="mg/%s" />\n' % (rel, f, f) for f in files) + '  </ItemGroup>\n</Project>\n')
