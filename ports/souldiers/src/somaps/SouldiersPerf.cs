// souldiers-perf (Souldiers only, opt-in): calls SoPerf (src/somaps/SoPerf.cs in the port, inside SoMaps.dll).
using Mono.Cecil;
using Mono.Cecil.Cil;
using Mono.Cecil.Rocks;

namespace AsmPatch;

sealed class SouldiersPerf : Patch
{
    public override string Name => "souldiers-perf";
    public override Kind Kind => Kind.Optimize;
    public override bool OptIn => true;
    public override string Summary => "Souldiers draws only the visible columns of its scenery meshes, rests unseen scenery animators and polls less input (needs the port's SoMaps.dll)";

    static TypeReference So(ModuleDefinition mod)
    {
        var scope = mod.AssemblyReferences.FirstOrDefault(r => r.Name == "SoMaps");
        if (scope == null) mod.AssemblyReferences.Add(scope = new AssemblyNameReference("SoMaps", new Version(0, 0, 0, 0)));
        return new TypeReference("", "SoPerf", mod, scope, false);
    }

    public override Result Run(Game game, bool apply)
    {
        var asm = game.Load("Assembly-CSharp"); var urp = game.Load("Unity.RenderPipelines.Universal.Runtime");
        var t = asm?.MainModule.GetType("InputManager"); var pp = urp?.MainModule.GetType("UnityEngine.Rendering.Universal.Internal.PostProcessPass");
        var awake = t?.Methods.FirstOrDefault(m => m.Name == "Awake" && m.HasBody);
        var kb = t?.Methods.FirstOrDefault(m => m.Name == "KeyboardInputReceived" && m.HasBody && m.Parameters.Count == 0);
        var bloom = pp?.Methods.FirstOrDefault(m => m.Name == "SetupBloom" && m.HasBody);
        var clamp = bloom?.Body.Instructions.Where(i => i.OpCode.Code == Code.Call && i.Operand is MethodReference { Name: "Clamp" } r && r.Parameters[0].ParameterType.MetadataType == MetadataType.Int32).ToList();
        var ex = urp?.MainModule.GetType("UnityEngine.Experimental.Rendering.Universal.Render2DLightingPass")?.Methods.FirstOrDefault(m => m.Name == "Execute" && m.HasBody);
        var lights = urp?.MainModule.GetType("UnityEngine.Experimental.Rendering.Universal.Light2DManager")?.Methods.FirstOrDefault(m => m.Name == "get_lights");
        var rng = ex?.Body.Instructions.Where(i => i.OpCode.Code == Code.Newobj && i.Operand is MethodReference { DeclaringType: { Name: "SortingLayerRange" } }).ToList();
        if (lights == null || rng == null || rng.Count != 1) return Result.NotApplicable("not the 2D renderer this patch knows");
        // ... stloc upper; ldloca filter; ldloc lower; ldloc upper; newobj SortingLayerRange
        var ldUpper = rng[0].Previous; var start = ldUpper.Previous?.Previous; var stUpper = start?.Previous;
        // the loop's end: ldloc i; ldc 1; add; stloc i; ldloc i; ldsfld s_SortingLayers; ldlen; conv; blt
        var tail = ex.Body.Instructions.Where(i => i.OpCode.Code is Code.Blt or Code.Blt_S && i.Previous.OpCode.Code == Code.Conv_I4 && i.Previous.Previous.OpCode.Code == Code.Ldlen && i.Previous.Previous.Previous.Operand is FieldReference { Name: "s_SortingLayers" }).ToList();
        if (tail.Count != 1 || stUpper?.OpCode.Code != Code.Stloc_S || ldUpper.OpCode.Code != Code.Ldloc_S || ldUpper.Operand != stUpper.Operand) return Result.NotApplicable("not the layer loop this patch knows");
        var arr = tail[0].Previous.Previous.Previous; var inc = arr.Previous.Previous.Previous.Previous.Previous;
        if (inc.OpCode.Code != Code.Ldloc_S || inc.Operand != arr.Previous.Operand || inc.Next.OpCode.Code != Code.Ldc_I4_1) return Result.NotApplicable("not the layer loop this patch knows");
        var hq = bloom?.Body.Instructions.Where(i => i.Operand is FieldReference { Name: "highQualityFiltering" }).ToList();
        var lut = urp?.MainModule.GetType("UnityEngine.Rendering.Universal.Internal.ColorGradingLutPass")?.Methods.FirstOrDefault(m => m.Name == "Execute" && m.HasBody);
        var blit = lut?.Body.Instructions.Where(i => i.OpCode.Code is Code.Call or Code.Callvirt && i.Operand is MethodReference { Name: "Blit", Parameters: { Count: 5 } }).ToList();
        var keep = bloom?.Body.Instructions.Where(i => i.Operand is MethodReference { Name: "SetGlobalTexture" } && i.Previous.OpCode.Code == Code.Call).Where(i => { var p = i; for (int k = 0; k < 6; k++) p = p.Previous; return p.Operand is FieldReference { Name: "_Bloom_Texture" } || i.Previous.Previous.Previous.Previous.Previous.Operand is FieldReference { Name: "_Bloom_Texture" }; }).ToList();
        if (keep == null || keep.Count != 1) return Result.NotApplicable("not the bloom this patch knows");
        if (hq == null || hq.Count == 0 || hq.Any(i => i.Next.Operand is not MethodReference { Name: "get_value" }) || blit == null || blit.Count != 1) return Result.NotApplicable("not the post processing this patch knows");
        if (awake == null || kb == null || clamp == null || clamp.Count != 1) return Result.NotApplicable("not the Souldiers this patch knows");
        if (awake.Body.Instructions[0].Operand is MethodReference { Name: "Init" }) return new Result { Outcome = Outcome.AlreadyApplied, Details = { "InputManager.Awake starts SoPerf" } };
        var res = new Result { Outcome = Outcome.Applied, Details = { $"{game.FileOf(asm)}: InputManager.Awake starts SoPerf; KeyboardInputReceived returns when no key went down", $"{game.FileOf(urp)}: PostProcessPass.SetupBloom: SO_BLOOM; Render2DLightingPass.Execute: layers lit alike drawn together" } };
        if (!apply) return res;
        var mod = asm.MainModule; var so = So(mod);
        var il = awake.Body.GetILProcessor();
        il.InsertBefore(awake.Body.Instructions[0], il.Create(OpCodes.Call, new MethodReference("Init", mod.TypeSystem.Void, so) { HasThis = false }));
        int axes = 0, triggers = 0;
        foreach (var ty in mod.GetAllTypes())
            foreach (var m in ty.Methods.Where(m => m.HasBody))
                foreach (var i in m.Body.Instructions)
                {
                    if (i.OpCode.Code is not (Code.Call or Code.Callvirt) || i.Operand is not MethodReference c) continue;
                    if (c.DeclaringType.FullName == "UnityEngine.Input" && c.Name is "GetAxis" or "GetAxisRaw" && c.DeclaringType.FullName == "UnityEngine.Input")
                    { var g = new MethodReference(c.Name, mod.TypeSystem.Single, so) { HasThis = false }; g.Parameters.Add(new ParameterDefinition(mod.TypeSystem.String)); i.Operand = g; axes++; }
                    else if (ty.Name.StartsWith("GUILayer_") && c.DeclaringType.FullName == "UnityEngine.Animator" && c.Name == "SetTrigger" && c.Parameters[0].ParameterType.MetadataType == MetadataType.String)
                    { var g = new MethodReference("Trigger", mod.TypeSystem.Void, so) { HasThis = false }; g.Parameters.Add(new ParameterDefinition(c.DeclaringType)); g.Parameters.Add(new ParameterDefinition(mod.TypeSystem.String)); i.OpCode = OpCodes.Call; i.Operand = g; triggers++; }
                }
        res.Details.Add($"{game.FileOf(asm)}: {axes} axis reads once a frame, {triggers} menu triggers through SoPerf");
        il = kb.Body.GetILProcessor(); var first = kb.Body.Instructions[0];
        il.InsertBefore(first, il.Create(OpCodes.Call, new MethodReference("NoKeyDown", mod.TypeSystem.Boolean, so) { HasThis = false }));
        il.InsertBefore(first, il.Create(OpCodes.Brfalse, first)); il.InsertBefore(first, il.Create(OpCodes.Ldc_I4_0)); il.InsertBefore(first, il.Create(OpCodes.Ret));
        var um = urp.MainModule; var bl = new MethodReference("BloomLevels", um.TypeSystem.Int32, So(um)) { HasThis = false }; bl.Parameters.Add(new ParameterDefinition(um.TypeSystem.Int32));
        il = bloom.Body.GetILProcessor(); il.InsertAfter(clamp[0], il.Create(OpCodes.Call, bl));
        var hqm = new MethodReference("BloomHQ", um.TypeSystem.Boolean, bl.DeclaringType) { HasThis = false }; hqm.Parameters.Add(new ParameterDefinition(um.TypeSystem.Boolean));
        foreach (var i in hq) il.InsertAfter(i.Next, il.Create(OpCodes.Call, hqm));
        // cmd = SoPerf.BloomCmd(cmd); ... SoPerf.BloomTexture(cmd, _Bloom_Texture, bloom, this)
        var cbt = bloom.Parameters[0].ParameterType; var bc = new MethodReference("BloomCmd", cbt, bl.DeclaringType) { HasThis = false }; bc.Parameters.Add(new ParameterDefinition(cbt));
        var set = (MethodReference)keep[0].Operand; var bt = new MethodReference("BloomTexture", um.TypeSystem.Void, bl.DeclaringType) { HasThis = false };
        bt.Parameters.Add(new ParameterDefinition(cbt)); foreach (var q in set.Parameters) bt.Parameters.Add(new ParameterDefinition(q.ParameterType)); bt.Parameters.Add(new ParameterDefinition(um.TypeSystem.Object));
        il.InsertBefore(keep[0], il.Create(OpCodes.Ldarg_0)); keep[0].OpCode = OpCodes.Call; keep[0].Operand = bt;
        var top = bloom.Body.Instructions[0];
        foreach (var n in new[] { il.Create(OpCodes.Ldarg_1), il.Create(OpCodes.Call, bc), il.Create(OpCodes.Starg, bloom.Parameters[0]) }) il.InsertBefore(top, n);
        var bm = (MethodReference)blit[0].Operand; var lb = new MethodReference("LutBlit", um.TypeSystem.Void, bl.DeclaringType) { HasThis = false };
        lb.Parameters.Add(new ParameterDefinition(um.GetType("UnityEngine.Rendering.Universal.ScriptableRenderPass"))); foreach (var q in bm.Parameters) lb.Parameters.Add(new ParameterDefinition(q.ParameterType));
        blit[0].OpCode = OpCodes.Call; blit[0].Operand = lb;
        // last = SoPerf.LastLayer(i, s_SortingLayers, Light2DManager.lights); upper = SoPerf.LastValue(s_SortingLayers, last); ... i = last + 1
        var idx = (VariableDefinition)inc.Operand; var last = new VariableDefinition(um.TypeSystem.Int32); ex.Body.Variables.Add(last); var layers = (FieldReference)arr.Operand;
        var ll = new MethodReference("LastLayer", um.TypeSystem.Int32, bl.DeclaringType) { HasThis = false };
        ll.Parameters.Add(new ParameterDefinition(um.TypeSystem.Int32)); ll.Parameters.Add(new ParameterDefinition(layers.FieldType)); ll.Parameters.Add(new ParameterDefinition(um.TypeSystem.Object));
        var lv = new MethodReference("LastValue", um.TypeSystem.Int16, bl.DeclaringType) { HasThis = false };
        lv.Parameters.Add(new ParameterDefinition(layers.FieldType)); lv.Parameters.Add(new ParameterDefinition(um.TypeSystem.Int32));
        il = ex.Body.GetILProcessor();
        foreach (var n in new[] { il.Create(OpCodes.Ldloc, idx), il.Create(OpCodes.Ldsfld, layers), il.Create(OpCodes.Call, lights), il.Create(OpCodes.Call, ll), il.Create(OpCodes.Stloc, last),
                                  il.Create(OpCodes.Ldsfld, layers), il.Create(OpCodes.Ldloc, last), il.Create(OpCodes.Call, lv), il.Create(OpCodes.Stloc, (VariableDefinition)stUpper.Operand) })
            il.InsertBefore(start, n);
        inc.OpCode = OpCodes.Ldloc; inc.Operand = last;
        ex.Body.OptimizeMacros();
        // LocalizationManager.SplitCsvGrid(text) => SoLoc.SplitCsvGrid(text): the CSVs split without Regex, once a line (src/somaps/SoLoc.cs)
        var grid = mod.GetType("LocalizationManager")?.Methods.FirstOrDefault(m => m.Name == "SplitCsvGrid" && m.IsStatic && m.HasBody && m.Parameters.Count == 1 && m.Parameters[0].ParameterType.MetadataType == MetadataType.String);
        if (grid != null)
        {
            var sg = new MethodReference("SplitCsvGrid", grid.ReturnType, new TypeReference("", "SoLoc", mod, so.Scope, false)) { HasThis = false };
            sg.Parameters.Add(new ParameterDefinition(mod.TypeSystem.String));
            grid.Body.Instructions.Clear(); grid.Body.Variables.Clear(); grid.Body.ExceptionHandlers.Clear();
            il = grid.Body.GetILProcessor();
            il.Append(il.Create(OpCodes.Ldarg_0)); il.Append(il.Create(OpCodes.Call, sg)); il.Append(il.Create(OpCodes.Ret));
            res.Details.Add($"{game.FileOf(asm)}: LocalizationManager.SplitCsvGrid through SoLoc (no Regex, one split a line)");
        }
        else res.Details.Add("LocalizationManager.SplitCsvGrid not found: localization left as it is");
        // LocalizationColors.ApplyColorReplacement(text): if (SoLoc.NoColorTag(text)) return text;
        var acr = mod.GetType("LocalizationColors")?.Methods.FirstOrDefault(m => m.Name == "ApplyColorReplacement" && !m.IsStatic && m.HasBody && m.Parameters.Count == 1 && m.Parameters[0].ParameterType.MetadataType == MetadataType.String && m.ReturnType.MetadataType == MetadataType.String);
        if (acr != null)
        {
            var nc = new MethodReference("NoColorTag", mod.TypeSystem.Boolean, new TypeReference("", "SoLoc", mod, so.Scope, false)) { HasThis = false };
            nc.Parameters.Add(new ParameterDefinition(mod.TypeSystem.String));
            il = acr.Body.GetILProcessor(); var f0 = acr.Body.Instructions[0];
            foreach (var n in new[] { il.Create(OpCodes.Ldarg_1), il.Create(OpCodes.Call, nc), il.Create(OpCodes.Brfalse, f0), il.Create(OpCodes.Ldarg_1), il.Create(OpCodes.Ret) }) il.InsertBefore(f0, n);
            res.Details.Add($"{game.FileOf(asm)}: LocalizationColors.ApplyColorReplacement returns a text without \"<color=\" as it is");
        }
        // AudioManager.AudioInstance.Update: 140 sources got pitch and volume every frame, playing or not. A source not in use is left alone; Deinit
        // gives its pitch back at once (Update did it a frame later)
        var ai = mod.GetType("AudioManager")?.NestedTypes.FirstOrDefault(n => n.Name == "AudioInstance"); var au = ai?.Methods.FirstOrDefault(m => m.Name == "Update" && m.HasBody); var ad = ai?.Methods.FirstOrDefault(m => m.Name == "Deinit" && m.HasBody);
        var used = ai?.Fields.FirstOrDefault(f => f.Name == "m_bInUse"); var src = ai?.Fields.FirstOrDefault(f => f.Name == "audioSource");
        var sp = au?.Body.Instructions.Select(i => i.Operand).OfType<MethodReference>().FirstOrDefault(r => r.Name == "set_pitch");
        if (used != null && src != null && ad != null && sp != null)
        {
            il = au.Body.GetILProcessor(); var u0 = au.Body.Instructions[0];
            foreach (var n in new[] { il.Create(OpCodes.Ldarg_0), il.Create(OpCodes.Ldfld, used), il.Create(OpCodes.Brtrue, u0), il.Create(OpCodes.Ret) }) il.InsertBefore(u0, n);
            il = ad.Body.GetILProcessor(); u0 = ad.Body.Instructions[0];
            foreach (var n in new[] { il.Create(OpCodes.Ldarg_0), il.Create(OpCodes.Ldfld, src), il.Create(OpCodes.Ldc_R4, 1f), il.Create(OpCodes.Callvirt, sp) }) il.InsertBefore(u0, n);
            res.Details.Add($"{game.FileOf(asm)}: AudioInstance.Update leaves sources not in use alone");
        }
        // SoFx (24/12/2026): GetParticlePrefab and LoadLayer tell what they load; ParticleManager.Init starts loading ahead what was met before
        var pmt = mod.GetType("ParticleManager"); var gpp = pmt?.Methods.FirstOrDefault(m => m.Name == "GetParticlePrefab" && m.HasBody && m.Parameters.Count == 3);
        var pin = pmt?.Methods.FirstOrDefault(m => m.Name == "Init" && m.HasBody && m.Parameters.Count == 0); var gll = mod.GetType("GUIManager")?.Methods.FirstOrDefault(m => m.Name == "LoadLayer" && m.HasBody && m.Parameters.Count == 1);
        var pfs = pmt?.Fields.FirstOrDefault(f => f.Name == "m_vParticlePrefabs");
        if (gpp != null && pin != null && gll != null && pfs != null)
        {
            var fx = new TypeReference("", "SoFx", mod, so.Scope, false);
            MethodReference Fx(string n, params TypeReference[] ps) { var r = new MethodReference(n, mod.TypeSystem.Void, fx) { HasThis = false }; foreach (var q in ps) r.Parameters.Add(new ParameterDefinition(q)); return r; }
            il = gpp.Body.GetILProcessor(); var g0 = gpp.Body.Instructions[0];
            foreach (var n in new[] { il.Create(OpCodes.Ldarg_0), il.Create(OpCodes.Ldarg_1), il.Create(OpCodes.Call, Fx("Particle", pmt, gpp.Parameters[0].ParameterType)) }) il.InsertBefore(g0, n);
            il = gll.Body.GetILProcessor(); g0 = gll.Body.Instructions[0];
            foreach (var n in new[] { il.Create(OpCodes.Ldarg_0), il.Create(OpCodes.Ldarg_1), il.Create(OpCodes.Call, Fx("Layer", gll.DeclaringType, gll.Parameters[0].ParameterType)) }) il.InsertBefore(g0, n);
            var done = pin.Body.Instructions.Last(i => i.OpCode.Code == Code.Stfld && i.Operand is FieldReference { Name: "m_bInitialized" });
            il = pin.Body.GetILProcessor(); var at = done;
            foreach (var n in new[] { il.Create(OpCodes.Ldarg_0), il.Create(OpCodes.Ldarg_0), il.Create(OpCodes.Ldfld, pfs), il.Create(OpCodes.Call, Fx("Start", pmt, pfs.FieldType)) }) { il.InsertAfter(at, n); at = n; }
            res.Details.Add($"{game.FileOf(asm)}: effects and layers met before are loaded behind the loading screen (SoFx)");
        }
        else res.Details.Add("ParticleManager/GUIManager not as known: no SoFx");
        game.MarkChanged(asm); game.MarkChanged(urp);
        return res;
    }
}
