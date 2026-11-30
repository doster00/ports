// ivpatch MANAGED OUT
// Patch do Infinitevania (Unity 2022.3.62f3 Mono) no Assembly-CSharp.dll, para o player Android do pmunity.
// O setup roda no aparelho, sobre a cópia do jogo do próprio jogador (port.toml files.assembly_patches);
// nada do jogo é distribuído. Imprime uma linha "ok ..." por mudança; sai com erro ("FAIL ...") se o código
// do jogo mudou e algo não foi achado.
//
// 1. anybutton: a tela "Pressione Qualquer Botão" (WarningsPanel) só avança com ações do PlayerInput ligadas a
//    pads específicos (<DualShockGamepad>, <XInputController>, <SwitchProControllerHID>); o pad do ua_host é um
//    Gamepad genérico. No início de WarningsPanel.Update: A/B/X/Y/Start do Gamepad.current fazem o mesmo que
//    PressAnyButton (aviso do controle -> aviso de luzes piscando -> Load(), uma vez só).
// 2. subtitles: SubtitleSizeManager.Update varre todos os TMP_Text (Resources.FindObjectsOfTypeAll) a cada 0,5 s
//    e reaplica o tamanho; no tamanho Normal (escala 1,0) não muda nada. Pula a varredura periódica no Normal
//    (troca de cena e mudança do tamanho continuam varrendo).
// 3. lights: com as luzes desligadas, PerformanceLightsSettings.LateUpdate faz FindObjectsOfType<Light2D>(true)
//    a cada 1 s; passa a 5 s (mudar a opção continua varrendo na hora).
// 4. resolution: os botões de resolução do menu (QualitySelect.Resolution*) chamam Screen.SetResolution até
//    3840x2160, que o Unity grava e reaplica a cada abertura por cima do tamanho do port (tela gigante). No
//    aparelho a tela é fixa: os botões não fazem nada.
using Mono.Cecil;
using Mono.Cecil.Cil;
using Mono.Cecil.Rocks;

static class P
{
    static int Main(string[] args)
    {
        if (args.Length < 2) { Console.WriteLine("FAIL uso: ivpatch MANAGED OUT"); return 2; }
        try
        {
            Run(args[0], args[1]);
            return 0;
        }
        catch (Exception e)
        {
            Console.WriteLine("FAIL " + e.Message);
            return 1;
        }
    }

    static void Run(string managed, string outDir)
    {
        var resolver = new DefaultAssemblyResolver();
        resolver.AddSearchDirectory(managed);
        using var game = ModuleDefinition.ReadModule(Path.Combine(managed, "Assembly-CSharp.dll"),
            new ReaderParameters { AssemblyResolver = resolver, ReadingMode = ReadingMode.Immediate });
        var rp = new ReaderParameters { AssemblyResolver = resolver };
        var isys = AssemblyDefinition.ReadAssembly(Path.Combine(managed, "Unity.InputSystem.dll"), rp).MainModule;
        var core = AssemblyDefinition.ReadAssembly(Path.Combine(managed, "UnityEngine.CoreModule.dll"), rp).MainModule;

        AnyButton(game, isys, core);
        Subtitles(game);
        Lights(game);
        Resolution(game);
        SpareCamera(game, core);
        Fog(game, core);

        Directory.CreateDirectory(outDir);
        game.Write(Path.Combine(outDir, "Assembly-CSharp.dll"));
    }

    static TypeDefinition T(ModuleDefinition m, string n) => m.GetType(n) ?? throw new Exception(n + " não encontrado");
    static MethodDefinition M(TypeDefinition t, string n) =>
        t.Methods.SingleOrDefault(x => x.Name == n && !x.HasParameters) ?? throw new Exception(t.Name + "." + n + " não encontrado");
    static FieldDefinition F(TypeDefinition t, string n) =>
        t.Fields.SingleOrDefault(x => x.Name == n) ?? throw new Exception(t.Name + "." + n + " não encontrado");

