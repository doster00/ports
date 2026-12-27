// Mostra deslocamento no arquivo, formato do cabeçalho e início do IL dos métodos pedidos (Tipo.Metodo).
// dotnet run findmethods.cs -- Assembly-CSharp.dll GOGManager.Awake ...
using System.Reflection.Metadata; using System.Reflection.PortableExecutable;
var all = File.ReadAllBytes(args[0]); var pe = new PEReader(new MemoryStream(all)); var md = pe.GetMetadataReader();
foreach (var h in md.MethodDefinitions) {
  var m = md.GetMethodDefinition(h); var n = md.GetString(md.GetTypeDefinition(m.GetDeclaringType()).Name) + "." + md.GetString(m.Name);
  if (!args.Skip(1).Contains(n)) continue;
  int rva = m.RelativeVirtualAddress; var sec = pe.PEHeaders.SectionHeaders[pe.PEHeaders.GetContainingSectionIndex(rva)];
  int f = rva - sec.VirtualAddress + sec.PointerToRawData; bool fat = (all[f] & 3) == 3; int body = fat ? f + 12 : f + 1;
  var b = pe.GetMethodBody(rva); int len = b.GetILBytes()!.Length;
  Console.WriteLine($"{n} body={body} len={len} fat={fat} eh={b.ExceptionRegions.Length} il={Convert.ToHexString(all, body, Math.Min(24, len))}");
}
