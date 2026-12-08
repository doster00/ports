#:package Mono.Cecil@0.11.6
// olija-input.cs IN_DLL OUT_DLL
// No player Android (ua_host), XboxOneInput.ConfigureActiveControllers deixa os 8 controles nulos
// (`if (Application.platform != Android) item = new BSXboxOneController(i)`), e todo Update de entrada
// e a tela de carregamento dão NullReferenceException a cada quadro (o jogo fica preso no carregamento).
// O patch troca a leitura de Application.platform nesse método por 0 (WindowsEditor/OSXEditor ≠ Android):
// os controles são criados como no PC; eles leem o Rewired, que o asmpatch rewired-android já põe no Android.
using System;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

var rp = new ReaderParameters { ReadingMode = ReadingMode.Immediate };
var res = new DefaultAssemblyResolver(); res.AddSearchDirectory(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(args[0])));
rp.AssemblyResolver = res;
using var m = ModuleDefinition.ReadModule(args[0], rp);
var t = m.GetType("XboxOneInput") ?? throw new Exception("XboxOneInput não encontrado");
var meth = t.Methods.Single(x => x.Name == "ConfigureActiveControllers");
int n = 0;
foreach (var i in meth.Body.Instructions.ToList())
    if (i.OpCode == OpCodes.Call && i.Operand is MethodReference r && r.Name == "get_platform" && r.DeclaringType.Name == "Application")
    { i.OpCode = OpCodes.Ldc_I4_0; i.Operand = null; n++; }
Console.WriteLine($"olija-input: {n} leitura(s) de Application.platform trocadas por 0");
// MLoader.Awake: MDataModel.PreallocateMDMDs(2000000) põe ~2 milhões de MDataModelData (~160 MB com ponteiros,
// numa lista encadeada) no heap do Mono; no R36S (1 GB) parte vai para o swap e cada GC completo leva ~9 s.
// O pool cresce sozinho (NewMDMD faz `new` quando vazio): pré-aloca só OLIJA_MDMD (padrão 200000).
int pre = int.Parse(Environment.GetEnvironmentVariable("OLIJA_MDMD") ?? "200000");
var aw = m.GetType("MLoader").Methods.Single(x => x.Name == "Awake");
int k = 0;
foreach (var i in aw.Body.Instructions)
    if (i.OpCode == OpCodes.Ldc_I4 && (int)i.Operand == 2000000 && i.Next.Operand is MethodReference r2 && r2.Name == "PreallocateMDMDs")
    { i.Operand = pre; k++; }
Console.WriteLine($"olija-input: PreallocateMDMDs 2000000 -> {pre} ({k})");
// PreloadAllImages (campo da cena) faz o carregamento inicial decodificar as texturas de todos os tipos do projeto
// (12 mil PNGs): no R36S a memória acaba antes do fim (OOM aos ~185 s). Desligado, o motor carrega/descarrega as
// texturas por layout em doChangeLayout (o caminho que ele já tem). OLIJA_PRELOAD=1 mantém o valor da cena.
if (Environment.GetEnvironmentVariable("OLIJA_PRELOAD") != "1" && !aw.Body.Instructions.Any(i => i.OpCode == OpCodes.Stfld && i.Operand is FieldReference f0 && f0.Name == "PreloadAllImages"))
{
    var fld = m.GetType("MLoader").Fields.Single(x => x.Name == "PreloadAllImages");
    var ilp = aw.Body.GetILProcessor(); var ret = aw.Body.Instructions.Last(i => i.OpCode == OpCodes.Ret);
    ilp.InsertBefore(ret, ilp.Create(OpCodes.Ldarg_0));
    ilp.InsertBefore(ret, ilp.Create(OpCodes.Ldc_I4_0));
    ilp.InsertBefore(ret, ilp.Create(OpCodes.Stfld, fld));
    k++; Console.WriteLine("olija-input: PreloadAllImages = false no fim de MLoader.Awake");
}
// MAudioLoader.LoadClip carrega os 1290 OGG (131 MB) na abertura com UnityWebRequestMultimedia sem streaming:
// a Unity decodifica cada um para PCM na RAM (>1 GB), e o R36S morre por OOM logo depois do projeto.
// compressed = true mantém o Vorbis na memória e decodifica ao tocar. OLIJA_PCM=1 deixa como está.
var lc = m.GetType("MAudioLoader").Methods.Single(x => x.Name == "LoadClip");
if (Environment.GetEnvironmentVariable("OLIJA_PCM") != "1" && !lc.Body.Instructions.Any(i => i.Operand is MethodReference q && q.Name == "set_compressed"))
{
    var ss = lc.Body.Instructions.Single(i => i.Operand is MethodReference q && q.Name == "set_streamAudio");
    var setc = m.ImportReference(((MethodReference)ss.Operand).DeclaringType.Resolve().Methods.Single(x => x.Name == "set_compressed"));
    var cast = ss.Previous.Previous;   // castclass DownloadHandlerAudioClip; ldarg stream; callvirt set_streamAudio
    if (cast.OpCode != OpCodes.Castclass) throw new Exception("LoadClip: IL inesperado antes de set_streamAudio: " + cast);
    var ilc = lc.Body.GetILProcessor();
    ilc.InsertAfter(cast, ilc.Create(OpCodes.Callvirt, setc));
    ilc.InsertAfter(cast, ilc.Create(OpCodes.Ldc_I4_1));
    ilc.InsertAfter(cast, ilc.Create(OpCodes.Dup));
    k++; Console.WriteLine("olija-input: LoadClip carrega o áudio comprimido (DownloadHandlerAudioClip.compressed = true)");
}
// OLIJA_STREAM=1 (experimento, desligado): streamAudio = true sempre. Testado no R36S em 06/12: não muda o OOM
// (o crescimento depois do projeto não era o áudio: renomear Files/ não mudou nada).
var ssa = lc.Body.Instructions.Single(i => i.Operand is MethodReference q && q.Name == "set_streamAudio");
if (Environment.GetEnvironmentVariable("OLIJA_STREAM") == "1" && ssa.Previous.OpCode != OpCodes.Ldc_I4_1)
{
    if (ssa.Previous.OpCode != OpCodes.Ldarg_2 && ssa.Previous.OpCode != OpCodes.Ldarg_S) throw new Exception("LoadClip: esperado ldarg stream antes de set_streamAudio: " + ssa.Previous);
    ssa.Previous.OpCode = OpCodes.Ldc_I4_1; ssa.Previous.Operand = null;
    k++; Console.WriteLine("olija-input: LoadClip sempre com streamAudio = true");
}
// MRuntime.loadTexture: `new WWW("file:///...")` + LoadImageIntoTexture, sem Dispose: o buffer nativo de cada PNG
// fica até o finalizador, e nessa fase o GC não roda (heap gerenciado parado). Dispose logo após LoadImageIntoTexture.
var lt = m.GetType("MRuntime").Methods.Single(x => x.Name == "loadTexture");
if (Environment.GetEnvironmentVariable("OLIJA_WWWLEAK") != "1" && !lt.Body.Instructions.Any(i => i.Operand is MethodReference q && q.Name == "Dispose" && q.DeclaringType.Name == "WWW"))
{
    var li = lt.Body.Instructions.Single(i => i.Operand is MethodReference q && q.Name == "LoadImageIntoTexture");
    var ldw = li.Previous.Previous;   // ldloc wWW; ldloc texture2D; callvirt LoadImageIntoTexture
    if (!ldw.OpCode.Name.StartsWith("ldloc")) throw new Exception("loadTexture: IL inesperado: " + ldw);
    var wwwT = ((MethodReference)li.Operand).DeclaringType.Resolve();
    var disp = m.ImportReference(wwwT.Methods.Single(x => x.Name == "Dispose" && !x.HasParameters));
    var ilt = lt.Body.GetILProcessor();
    ilt.InsertAfter(li, ilt.Create(OpCodes.Callvirt, disp));
    ilt.InsertAfter(li, ldw.Operand is VariableDefinition vd ? ilt.Create(ldw.OpCode, vd) : ilt.Create(ldw.OpCode));
    k++; Console.WriteLine("olija-input: loadTexture descarta o WWW depois de LoadImageIntoTexture");
}
// MRuntime.FindEventSheetRecursiveTypes: para cada evento j de cada sheet, percorre o dicionário inteiro de tipos e faz
// SheetTypesToLoadList.Add de todos de novo: a lista cresce eventos x tipos, com repetições (no R36S a memória sobe
// ~14 MB/s até o OOM, ~165-200 s). A lista só é lida como conjunto (MLayout.SearchForTypesToLoad: types[x] = true),
// então o Add vira OlijaAddUnique: um Dictionary "já visto" por lista (cada sheet é preenchida de uma vez, em sequência).
var fr = m.GetType("MRuntime").Methods.Single(x => x.Name == "FindEventSheetRecursiveTypes");
if (Environment.GetEnvironmentVariable("OLIJA_DUPS") != "1" && !fr.Body.Instructions.Any(i => i.Operand is MethodReference q && q.Name == "OlijaAddUnique"))
{
    var addI = fr.Body.Instructions.Single(i => i.Operand is MethodReference q && q.Name == "Add" && q.DeclaringType.Name.StartsWith("List"));
    var addRef = (MethodReference)addI.Operand;                       // List<MTypeInstance>.Add
    var listT = addRef.DeclaringType;                                // List<MTypeInstance>
    var dictField = m.GetType("MEventSheet").Fields.Single(x => x.Name == "SheetTypesToLoadDictionary");
    var dictT = (GenericInstanceType)dictField.FieldType;            // Dictionary<MTypeInstance,bool>
    var dictDef = dictT.Resolve();
    MethodReference OnDict(MethodDefinition d)
    {
        var r = new MethodReference(d.Name, d.ReturnType, dictT) { HasThis = d.HasThis };
        foreach (var p in d.Parameters) r.Parameters.Add(new ParameterDefinition(p.ParameterType));
        return m.ImportReference(r);
    }
    var ctor = OnDict(dictDef.Methods.Single(x => x.IsConstructor && !x.IsStatic && x.Parameters.Count == 0));
    var contains = OnDict(dictDef.Methods.Single(x => x.Name == "ContainsKey"));
    var setItem = OnDict(dictDef.Methods.Single(x => x.Name == "set_Item"));
    var rt = m.GetType("MRuntime");
    var fSeen = new FieldDefinition("olijaSeen", FieldAttributes.Private | FieldAttributes.Static, dictT); rt.Fields.Add(fSeen);
    var fList = new FieldDefinition("olijaSeenList", FieldAttributes.Private | FieldAttributes.Static, listT); rt.Fields.Add(fList);
    var h = new MethodDefinition("OlijaAddUnique", MethodAttributes.Private | MethodAttributes.Static | MethodAttributes.HideBySig, m.TypeSystem.Void);
    h.Parameters.Add(new ParameterDefinition("list", ParameterAttributes.None, listT));
    h.Parameters.Add(new ParameterDefinition("t", ParameterAttributes.None, ((GenericInstanceType)listT).GenericArguments[0]));
    rt.Methods.Add(h);
    var il = h.Body.GetILProcessor();
    var same = il.Create(OpCodes.Nop); var ret = il.Create(OpCodes.Ret);
    // if (olijaSeenList != list) { olijaSeenList = list; olijaSeen = new Dictionary<...>(); }
    il.Append(il.Create(OpCodes.Ldsfld, fList)); il.Append(il.Create(OpCodes.Ldarg_0)); il.Append(il.Create(OpCodes.Beq, same));
    il.Append(il.Create(OpCodes.Ldarg_0)); il.Append(il.Create(OpCodes.Stsfld, fList));
    il.Append(il.Create(OpCodes.Newobj, ctor)); il.Append(il.Create(OpCodes.Stsfld, fSeen));
    il.Append(same);
    // if (olijaSeen.ContainsKey(t)) return; olijaSeen[t] = true; list.Add(t);
    il.Append(il.Create(OpCodes.Ldsfld, fSeen)); il.Append(il.Create(OpCodes.Ldarg_1)); il.Append(il.Create(OpCodes.Callvirt, contains)); il.Append(il.Create(OpCodes.Brtrue, ret));
    il.Append(il.Create(OpCodes.Ldsfld, fSeen)); il.Append(il.Create(OpCodes.Ldarg_1)); il.Append(il.Create(OpCodes.Ldc_I4_1)); il.Append(il.Create(OpCodes.Callvirt, setItem));
    il.Append(il.Create(OpCodes.Ldarg_0)); il.Append(il.Create(OpCodes.Ldarg_1)); il.Append(il.Create(OpCodes.Callvirt, addRef));
    il.Append(ret);
    addI.OpCode = OpCodes.Call; addI.Operand = h;
    k++; Console.WriteLine("olija-input: FindEventSheetRecursiveTypes sem repetições em SheetTypesToLoadList (OlijaAddUnique)");
}
// MLoader.ContinueLoadingAudio pré-carrega os 1290 efeitos (getAudioBuffer(src, force_load_into_SFX: true)) logo após o
// projeto: no R36S a memória sobe ~250 MB em 25 s até o OOM (nem compressed nem streamAudio bastaram). Pulamos só essa
// chamada: o som segue registrado em allSoundFiles e a primeira vez que toca o motor o carrega (getAudioInstance ->
// musicBuffers, streaming). OLIJA_PRELOAD_SFX=1 mantém a pré-carga.
var cla = m.GetType("MLoader").Methods.Single(x => x.Name == "ContinueLoadingAudio");
if (Environment.GetEnvironmentVariable("OLIJA_PRELOAD_SFX") != "1")
{
    var gab = cla.Body.Instructions.SingleOrDefault(i => i.Operand is MethodReference q && q.Name == "getAudioBuffer");
    if (gab != null)
    {
        if (gab.Next.OpCode != OpCodes.Pop) throw new Exception("ContinueLoadingAudio: resultado de getAudioBuffer não é descartado: " + gab.Next);
        var ilg = cla.Body.GetILProcessor();
        gab.OpCode = OpCodes.Pop; gab.Operand = null;           // dont_create
        ilg.InsertAfter(gab, ilg.Create(OpCodes.Pop));            // instância (audioInstance)
        ilg.InsertAfter(gab, ilg.Create(OpCodes.Pop));            // src
        ilg.InsertAfter(gab, ilg.Create(OpCodes.Pop));            // force_load_into_SFX
        // (e o Pop original que vinha depois descarta... nada: troque-o por Nop)
        var after = gab.Next.Next.Next.Next;
        if (after.OpCode != OpCodes.Pop) throw new Exception("ContinueLoadingAudio: esperado pop: " + after);
        after.OpCode = OpCodes.Nop;
        k++; Console.WriteLine("olija-input: ContinueLoadingAudio não pré-carrega os efeitos (carga sob demanda)");
    }
}
// MSystem.GetStreamingAssetsFilePath: no Android devolve "jar:file://<dataPath>!assets/...", e MRuntime.loadTexture
// prefixa "file:///": toda textura dá 404 (tela preta/blocos no R36S). Sem o ramo Android, o caminho vem de
// streamingAssetsPath, que o asmpatch streaming-assets já aponta para Game_Data/StreamingAssets ao lado do APK.
var gsa = m.GetType("MSystem").Methods.Single(x => x.Name == "GetStreamingAssetsFilePath");
foreach (var i in gsa.Body.Instructions.ToList())
    if (i.OpCode == OpCodes.Call && i.Operand is MethodReference r3 && r3.Name == "get_platform" && r3.DeclaringType.Name == "Application")
    { i.OpCode = OpCodes.Ldc_I4_0; i.Operand = null; k++; Console.WriteLine("olija-input: GetStreamingAssetsFilePath sem o ramo jar: do Android"); }