    static void AnyButton(ModuleDefinition game, ModuleDefinition isys, ModuleDefinition core)
    {
        var wp = T(game, "WarningsPanel");
        if (wp.Fields.Any(f => f.Name == "ivLoaded")) { Console.WriteLine("ok   anybutton: already patched"); return; }
        var update = M(wp, "Update");
        var load = M(wp, "Load");
        var selecting = F(wp, "isSelectingFirstRunLanguage");
        var ctrl = F(wp, "ControllerScream");
        var flash = F(wp, "FlashingLightsScream");
        var loaded = new FieldDefinition("ivLoaded", FieldAttributes.Private, game.TypeSystem.Boolean);
        wp.Fields.Add(loaded);

        var gamepadT = T(isys, "UnityEngine.InputSystem.Gamepad");
        var buttonT = T(isys, "UnityEngine.InputSystem.Controls.ButtonControl");
        var getCurrent = game.ImportReference(gamepadT.Methods.Single(m => m.Name == "get_current"));
        var pressed = game.ImportReference(buttonT.Methods.Single(m => m.Name == "get_wasPressedThisFrame"));
        var buttons = new[] { "get_buttonSouth", "get_buttonEast", "get_buttonWest", "get_buttonNorth", "get_startButton" }
            .Select(n => game.ImportReference(gamepadT.Methods.Single(m => m.Name == n))).ToArray();
        var goT = T(core, "UnityEngine.GameObject");
        var activeSelf = game.ImportReference(goT.Methods.Single(m => m.Name == "get_activeSelf"));
        var setActive = game.ImportReference(goT.Methods.Single(m => m.Name == "SetActive"));
        var objT = T(core, "UnityEngine.Object");
        var opInequality = game.ImportReference(objT.Methods.Single(m => m.Name == "op_Inequality"));

        var body = update.Body;
        body.SimplifyMacros();
        var il = body.GetILProcessor();
        var first = body.Instructions[0];
        var gp = new VariableDefinition(game.ImportReference(gamepadT));
        body.Variables.Add(gp);
        var doIt = il.Create(OpCodes.Nop);
        var notCtrl = il.Create(OpCodes.Ldarg_0);
        void Ins(Instruction i) => il.InsertBefore(first, i);

        Ins(il.Create(OpCodes.Ldarg_0)); Ins(il.Create(OpCodes.Ldfld, selecting)); Ins(il.Create(OpCodes.Brtrue, first));
        Ins(il.Create(OpCodes.Ldarg_0)); Ins(il.Create(OpCodes.Ldfld, loaded)); Ins(il.Create(OpCodes.Brtrue, first));
        Ins(il.Create(OpCodes.Call, getCurrent)); Ins(il.Create(OpCodes.Stloc, gp));
        Ins(il.Create(OpCodes.Ldloc, gp)); Ins(il.Create(OpCodes.Brfalse, first));
        foreach (var b in buttons)
        {
            Ins(il.Create(OpCodes.Ldloc, gp)); Ins(il.Create(OpCodes.Callvirt, b)); Ins(il.Create(OpCodes.Callvirt, pressed));
            Ins(il.Create(OpCodes.Brtrue, doIt));
        }
        Ins(il.Create(OpCodes.Br, first));
        Ins(doIt);
        Ins(il.Create(OpCodes.Ldarg_0)); Ins(il.Create(OpCodes.Ldfld, ctrl)); Ins(il.Create(OpCodes.Ldnull)); Ins(il.Create(OpCodes.Call, opInequality));
        Ins(il.Create(OpCodes.Brfalse, notCtrl));
        Ins(il.Create(OpCodes.Ldarg_0)); Ins(il.Create(OpCodes.Ldfld, ctrl)); Ins(il.Create(OpCodes.Callvirt, activeSelf));
        Ins(il.Create(OpCodes.Brfalse, notCtrl));
        Ins(il.Create(OpCodes.Ldarg_0)); Ins(il.Create(OpCodes.Ldfld, ctrl)); Ins(il.Create(OpCodes.Ldc_I4_0)); Ins(il.Create(OpCodes.Callvirt, setActive));
        Ins(il.Create(OpCodes.Ldarg_0)); Ins(il.Create(OpCodes.Ldfld, flash)); Ins(il.Create(OpCodes.Ldc_I4_1)); Ins(il.Create(OpCodes.Callvirt, setActive));
        Ins(il.Create(OpCodes.Br, first));
        Ins(notCtrl); Ins(il.Create(OpCodes.Ldfld, flash)); Ins(il.Create(OpCodes.Ldnull)); Ins(il.Create(OpCodes.Call, opInequality));
        Ins(il.Create(OpCodes.Brfalse, first));
        Ins(il.Create(OpCodes.Ldarg_0)); Ins(il.Create(OpCodes.Ldfld, flash)); Ins(il.Create(OpCodes.Callvirt, activeSelf));
        Ins(il.Create(OpCodes.Brfalse, first));
        Ins(il.Create(OpCodes.Ldarg_0)); Ins(il.Create(OpCodes.Ldc_I4_1)); Ins(il.Create(OpCodes.Stfld, loaded));
        Ins(il.Create(OpCodes.Ldarg_0)); Ins(il.Create(OpCodes.Call, load));
        body.InitLocals = true;
        body.OptimizeMacros();
        body.MaxStackSize = Math.Max(body.MaxStackSize, 4);
        Console.WriteLine("ok   anybutton: WarningsPanel.Update: A/B/X/Y/Start of any gamepad pass the warnings");
    }

