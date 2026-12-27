// souldiers-maps (Souldiers only, opt-in): SaveableMap's methods use SoMaps (src/somaps/SoMaps.cs in the port) instead of
// two full-size textures per map. The map the player sees and the files saved are the same.
using Mono.Cecil;
using Mono.Cecil.Cil;

namespace AsmPatch;

sealed class SouldiersMaps : Patch
{
    public override string Name => "souldiers-maps";
    public override Kind Kind => Kind.Optimize;
    public override bool OptIn => true;
    public override string Summary => "Souldiers' SaveableMap keeps its checkpoints run-length coded and shares one scratch texture (needs the port's SoMaps.dll)";

    public override Result Run(Game game, bool apply)
    {
        var asm = game.Load("Assembly-CSharp");
        var t = asm?.MainModule.GetType("SaveableMap");
        if (t == null) return Result.NotApplicable("no SaveableMap in Assembly-CSharp");
        var mod = asm.MainModule; var file = game.FileOf(asm);
        FieldDefinition F(string n) => t.Fields.FirstOrDefault(x => x.Name == n);
        MethodDefinition M(string n) => t.Methods.FirstOrDefault(x => x.Name == n && x.HasBody);
        var rtF = F("m_cTextureProfile"); var tmpF = F("m_cTempCheckpointTexture"); var auxF = F("m_AuxTexture"); var clearF = F("m_ClearColor");
        var awake = M("Awake"); var saveTemp = M("SaveTempCheckpoint"); var loadTemp = M("LoadTempCheckpoint");
        var toDisk = M("SaveToDisk"); var fromDisk = M("LoadFromDisk"); var clear = M("ClearTextures");
        if (rtF == null || tmpF == null || auxF == null || clearF == null || awake == null || saveTemp == null || loadTemp == null || toDisk == null || fromDisk == null || clear == null)
            return Result.NotApplicable($"{file}: not the SaveableMap this patch knows");
        if (mod.AssemblyReferences.Any(r => r.Name == "SoMaps"))
            return new Result { Outcome = Outcome.AlreadyApplied, Details = { $"{file}: SaveableMap uses SoMaps" } };
        // the two textures are used only where they are replaced
        int Uses(MethodDefinition m, FieldDefinition f) => m.Body.Instructions.Count(i => i.Operand is FieldReference && Cecil.SameField(i.Operand, f));
        if (t.Methods.Where(m => m.HasBody).Sum(m => Uses(m, tmpF)) != Uses(awake, tmpF) + Uses(saveTemp, tmpF) + Uses(loadTemp, tmpF) + Uses(clear, tmpF) || Uses(loadTemp, tmpF) != 1 ||
            t.Methods.Where(m => m.HasBody).Sum(m => Uses(m, auxF)) != Uses(awake, auxF) + Uses(toDisk, auxF) + Uses(fromDisk, auxF) + Uses(clear, auxF) || Uses(toDisk, auxF) != 2 || Uses(fromDisk, auxF) != 2)
            return Result.NotApplicable($"{file}: SaveableMap uses its textures in another way");
        var read = toDisk.Body.Instructions.SingleOrDefault(i => i.Operand is MethodReference { Name: "toTexture2D" });
        var color = awake.Body.Instructions.ToList().FindIndex(i => i.OpCode.Code == Code.Stfld && Cecil.SameField(i.Operand, clearF));
        if (read == null || color < 6) return Result.NotApplicable($"{file}: SaveableMap.SaveToDisk or Awake is not the one known");
        var res = new Result { Outcome = Outcome.Applied, Details = { $"{file}: SaveableMap: one shared scratch texture, checkpoints run-length coded (SoMaps.dll)" } };
        if (!apply) return res;

        var scope = new AssemblyNameReference("SoMaps", new Version(0, 0, 0, 0));
        mod.AssemblyReferences.Add(scope);
        var so = new TypeReference("", "SoMaps", mod, scope, false);
        var rtT = rtF.FieldType; var texT = tmpF.FieldType; var v = mod.TypeSystem.Void;
        MethodReference R(string n, TypeReference ret, params TypeReference[] ps)
        {
            var r = new MethodReference(n, ret, so) { HasThis = false };
            foreach (var p in ps) r.Parameters.Add(new ParameterDefinition(p));
            return r;
        }
        var scratch = R("Scratch", texT, rtT); var free = R("Free", v); var readM = R("Read", v, rtT, texT);
        var save = R("Save", v, rtT); var load = R("Load", texT, rtT); var clearM = R("ClearSaved", v, rtT);

        void Body(MethodDefinition m, MethodReference call)   // { SoMaps.<call>(m_cTextureProfile); }
        {
            m.Body.Variables.Clear(); m.Body.ExceptionHandlers.Clear(); m.Body.Instructions.Clear();
            var il = m.Body.GetILProcessor();
            il.Emit(OpCodes.Ldarg_0); il.Emit(OpCodes.Ldfld, rtF); il.Emit(OpCodes.Call, call); il.Emit(OpCodes.Ret);
        }
        Body(saveTemp, save); Body(clear, clearM);

        // this.m_xTexture -> SoMaps.<call>(this.m_cTextureProfile); SoMaps.Free() before every return
        void Swap(MethodDefinition m, FieldDefinition f, MethodReference call)
        {
            var il = m.Body.GetILProcessor();
            foreach (var i in m.Body.Instructions.ToList())
            {
                if (i.OpCode.Code == Code.Ldfld && Cecil.SameField(i.Operand, f)) { i.Operand = rtF; il.InsertAfter(i, il.Create(OpCodes.Call, call)); }
                else if (i.OpCode.Code == Code.Ret) { i.OpCode = OpCodes.Call; i.Operand = free; il.InsertAfter(i, il.Create(OpCodes.Ret)); }
            }
        }
        Swap(loadTemp, tmpF, load); Swap(toDisk, auxF, scratch); Swap(fromDisk, auxF, scratch);
        read.Operand = readM;

        // Awake: only m_ClearColor = ...; ClearTextures();
        var ins = awake.Body.Instructions;
        while (ins.Count > 0 && !(ins[0].OpCode.Code == Code.Ldarg_0 && ins[1].OpCode.Code == Code.Ldc_R4)) ins.RemoveAt(0);
        game.MarkChanged(asm);
        return res;
    }
}