// Com caminhos comuns (sem jar:), as leituras do MSystem por UnityWebRequest.Get(caminho) recebem HTML no player Android
// (sem esquema "file://"). ReadAllBytes passa pelo ramo PS4/Switch (File.ReadAllBytes); FileExists/ReadAllText viram
// File.Exists/File.ReadAllText; MAudioLoader.LoadClip ganha "file://" na frente do caminho do áudio.
{
    var ms = m.GetType("MSystem");
    var corlib2 = m.TypeSystem.String.Resolve().Module;
    MethodReference C(string type, string name, params string[] ps) => m.ImportReference(corlib2.GetType(type).Methods.Single(x => x.Name == name && x.Parameters.Count == ps.Length && x.Parameters.Select(p => p.ParameterType.FullName).SequenceEqual(ps)));
    var rab = ms.Methods.Single(x => x.Name == "ReadAllBytes");
    var gp = rab.Body.Instructions.FirstOrDefault(i => i.OpCode == OpCodes.Call && i.Operand is MethodReference r4 && r4.Name == "get_platform");
    if (gp != null) { gp.OpCode = OpCodes.Ldc_I4; gp.Operand = 25; k++; Console.WriteLine("olija-input: MSystem.ReadAllBytes por File.ReadAllBytes (ramo PS4)"); }
    void Body(string name, MethodReference call)
    {
        var md = ms.Methods.Single(x => x.Name == name && x.Parameters.Count == 1);
        if (md.Body.Instructions.Count == 3 && md.Body.Instructions[1].Operand == call) return;
        md.Body.Instructions.Clear(); md.Body.ExceptionHandlers.Clear(); md.Body.Variables.Clear();
        var ilb = md.Body.GetILProcessor();
        ilb.Append(ilb.Create(OpCodes.Ldarg_0)); ilb.Append(ilb.Create(OpCodes.Call, call)); ilb.Append(ilb.Create(OpCodes.Ret));
        k++; Console.WriteLine($"olija-input: MSystem.{name} por {call.DeclaringType.Name}.{call.Name}");
    }
    Body("FileExists", C("System.IO.File", "Exists", "System.String"));
    Body("ReadAllText", C("System.IO.File", "ReadAllText", "System.String"));
    var gsaCall = lc.Body.Instructions.Single(i => i.Operand is MethodReference q && q.Name == "GetStreamingAssetsFilePath");
    if (!(gsaCall.Previous.OpCode == OpCodes.Ldstr && (string)gsaCall.Previous.Operand == "file://") && !lc.Body.Instructions.Any(i => i.OpCode == OpCodes.Ldstr && (string)i.Operand == "file://"))
    {
        // stack: path  ->  "file://" + path   (call String.Concat(string,string) precisa de "file://" antes: usa um local)
        var concat2 = m.ImportReference(m.TypeSystem.String.Resolve().Methods.Single(x => x.Name == "Concat" && x.Parameters.Count == 2 && x.Parameters.All(p => p.ParameterType.FullName == "System.String")));
        var tmp = new VariableDefinition(m.TypeSystem.String); lc.Body.Variables.Add(tmp);
        var ilc2 = lc.Body.GetILProcessor();
        var a1 = ilc2.Create(OpCodes.Stloc, tmp); var a2 = ilc2.Create(OpCodes.Ldstr, "file://"); var a3 = ilc2.Create(OpCodes.Ldloc, tmp); var a4 = ilc2.Create(OpCodes.Call, concat2);
        ilc2.InsertAfter(gsaCall, a4); ilc2.InsertAfter(gsaCall, a3); ilc2.InsertAfter(gsaCall, a2); ilc2.InsertAfter(gsaCall, a1);
        k++; Console.WriteLine("olija-input: LoadClip usa file:// + caminho");
    }
}
// SteamFunctions: saves no Steam Remote Storage (sem Steam: InvalidOperationException a cada leitura, tela parada).
// ReadFile/WriteFile/WriteFileAsync/FileExists passam a usar <persistentDataPath>/steam/<arquivo>; UnlockAchievement -> false.
var sf = m.GetType("SteamFunctions");
if (Environment.GetEnvironmentVariable("OLIJA_STEAMSAVE") != "1" && !sf.Methods.Any(x => x.Name == "OlijaPath"))
{
    var corlib = m.TypeSystem.String.Resolve().Module;
    var coreM = m.AssemblyResolver.Resolve(AssemblyNameReference.Parse("UnityEngine.CoreModule")).MainModule;
    MethodReference M(ModuleDefinition mod, string type, string name, params string[] ps) => m.ImportReference(mod.GetType(type).Methods.Single(x => x.Name == name && x.Parameters.Count == ps.Length && x.Parameters.Select(p => p.ParameterType.FullName).SequenceEqual(ps)));
    var pdp = M(coreM, "UnityEngine.Application", "get_persistentDataPath");
    var comb3 = M(corlib, "System.IO.Path", "Combine", "System.String", "System.String", "System.String");
    var gdn = M(corlib, "System.IO.Path", "GetDirectoryName", "System.String");
    var mkd = M(corlib, "System.IO.Directory", "CreateDirectory", "System.String");
    var fex = M(corlib, "System.IO.File", "Exists", "System.String");
    var frd = M(corlib, "System.IO.File", "ReadAllBytes", "System.String");
    var fwr = M(corlib, "System.IO.File", "WriteAllBytes", "System.String", "System.Byte[]");
    // static string OlijaPath(string f) { var p = Path.Combine(persistentDataPath, "steam", f); Directory.CreateDirectory(Path.GetDirectoryName(p)); return p; }
    var op = new MethodDefinition("OlijaPath", MethodAttributes.Private | MethodAttributes.Static | MethodAttributes.HideBySig, m.TypeSystem.String);
    op.Parameters.Add(new ParameterDefinition("f", ParameterAttributes.None, m.TypeSystem.String));
    sf.Methods.Add(op);
    var ilo = op.Body.GetILProcessor();
    ilo.Append(ilo.Create(OpCodes.Call, pdp)); ilo.Append(ilo.Create(OpCodes.Ldstr, "steam")); ilo.Append(ilo.Create(OpCodes.Ldarg_0)); ilo.Append(ilo.Create(OpCodes.Call, comb3));
    ilo.Append(ilo.Create(OpCodes.Dup)); ilo.Append(ilo.Create(OpCodes.Call, gdn)); ilo.Append(ilo.Create(OpCodes.Call, mkd)); ilo.Append(ilo.Create(OpCodes.Pop));
    ilo.Append(ilo.Create(OpCodes.Ret));
    ILProcessor Reset(string name, int nparams)
    {
        var md = sf.Methods.Single(x => x.Name == name && x.Parameters.Count == nparams);
        md.Body.Instructions.Clear(); md.Body.ExceptionHandlers.Clear(); md.Body.Variables.Clear();
        return md.Body.GetILProcessor();
    }
    // byte[] ReadFile(string f) { var p = OlijaPath(f); return File.Exists(p) ? File.ReadAllBytes(p) : null; }
    var il1 = Reset("ReadFile", 1); var no = il1.Create(OpCodes.Ldnull);
    il1.Append(il1.Create(OpCodes.Ldarg_1)); il1.Append(il1.Create(OpCodes.Call, op)); il1.Append(il1.Create(OpCodes.Dup)); il1.Append(il1.Create(OpCodes.Call, fex));
    var popNo = il1.Create(OpCodes.Pop);
    il1.Append(il1.Create(OpCodes.Brfalse, popNo)); il1.Append(il1.Create(OpCodes.Call, frd)); il1.Append(il1.Create(OpCodes.Ret));
    il1.Append(popNo); il1.Append(no); il1.Append(il1.Create(OpCodes.Ret));
    foreach (var wn in new[] { "WriteFile", "WriteFileAsync" })
    {   // void WriteFile(string f, byte[] d) { File.WriteAllBytes(OlijaPath(f), d); }
        var il2 = Reset(wn, 2);
        il2.Append(il2.Create(OpCodes.Ldarg_1)); il2.Append(il2.Create(OpCodes.Call, op)); il2.Append(il2.Create(OpCodes.Ldarg_2)); il2.Append(il2.Create(OpCodes.Call, fwr)); il2.Append(il2.Create(OpCodes.Ret));
    }
    var il3 = Reset("FileExists", 1);   // bool FileExists(string f) => File.Exists(OlijaPath(f));
    il3.Append(il3.Create(OpCodes.Ldarg_1)); il3.Append(il3.Create(OpCodes.Call, op)); il3.Append(il3.Create(OpCodes.Call, fex)); il3.Append(il3.Create(OpCodes.Ret));
    var il4 = Reset("UnlockAchievement", 1);   // bool UnlockAchievement(string a) => false;
    il4.Append(il4.Create(OpCodes.Ldc_I4_0)); il4.Append(il4.Create(OpCodes.Ret));
    k++; Console.WriteLine("olija-input: SteamFunctions grava/lê saves em persistentDataPath/steam (sem Steam Cloud); conquistas desligadas");
}
// ---- Memória do heap do Mono (censo t24 no R36S, 06/12: 410 MB vivos de 480 MB de heap; captures/t24/log.txt)
// (a) MDataModelData (1,9 milhão vivos) e MSelectionList (102 mil) têm finalizador vazio (`~X() {}`): a Mono registra
//     cada objeto na fila de finalização do Boehm (memória fora da classe, GC mais lento, objeto sobrevive a mais uma
//     coleta). Sem o método Finalize o comportamento é o mesmo (o corpo é vazio). OLIJA_FINALIZERS=1 mantém.
if (Environment.GetEnvironmentVariable("OLIJA_FINALIZERS") != "1")
    foreach (var tn in new[] { "MDataModel/MDataModelData", "MSelectionList" })
    {
        var ty = tn.Contains('/') ? m.GetType(tn.Split('/')[0]).NestedTypes.Single(x => x.Name == tn.Split('/')[1]) : m.GetType(tn);
        var fin = ty.Methods.SingleOrDefault(x => x.Name == "Finalize" && !x.HasParameters);
        if (fin == null) continue;
        var real = fin.Body.Instructions.Where(i => i.OpCode != OpCodes.Nop && i.OpCode != OpCodes.Ret && i.OpCode != OpCodes.Leave && i.OpCode != OpCodes.Leave_S && i.OpCode != OpCodes.Endfinally && i.OpCode != OpCodes.Ldarg_0
            && !(i.OpCode == OpCodes.Call && i.Operand is MethodReference fr0 && fr0.Name == "Finalize")).ToList();
        if (real.Count > 0) throw new Exception($"{tn}.Finalize não é vazio: {string.Join("; ", real)}");
        ty.Methods.Remove(fin);
        k++; Console.WriteLine($"olija-input: {tn} sem finalizador (era vazio)");
    }