    static void Subtitles(ModuleDefinition game)
    {
        var ssm = T(game, "SubtitleSizeManager");
        var upd = M(ssm, "Update");
        var getSize = M(ssm, "get_CurrentSize");
        var first = upd.Body.Instructions[0];
        if (first.OpCode == OpCodes.Call && first.Operand is MethodReference mr && mr.Name == "get_CurrentSize")
        { Console.WriteLine("ok   subtitles: already patched"); return; }
        var il = upd.Body.GetILProcessor();
        il.InsertBefore(first, il.Create(OpCodes.Call, getSize));
        il.InsertBefore(first, il.Create(OpCodes.Ldc_I4_1));          // GameTextSize.Normal
        il.InsertBefore(first, il.Create(OpCodes.Bne_Un, first));
        il.InsertBefore(first, il.Create(OpCodes.Ret));
        upd.Body.MaxStackSize = Math.Max(upd.Body.MaxStackSize, 2);
        Console.WriteLine("ok   subtitles: SubtitleSizeManager.Update: no periodic text scan at the Normal size");
    }

    static void Lights(ModuleDefinition game)
    {
        var pls = T(game, "PerformanceLightsSettings");
        var late = M(pls, "LateUpdate");
        var timer = F(pls, "lightRefreshTimer");
        var ins = late.Body.Instructions;
        int n = 0, done = 0;
        for (int i = 0; i + 1 < ins.Count; i++)
        {
            if (ins[i].OpCode != OpCodes.Ldc_R4 || ins[i + 1].OpCode != OpCodes.Stfld || ins[i + 1].Operand != (object)timer) continue;
            var v = (float)ins[i].Operand;
            if (v == 1f) { ins[i].Operand = 5f; n++; }
            else if (v == 5f) done++;
        }
        if (n == 0 && done == 0) throw new Exception("PerformanceLightsSettings.LateUpdate: lightRefreshTimer = 1 não achado");
        Console.WriteLine(n > 0 ? "ok   lights: PerformanceLightsSettings.LateUpdate: lights scanned every 5 s instead of 1 s"
                                : "ok   lights: already patched");
    }

    static void Resolution(ModuleDefinition game)
    {
        var qs = T(game, "QualitySelect");
        var ms = qs.Methods.Where(m => m.Name.StartsWith("Resolution") && !m.HasParameters && m.HasBody
            && m.Body.Instructions.Any(i => i.Operand is MethodReference r && r.Name == "SetResolution")).ToList();
        int already = qs.Methods.Count(m => m.Name.StartsWith("Resolution") && !m.HasParameters && m.HasBody
            && m.Body.Instructions.Count == 1 && m.Body.Instructions[0].OpCode == OpCodes.Ret);
        if (ms.Count == 0 && already > 0) { Console.WriteLine("ok   resolution: already patched"); return; }
        if (ms.Count == 0) throw new Exception("QualitySelect.Resolution*: nenhum chama Screen.SetResolution");
        foreach (var m in ms)
        {
            m.Body.Instructions.Clear();
            m.Body.ExceptionHandlers.Clear();
            m.Body.Variables.Clear();
            m.Body.GetILProcessor().Append(Instruction.Create(OpCodes.Ret));
        }
        Console.WriteLine($"ok   resolution: QualitySelect: {ms.Count} resolution buttons do nothing (the handheld's screen is fixed)");
    }

