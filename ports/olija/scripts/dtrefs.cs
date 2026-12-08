#:package Mono.Cecil@0.11.6
// dtrefs.cs DLL: métodos que leem Time.deltaTime/unscaledDeltaTime/time/realtimeSinceStartup, com as 8 instruções seguintes
using Mono.Cecil; using Mono.Cecil.Cil; using System.Linq;
using var m = ModuleDefinition.ReadModule(args[0]);
var names = new[] { "get_deltaTime", "get_unscaledDeltaTime", "get_realtimeSinceStartup", "get_smoothDeltaTime" };
foreach (var t in m.GetTypes()) foreach (var md in t.Methods.Where(x => x.HasBody))
{
    var ins = md.Body.Instructions;
    for (int k = 0; k < ins.Count; k++)
        if (ins[k].Operand is MethodReference r && names.Contains(r.Name) && (args.Length < 2 || t.Name.StartsWith(args[1])))
        {
            System.Console.WriteLine($"== {t.FullName}.{md.Name}: {r.Name}");
            for (int j = k + 1; j < System.Math.Min(ins.Count, k + 9); j++) System.Console.WriteLine("   " + ins[j]);
        }
}
