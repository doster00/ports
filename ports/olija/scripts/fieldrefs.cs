#:package Mono.Cecil@0.11.6
// fieldrefs.cs DLL TIPO CAMPO[,CAMPO2...] : quem grava (stfld/stsfld) cada campo, com as 6 instruções antes
using Mono.Cecil; using Mono.Cecil.Cil; using System.Linq;
using var m = ModuleDefinition.ReadModule(args[0]);
var want = args[2].Split(',');
foreach (var t in m.GetTypes()) foreach (var md in t.Methods.Where(x => x.HasBody))
{
    var ins = md.Body.Instructions;
    for (int k = 0; k < ins.Count; k++)
        if ((ins[k].OpCode == OpCodes.Stfld || ins[k].OpCode == OpCodes.Stsfld) && ins[k].Operand is FieldReference f
            && f.DeclaringType.Name == args[1] && want.Contains(f.Name))
        {
            System.Console.WriteLine($"== {t.FullName}.{md.Name} grava {f.Name}");
            for (int j = System.Math.Max(0, k - 6); j <= k; j++) System.Console.WriteLine("   " + ins[j]);
        }
}