    // 5. spare-camera: as cenas de jogo (level3..7) têm "Game Camera (1)", cópia da câmera principal parada num ponto
    //    do mapa (CinemachineBrain desligado, sem tag MainCamera, profundidade -2): renderiza antes da "Game Camera",
    //    que limpa e redesenha a mesma área por cima, e paga o bloom do URP inteiro (~10 ms de GPU por quadro no
    //    RG43H, UA_GL_TRACE 30/11). A cada cena carregada (SubtitleSizeManager.OnSceneLoaded, objeto persistente),
    //    o componente Camera dela é desligado (o objeto e o AudioListener ficam).
    static void SpareCamera(ModuleDefinition game, ModuleDefinition core)
    {
        var ssm = T(game, "SubtitleSizeManager");
        if (ssm.Methods.Any(m => m.Name == "ivDisableSpareCameras")) { Console.WriteLine("ok   spare-camera: already patched"); return; }
        var onLoaded = ssm.Methods.SingleOrDefault(m => m.Name == "OnSceneLoaded" && m.Parameters.Count == 2)
            ?? throw new Exception("SubtitleSizeManager.OnSceneLoaded não encontrado");
        var camT = T(core, "UnityEngine.Camera");
        var compT = T(core, "UnityEngine.Component");
        var objT = T(core, "UnityEngine.Object");
        var behT = T(core, "UnityEngine.Behaviour");
        var dbgT = T(core, "UnityEngine.Debug");
        var allCameras = game.ImportReference(camT.Methods.Single(m => m.Name == "get_allCameras"));
        var getGo = game.ImportReference(compT.Methods.Single(m => m.Name == "get_gameObject"));
        var compareTag = game.ImportReference(compT.Methods.Single(m => m.Name == "CompareTag" && m.Parameters.Count == 1 && m.Parameters[0].ParameterType.FullName == "System.String"));
        var getName = game.ImportReference(objT.Methods.Single(m => m.Name == "get_name"));
        var setEnabled = game.ImportReference(behT.Methods.Single(m => m.Name == "set_enabled"));
        var log = game.ImportReference(dbgT.Methods.Single(m => m.Name == "Log" && m.Parameters.Count == 1));
        var strEq = game.ImportReference(game.TypeSystem.String.Resolve().Methods.Single(m => m.Name == "op_Equality" && m.Parameters.Count == 2
            && m.Parameters.All(p => p.ParameterType.FullName == "System.String")));

        var concat = game.ImportReference(game.TypeSystem.String.Resolve().Methods.Single(m => m.Name == "Concat" && m.Parameters.Count == 2
            && m.Parameters.All(p => p.ParameterType.FullName == "System.String")));
        var md = new MethodDefinition("ivDisableSpareCameras", MethodAttributes.Public | MethodAttributes.Static | MethodAttributes.HideBySig, game.TypeSystem.Void);
        ssm.Methods.Add(md);
        var b = md.Body; b.InitLocals = true;
        var arr = new VariableDefinition(new ArrayType(game.ImportReference(camT))); b.Variables.Add(arr);
        var idx = new VariableDefinition(game.TypeSystem.Int32); b.Variables.Add(idx);
        var cam = new VariableDefinition(game.ImportReference(camT)); b.Variables.Add(cam);
        var il = b.GetILProcessor();
        var cond = il.Create(OpCodes.Ldloc, idx);
        var next = il.Create(OpCodes.Ldloc, idx);
        var body = il.Create(OpCodes.Ldloc, arr);
        il.Append(il.Create(OpCodes.Call, allCameras)); il.Append(il.Create(OpCodes.Stloc, arr));
        il.Append(il.Create(OpCodes.Ldc_I4_0)); il.Append(il.Create(OpCodes.Stloc, idx));
        il.Append(il.Create(OpCodes.Br, cond));
        il.Append(body); il.Append(il.Create(OpCodes.Ldloc, idx)); il.Append(il.Create(OpCodes.Ldelem_Ref)); il.Append(il.Create(OpCodes.Stloc, cam));
        // diagnóstico: "[ivpatch] camera <nome>" para cada câmera ativa
        il.Append(il.Create(OpCodes.Ldstr, "[ivpatch] camera "));
        il.Append(il.Create(OpCodes.Ldloc, cam)); il.Append(il.Create(OpCodes.Callvirt, getGo)); il.Append(il.Create(OpCodes.Callvirt, getName));
        il.Append(il.Create(OpCodes.Call, concat)); il.Append(il.Create(OpCodes.Call, log));
        il.Append(il.Create(OpCodes.Ldloc, cam)); il.Append(il.Create(OpCodes.Callvirt, getGo)); il.Append(il.Create(OpCodes.Callvirt, getName));
        il.Append(il.Create(OpCodes.Ldstr, "Game Camera (1)")); il.Append(il.Create(OpCodes.Call, strEq)); il.Append(il.Create(OpCodes.Brfalse, next));
        il.Append(il.Create(OpCodes.Ldloc, cam)); il.Append(il.Create(OpCodes.Ldstr, "MainCamera")); il.Append(il.Create(OpCodes.Callvirt, compareTag)); il.Append(il.Create(OpCodes.Brtrue, next));
        il.Append(il.Create(OpCodes.Ldloc, cam)); il.Append(il.Create(OpCodes.Ldc_I4_0)); il.Append(il.Create(OpCodes.Callvirt, setEnabled));
        il.Append(il.Create(OpCodes.Ldstr, "[ivpatch] spare camera 'Game Camera (1)' off")); il.Append(il.Create(OpCodes.Call, log));
        il.Append(next); il.Append(il.Create(OpCodes.Ldc_I4_1)); il.Append(il.Create(OpCodes.Add)); il.Append(il.Create(OpCodes.Stloc, idx));
        il.Append(cond); il.Append(il.Create(OpCodes.Ldloc, arr)); il.Append(il.Create(OpCodes.Ldlen)); il.Append(il.Create(OpCodes.Conv_I4)); il.Append(il.Create(OpCodes.Blt, body));
        il.Append(il.Create(OpCodes.Ret));
        b.OptimizeMacros();

        var first = onLoaded.Body.Instructions[0];
        onLoaded.Body.GetILProcessor().InsertBefore(first, Instruction.Create(OpCodes.Call, md));
        // também quando o jogador surge na fase (o carregamento de cena sozinho não bastou no 1º teste, 30/11)
        var pcStart = M(T(game, "PlayerController"), "Start");
        var pcFirst = pcStart.Body.Instructions[0];
        pcStart.Body.GetILProcessor().InsertBefore(pcFirst, Instruction.Create(OpCodes.Call, md));
        Console.WriteLine("ok   spare-camera: SubtitleSizeManager.OnSceneLoaded, PlayerController.Start: 'Game Camera (1)' (untagged copy of the game camera) disabled");
    }

