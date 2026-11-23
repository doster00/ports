#:package Mono.Cecil@0.11.6
// skul-title-hdr.cs IN_DIR OUT_DIR
// Tela de título preta no ua_host (RG52/R36S): a câmera do título (Scenes.Main) não tem HDR nem pós-processamento,
// então o Renderer2D do URP 10 desenha direto no CameraTarget, e o GLES do player Android acaba com um framebuffer
// sem cor (UA_GL_TRACE: "fb1 = tex0 960x540 no colour buffer"): a arte e os textos somem, só fica o clear preto.
// O patch liga allowHDR na Camera.main no início de Scenes.Main.Start: o Renderer2D cria a textura de cor
// intermediária (R11G11B10, como no jogo) e copia para a tela.
using System;
using System.IO;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

if (args.Length < 2) throw new ArgumentException("uso: skul-title-hdr.cs IN_DIR OUT_DIR [MANAGED_DO_JOGO]");
var resolver = new DefaultAssemblyResolver();
resolver.AddSearchDirectory(args[0]);
if (args.Length > 2) resolver.AddSearchDirectory(args[2]);
var input = Path.Combine(args[0], "Assembly-CSharp.dll");
using var game = ModuleDefinition.ReadModule(input, new ReaderParameters { AssemblyResolver = resolver, ReadingMode = ReadingMode.Immediate });
var main = game.GetType("Scenes.Main") ?? throw new Exception("Scenes.Main não encontrado");
var start = main.Methods.Single(m => m.Name == "Start" && !m.HasParameters);
if (start.Body.Instructions.Any(i => i.Operand is MethodReference r && r.Name == "set_allowHDR"))
{
    Console.WriteLine("já aplicado");
    return;
}
var core = AssemblyDefinition.ReadAssembly(Path.Combine(args[0], "UnityEngine.CoreModule.dll"), new ReaderParameters { AssemblyResolver = resolver });
var camera = core.MainModule.GetType("UnityEngine.Camera");
var getMain = game.ImportReference(camera.Methods.Single(m => m.Name == "get_main"));
var setHdr = game.ImportReference(camera.Methods.Single(m => m.Name == "set_allowHDR"));

var il = start.Body.GetILProcessor();
var first = start.Body.Instructions[0];
var setIt = il.Create(OpCodes.Ldc_I4_1);
var pop = il.Create(OpCodes.Pop);
il.InsertBefore(first, il.Create(OpCodes.Call, getMain));
il.InsertBefore(first, il.Create(OpCodes.Dup));
il.InsertBefore(first, il.Create(OpCodes.Brtrue_S, setIt));
il.InsertBefore(first, pop);
il.InsertBefore(first, il.Create(OpCodes.Br_S, first));
il.InsertBefore(first, setIt);
il.InsertBefore(first, il.Create(OpCodes.Callvirt, setHdr));
start.Body.MaxStackSize = Math.Max(start.Body.MaxStackSize, 2);

Directory.CreateDirectory(args[1]);
game.Write(Path.Combine(args[1], "Assembly-CSharp.dll"));
Console.WriteLine("Scenes.Main.Start: Camera.main.allowHDR = true");
