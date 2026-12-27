// cctors <Managed> <jitwarm.txt> <saida.txt>: classes do jogo cujo construtor estatico e puro (so cria valores e guarda nos proprios campos),
// logo pode rodar na tela de carga sem efeito visivel. O jitwarm do ua_host deixa em espera todo metodo que toca numa classe com .cctor
// ainda nao rodado. Saida: "<assembly> <tipo>" (nomes para Assembly.GetType).
using System; using System.Collections.Generic; using System.IO; using System.Linq; using Mono.Cecil; using Mono.Cecil.Cil;
static class P {
  static readonly Dictionary<string,string> memo = new(); static readonly HashSet<string> busy = new();
  static MethodDefinition Cctor(TypeDefinition t) => t.Methods.FirstOrDefault(m => m.IsConstructor && m.IsStatic);
  static bool Sys(string ns) => ns == "System" || ns.StartsWith("System.Collections") || ns == "System.Text" || ns == "System.Text.RegularExpressions";
  static readonly string[] unityOk = { "UnityEngine.Vector2","UnityEngine.Vector3","UnityEngine.Vector4","UnityEngine.Color","UnityEngine.Color32","UnityEngine.Quaternion","UnityEngine.Rect","UnityEngine.Matrix4x4","UnityEngine.Vector2Int","UnityEngine.Vector3Int","UnityEngine.Bounds" };
  static string Why(MethodDefinition m, TypeDefinition owner, int depth) {          // null = puro
    if (m == null || !m.HasBody) return "sem corpo";
    if (depth > 4) return "fundo demais";
    foreach (var i in m.Body.Instructions) {
      if (i.OpCode.Code == Code.Stsfld) { var f = (FieldReference)i.Operand; if (f.DeclaringType.Resolve() != owner) return "grava em " + f.DeclaringType.Name; }
      else if (i.OpCode.Code == Code.Ldsfld || i.OpCode.Code == Code.Ldsflda) {
        var d = ((FieldReference)i.Operand).DeclaringType; var r = d.Resolve(); if (r == null) return "?"; if (r == owner || Sys(r.Namespace)) continue;
        if (i.OpCode.Code == Code.Ldsfld && !(((FieldReference)i.Operand).Resolve()?.IsInitOnly ?? false) && !r.Namespace.StartsWith("UnityEngine")) return "le campo mutavel de " + r.Name;
        if (Cctor(r) != null) { var w = Type(r); if (w != null) return "le " + r.Name + ": " + w; } }
      else if (i.OpCode.Code is Code.Call or Code.Callvirt or Code.Newobj) {
        var c = (MethodReference)i.Operand; var dt = c.DeclaringType.GetElementType(); string full = dt.FullName, ns = dt.Namespace;
        if (dt.IsNested && ns == "") { var o = dt; while (o.DeclaringType != null) o = o.DeclaringType; ns = o.Namespace; }
        if (full is "System.Environment" or "System.Threading.Thread" or "System.GC" or "System.Activator" or "System.DateTime" or "System.Random" or "System.Guid") return "chama " + full;
        if (Sys(ns) || full == "System.Runtime.CompilerServices.RuntimeHelpers" && c.Name == "InitializeArray") continue;
        if (unityOk.Contains(full)) continue;
        if (full == "UnityEngine.Animator" && c.Name == "StringToHash" || full == "UnityEngine.Shader" && c.Name == "PropertyToID") continue;
        var d = c.Resolve(); if (d == null) return "nao resolvido " + full;
        if (d.DeclaringType.Module != owner.Module || i.OpCode.Code == Code.Callvirt && d.IsVirtual) return "chama " + full + "." + c.Name;
        for (var b = d.DeclaringType; b != null && b.FullName != "System.Object"; b = b.BaseType?.Resolve()) if (b.Namespace.StartsWith("UnityEngine")) return "cria/chama " + full;
        if (d.DeclaringType != owner && Cctor(d.DeclaringType) != null) { var w = Type(d.DeclaringType); if (w != null) return "usa " + full + ": " + w; }
        string k = d.FullName; if (!busy.Add(k)) continue; try { var w = Why(d, owner, depth + 1); if (w != null) return c.Name + " > " + w; } finally { busy.Remove(k); } }
      else if (i.OpCode.Code == Code.Calli) return "calli";
    }
    return null;
  }
  static string Type(TypeDefinition t) {
    if (memo.TryGetValue(t.FullName, out var r)) return r; memo[t.FullName] = null;
    if (t.HasGenericParameters) return memo[t.FullName] = "generico";
    return memo[t.FullName] = Why(Cctor(t), t, 0);
  }
  static void Main(string[] a) {
    var res = new DefaultAssemblyResolver(); res.AddSearchDirectory(a[0]); var rp = new ReaderParameters { AssemblyResolver = res };
    var mods = new Dictionary<string, ModuleDefinition>(); var block = new Dictionary<string,int>(); var listed = new HashSet<string>(); int nb = 0, n = 0, okm = 0;
    foreach (var l in File.ReadLines(a[1])) {
      if (l.StartsWith("#")) continue; var p = l.Split(' ', 3); if (p.Length < 3) continue; string f = Path.Combine(a[0], p[0] + ".dll"); if (!File.Exists(f)) continue;
      if (!mods.TryGetValue(p[0], out var mod)) mods[p[0]] = mod = ModuleDefinition.ReadModule(f, rp);
      MethodDefinition m; try { m = mod.LookupToken(Convert.ToInt32(p[1], 16)) as MethodDefinition; } catch { continue; } if (m == null || !m.HasBody || m.Name == ".cctor") continue; n++;
      var ts = new HashSet<TypeDefinition>(); if (Cctor(m.DeclaringType) != null) ts.Add(m.DeclaringType);
      foreach (var i in m.Body.Instructions) if (i.OpCode.Code is Code.Ldsfld or Code.Ldsflda or Code.Stsfld) { var r = ((FieldReference)i.Operand).DeclaringType.Resolve(); if (r != null && Cctor(r) != null) ts.Add(r); }
      if (ts.Count == 0) continue; nb++; if (ts.All(t => Type(t) == null)) okm++;
      foreach (var t in ts) { string k = t.Module.Assembly.Name.Name + " " + t.FullName; block[k] = block.GetValueOrDefault(k) + 1; }
    }
    Console.WriteLine($"{n} metodos da lista, {nb} tocam classe com .cctor, {okm} so em classes puras");
    foreach (var k in block.OrderByDescending(x => x.Value).Take(45)) { var t = k.Key.Split(' ', 2)[1]; Console.WriteLine($"{k.Value,5} {k.Key}  {memo.GetValueOrDefault(t) ?? "PURO"}"); }
    var o = new List<string>(); int tot = 0; var why = new Dictionary<string,int>();
    foreach (var name in new[] { "Assembly-CSharp", "Assembly-CSharp-firstpass", "PlayMaker", "Cinemachine" }) {
      string f = Path.Combine(a[0], name + ".dll"); if (!File.Exists(f)) continue; var mod = mods.TryGetValue(name, out var q) ? q : ModuleDefinition.ReadModule(f, rp);
      foreach (var t in mod.GetTypes()) if (Cctor(t) != null) { tot++; var w = Type(t); if (w == null) o.Add(name + " " + t.FullName.Replace('/', '+')); else { w = w.Split(':')[0]; why[w] = why.GetValueOrDefault(w) + 1; } }
    }
    File.WriteAllText(a[2], string.Join("\n", o) + "\n");
    Console.WriteLine($"{tot} classes com .cctor no jogo, {o.Count} puras ({o.Count(x => x.EndsWith("<>c"))} <>c)"); foreach (var k in why.OrderByDescending(x => x.Value).Take(15)) Console.WriteLine($"  {k.Value} {k.Key}");
  }
}
