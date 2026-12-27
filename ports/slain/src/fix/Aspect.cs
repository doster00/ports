// Aspect: 4:3 na partida. Uso: aspect Assembly-CSharp.dll saida
// O jogo faz a camera com orthographicSize = (altura/largura) x 2,489: 1,40 em 16:9, 1,87 em 4:3 (mostra mais acima e abaixo) e cobre
// a sobra com duas barras (Stage.CreateAspectBars, acima de 1,41). Acrescenta Calculations.PortOrtho/PortOrthoBars e troca as chamadas
// de GetOrthoDefault em OldCameraFollow.Inititate e Stage.CreateAspectBars. SLAIN_ASPECT (variavel de ambiente):
//   4:3 (padrao) = zoom de 16:9 (1,40): mesma altura de cena, laterais cortadas, sem barras
//   tall         = zoom original de 4:3 (1,87) sem as barras: mostra o que as barras cobriam
//   16:9         = jogo original (barras)
// Menus (MenuGamepad/MenuKeyboard) continuam com o valor real.
using System; using System.Linq; using Mono.Cecil; using Mono.Cecil.Cil;
class A { static void Main(string[] a){
  var r=new DefaultAssemblyResolver(); r.AddSearchDirectory(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(a[0])));
  var m=ModuleDefinition.ReadModule(a[0], new ReaderParameters{AssemblyResolver=r});
  var cor=r.Resolve(m.AssemblyReferences.First(x=>x.Name=="mscorlib"));
  var getenv=m.Import(cor.MainModule.GetType("System.Environment").Methods.First(x=>x.Name=="GetEnvironmentVariable"&&x.Parameters.Count==1));
  var streq=m.Import(cor.MainModule.GetType("System.String").Methods.First(x=>x.Name=="op_Equality"));
  var calc=m.GetType("Calculations"); var orig=calc.Methods.First(x=>x.Name=="GetOrthoDefault");
  if(calc.Methods.Any(x=>x.Name=="PortOrtho")) throw new Exception("ja tem PortOrtho");
  // modos que voltam ao valor original; o resto devolve 1,4
  Func<string,string[],MethodDefinition> make=(name,keep)=>{
    var md=new MethodDefinition(name,MethodAttributes.Public|MethodAttributes.Static|MethodAttributes.HideBySig,m.TypeSystem.Single);
    md.Body.Variables.Add(new VariableDefinition(m.TypeSystem.String)); md.Body.InitLocals=true;
    var il=md.Body.GetILProcessor(); var callOrig=il.Create(OpCodes.Call,orig);
    il.Append(il.Create(OpCodes.Ldstr,"SLAIN_ASPECT")); il.Append(il.Create(OpCodes.Call,getenv)); il.Append(il.Create(OpCodes.Stloc_0));
    foreach(var k in keep){ il.Append(il.Create(OpCodes.Ldloc_0)); il.Append(il.Create(OpCodes.Ldstr,k)); il.Append(il.Create(OpCodes.Call,streq)); il.Append(il.Create(OpCodes.Brtrue,callOrig)); }
    il.Append(il.Create(OpCodes.Ldc_R4,1.4f)); il.Append(il.Create(OpCodes.Ret)); il.Append(callOrig); il.Append(il.Create(OpCodes.Ret));
    calc.Methods.Add(md); return md; };
  var cam=make("PortOrtho",new[]{"16:9","tall"}); var bars=make("PortOrthoBars",new[]{"16:9"});
  int n=0; Action<string,string,MethodDefinition> swap=(t,f,to)=>{ foreach(var i in m.GetType(t).Methods.First(q=>q.Name==f).Body.Instructions)
      if(i.OpCode==OpCodes.Call&&((MethodReference)i.Operand).Name=="GetOrthoDefault"&&((MethodReference)i.Operand).DeclaringType.Name=="Calculations"){ i.Operand=to; n++; } };
  swap("OldCameraFollow","Inititate",cam); swap("Stage","CreateAspectBars",bars);
  Console.WriteLine("chamadas trocadas "+n); if(n!=2) throw new Exception("esperava 2");
  m.Write(a[1]); Console.WriteLine("ok"); } }
