// Aspect43: Valfaris em 4:3 cheio. Uso: aspect43 Assembly-CSharp.dll saida [crop]
// Padrao "alto" (23/12/2026): zoom original do jogo (em 4:3 mostra a largura toda do 16:9 e mais acima/abaixo), sem barras.
// "crop" (descartado pelo usuário: a camera adianta para o lado e o personagem saia da area visivel) = zoom de 16:9, laterais cortadas.
// O jogo (Steel Mantis, mesmo padrao do Slain) faz o zoom da camera com (altura/largura) x multiplicador e cobre a sobra de uma tela
// mais alta que 16:9 com barras (Stage.GetAspectSpacing, que tambem desloca o HUD e o menu de pausa). Aqui:
//   (so com crop) Calculations.GetOrthoDefault(w,h,m) = 0,5625 x m
//   Stage.GetAspectSpacing(...)          = sem barras, espacamento zero
// Em 16:9 (UA_ASPECT=16:9, janela 640x360) os dois dao o mesmo que o original. Nenhum metodo novo: so os corpos trocados.
using System; using System.Linq; using Mono.Cecil; using Mono.Cecil.Cil;
class A { static void Main(string[] a){
  var r=new DefaultAssemblyResolver(); r.AddSearchDirectory(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(a[0])));
  var m=ModuleDefinition.ReadModule(a[0], new ReaderParameters{AssemblyResolver=r});
  bool crop=a.Length>2&&a[2]=="crop"; ILProcessor il;
  if(crop){
  var go=m.GetType("Calculations").Methods.Single(x=>x.Name=="GetOrthoDefault");
  if(go.Parameters.Count!=3) throw new Exception("GetOrthoDefault: assinatura inesperada");
  go.Body.Instructions.Clear(); go.Body.Variables.Clear(); go.Body.ExceptionHandlers.Clear();
  il=go.Body.GetILProcessor();
  il.Append(il.Create(OpCodes.Ldc_R4,0.5625f)); il.Append(il.Create(OpCodes.Ldarg_2)); il.Append(il.Create(OpCodes.Mul)); il.Append(il.Create(OpCodes.Ret));
  }
  var sp=m.GetType("Stage").Methods.Single(x=>x.Name=="GetAspectSpacing");
  if(sp.Parameters.Count!=4||sp.IsStatic) throw new Exception("GetAspectSpacing: assinatura inesperada");
  var v2=((ByReferenceType)sp.Parameters[3].ParameterType).ElementType;
  sp.Body.Instructions.Clear(); sp.Body.Variables.Clear(); sp.Body.ExceptionHandlers.Clear();
  il=sp.Body.GetILProcessor();
  il.Append(il.Create(OpCodes.Ldarg_3)); il.Append(il.Create(OpCodes.Ldc_I4_1)); il.Append(il.Create(OpCodes.Stind_I1));
  il.Append(il.Create(OpCodes.Ldarg_S,sp.Parameters[3])); il.Append(il.Create(OpCodes.Initobj,v2)); il.Append(il.Create(OpCodes.Ret));
  // Persistence.Awake reaplica a resolucao do save (Screen.SetResolution): um save de 640x360 (16:9) deixa a imagem 640x360 colada
  // embaixo da janela 640x480. Sem essa chamada o jogo fica no tamanho da janela que o port da (e o grava no save logo depois).
  var aw=m.GetType("Persistence").Methods.Single(x=>x.Name=="Awake"); int k=0;
  foreach(var i in aw.Body.Instructions.ToList()) if(i.OpCode==OpCodes.Call&&((MethodReference)i.Operand).Name=="SetResolution"&&((MethodReference)i.Operand).DeclaringType.Name=="Screen"){
    int n=((MethodReference)i.Operand).Parameters.Count; var p=aw.Body.GetILProcessor();
    for(int j=1;j<n;j++) p.InsertBefore(i,p.Create(OpCodes.Pop));
    i.OpCode=OpCodes.Pop; i.Operand=null; k++; }
  if(k!=1) throw new Exception("Persistence.Awake: esperava 1 SetResolution, achei "+k);
  if(!crop){
    // Modo alto: a arte do cenario acaba onde acabava o quadro 16:9 (cortes retos no alto). A camera desce pela diferenca de zoom,
    // a borda de cima fica onde era no 16:9 e o cenario extra vai todo para baixo (chao). Calculations.PortCamShift(p, ortho):
    //   r = Screen.height/Screen.width; se r > 0,5626: p.y -= ortho * (1 - 0,5625/r)   (16:9: nada muda)
    // chamado em StageCam.UpdatePosition logo antes de RB.MovePosition (so a imagem; Position e o retangulo do jogo ficam iguais).
    var calc=m.GetType("Calculations");
    var sw=m.GetMemberReferences().OfType<MethodReference>().First(x=>x.Name=="get_width"&&x.DeclaringType.FullName=="UnityEngine.Screen");
    var sh=m.GetMemberReferences().OfType<MethodReference>().First(x=>x.Name=="get_height"&&x.DeclaringType.FullName=="UnityEngine.Screen");
    var mp0=m.GetType("StageCam").Methods.Single(x=>x.Name=="UpdatePosition");
    var mv=mp0.Body.Instructions.Single(x=>(x.OpCode==OpCodes.Callvirt||x.OpCode==OpCodes.Call)&&((MethodReference)x.Operand).Name=="MovePosition");
    var vec2=((MethodReference)mv.Operand).Parameters[0].ParameterType;
    if(vec2.FullName!="UnityEngine.Vector2"&&vec2.FullName!="UnityEngine.Vector3") throw new Exception("MovePosition("+vec2.FullName+")");
    var fy=new FieldReference("y",m.TypeSystem.Single,vec2);
    var shm=new MethodDefinition("PortCamShift",MethodAttributes.Public|MethodAttributes.Static|MethodAttributes.HideBySig,vec2);
    shm.Parameters.Add(new ParameterDefinition("p",ParameterAttributes.None,vec2)); shm.Parameters.Add(new ParameterDefinition("ortho",ParameterAttributes.None,m.TypeSystem.Single));
    shm.Body.Variables.Add(new VariableDefinition(m.TypeSystem.Single)); shm.Body.InitLocals=true;
    var q=shm.Body.GetILProcessor(); var done=q.Create(OpCodes.Ldarg_0);
    q.Append(q.Create(OpCodes.Call,sh)); q.Append(q.Create(OpCodes.Conv_R4)); q.Append(q.Create(OpCodes.Call,sw)); q.Append(q.Create(OpCodes.Conv_R4)); q.Append(q.Create(OpCodes.Div)); q.Append(q.Create(OpCodes.Stloc_0));
    q.Append(q.Create(OpCodes.Ldloc_0)); q.Append(q.Create(OpCodes.Ldc_R4,0.5626f)); q.Append(q.Create(OpCodes.Ble_Un,done));
    q.Append(q.Create(OpCodes.Ldarga_S,shm.Parameters[0])); q.Append(q.Create(OpCodes.Dup)); q.Append(q.Create(OpCodes.Ldfld,fy));
    q.Append(q.Create(OpCodes.Ldarg_1)); q.Append(q.Create(OpCodes.Ldc_R4,1f)); q.Append(q.Create(OpCodes.Ldc_R4,0.5625f)); q.Append(q.Create(OpCodes.Ldloc_0)); q.Append(q.Create(OpCodes.Div));
    q.Append(q.Create(OpCodes.Sub)); q.Append(q.Create(OpCodes.Mul)); q.Append(q.Create(OpCodes.Sub)); q.Append(q.Create(OpCodes.Stfld,fy));
    q.Append(done); q.Append(q.Create(OpCodes.Ret));
    calc.Methods.Add(shm);
    var getOrtho=m.GetType("StageCam").Properties.Single(x=>x.Name=="Ortho").GetMethod;
    var pp=mp0.Body.GetILProcessor();
    pp.InsertBefore(mv,pp.Create(OpCodes.Ldarg_0)); pp.InsertBefore(mv,pp.Create(OpCodes.Call,getOrtho)); pp.InsertBefore(mv,pp.Create(OpCodes.Call,shm));
  }
  m.Write(a[1]); Console.WriteLine("ok"); } }
