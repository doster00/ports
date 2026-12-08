// Tails of Iron (build GOG de PC) no player Android do pmunity. Uso: tipatch <Assembly-CSharp.dll in> <out>
// 1. HidLibrary.BusDevice.InitializeBusDevice -> return null: procura DS4/DualSense por hid.dll/setupapi do
//    Windows; o DllNotFoundException abortava o BootStrapper (tela preta). Sem DS4: o jogo segue no XInput.
// 2. SaveDataManager/SaveDataManagerBase: Application.dataPath -> Application.persistentDataPath. Os saves
//    ficam em dataPath/Resources/SaveFiles; no Android dataPath é o OBB (IOException ao criar a pasta).
using System; using System.Linq; using Mono.Cecil; using Mono.Cecil.Cil;
class P { static int Main(string[] a) {
  var res = new DefaultAssemblyResolver();
  res.AddSearchDirectory(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(a[0])));
  var asm = AssemblyDefinition.ReadAssembly(a[0], new ReaderParameters { AssemblyResolver = res });
  var mod = asm.MainModule;
  var t = mod.Types.First(x => x.FullName == "HidLibrary.BusDevice");
  var m = t.Methods.First(x => x.Name == "InitializeBusDevice" && x.IsStatic);
  m.Body.Instructions.Clear(); m.Body.ExceptionHandlers.Clear(); m.Body.Variables.Clear();
  var il = m.Body.GetILProcessor(); il.Emit(OpCodes.Ldnull); il.Emit(OpCodes.Ret);
  Console.WriteLine("ok: HidLibrary.BusDevice.InitializeBusDevice -> null");
  int n = 0; MethodReference pers = null;
  foreach (var tn in new[] { "SaveDataManager", "SaveDataManagerBase" })
    foreach (var mm in mod.Types.First(x => x.FullName == tn).Methods.Where(x => x.HasBody))
      foreach (var ins in mm.Body.Instructions)
        if (ins.OpCode == OpCodes.Call && ins.Operand is MethodReference r && r.Name == "get_dataPath" && r.DeclaringType.FullName == "UnityEngine.Application") {
          if (pers == null) { var d = r.DeclaringType.Resolve(); pers = mod.ImportReference(d.Methods.First(x => x.Name == "get_persistentDataPath")); }
          ins.Operand = pers; n++; Console.WriteLine("ok: " + mm.FullName + ": dataPath -> persistentDataPath");
        }
  if (n == 0) { Console.Error.WriteLine("nenhum dataPath trocado"); return 1; }
  asm.Write(a[1]); return 0; } }
