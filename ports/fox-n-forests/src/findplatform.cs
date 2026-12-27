// Acha, em CSaveDataManager..ctor, a chamada Application.get_platform (5 bytes: 28 token) e mostra o deslocamento no arquivo.
// dotnet run findplatform.cs -- Assembly-CSharp.dll
using System.Reflection.Metadata; using System.Reflection.Metadata.Ecma335; using System.Reflection.PortableExecutable;
var pe = new PEReader(File.OpenRead(args[0])); var md = pe.GetMetadataReader(); var all = File.ReadAllBytes(args[0]);
foreach (var h in md.MethodDefinitions) {
  var m = md.GetMethodDefinition(h); var t = md.GetTypeDefinition(m.GetDeclaringType());
  if (md.GetString(t.Name) != "CSaveDataManager" || md.GetString(m.Name) != ".ctor") continue;
  var il = pe.GetMethodBody(m.RelativeVirtualAddress).GetILBytes()!;
  int s = pe.PEHeaders.GetContainingSectionIndex(m.RelativeVirtualAddress); var sec = pe.PEHeaders.SectionHeaders[s];
  int f = m.RelativeVirtualAddress - sec.VirtualAddress + sec.PointerToRawData; int body = (all[f] & 3) == 3 ? f + 12 : f + 1;
  for (int i = 0; i + 5 <= il.Length; i++) {
    if (il[i] != 0x28) continue; int tok = BitConverter.ToInt32(il, i + 1); if ((tok >> 24) != 0x0A) continue;
    int row = tok & 0xFFFFFF; if (row == 0 || row > md.GetTableRowCount(TableIndex.MemberRef)) continue;
    if (md.GetString(md.GetMemberReference(MetadataTokens.MemberReferenceHandle(row)).Name) == "get_platform")
      Console.WriteLine($"offset {body + i} bytes {Convert.ToHexString(all, body + i, 5)} seguinte {Convert.ToHexString(all, body + i + 5, 8)}");
  }
}
// CRenderTargetBackBufferAdjuster.Awake: o piso 1.0 de Mathf.Max(1f, escala) (ldc.r4: 22 0000803F) que obriga 1920x1080
foreach (var h in md.MethodDefinitions) {
  var m = md.GetMethodDefinition(h); var t = md.GetTypeDefinition(m.GetDeclaringType());
  if (md.GetString(t.Name) != "CRenderTargetBackBufferAdjuster" || md.GetString(m.Name) != "Awake") continue;
  int rva = m.RelativeVirtualAddress; var sec = pe.PEHeaders.SectionHeaders[pe.PEHeaders.GetContainingSectionIndex(rva)];
  int f = rva - sec.VirtualAddress + sec.PointerToRawData; int body = (all[f] & 3) == 3 ? f + 12 : f + 1; int n = pe.GetMethodBody(rva).GetILBytes()!.Length;
  Console.WriteLine("Awake IL " + Convert.ToHexString(all, body, n));
  for (int i = body; i + 5 <= body + n; i++) if (all[i] == 0x22) Console.WriteLine($"offset {i} ldc.r4 {BitConverter.ToSingle(all, i + 1)}");
}
