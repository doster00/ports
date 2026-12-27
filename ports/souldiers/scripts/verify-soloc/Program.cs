// WSL: dotnet run -- <pasta com os CSV>: SoLoc.SplitLine e SplitCsvGrid contra a Regex do jogo
using System; using System.IO; using System.Linq; using System.Text;
static class P {
  static int Main(string[] a) {
    long lines = 0, bad = 0;
    foreach (var f in Directory.GetFiles(a[0], "*.csv")) {
      var t = Encoding.UTF8.GetString(File.ReadAllBytes(f));
      foreach (var l in t.Split(new[] { "\r\n" }, StringSplitOptions.None)) {
        lines++; var x = SoLoc.SplitLine(l); var y = SoLoc.SplitLineRegex(l);
        if (!x.SequenceEqual(y)) { if (bad++ < 5) Console.WriteLine($"DIFERE {f}: [{l}]"); }
      }
    }
    Console.WriteLine($"CSV reais: {lines} linhas, {bad} diferenças");
    var rnd = new Random(1234); var al = "ab~\"\r\n"; long fz = 0, fbad = 0;
    for (int it = 0; it < 3000000; it++) {
      int n = rnd.Next(0, 14); var sb = new StringBuilder();
      for (int i = 0; i < n; i++) sb.Append(al[rnd.Next(rnd.Next(2) == 0 ? 6 : 4)]);
      var s = sb.ToString(); fz++;
      if (!SoLoc.SplitLine(s).SequenceEqual(SoLoc.SplitLineRegex(s))) { if (fbad++ < 8) Console.WriteLine("DIFERE aleatória: [" + s.Replace("\r","\\r").Replace("\n","\\n") + "] " + string.Join("|", SoLoc.SplitLine(s)) + " vs " + string.Join("|", SoLoc.SplitLineRegex(s))); }
    }
    Console.WriteLine($"aleatórias: {fz}, {fbad} diferenças");
    return bad + fbad == 0 ? 0 : 1;
  }
}
