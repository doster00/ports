// NoReverb: desliga o AudioReverbFilter de cada SoundAudioSource do Valfaris. Uso: noreverb Assembly-CSharp.dll saida
// Motivo (23/12/2026, R36S): a FMOD mixer thread fica a 75-92 % de um nucleo ja no titulo; cada fonte de som (16 sfx + 4 UI + cada
// SoundLooper) leva um AudioReverbFilter (DSP SFX Reverb do FMOD). Nos golpes entram mais vozes, o mixer passa de 100 % e a
// thread principal espera. Aqui: em SoundAudioSource.Initiate, logo depois de "AudioReverbFilter.reverbPreset = 0", entra
// "AudioReverbFilter.enabled = false" (filtro desligado = DSP ignorado). O componente continua existindo: SetAudioReverbFilter
// so muda o preset e nao quebra. Nenhum metodo novo; so 4 instrucoes.
using System; using System.Linq; using Mono.Cecil; using Mono.Cecil.Cil;
class A { static void Main(string[] a){
  var r=new DefaultAssemblyResolver(); r.AddSearchDirectory(System.IO.Path.GetDirectoryName(System.IO.Path.GetFullPath(a[0])));
  var m=ModuleDefinition.ReadModule(a[0], new ReaderParameters{AssemblyResolver=r});
  var t=m.GetType("SoundAudioSource");
  var ini=t.Methods.Single(x=>x.Name=="Initiate");
  var getF=t.Properties.Single(x=>x.Name=="AudioReverbFilter").GetMethod;
  var setPreset=ini.Body.Instructions.Where(i=>(i.OpCode==OpCodes.Callvirt||i.OpCode==OpCodes.Call)&&((MethodReference)i.Operand).Name=="set_reverbPreset").ToList();
  if(setPreset.Count!=1) throw new Exception("Initiate: esperava 1 set_reverbPreset, achei "+setPreset.Count);
  var setEnabled=m.GetMemberReferences().OfType<MethodReference>().First(x=>x.Name=="set_enabled"&&x.DeclaringType.FullName=="UnityEngine.Behaviour");
  var il=ini.Body.GetILProcessor(); var at=setPreset[0];
  var i4=il.Create(OpCodes.Callvirt,setEnabled);
  il.InsertAfter(at,i4);
  il.InsertBefore(i4,il.Create(OpCodes.Ldarg_0));
  il.InsertBefore(i4,il.Create(OpCodes.Call,getF));
  il.InsertBefore(i4,il.Create(OpCodes.Ldc_I4_0));
  m.Write(a[1]); Console.WriteLine("ok"); } }
