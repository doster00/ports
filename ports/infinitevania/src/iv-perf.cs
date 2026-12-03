#:package Mono.Cecil@0.11.6
// iv-perf.cs IN_DIR OUT_DIR MANAGED_DO_JOGO
// Engasgos periódicos no RG43H (perfil 30/11, captures/prof-640-semluz.txt: ~13% do UnityMain em
// FindObjectsOfType/FindObjectsOfTypeAll):
//  1. SubtitleSizeManager.Update chama ScanForTexts a cada 0,5 s (Resources.FindObjectsOfTypeAll<TMP_Text> + reaplica o
//     tamanho em todos os textos). Com o tamanho Normal a escala é 1,0: a varredura não muda nada. Patch: no início de
//     Update, `if (CurrentSize == Normal) return;` (troca de cena e SetSize continuam varrendo).
//  2. PerformanceLightsSettings.LateUpdate (luzes desligadas) faz FindObjectsOfType<Light2D>(true) a cada 1 s.
//     Patch: intervalo 1 s -> 5 s (Apply continua varrendo na hora em que a opção muda).
using System;
using System.IO;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

if (args.Length < 3) throw new ArgumentException("uso: iv-perf.cs IN_DIR OUT_DIR MANAGED_DO_JOGO");
var resolver = new DefaultAssemblyResolver();
resolver.AddSearchDirectory(args[0]);
resolver.AddSearchDirectory(args[2]);
using var game = ModuleDefinition.ReadModule(Path.Combine(args[0], "Assembly-CSharp.dll"),
    new ReaderParameters { AssemblyResolver = resolver, ReadingMode = ReadingMode.Immediate });

// 1. legendas
var ssm = game.GetType("SubtitleSizeManager") ?? throw new Exception("SubtitleSizeManager não encontrado");
var upd = ssm.Methods.Single(m => m.Name == "Update" && !m.HasParameters);
var getSize = ssm.Methods.Single(m => m.Name == "get_CurrentSize");
var first = upd.Body.Instructions[0];
if (first.OpCode == OpCodes.Call && first.Operand is MethodReference mr && mr.Name == "get_CurrentSize")
{
    Console.WriteLine("SubtitleSizeManager.Update: já aplicado");
}
else
{
    var il = upd.Body.GetILProcessor();
    il.InsertBefore(first, il.Create(OpCodes.Call, getSize));
    il.InsertBefore(first, il.Create(OpCodes.Ldc_I4_1));          // GameTextSize.Normal
    il.InsertBefore(first, il.Create(OpCodes.Bne_Un, first));
    il.InsertBefore(first, il.Create(OpCodes.Ret));
    upd.Body.MaxStackSize = Math.Max(upd.Body.MaxStackSize, 2);
    Console.WriteLine("SubtitleSizeManager.Update: sem varredura periódica no tamanho Normal");
}

// 2. luzes
var pls = game.GetType("PerformanceLightsSettings") ?? throw new Exception("PerformanceLightsSettings não encontrado");
var late = pls.Methods.Single(m => m.Name == "LateUpdate" && !m.HasParameters);
var timer = pls.Fields.Single(f => f.Name == "lightRefreshTimer");
var ins = late.Body.Instructions;
int n = 0;
for (int i = 0; i + 1 < ins.Count; i++)
{
    if (ins[i].OpCode == OpCodes.Ldc_R4 && ins[i + 1].OpCode == OpCodes.Stfld && ins[i + 1].Operand == (object)timer)
    {
        var v = (float)ins[i].Operand;
        if (v == 1f) { ins[i].Operand = 5f; n++; }
        else if (v == 5f) { Console.WriteLine("PerformanceLightsSettings.LateUpdate: já aplicado"); n = -1; }
    }
}
if (n == 0) throw new Exception("ldc.r4 1 -> lightRefreshTimer não achado");
if (n > 0) Console.WriteLine($"PerformanceLightsSettings.LateUpdate: varredura de luzes 1 s -> 5 s ({n})");

Directory.CreateDirectory(args[1]);
game.Write(Path.Combine(args[1], "Assembly-CSharp.dll"));
