// Weave: chama <Classe>.Init() no inicio de Stage.Awake. Uso: weave Assembly-CSharp.dll plugin.dll Classe saida
using System; using System.Linq; using Mono.Cecil; using Mono.Cecil.Cil;
class W { static void Main(string[] a){ var r=new DefaultAssemblyResolver(); r.AddSearchDirectory(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(a[0])));
 var m=ModuleDefinition.ReadModule(a[0], new ReaderParameters{AssemblyResolver=r}); var p=ModuleDefinition.ReadModule(a[1]);
 var init=m.Import(p.GetType(a[2]).Methods.First(x=>x.Name=="Init")); var aw=m.GetType("Stage").Methods.First(x=>x.Name=="Awake");
 var il=aw.Body.GetILProcessor(); il.InsertBefore(aw.Body.Instructions[0], il.Create(OpCodes.Call,init)); if(a[2]=="SlainFix"){ // valores por passo: passo 0,01 s -> 1/60 s (x0,6)
  int n=0; Action<string,string,float,float> k=(c,f,x,y)=>{ foreach(var i in m.GetType(c).Methods.First(q=>q.Name==f).Body.Instructions) if(i.OpCode==OpCodes.Ldc_R4&&(float)i.Operand==x){ i.Operand=y; n++; } };
  k("MovingPlatform","UpdatePosition",95f,57f); k("OldCameraFollow","TrackPlayer",50f,30f); k("OldCameraFollow","TrackPlayer",7.5f,4.5f); Console.WriteLine("constantes "+n); if(n!=3) throw new Exception("esperava 3"); }
 m.Write(a[3]); Console.WriteLine("ok"); } }
