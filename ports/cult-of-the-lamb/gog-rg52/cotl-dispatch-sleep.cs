#:package Mono.Cecil@0.11.6
// cotl-dispatch-sleep.cs IN_DIR OUT_DIR [MANAGED_DO_JOGO]
// Cult of the Lamb: DOGames.Threading.DispatchThread.ThreadFunction espera a fila com
// `while (_backgroundThreadQueue.IsEmpty) Thread.Yield();` — nunca dorme e ocupa um núcleo inteiro
// (RG52, UA_PROF: Dispatch_Thread 86 % de um núcleo o tempo todo). Troca Thread.Yield() por Thread.Sleep(1):
// a fila é atendida em até ~1 ms e o núcleo fica livre para UnityMain, a GPU e o carregamento.
using System;
using System.IO;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

if (args.Length < 2) throw new ArgumentException("uso: cotl-dispatch-sleep.cs IN_DIR OUT_DIR [MANAGED_DO_JOGO]");
var resolver = new DefaultAssemblyResolver();
resolver.AddSearchDirectory(args[0]);
if (args.Length > 2) resolver.AddSearchDirectory(args[2]);
var path = Path.Combine(args[0], "DOGames.Threading.dll");
using var module = ModuleDefinition.ReadModule(path, new ReaderParameters { AssemblyResolver = resolver, ReadingMode = ReadingMode.Immediate });
var type = module.Types.Single(t => t.Name == "DispatchThread");
var fn = type.Methods.Single(m => m.Name == "ThreadFunction");
var yields = fn.Body.Instructions.Where(i => i.OpCode == OpCodes.Call && i.Operand is MethodReference r
    && r.Name == "Yield" && r.DeclaringType.FullName == "System.Threading.Thread").ToList();
if (yields.Count == 0)
{
    Console.WriteLine(fn.Body.Instructions.Any(i => i.Operand is MethodReference r && r.Name == "Sleep") ? "já aplicado" : "Thread.Yield não encontrado");
    return;
}
var yieldRef = (MethodReference)yields[0].Operand;
var thread = yieldRef.DeclaringType.Resolve();
var sleep = module.ImportReference(thread.Methods.Single(m => m.Name == "Sleep" && m.Parameters.Count == 1
    && m.Parameters[0].ParameterType.FullName == "System.Int32"));
var il = fn.Body.GetILProcessor();
foreach (var y in yields)
{
    // antes: call bool Thread::Yield(); pop   depois: ldc.i4.1; call void Thread::Sleep(int32); ldc.i4.1; pop
    // (a própria instrução vira o ldc: desvios que apontam para ela continuam certos)
    var dummy = il.Create(OpCodes.Ldc_I4_1);
    il.InsertAfter(y, dummy);
    il.InsertAfter(y, il.Create(OpCodes.Call, sleep));
    y.OpCode = OpCodes.Ldc_I4_1;
    y.Operand = null;
}
Directory.CreateDirectory(args[1]);
module.Write(Path.Combine(args[1], "DOGames.Threading.dll"));
Console.WriteLine($"DispatchThread.ThreadFunction: {yields.Count} Thread.Yield -> Thread.Sleep(1)");
