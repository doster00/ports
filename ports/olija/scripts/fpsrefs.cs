#:package Mono.Cecil@0.11.6
// fpsrefs.cs DLL: lista os métodos que chamam set_targetFrameRate / set_vSyncCount / set_maximumDeltaTime / set_fixedDeltaTime / set_captureFramerate
using Mono.Cecil; using Mono.Cecil.Cil; using System.Linq;
using var m = ModuleDefinition.ReadModule(args[0]);
var names = new[] { "set_targetFrameRate", "set_vSyncCount", "set_maximumDeltaTime", "set_fixedDeltaTime", "set_captureFramerate", "get_targetFrameRate", "get_deltaTime", "get_unscaledDeltaTime" };
foreach (var t in m.GetTypes()) foreach (var md in t.Methods.Where(x => x.HasBody))
  foreach (var i in md.Body.Instructions.Where(i => i.Operand is MethodReference r && names.Contains(r.Name)))
  { var r = (MethodReference)i.Operand; if (r.Name.StartsWith("get_delta") || r.Name.StartsWith("get_unscaled")) continue;
    System.Console.WriteLine($"{t.FullName}.{md.Name}: {r.DeclaringType.Name}.{r.Name}  prev={i.Previous}"); }
// contagem de deltaTime (para saber se o jogo anda por tempo ou por quadro)
int dt = m.GetTypes().SelectMany(t => t.Methods.Where(x => x.HasBody)).SelectMany(md => md.Body.Instructions).Count(i => i.Operand is MethodReference r && r.Name == "get_deltaTime");
System.Console.WriteLine($"get_deltaTime: {dt} chamadas");
