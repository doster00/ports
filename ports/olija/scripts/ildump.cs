#:package Mono.Cecil@0.11.6
using Mono.Cecil; using System.Linq;
using var m = ModuleDefinition.ReadModule(args[0]);
var md = m.GetType(args[1]).Methods.First(x => x.Name == args[2]);
foreach (var v in md.Body.Variables) System.Console.WriteLine($"var {v.Index} {v.VariableType}");
foreach (var i in md.Body.Instructions.Take(int.Parse(args.Length > 3 ? args[3] : "60"))) System.Console.WriteLine(i);
