// PedestalFix: corrige um laco infinito do proprio Valfaris. Uso: pedestalfix Assembly-CSharp.dll saida
// HekatePedestal.RoutineAddPointOfInterest (pedestal 1 vazio da LandingPad, com dicas ligadas):
//   while (counter < 2) { if (Stage.CanUpdate) { counter++; ...; yield return null; } }
// Se a corrotina e retomada com o tempo parado (timeScale 0 ou pausa), nunca chega ao yield e gira para sempre na thread
// principal (R36S, 23/12/2026: travou ao carregar o save, UnityMain 100 %, amostras em MoveNext/get_CanUpdate).
// Aqui o "brfalse" depois de get_CanUpdate passa a ir para o mesmo "yield return null": com o tempo parado espera um quadro
// e testa de novo, sem contar. Nada mais muda.
// O mesmo defeito em Bomber.RoutineAscend (while timer<1 { if CanUpdate { ...; yield WaitForFixedUpdate } }): um hit stop durante a
// subida do Bomber travaria do mesmo jeito; corrigido igual.
using System; using System.Linq; using Mono.Cecil; using Mono.Cecil.Cil;
class A { static void Main(string[] a){
  var r=new DefaultAssemblyResolver(); r.AddSearchDirectory(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(a[0])));
  var m=ModuleDefinition.ReadModule(a[0], new ReaderParameters{AssemblyResolver=r});
  foreach(var tm in new[]{new[]{"HekatePedestal","RoutineAddPointOfInterest"},new[]{"Bomber","RoutineAscend"}}){
  var it=m.GetType(tm[0]).NestedTypes.Single(x=>x.Name.Contains(tm[1]));
  var mn=it.Methods.Single(x=>x.Name=="MoveNext"); var ins=mn.Body.Instructions;
  var cu=ins.Where(i=>i.OpCode==OpCodes.Call&&((MethodReference)i.Operand).Name=="get_CanUpdate").ToList();
  if(cu.Count!=1) throw new Exception(tm[0]+" get_CanUpdate: "+cu.Count);
  var br=cu[0].Next;
  if(br.OpCode!=OpCodes.Brfalse&&br.OpCode!=OpCodes.Brfalse_S) throw new Exception("depois de get_CanUpdate: "+br);
  var cur=ins.Where(i=>i.OpCode==OpCodes.Stfld&&((FieldReference)i.Operand).Name.Contains("current")&&(i.Previous.OpCode==OpCodes.Ldnull||i.Previous.OpCode==OpCodes.Newobj)).ToList();
  if(cur.Count!=1) throw new Exception(tm[0]+" yield: "+cur.Count);
  var start=cur[0].Previous.Previous;
  if(start.OpCode!=OpCodes.Ldarg_0) throw new Exception("inicio do yield: "+start);
  br.OpCode=OpCodes.Brfalse; br.Operand=start;
  Console.WriteLine(tm[0]+"."+tm[1]+": brfalse -> "+start+" ("+cur[0].Previous+")");
  }
  m.Write(a[1]); Console.WriteLine("ok"); } }