// (b) `new MDataModel()` cria List<MDataModelData>(32): 474 mil arrays de 144 bytes (65 MB) para ~4 itens em média.
//     A List cresce sozinha (dobra); só a capacidade inicial muda. OLIJA_MDCAP (padrão 4; 32 = original).
{
    int cap = int.Parse(Environment.GetEnvironmentVariable("OLIJA_MDCAP") ?? "4");
    var mdc = m.GetType("MDataModel").Methods.Single(x => x.IsConstructor && !x.IsStatic && !x.HasParameters);
    var c32 = mdc.Body.Instructions.SingleOrDefault(i => (i.OpCode == OpCodes.Ldc_I4_S && (sbyte)i.Operand == 32) && i.Next.OpCode == OpCodes.Newobj);
    if (c32 != null && cap != 32) { c32.Operand = (sbyte)cap; k++; Console.WriteLine($"olija-input: MDataModel() List capacidade 32 -> {cap}"); }
}
// (c) MParticlesPlugin.CreateTypeInstance chama PreallocateParticles(16384) para CADA tipo de partícula: 26 tipos =
//     425.984 MParticle (26 MB) num pool estático que cresce sozinho (allocateParticle faz `new` quando vazio).
//     OLIJA_PARTICLES por tipo (padrão 1024).
{
    int np = int.Parse(Environment.GetEnvironmentVariable("OLIJA_PARTICLES") ?? "1024");
    var cti = m.GetType("MParticlesPlugin").Methods.Single(x => x.Name == "CreateTypeInstance");
    foreach (var i in cti.Body.Instructions)
        if (i.OpCode == OpCodes.Ldc_I4 && (int)i.Operand == 16384 && i.Next.Operand is MethodReference pr && pr.Name == "PreallocateParticles")
        { i.Operand = np; k++; Console.WriteLine($"olija-input: PreallocateParticles 16384 -> {np} por tipo"); }
}
// (d) PreallocateSolStates(100000): 100 mil MSolState + MSelectionList + MInstance[] (~14 MB); allocSolStateObject faz
//     `new` quando a pilha esvazia. OLIJA_SOLSTATES (padrão 10000).
{
    int ns = int.Parse(Environment.GetEnvironmentVariable("OLIJA_SOLSTATES") ?? "10000");
    foreach (var md in m.GetType("MSelectionListPool").Methods.Where(x => x.HasBody))
        foreach (var i in md.Body.Instructions)
            if (i.OpCode == OpCodes.Ldc_I4 && (int)i.Operand == 100000 && i.Next.Operand is MethodReference ps && ps.Name == "PreallocateSolStates")
            { i.Operand = ns; k++; Console.WriteLine($"olija-input: PreallocateSolStates 100000 -> {ns}"); }
}
// (e) MRuntime.LoadInit faz RecursiveCleanMDataModel(projectDataModel) + ClearMDMDPool + GC.Collect, mas os campos
//     MDataModel de MLoadData.Inst (a raiz do Olija.project desserializado, eventSheetData e os cursores do
//     carregamento) continuam apontando para a árvore: ~1,87 milhão de MDataModelData + listas (~175 MB) ficam vivos
//     (censo t25). Fora do carregamento só m_objectNameToObjectDataModel (Dictionary, criação de instâncias) e os
//     dicionários de strings são lidos: esses ficam. Os campos do tipo MDataModel viram null logo após o
//     RecursiveCleanMDataModel, antes do GC.Collect do próprio LoadInit. OLIJA_KEEPPROJECT=1 mantém.
if (Environment.GetEnvironmentVariable("OLIJA_KEEPPROJECT") != "1")
{
    var li2 = m.GetType("MRuntime").Methods.Single(x => x.Name == "LoadInit");
    var rc = li2.Body.Instructions.Single(i => i.Operand is MethodReference q && q.Name == "RecursiveCleanMDataModel");
    if (!li2.Body.Instructions.Any(i => i.OpCode == OpCodes.Stfld && i.Operand is FieldReference f1 && f1.DeclaringType.Name == "MLoadData"))
    {
        var mld = m.GetType("MLoadData");
        var inst = mld.Fields.Single(x => x.Name == "Inst" && x.IsStatic);
        var ilq = li2.Body.GetILProcessor(); var at = rc;
        int nf = 0;
        foreach (var f in mld.Fields.Where(x => !x.IsStatic && x.FieldType.FullName == "MDataModel"))
        {
            var a = ilq.Create(OpCodes.Ldsfld, inst); var b = ilq.Create(OpCodes.Ldnull); var c = ilq.Create(OpCodes.Stfld, f);
            ilq.InsertAfter(at, a); ilq.InsertAfter(a, b); ilq.InsertAfter(b, c); at = c; nf++;
        }
        // t26: só MLoadData não bastou (1,87 milhão continuam): MRuntime.loadProject faz `layoutSheetPM = pm` (o projeto
        // inteiro) e só LoadLayouts o lê, no carregamento. eventSheetPM é declarado e nunca usado.
        var rtT = m.GetType("MRuntime");
        foreach (var fn in new[] { "layoutSheetPM", "eventSheetPM" })
        {
            var f = rtT.Fields.Single(x => x.Name == fn);
            var a = ilq.Create(OpCodes.Ldarg_0); var b = ilq.Create(OpCodes.Ldnull); var c = ilq.Create(OpCodes.Stfld, f);
            ilq.InsertAfter(at, a); ilq.InsertAfter(a, b); ilq.InsertAfter(b, c); at = c; nf++;
        }
        k++; Console.WriteLine($"olija-input: LoadInit solta {nf} campos MDataModel (MLoadData + MRuntime.layoutSheetPM/eventSheetPM)");
    }
}
// (f) MRuntime.loadTexture: o PNG vira Texture2D ARGB32 legível (cópia na CPU + na GPU), é desenhado numa RenderTexture
//     (m_directXFlip é sempre true) e o Texture2D vai para Object.Destroy, que só libera no fim do quadro: a troca de
//     layout carrega muitas texturas por quadro e as cópias se acumulam (t25: 3945 RenderTextures, Mali +93 MB, OOM).
//     DestroyImmediate libera na hora (a destruição entra na fila do render thread depois do ExecuteCommandBuffer
//     que a usou). OLIJA_TEXDEFER=1 mantém o Destroy.
if (Environment.GetEnvironmentVariable("OLIJA_TEXDEFER") != "1")
{
    var dI = lt.Body.Instructions.SingleOrDefault(i => i.OpCode == OpCodes.Call && i.Operand is MethodReference q && q.Name == "Destroy" && q.Parameters.Count == 1 && q.DeclaringType.FullName == "UnityEngine.Object");
    if (dI != null)
    {
        var objT = ((MethodReference)dI.Operand).DeclaringType.Resolve();
        dI.Operand = m.ImportReference(objT.Methods.Single(x => x.Name == "DestroyImmediate" && x.Parameters.Count == 1));
        k++; Console.WriteLine("olija-input: loadTexture usa DestroyImmediate no Texture2D intermediário");
    }
}
// (g) Cada PNG vira uma RenderTexture (o "flip" de m_directXFlip) e cada RenderTexture tem um framebuffer: no R36S o
//     driver GLES da Mali reserva ~173 KB de malloc por framebuffer (t29: malloc 50 -> 709 MB com 129 -> 3929
//     RenderTextures na troca de layout; Unity e Mono parados) e o OOM vem antes do fim da troca. Além disso
//     MGLWrap.deleteTexture guarda RenderTextures numa pilha em vez de destruí-las (nunca voltam).
//     OlijaBake: depois do desenho na RenderTexture, copia na GPU (Graphics.CopyTexture, texels iguais, mesma
//     orientação) para um Texture2D RGBA32 não legível (Apply(false, true) antes: sem cópia na CPU), com o mesmo
//     filtro e repetição, e destrói a RenderTexture. Sem suporte RTToTexture (SystemInfo.copyTextureSupport) não muda.
//     MNinePatchInstance (slicePatch lê pixels da RenderTexture) fica de fora pela flag olijaNoBake. OLIJA_RTBAKE=0 desliga.
if (Environment.GetEnvironmentVariable("OLIJA_RTBAKE") != "0" && !m.GetType("MRuntime").Methods.Any(x => x.Name == "OlijaBake"))
{
    var rtT = m.GetType("MRuntime");
    var core = m.AssemblyResolver.Resolve(AssemblyNameReference.Parse("UnityEngine.CoreModule")).MainModule;
    TypeDefinition U(string n) => core.GetType(n) ?? throw new Exception("tipo " + n);
    MethodReference UM(string type, string name, int np, Func<MethodDefinition, bool> extra = null) =>
        m.ImportReference(U(type).Methods.Single(x => x.Name == name && x.Parameters.Count == np && (extra == null || extra(x))));
    var texRef = m.ImportReference(U("UnityEngine.Texture"));
    var rtRef = m.ImportReference(U("UnityEngine.RenderTexture"));
    var t2dRef = m.ImportReference(U("UnityEngine.Texture2D"));
    var noBake = new FieldDefinition("olijaNoBake", FieldAttributes.Public | FieldAttributes.Static, m.TypeSystem.Boolean); rtT.Fields.Add(noBake);
    var bake = new MethodDefinition("OlijaBake", MethodAttributes.Public | MethodAttributes.Static | MethodAttributes.HideBySig, texRef);
    bake.Parameters.Add(new ParameterDefinition("tex", ParameterAttributes.None, texRef));
    rtT.Methods.Add(bake);
    var vRt = new VariableDefinition(rtRef); var vT = new VariableDefinition(t2dRef);
    bake.Body.Variables.Add(vRt); bake.Body.Variables.Add(vT); bake.Body.InitLocals = true;
    var il = bake.Body.GetILProcessor();
    var retTex = il.Create(OpCodes.Ldarg_0);
    // if (olijaNoBake) return tex;
    il.Append(il.Create(OpCodes.Ldsfld, noBake)); il.Append(il.Create(OpCodes.Brtrue, retTex));
    // if ((SystemInfo.copyTextureSupport & RTToTexture(16)) == 0) return tex;
    var sysInfo = core.GetType("UnityEngine.SystemInfo");
    il.Append(il.Create(OpCodes.Call, m.ImportReference(sysInfo.Methods.Single(x => x.Name == "get_copyTextureSupport"))));
    il.Append(il.Create(OpCodes.Ldc_I4, 16)); il.Append(il.Create(OpCodes.And)); il.Append(il.Create(OpCodes.Brfalse, retTex));
    // rt = tex as RenderTexture; if (rt == null) return tex;
    il.Append(il.Create(OpCodes.Ldarg_0)); il.Append(il.Create(OpCodes.Isinst, rtRef)); il.Append(il.Create(OpCodes.Stloc, vRt));
    il.Append(il.Create(OpCodes.Ldloc, vRt)); il.Append(il.Create(OpCodes.Brfalse, retTex));
    // t = new Texture2D(rt.width, rt.height, TextureFormat.RGBA32 (4), false);
    il.Append(il.Create(OpCodes.Ldloc, vRt)); il.Append(il.Create(OpCodes.Callvirt, UM("UnityEngine.Texture", "get_width", 0)));
    il.Append(il.Create(OpCodes.Ldloc, vRt)); il.Append(il.Create(OpCodes.Callvirt, UM("UnityEngine.Texture", "get_height", 0)));
    il.Append(il.Create(OpCodes.Ldc_I4_4)); il.Append(il.Create(OpCodes.Ldc_I4_0));
    il.Append(il.Create(OpCodes.Newobj, UM("UnityEngine.Texture2D", ".ctor", 4, x => x.Parameters[2].ParameterType.Name == "TextureFormat" && x.Parameters[3].ParameterType.Name == "Boolean")));
    il.Append(il.Create(OpCodes.Stloc, vT));
    // t.filterMode = rt.filterMode; t.wrapMode = rt.wrapMode;
    foreach (var p in new[] { "filterMode", "wrapMode" })
    {
        il.Append(il.Create(OpCodes.Ldloc, vT)); il.Append(il.Create(OpCodes.Ldloc, vRt));
        il.Append(il.Create(OpCodes.Callvirt, UM("UnityEngine.Texture", "get_" + p, 0)));
        il.Append(il.Create(OpCodes.Callvirt, UM("UnityEngine.Texture", "set_" + p, 1)));
    }
    // t.Apply(false, true);   (sobe a textura e solta a cópia na CPU)
    il.Append(il.Create(OpCodes.Ldloc, vT)); il.Append(il.Create(OpCodes.Ldc_I4_0)); il.Append(il.Create(OpCodes.Ldc_I4_1));
    il.Append(il.Create(OpCodes.Callvirt, UM("UnityEngine.Texture2D", "Apply", 2, x => x.Parameters[0].ParameterType.Name == "Boolean")));
    // Graphics.CopyTexture(rt, t);
    il.Append(il.Create(OpCodes.Ldloc, vRt)); il.Append(il.Create(OpCodes.Ldloc, vT));
    il.Append(il.Create(OpCodes.Call, UM("UnityEngine.Graphics", "CopyTexture", 2)));
    // rt.Release(); Object.DestroyImmediate(rt); return t;
    il.Append(il.Create(OpCodes.Ldloc, vRt)); il.Append(il.Create(OpCodes.Callvirt, UM("UnityEngine.RenderTexture", "Release", 0)));
    il.Append(il.Create(OpCodes.Ldloc, vRt)); il.Append(il.Create(OpCodes.Call, UM("UnityEngine.Object", "DestroyImmediate", 1)));
    il.Append(il.Create(OpCodes.Ldloc, vT)); il.Append(il.Create(OpCodes.Ret));
    il.Append(retTex); il.Append(il.Create(OpCodes.Ret));
    // loadTexture: `texture_img.c2webGL_texture = renderTexture;` -> `= OlijaBake(renderTexture);`
    var st = lt.Body.Instructions.Where(i => i.OpCode == OpCodes.Stfld && i.Operand is FieldReference f2 && f2.Name == "c2webGL_texture"
        && i.Previous.OpCode.Name.StartsWith("ldloc") && (i.Previous.Operand is VariableDefinition vd2 ? vd2.VariableType.Name == "RenderTexture" : lt.Body.Variables.Any(v => v.VariableType.Name == "RenderTexture"))).ToList();
    var stRt = st.Single(i => { var p = i.Previous; var vd3 = p.Operand as VariableDefinition ?? (p.OpCode == OpCodes.Ldloc_0 ? lt.Body.Variables[0] : p.OpCode == OpCodes.Ldloc_1 ? lt.Body.Variables[1] : p.OpCode == OpCodes.Ldloc_2 ? lt.Body.Variables[2] : p.OpCode == OpCodes.Ldloc_3 ? lt.Body.Variables[3] : null); return vd3 != null && vd3.VariableType.Name == "RenderTexture"; });
    lt.Body.GetILProcessor().InsertBefore(stRt, Instruction.Create(OpCodes.Call, bake));
    // MNinePatchInstance: olijaNoBake = true antes do loadTexture, false depois.
    foreach (var md in m.GetType("MNinePatchInstance").Methods.Where(x => x.HasBody))
        foreach (var ci in md.Body.Instructions.Where(i => i.Operand is MethodReference q && q.Name == "loadTexture" && q.DeclaringType.Name == "MRuntime").ToList())
        {
            var ilp = md.Body.GetILProcessor();
            var first = md.Body.Instructions[0];
            ilp.InsertBefore(first, ilp.Create(OpCodes.Ldc_I4_1)); ilp.InsertBefore(first, ilp.Create(OpCodes.Stsfld, noBake));
            ilp.InsertAfter(ci, ilp.Create(OpCodes.Stsfld, noBake)); ilp.InsertAfter(ci, ilp.Create(OpCodes.Ldc_I4_0));
            Console.WriteLine($"olija-input: {md.Name}: nine-patch sem OlijaBake");
        }
    k++; Console.WriteLine("olija-input: loadTexture copia cada RenderTexture para Texture2D (OlijaBake) e solta o framebuffer");
}
// (h) loadTexture pede cada PNG por `new WWW("file:///...")` e gira em `while (!wWW.isDone) {}` (t32, perfil da troca
//     de layout no R36S: loadTexture 65% da UnityMain, ~40% dentro de isDone/UnityWebRequest; ~10 s por troca).
//     OlijaLoadPng(tex, path): File.ReadAllBytes + ImageConversion.LoadImage (o mesmo PNG para o mesmo Texture2D,
//     sem a máquina HTTP nem a espera ativa). Arquivo ausente: o mesmo LogError do original. OLIJA_WWW=1 mantém o WWW.
if (Environment.GetEnvironmentVariable("OLIJA_WWW") != "1" && !m.GetType("MRuntime").Methods.Any(x => x.Name == "OlijaLoadPng"))
{
    var rtT = m.GetType("MRuntime");
    var core = m.AssemblyResolver.Resolve(AssemblyNameReference.Parse("UnityEngine.CoreModule")).MainModule;
    var icm = m.AssemblyResolver.Resolve(AssemblyNameReference.Parse("UnityEngine.ImageConversionModule")).MainModule;
    var corlib = m.TypeSystem.String.Resolve().Module;
    var loadImage = m.ImportReference(icm.GetType("UnityEngine.ImageConversion").Methods.Single(x => x.Name == "LoadImage" && x.Parameters.Count == 3));
    var fRead = m.ImportReference(corlib.GetType("System.IO.File").Methods.Single(x => x.Name == "ReadAllBytes" && x.Parameters.Count == 1));
    var fExists = m.ImportReference(corlib.GetType("System.IO.File").Methods.Single(x => x.Name == "Exists" && x.Parameters.Count == 1));
    var logErr = m.ImportReference(core.GetType("UnityEngine.Debug").Methods.Single(x => x.Name == "LogError" && x.Parameters.Count == 1));
    var concat2 = m.ImportReference(m.TypeSystem.String.Resolve().Methods.Single(x => x.Name == "Concat" && x.Parameters.Count == 2 && x.Parameters.All(p => p.ParameterType.FullName == "System.String")));
    var t2d = m.ImportReference(core.GetType("UnityEngine.Texture2D"));
    var lp = new MethodDefinition("OlijaLoadPng", MethodAttributes.Public | MethodAttributes.Static | MethodAttributes.HideBySig, m.TypeSystem.Void);
    lp.Parameters.Add(new ParameterDefinition("tex", ParameterAttributes.None, t2d));
    lp.Parameters.Add(new ParameterDefinition("path", ParameterAttributes.None, m.TypeSystem.String));
    rtT.Methods.Add(lp);
    var il = lp.Body.GetILProcessor(); var ok = il.Create(OpCodes.Ldarg_0);
    il.Append(il.Create(OpCodes.Ldarg_1)); il.Append(il.Create(OpCodes.Call, fExists)); il.Append(il.Create(OpCodes.Brtrue, ok));
    il.Append(il.Create(OpCodes.Ldstr, "C2UError - \nTexture load error: file not found. Path assumed to be: "));
    il.Append(il.Create(OpCodes.Ldarg_1)); il.Append(il.Create(OpCodes.Call, concat2)); il.Append(il.Create(OpCodes.Call, logErr)); il.Append(il.Create(OpCodes.Ret));
    il.Append(ok); il.Append(il.Create(OpCodes.Ldarg_1)); il.Append(il.Create(OpCodes.Call, fRead)); il.Append(il.Create(OpCodes.Ldc_I4_0));
    il.Append(il.Create(OpCodes.Call, loadImage)); il.Append(il.Create(OpCodes.Pop)); il.Append(il.Create(OpCodes.Ret));
    // loadTexture: de `newobj WWW(string)` (com o ldloc da url antes) até `callvirt LoadImageIntoTexture` -> nop, e no
    // começo: ldloc texture2D; ldarg path; call OlijaLoadPng. Os desvios internos caem em nops (válidos).
    var ins = lt.Body.Instructions;
    var nw = ins.Single(i => i.OpCode == OpCodes.Newobj && i.Operand is MethodReference q && q.DeclaringType.Name == "WWW");
    var lii = ins.Single(i => i.Operand is MethodReference q && q.Name == "LoadImageIntoTexture");
    var texLd = lii.Previous;                       // ldloc texture2D
    int a0 = ins.IndexOf(nw.Previous), a1 = ins.IndexOf(lii);
    var texOp = texLd.OpCode; var texOperand = texLd.Operand;
    for (int x = a0; x <= a1; x++) { ins[x].OpCode = OpCodes.Nop; ins[x].Operand = null; }
    ins[a0].OpCode = texOp; ins[a0].Operand = texOperand;
    ins[a0 + 1].OpCode = OpCodes.Ldarg_2; ins[a0 + 1].Operand = null;
    ins[a0 + 2].OpCode = OpCodes.Call; ins[a0 + 2].Operand = lp;
    foreach (var d in ins.Where(i => i.Operand is MethodReference q && q.Name == "Dispose" && q.DeclaringType.Name == "WWW").ToList())
    { d.Previous.OpCode = OpCodes.Nop; d.Previous.Operand = null; d.OpCode = OpCodes.Nop; d.Operand = null; }
    k++; Console.WriteLine("olija-input: loadTexture lê o PNG com File.ReadAllBytes + ImageConversion.LoadImage (sem WWW)");
}
// (i) Ritmo de quadros. MLoader.Awake e MLoader.Update (a cada quadro) põem QualitySettings.vSyncCount = 1, e o player
//     Android do Unity 2020.3 segue o vsync (60 Hz no R36S): a fase fica entre 40 e 60 fps e o tempo de cada quadro varia.
//     SCS_LimitFramerate.Update põe vSyncCount 0 + targetFrameRate 60. O jogo anda por Time.deltaTime
//     (MRuntime.logicPreChangeLayout: dt = deltaTime * timescale), então 30 fps não muda a velocidade do jogo.
//     OlijaVsync/OlijaRate leem OLIJA_FPS **ao rodar** (uma vez; padrão 30): >0 = vSyncCount 0 + targetFrameRate N
//     (o framerate.c do ua_host, modo desktop, repassa N); OLIJA_FPS=0 = vSyncCount/targetFrameRate do jogo, como antes.
//     OLIJA_FPSPATCH=0 (na hora do patch) não insere nada.
if (Environment.GetEnvironmentVariable("OLIJA_FPSPATCH") != "0" && !m.GetType("MLoader").Methods.Any(x => x.Name == "OlijaVsync"))
{
    var ld = m.GetType("MLoader");
    var core = m.AssemblyResolver.Resolve(AssemblyNameReference.Parse("UnityEngine.CoreModule")).MainModule;
    var corlib = m.TypeSystem.String.Resolve().Module;
    var setVs = m.ImportReference(core.GetType("UnityEngine.QualitySettings").Methods.Single(x => x.Name == "set_vSyncCount"));
    var setTf = m.ImportReference(core.GetType("UnityEngine.Application").Methods.Single(x => x.Name == "set_targetFrameRate"));
    var getEnv = m.ImportReference(corlib.GetType("System.Environment").Methods.Single(x => x.Name == "GetEnvironmentVariable" && x.Parameters.Count == 1));
    var tryParse = m.ImportReference(corlib.GetType("System.Int32").Methods.Single(x => x.Name == "TryParse" && x.Parameters.Count == 2 && x.Parameters[0].ParameterType.FullName == "System.String"));
    var fRead = new FieldDefinition("olijaFpsRead", FieldAttributes.Private | FieldAttributes.Static, m.TypeSystem.Boolean); ld.Fields.Add(fRead);
    var fVal = new FieldDefinition("olijaFps", FieldAttributes.Private | FieldAttributes.Static, m.TypeSystem.Int32); ld.Fields.Add(fVal);
    // static int OlijaFps() { if (!olijaFpsRead) { olijaFpsRead = true; string s = Env("OLIJA_FPS"); int v;
    //   if (s == null) v = 30; else if (!int.TryParse(s, out v)) v = 0; olijaFps = v; } return olijaFps; }
    var fps = new MethodDefinition("OlijaFps", MethodAttributes.Public | MethodAttributes.Static | MethodAttributes.HideBySig, m.TypeSystem.Int32);
    ld.Methods.Add(fps);
    var vS = new VariableDefinition(m.TypeSystem.String); var vV = new VariableDefinition(m.TypeSystem.Int32);
    fps.Body.Variables.Add(vS); fps.Body.Variables.Add(vV); fps.Body.InitLocals = true;
    var il = fps.Body.GetILProcessor();
    var ret = il.Create(OpCodes.Ldsfld, fVal); var store = il.Create(OpCodes.Ldloc, vV); var parse = il.Create(OpCodes.Ldloc, vS);
    il.Append(il.Create(OpCodes.Ldsfld, fRead)); il.Append(il.Create(OpCodes.Brtrue, ret));
    il.Append(il.Create(OpCodes.Ldc_I4_1)); il.Append(il.Create(OpCodes.Stsfld, fRead));
    il.Append(il.Create(OpCodes.Ldstr, "OLIJA_FPS")); il.Append(il.Create(OpCodes.Call, getEnv)); il.Append(il.Create(OpCodes.Stloc, vS));
    il.Append(il.Create(OpCodes.Ldloc, vS)); il.Append(il.Create(OpCodes.Brtrue, parse));
    il.Append(il.Create(OpCodes.Ldc_I4_S, (sbyte)30)); il.Append(il.Create(OpCodes.Stloc, vV)); il.Append(il.Create(OpCodes.Br, store));
    il.Append(parse); il.Append(il.Create(OpCodes.Ldloca, vV)); il.Append(il.Create(OpCodes.Call, tryParse)); il.Append(il.Create(OpCodes.Brtrue, store));
    il.Append(il.Create(OpCodes.Ldc_I4_0)); il.Append(il.Create(OpCodes.Stloc, vV));
    il.Append(store); il.Append(il.Create(OpCodes.Stsfld, fVal));
    il.Append(ret); il.Append(il.Create(OpCodes.Ret));
    // static void OlijaVsync(int v) { int f = OlijaFps(); if (f > 0) { vSyncCount = 0; targetFrameRate = f; } else vSyncCount = v; }
    var vs = new MethodDefinition("OlijaVsync", MethodAttributes.Public | MethodAttributes.Static | MethodAttributes.HideBySig, m.TypeSystem.Void);
    vs.Parameters.Add(new ParameterDefinition("v", ParameterAttributes.None, m.TypeSystem.Int32));
    ld.Methods.Add(vs);
    var vF = new VariableDefinition(m.TypeSystem.Int32); vs.Body.Variables.Add(vF); vs.Body.InitLocals = true;
    il = vs.Body.GetILProcessor();
    var orig = il.Create(OpCodes.Ldarg_0);
    il.Append(il.Create(OpCodes.Call, fps)); il.Append(il.Create(OpCodes.Stloc, vF));
    il.Append(il.Create(OpCodes.Ldloc, vF)); il.Append(il.Create(OpCodes.Ldc_I4_0)); il.Append(il.Create(OpCodes.Ble, orig));
    il.Append(il.Create(OpCodes.Ldc_I4_0)); il.Append(il.Create(OpCodes.Call, setVs));
    il.Append(il.Create(OpCodes.Ldloc, vF)); il.Append(il.Create(OpCodes.Call, setTf)); il.Append(il.Create(OpCodes.Ret));
    il.Append(orig); il.Append(il.Create(OpCodes.Call, setVs)); il.Append(il.Create(OpCodes.Ret));
    // static int OlijaRate(int r) { int f = OlijaFps(); return f > 0 ? f : r; }
    var rate = new MethodDefinition("OlijaRate", MethodAttributes.Public | MethodAttributes.Static | MethodAttributes.HideBySig, m.TypeSystem.Int32);
    rate.Parameters.Add(new ParameterDefinition("r", ParameterAttributes.None, m.TypeSystem.Int32));
    ld.Methods.Add(rate);
    var vF2 = new VariableDefinition(m.TypeSystem.Int32); rate.Body.Variables.Add(vF2); rate.Body.InitLocals = true;
    il = rate.Body.GetILProcessor();
    var useR = il.Create(OpCodes.Ldarg_0);
    il.Append(il.Create(OpCodes.Call, fps)); il.Append(il.Create(OpCodes.Stloc, vF2));
    il.Append(il.Create(OpCodes.Ldloc, vF2)); il.Append(il.Create(OpCodes.Ldc_I4_0)); il.Append(il.Create(OpCodes.Ble, useR));
    il.Append(il.Create(OpCodes.Ldloc, vF2)); il.Append(il.Create(OpCodes.Ret));
    il.Append(useR); il.Append(il.Create(OpCodes.Ret));
    // MLoader.Awake/Update: call set_vSyncCount -> call OlijaVsync (o argumento 1 do jogo continua na pilha)
    int nv = 0;
    foreach (var mn in new[] { "Awake", "Update" })
        foreach (var i in ld.Methods.Single(x => x.Name == mn).Body.Instructions.Where(i => i.OpCode == OpCodes.Call && i.Operand is MethodReference q && q.Name == "set_vSyncCount" && q.DeclaringType.Name == "QualitySettings"))
        { i.Operand = vs; nv++; }
    if (nv != 2) throw new Exception($"OLIJA_FPS: esperava 2 set_vSyncCount em MLoader.Awake/Update, achei {nv}");
    // SCS_LimitFramerate.Update: ldc.i4.s 60; call set_targetFrameRate -> ldc.i4.s 60; call OlijaRate; call set_targetFrameRate
    var lf = m.GetType("SCS_LimitFramerate")?.Methods.SingleOrDefault(x => x.Name == "Update");
    if (lf != null)
        foreach (var i in lf.Body.Instructions.Where(i => i.OpCode == OpCodes.Call && i.Operand is MethodReference q && q.Name == "set_targetFrameRate").ToList())
            lf.Body.GetILProcessor().InsertBefore(i, Instruction.Create(OpCodes.Call, rate));
    k++; Console.WriteLine("olija-input: ritmo de quadros por OLIJA_FPS ao rodar (padrão 30; 0 = vsync do jogo)");
}
// (j) Lógica a 60 Hz com desenho no que o console der. O jogo nunca roda na velocidade certa no R36S (~28 fps
//     desenhados: "parece 0,5x", e sempre foi assim). O motor passa Time.deltaTime aos comportamentos, mas a lógica dos
//     event sheets (dados do Construct) avança por tick, feita para 60. MLoader.Update lê a entrada e chama
//     MRuntime.tick (só lógica: logic/logicPreChangeLayout/logicPostChangeLayout) + latetick; o desenho fica fora.
//     OlijaTick: acumulador de tempo real (unscaledDeltaTime x OLIJA_LOGICHZ, padrão 60) -> k passos (1..OLIJA_MAXSTEPS,
//     padrão 3) de tick, com latetick entre eles; para se começar troca de layout; durante carga/troca, 1 passo.
//     Dentro dos passos todo Time.deltaTime/unscaledDeltaTime lido pelo Assembly-CSharp vale deltaTime/k (OlijaDt/OlijaUDt),
//     então a lógica que já é por tempo não acelera. A cada 300 quadros: "[olija-step] quadros, passos, ms na lógica".
//     OLIJA_LOGICHZ=0 (ao rodar) = 1 tick por quadro, como antes. OLIJA_STEPPATCH=0 (na hora do patch) não insere nada.
if (Environment.GetEnvironmentVariable("OLIJA_STEPPATCH") != "0" && !m.GetType("MRuntime").Methods.Any(x => x.Name == "OlijaTick"))
{
    var rtT = m.GetType("MRuntime");
    var core = m.AssemblyResolver.Resolve(AssemblyNameReference.Parse("UnityEngine.CoreModule")).MainModule;
    var corlib = m.TypeSystem.String.Resolve().Module;
    var timeT = core.GetType("UnityEngine.Time");
    var getDt = m.ImportReference(timeT.Methods.Single(x => x.Name == "get_deltaTime"));
    var getUDt = m.ImportReference(timeT.Methods.Single(x => x.Name == "get_unscaledDeltaTime"));
    var getEnv = m.ImportReference(corlib.GetType("System.Environment").Methods.Single(x => x.Name == "GetEnvironmentVariable" && x.Parameters.Count == 1));
    var tryParse = m.ImportReference(corlib.GetType("System.Int32").Methods.Single(x => x.Name == "TryParse" && x.Parameters.Count == 2 && x.Parameters[0].ParameterType.FullName == "System.String"));
    var swT = corlib.GetType("System.Diagnostics.Stopwatch")
        ?? m.AssemblyResolver.Resolve(AssemblyNameReference.Parse("System")).MainModule.GetType("System.Diagnostics.Stopwatch");
    var swNow = m.ImportReference(swT.Methods.Single(x => x.Name == "GetTimestamp"));
    var swFreq = m.ImportReference(swT.Fields.Single(x => x.Name == "Frequency"));
    var fmt3 = m.ImportReference(m.TypeSystem.String.Resolve().Methods.Single(x => x.Name == "Format" && x.Parameters.Count == 4 && x.Parameters[0].ParameterType.FullName == "System.String" && x.Parameters[1].ParameterType.FullName == "System.Object"));
    var dlog = m.ImportReference(core.GetType("UnityEngine.Debug").Methods.Single(x => x.Name == "Log" && x.Parameters.Count == 1));
    var mTick = rtT.Methods.Single(x => x.Name == "tick" && x.Parameters.Count == 3);
    var mLate = rtT.Methods.Single(x => x.Name == "latetick");
    var fLoading = rtT.Fields.Single(x => x.Name == "isloading");
    var fChanging = rtT.Fields.Single(x => x.Name == "changingLayout");
    var fChange = rtT.Fields.Single(x => x.Name == "changelayout");
    FieldDefinition SF(string name, TypeReference ty) { var f = new FieldDefinition(name, FieldAttributes.Private | FieldAttributes.Static, ty); rtT.Fields.Add(f); return f; }
    var sK = SF("olijaK", m.TypeSystem.Int32); var sAcc = SF("olijaAcc", m.TypeSystem.Single);
    var sHz = SF("olijaHz", m.TypeSystem.Int32); var sMax = SF("olijaMax", m.TypeSystem.Int32);
    var sInit = SF("olijaStepInit", m.TypeSystem.Boolean);
    var sF = SF("olijaF", m.TypeSystem.Int32); var sS = SF("olijaS", m.TypeSystem.Int32); var sT = SF("olijaT", m.TypeSystem.Int64);
    MethodDefinition NewM(string name, TypeReference ret) { var md = new MethodDefinition(name, MethodAttributes.Public | MethodAttributes.Static | MethodAttributes.HideBySig, ret); rtT.Methods.Add(md); return md; }
    // static int OlijaEnvInt(string name, int def) { var s = Env(name); if (s == null) return def; int v; return int.TryParse(s, out v) ? v : 0; }
    var envInt = NewM("OlijaEnvInt", m.TypeSystem.Int32);
    envInt.Parameters.Add(new ParameterDefinition("name", ParameterAttributes.None, m.TypeSystem.String));
    envInt.Parameters.Add(new ParameterDefinition("def", ParameterAttributes.None, m.TypeSystem.Int32));
    { var vs = new VariableDefinition(m.TypeSystem.String); var vv = new VariableDefinition(m.TypeSystem.Int32);
      envInt.Body.Variables.Add(vs); envInt.Body.Variables.Add(vv); envInt.Body.InitLocals = true;
      var p = envInt.Body.GetILProcessor(); var has = p.Create(OpCodes.Ldloc, vs); var bad = p.Create(OpCodes.Ldc_I4_0);
      p.Append(p.Create(OpCodes.Ldarg_0)); p.Append(p.Create(OpCodes.Call, getEnv)); p.Append(p.Create(OpCodes.Stloc, vs));
      p.Append(p.Create(OpCodes.Ldloc, vs)); p.Append(p.Create(OpCodes.Brtrue, has)); p.Append(p.Create(OpCodes.Ldarg_1)); p.Append(p.Create(OpCodes.Ret));
      p.Append(has); p.Append(p.Create(OpCodes.Ldloca, vv)); p.Append(p.Create(OpCodes.Call, tryParse)); p.Append(p.Create(OpCodes.Brfalse, bad));
      p.Append(p.Create(OpCodes.Ldloc, vv)); p.Append(p.Create(OpCodes.Ret)); p.Append(bad); p.Append(p.Create(OpCodes.Ret)); }
    // static float OlijaDt() / OlijaUDt(): Time.x / olijaK dentro dos passos (olijaK > 1), senão Time.x
    MethodDefinition DtM(string name, MethodReference src)
    { var md = NewM(name, m.TypeSystem.Single); var p = md.Body.GetILProcessor(); var r = p.Create(OpCodes.Ret);
      p.Append(p.Create(OpCodes.Call, src)); p.Append(p.Create(OpCodes.Ldsfld, sK)); p.Append(p.Create(OpCodes.Ldc_I4_1)); p.Append(p.Create(OpCodes.Ble, r));
      p.Append(p.Create(OpCodes.Ldsfld, sK)); p.Append(p.Create(OpCodes.Conv_R4)); p.Append(p.Create(OpCodes.Div)); p.Append(r); return md; }
    var oDt = DtM("OlijaDt", getDt); var oUDt = DtM("OlijaUDt", getUDt);
    // static void OlijaTick(MRuntime rt, bool a, long b, bool c)
    var ot = NewM("OlijaTick", m.TypeSystem.Void);
    ot.Parameters.Add(new ParameterDefinition("rt", ParameterAttributes.None, rtT));
    ot.Parameters.Add(new ParameterDefinition("a", ParameterAttributes.None, m.TypeSystem.Boolean));
    ot.Parameters.Add(new ParameterDefinition("b", ParameterAttributes.None, m.TypeSystem.Int64));
    ot.Parameters.Add(new ParameterDefinition("c", ParameterAttributes.None, m.TypeSystem.Boolean));
    var vK = new VariableDefinition(m.TypeSystem.Int32); var vI = new VariableDefinition(m.TypeSystem.Int32); var vT0 = new VariableDefinition(m.TypeSystem.Int64);
    ot.Body.Variables.Add(vK); ot.Body.Variables.Add(vI); ot.Body.Variables.Add(vT0); ot.Body.InitLocals = true;
    var q = ot.Body.GetILProcessor();
    Instruction L(OpCode op) => q.Create(op);
    var initDone = L(OpCodes.Ldc_I4_1); var reset = q.Create(OpCodes.Ldc_R4, 0f); var loopStart = q.Create(OpCodes.Call, swNow);
    var ok1 = q.Create(OpCodes.Ldloc, vK); var ok2 = q.Create(OpCodes.Ldsfld, sAcc); var ok3 = q.Create(OpCodes.Ldsfld, sAcc); var ok4 = q.Create(OpCodes.Br, loopStart);
    var body = q.Create(OpCodes.Ldloc, vI); var doTick = L(OpCodes.Ldarg_0); var cond = q.Create(OpCodes.Ldloc, vI); var end = L(OpCodes.Ldc_I4_0); var ret = L(OpCodes.Ret);
    // init uma vez
    q.Append(q.Create(OpCodes.Ldsfld, sInit)); q.Append(q.Create(OpCodes.Brtrue, initDone));
    q.Append(L(OpCodes.Ldc_I4_1)); q.Append(q.Create(OpCodes.Stsfld, sInit));
    q.Append(q.Create(OpCodes.Ldstr, "OLIJA_LOGICHZ")); q.Append(q.Create(OpCodes.Ldc_I4, 60)); q.Append(q.Create(OpCodes.Call, envInt)); q.Append(q.Create(OpCodes.Stsfld, sHz));
    q.Append(q.Create(OpCodes.Ldstr, "OLIJA_MAXSTEPS")); q.Append(q.Create(OpCodes.Ldc_I4, 3)); q.Append(q.Create(OpCodes.Call, envInt)); q.Append(q.Create(OpCodes.Stsfld, sMax));
    // k = 1; se ligado e fora de carga/troca: acumulador
    q.Append(initDone); q.Append(q.Create(OpCodes.Stloc, vK));
    q.Append(q.Create(OpCodes.Ldsfld, sHz)); q.Append(L(OpCodes.Ldc_I4_0)); q.Append(q.Create(OpCodes.Ble, reset));
    q.Append(L(OpCodes.Ldarg_0)); q.Append(q.Create(OpCodes.Ldfld, fLoading)); q.Append(q.Create(OpCodes.Brtrue, reset));
    q.Append(L(OpCodes.Ldarg_0)); q.Append(q.Create(OpCodes.Ldfld, fChanging)); q.Append(q.Create(OpCodes.Brtrue, reset));
    q.Append(L(OpCodes.Ldarg_0)); q.Append(q.Create(OpCodes.Ldfld, fChange)); q.Append(q.Create(OpCodes.Brtrue, reset));
    q.Append(q.Create(OpCodes.Ldsfld, sAcc)); q.Append(q.Create(OpCodes.Call, getUDt)); q.Append(q.Create(OpCodes.Ldsfld, sHz)); q.Append(L(OpCodes.Conv_R4));
    q.Append(L(OpCodes.Mul)); q.Append(L(OpCodes.Add)); q.Append(q.Create(OpCodes.Stsfld, sAcc));
    q.Append(q.Create(OpCodes.Ldsfld, sAcc)); q.Append(L(OpCodes.Conv_I4)); q.Append(q.Create(OpCodes.Stloc, vK));
    q.Append(q.Create(OpCodes.Ldloc, vK)); q.Append(L(OpCodes.Ldc_I4_1)); q.Append(q.Create(OpCodes.Bge, ok1)); q.Append(L(OpCodes.Ldc_I4_1)); q.Append(q.Create(OpCodes.Stloc, vK));
    q.Append(ok1); q.Append(q.Create(OpCodes.Ldsfld, sMax)); q.Append(q.Create(OpCodes.Ble, ok2)); q.Append(q.Create(OpCodes.Ldsfld, sMax)); q.Append(q.Create(OpCodes.Stloc, vK));
    q.Append(ok2); q.Append(q.Create(OpCodes.Ldloc, vK)); q.Append(L(OpCodes.Conv_R4)); q.Append(L(OpCodes.Sub)); q.Append(q.Create(OpCodes.Stsfld, sAcc));
    // acumulador entre -1 e 1 (sem espiral depois de uma travada)
    q.Append(q.Create(OpCodes.Ldsfld, sAcc)); q.Append(q.Create(OpCodes.Ldc_R4, 1f)); q.Append(q.Create(OpCodes.Ble, ok3)); q.Append(q.Create(OpCodes.Ldc_R4, 1f)); q.Append(q.Create(OpCodes.Stsfld, sAcc));
    q.Append(ok3); q.Append(q.Create(OpCodes.Ldc_R4, -1f)); q.Append(q.Create(OpCodes.Bge, ok4)); q.Append(q.Create(OpCodes.Ldc_R4, -1f)); q.Append(q.Create(OpCodes.Stsfld, sAcc));
    q.Append(ok4);
    q.Append(reset); q.Append(q.Create(OpCodes.Stsfld, sAcc));
    // laço
    q.Append(loopStart); q.Append(q.Create(OpCodes.Stloc, vT0));
    q.Append(q.Create(OpCodes.Ldloc, vK)); q.Append(q.Create(OpCodes.Stsfld, sK));
    q.Append(L(OpCodes.Ldc_I4_0)); q.Append(q.Create(OpCodes.Stloc, vI)); q.Append(q.Create(OpCodes.Br, cond));
    q.Append(body); q.Append(q.Create(OpCodes.Brfalse, doTick));
    q.Append(L(OpCodes.Ldarg_0)); q.Append(q.Create(OpCodes.Callvirt, mLate));
    q.Append(L(OpCodes.Ldarg_0)); q.Append(q.Create(OpCodes.Ldfld, fChanging)); q.Append(q.Create(OpCodes.Brtrue, end));
    q.Append(L(OpCodes.Ldarg_0)); q.Append(q.Create(OpCodes.Ldfld, fChange)); q.Append(q.Create(OpCodes.Brtrue, end));
    q.Append(doTick); q.Append(L(OpCodes.Ldarg_1)); q.Append(L(OpCodes.Ldarg_2)); q.Append(L(OpCodes.Ldarg_3)); q.Append(q.Create(OpCodes.Callvirt, mTick));
    q.Append(q.Create(OpCodes.Ldloc, vI)); q.Append(L(OpCodes.Ldc_I4_1)); q.Append(L(OpCodes.Add)); q.Append(q.Create(OpCodes.Stloc, vI));
    q.Append(cond); q.Append(q.Create(OpCodes.Ldloc, vK)); q.Append(q.Create(OpCodes.Blt, body));
    // fim: olijaK = 0; estatística
    q.Append(end); q.Append(q.Create(OpCodes.Stsfld, sK));
    q.Append(q.Create(OpCodes.Ldsfld, sT)); q.Append(q.Create(OpCodes.Call, swNow)); q.Append(q.Create(OpCodes.Ldloc, vT0)); q.Append(L(OpCodes.Sub)); q.Append(L(OpCodes.Add)); q.Append(q.Create(OpCodes.Stsfld, sT));
    q.Append(q.Create(OpCodes.Ldsfld, sS)); q.Append(q.Create(OpCodes.Ldloc, vI)); q.Append(L(OpCodes.Add)); q.Append(q.Create(OpCodes.Stsfld, sS));
    q.Append(q.Create(OpCodes.Ldsfld, sF)); q.Append(L(OpCodes.Ldc_I4_1)); q.Append(L(OpCodes.Add)); q.Append(L(OpCodes.Dup)); q.Append(q.Create(OpCodes.Stsfld, sF));
    q.Append(q.Create(OpCodes.Ldc_I4, 300)); q.Append(q.Create(OpCodes.Blt, ret));
    q.Append(q.Create(OpCodes.Ldstr, "[olija-step] {0} quadros, {1} passos de logica, {2} ms na logica"));
    q.Append(q.Create(OpCodes.Ldsfld, sF)); q.Append(q.Create(OpCodes.Box, m.TypeSystem.Int32));
    q.Append(q.Create(OpCodes.Ldsfld, sS)); q.Append(q.Create(OpCodes.Box, m.TypeSystem.Int32));
    q.Append(q.Create(OpCodes.Ldsfld, sT)); q.Append(q.Create(OpCodes.Ldc_I4, 1000)); q.Append(L(OpCodes.Conv_I8)); q.Append(L(OpCodes.Mul));
    q.Append(q.Create(OpCodes.Ldsfld, swFreq)); q.Append(L(OpCodes.Div)); q.Append(q.Create(OpCodes.Box, m.TypeSystem.Int64));
    q.Append(q.Create(OpCodes.Call, fmt3)); q.Append(q.Create(OpCodes.Call, dlog));
    q.Append(L(OpCodes.Ldc_I4_0)); q.Append(q.Create(OpCodes.Stsfld, sF));
    q.Append(L(OpCodes.Ldc_I4_0)); q.Append(q.Create(OpCodes.Stsfld, sS));
    q.Append(L(OpCodes.Ldc_I4_0)); q.Append(L(OpCodes.Conv_I8)); q.Append(q.Create(OpCodes.Stsfld, sT));
    q.Append(ret);
    // MLoader.Update: callvirt MRuntime::tick -> call MRuntime::OlijaTick (mesma pilha: rt, a, b, c)
    var up = m.GetType("MLoader").Methods.Single(x => x.Name == "Update");
    var tc = up.Body.Instructions.Single(i => i.OpCode == OpCodes.Callvirt && i.Operand is MethodReference r && r.Name == "tick" && r.DeclaringType.Name == "MRuntime");
    tc.OpCode = OpCodes.Call; tc.Operand = ot;
    // Time.deltaTime / unscaledDeltaTime no Assembly-CSharp -> OlijaDt / OlijaUDt (fora dos novos métodos)
    var own = new[] { "OlijaDt", "OlijaUDt", "OlijaTick" };
    int nd = 0;
    foreach (var ty in m.GetTypes()) foreach (var md in ty.Methods.Where(x => x.HasBody && !(ty == rtT && own.Contains(x.Name))))
        foreach (var i in md.Body.Instructions.Where(i => i.OpCode == OpCodes.Call && i.Operand is MethodReference r && r.DeclaringType.FullName == "UnityEngine.Time"))
        {
            var r = (MethodReference)i.Operand;
            if (r.Name == "get_deltaTime") { i.Operand = oDt; nd++; }
            else if (r.Name == "get_unscaledDeltaTime") { i.Operand = oUDt; nd++; }
        }
    k++; Console.WriteLine($"olija-input: lógica a OLIJA_LOGICHZ (padrão 60) por passos em MLoader.Update; {nd} leituras de deltaTime divididas pelos passos");
}
// OLIJA_TEXLOG=1 (diagnóstico): Debug.Log("[olija-tex] " + path) no início de loadTexture.
if (Environment.GetEnvironmentVariable("OLIJA_TEXLOG") == "1")
{
    var core = lt.Module.AssemblyResolver.Resolve(AssemblyNameReference.Parse("UnityEngine.CoreModule")).MainModule;
    var log = m.ImportReference(core.GetType("UnityEngine.Debug").Methods.Single(x => x.Name == "Log" && x.Parameters.Count == 1));
    var concat = m.ImportReference(m.TypeSystem.String.Resolve().Methods.Single(x => x.Name == "Concat" && x.Parameters.Count == 2 && x.Parameters.All(p => p.ParameterType.FullName == "System.String")));
    var ilx = lt.Body.GetILProcessor(); var f0 = lt.Body.Instructions[0];
    ilx.InsertBefore(f0, ilx.Create(OpCodes.Ldstr, "[olija-tex] "));
    ilx.InsertBefore(f0, ilx.Create(OpCodes.Ldarg_2));
    ilx.InsertBefore(f0, ilx.Create(OpCodes.Call, concat));
    ilx.InsertBefore(f0, ilx.Create(OpCodes.Call, log));
    k++; Console.WriteLine("olija-input: [diagnóstico] loadTexture registra cada caminho");
}
if (n + k == 0) { Console.WriteLine("nada a mudar"); return; }
m.Write(args[1]);
