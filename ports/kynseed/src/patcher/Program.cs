// Adapts the user's own Kynseed.exe and MonoProtoFramework.dll to Linux: path separators, directory listings, audio output.
// usage: kynpatch <original game dir> <port libs dir> <output dir>
using System;
using System.IO;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;

static class P
{
    static readonly string[] KeepExact = { "\\n", "\\b", "\\*", "\\\"", "/\\", "\\/" };

    static bool IsPath(string s, string type)
    {
        if (s.IndexOf('\\') < 0 || type.EndsWith(".UILabel") || KeepExact.Contains(s)) return false;
        return !(s.Contains("\\d") && s.Contains("(")) && !s.Contains("\\s+") && !s.Contains("HH\\:") ;
    }

    static int Main(string[] a)
    {
        if (a.Length < 3) { Console.WriteLine("usage: kynpatch <game> <libs> <out>"); return 2; }
        string game = a[0], libs = a[1], dst = a[2]; Directory.CreateDirectory(dst);
        var res = new DefaultAssemblyResolver(); res.AddSearchDirectory(libs); res.AddSearchDirectory(game);
        foreach (var d in res.GetSearchDirectories().Where(x => x == "." || x == "bin").ToArray()) res.RemoveSearchDirectory(d);
        using (var shim = AssemblyDefinition.ReadAssembly(Path.Combine(libs, "KynShim.dll"), new ReaderParameters { AssemblyResolver = res }))
        {
            int bad = 0;
            foreach (var name in new[] { "MonoProtoFramework.dll", "Kynseed.exe" })
            {
                using (var asm = AssemblyDefinition.ReadAssembly(Path.Combine(game, name), new ReaderParameters { AssemblyResolver = res, InMemory = true }))
                {
                    var m = asm.MainModule; int paths = 0, calls = 0, err = 0;
                    var files = shim.MainModule.GetType("KynShim.Files");
                    Func<string, MethodReference, bool, MethodReference> pick = (n, r, inst) => m.ImportReference(files.Methods.Single(x => x.Name == n && x.Parameters.Count == r.Parameters.Count + (inst ? 1 : 0)));
                    foreach (var t in m.GetTypes())
                        foreach (var me in t.Methods.Where(x => x.HasBody))
                            foreach (var i in me.Body.Instructions)
                            {
                                var s = i.Operand as string;
                                if (i.OpCode == OpCodes.Ldstr && IsPath(s, (t.DeclaringType ?? t).FullName)) { i.Operand = s.Replace('\\', '/'); paths++; }
                                var r = i.Operand as MethodReference; if (r == null || (i.OpCode != OpCodes.Call && i.OpCode != OpCodes.Callvirt)) continue;
                                string on = r.DeclaringType.FullName; MethodReference to = null;
                                if (on == "System.IO.Directory" && (r.Name == "GetFiles" || r.Name == "GetDirectories") && files.Methods.Any(x => x.Name == r.Name && x.Parameters.Count == r.Parameters.Count)) to = pick(r.Name, r, false);
                                else if (on == "System.IO.DirectoryInfo" && r.Name == "GetFiles") to = pick("InfoFiles", r, true);
                                else if (on == "System.IO.DirectoryInfo" && r.Name == "GetDirectories" && r.Parameters.Count == 0) to = pick("InfoDirectories", r, true);
                                else if (r.Name == "Run" && on == "Microsoft.Xna.Framework.Game" && me.Name == "HandleException") { to = m.ImportReference(files.Methods.Single(x => x.Name == "ErrorWindow")); err++; }
                                if (to != null) { i.OpCode = OpCodes.Call; i.Operand = to; calls++; }
                            }
                    // The game resets the scissor to the screen size while drawing to a 1280x720 target: on a smaller panel that cuts the UI.
                    int sc = 0;
                    foreach (var t in m.GetTypes().Where(x => x.Name == "UILabel" || x.Name == "Renderer"))
                        foreach (var me in t.Methods.Where(x => x.HasBody && x.Body.Instructions.Any(i => i.Operand is MethodReference && ((MethodReference)i.Operand).Name == "set_ScissorRectangle")))
                            foreach (var i in me.Body.Instructions)
                            {
                                var r = i.Operand as MethodReference;
                                if (r != null && r.Name == "get_ScreenSize" && r.DeclaringType.Name == "Renderer") { i.Operand = m.ImportReference(r.Resolve().DeclaringType.Methods.Single(x => x.Name == "get_RenderSize")); sc++; }
                            }
                    // NAudio.Wave.WaveOutEvent / WaveOut -> KynShim
                    var scope = m.AssemblyReferences.FirstOrDefault(x => x.Name == "KynShim");
                    if (scope == null) { scope = new AssemblyNameReference("KynShim", shim.Name.Version); m.AssemblyReferences.Add(scope); }
                    int types = 0;
                    foreach (var tr in m.GetTypeReferences().Where(x => x.FullName == "NAudio.Wave.WaveOutEvent" || x.FullName == "NAudio.Wave.WaveOut").ToArray())
                    { tr.Namespace = "KynShim"; tr.Scope = scope; types++; }
                    string o = Path.Combine(dst, name); asm.Write(o + ".tmp");
                    Console.WriteLine(name + ": paths=" + paths + " listings=" + calls + " audio types=" + types + " error window=" + err + " scissor=" + sc);
                }
                string f = Path.Combine(dst, name); if (File.Exists(f)) File.Delete(f); File.Move(f + ".tmp", f);
            }
            // Every member the game uses must exist in the replaced libraries.
            var res2 = new DefaultAssemblyResolver(); foreach (var d in res2.GetSearchDirectories()) res2.RemoveSearchDirectory(d);
            res2.AddSearchDirectory(dst); res2.AddSearchDirectory(libs); res2.AddSearchDirectory(game);
            foreach (var name in new[] { "MonoProtoFramework.dll", "Kynseed.exe" })
                using (var asm = AssemblyDefinition.ReadAssembly(Path.Combine(dst, name), new ReaderParameters { AssemblyResolver = res2 }))
                    foreach (var r in asm.MainModule.GetMemberReferences())
                    {
                        string sc = r.DeclaringType.GetElementType().Scope.Name;
                        if (!sc.StartsWith("MonoGame") && !sc.StartsWith("KynShim") && !sc.StartsWith("WindowsSpecific") && !sc.StartsWith("NAudio")) continue;
                        object d = null; try { var mr = r as MethodReference; d = mr != null ? (object)mr.Resolve() : ((FieldReference)r).Resolve(); } catch (Exception) { }
                        if (d == null) { Console.WriteLine("missing: " + r.FullName); bad++; }
                    }
            Console.WriteLine(bad == 0 ? "OK" : bad + " missing members"); return bad == 0 ? 0 : 1;
        }
    }
}