    // 6. fog: ForestAtmosphereFog2D (wisps de névoa, 28 sprites animados por quadro, ~4% do UnityMain) não está na
    //    lista que a opção "Névoa" desliga (PerformanceVisualEffectsSettings.fogObjects) em todas as cenas. Com a
    //    opção desligada, o componente se desliga no 1º Update (OnDisable destrói as wisps); religada, volta na
    //    próxima cena.
    static void Fog(ModuleDefinition game, ModuleDefinition core)
    {
        var fog = T(game, "ForestAtmosphereFog2D");
        var upd = M(fog, "Update");
        var pves = T(game, "PerformanceVisualEffectsSettings");
        var getFog = pves.Methods.SingleOrDefault(m => m.Name == "get_FogEnabled") ?? throw new Exception("PerformanceVisualEffectsSettings.FogEnabled não encontrado");
        var first = upd.Body.Instructions[0];
        if (first.OpCode == OpCodes.Call && first.Operand is MethodReference mr && mr.Name == "get_FogEnabled")
        { Console.WriteLine("ok   fog: already patched"); return; }
        var setEnabled = game.ImportReference(T(core, "UnityEngine.Behaviour").Methods.Single(m => m.Name == "set_enabled"));
        var il = upd.Body.GetILProcessor();
        il.InsertBefore(first, il.Create(OpCodes.Call, getFog));
        il.InsertBefore(first, il.Create(OpCodes.Brtrue, first));
        il.InsertBefore(first, il.Create(OpCodes.Ldarg_0));
        il.InsertBefore(first, il.Create(OpCodes.Ldc_I4_0));
        il.InsertBefore(first, il.Create(OpCodes.Call, setEnabled));
        il.InsertBefore(first, il.Create(OpCodes.Ret));
        upd.Body.MaxStackSize = Math.Max(upd.Body.MaxStackSize, 2);
        Console.WriteLine("ok   fog: ForestAtmosphereFog2D off while the game's Fog option is off");
    }
}
