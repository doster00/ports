#:package Mono.Cecil@0.11.6
// cotl-orientation-invert.cs IN_DIR OUT_DIR [MANAGED_DO_JOGO]
// O hook do Codex (Bootstrap.UpdatePortOrientation) grava "1" (inverter a imagem) só em Splash e Main Menu.
// No RG52 o jogo em si (Game Biome Intro e demais) também sai de cabeça para baixo; só a QuoteScreen sai certa.
// Este patch inverte a regra: "0" para QuoteScreen, "1" para todas as outras cenas.
using System;
using System.IO;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

if (args.Length < 2) throw new ArgumentException("uso: cotl-orientation-invert.cs IN_DIR OUT_DIR [MANAGED_DO_JOGO]");
var resolver = new DefaultAssemblyResolver();
resolver.AddSearchDirectory(args[0]);
if (args.Length > 2) resolver.AddSearchDirectory(args[2]);
using var game = ModuleDefinition.ReadModule(Path.Combine(args[0], "Assembly-CSharp.dll"),
    new ReaderParameters { AssemblyResolver = resolver, ReadingMode = ReadingMode.Immediate });
var cb = game.GetType("DOGames.Scripts.Bootstrap").Methods.Single(m => m.Name == "UpdatePortOrientation");
var strs = cb.Body.Instructions.Where(i => i.OpCode == OpCodes.Ldstr).ToList();
if (strs.Any(i => (string)i.Operand == "QuoteScreen")) { Console.WriteLine("já aplicado"); return; }
foreach (var i in strs)
{
    switch ((string)i.Operand)
    {
        case "Splash": case "Main Menu": i.Operand = "QuoteScreen"; break;   // as cenas comparadas
        case "1": i.Operand = "0"; break;                                    // achou: não inverter
        case "0": i.Operand = "1"; break;                                    // as demais: inverter
    }
}
Directory.CreateDirectory(args[1]);
game.Write(Path.Combine(args[1], "Assembly-CSharp.dll"));
Console.WriteLine("UpdatePortOrientation: inverte em todas as cenas menos QuoteScreen");
