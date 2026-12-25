// Directory listings with Windows rules: NTFS order (the game numbers its textures by it), case-insensitive patterns, '\' accepted.
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;

namespace KynShim
{
    public static class Files
    {
        static string Fix(string p) { return p.Replace('\\', '/'); }

        static bool Match(string name, string pat)
        {
            if (pat == "*" || pat == "*.*") return true;
            return Match(name.ToUpperInvariant(), 0, pat.ToUpperInvariant(), 0);
        }
        static bool Match(string s, int i, string p, int j)
        {
            for (; j < p.Length; j++)
            {
                if (p[j] == '*') { for (int k = i; k <= s.Length; k++) if (Match(s, k, p, j + 1)) return true; return false; }
                if (i >= s.Length || (p[j] != '?' && p[j] != s[i])) return false;
                i++;
            }
            return i == s.Length;
        }
        static IEnumerable<string> Sort(IEnumerable<string> l) { return l.OrderBy(x => Path.GetFileName(x).ToUpperInvariant(), StringComparer.Ordinal); }

        public static string[] GetFiles(string path) { return GetFiles(path, "*", SearchOption.TopDirectoryOnly); }
        public static string[] GetFiles(string path, string pattern) { return GetFiles(path, pattern, SearchOption.TopDirectoryOnly); }
        public static string[] GetFiles(string path, string pattern, SearchOption opt)
        {
            var r = new List<string>(); Walk(Fix(path), Fix(pattern), opt, r); return r.ToArray();
        }
        static void Walk(string dir, string pat, SearchOption opt, List<string> r)
        {
            r.AddRange(Sort(Directory.GetFiles(dir)).Where(f => Match(Path.GetFileName(f), pat)));
            if (opt == SearchOption.AllDirectories) foreach (var d in Sort(Directory.GetDirectories(dir))) Walk(d, pat, opt, r);
        }
        public static string[] GetDirectories(string path) { return Sort(Directory.GetDirectories(Fix(path))).ToArray(); }

        // DirectoryInfo instance methods become static calls with the instance first.
        public static FileInfo[] InfoFiles(DirectoryInfo d) { return InfoFiles(d, "*"); }
        public static FileInfo[] InfoFiles(DirectoryInfo d, string pattern) { return InfoFiles(d, pattern, SearchOption.TopDirectoryOnly); }
        public static FileInfo[] InfoFiles(DirectoryInfo d, string pattern, SearchOption opt)
        {
            return GetFiles(d.ToString(), pattern, opt).Select(f => new FileInfo(f)).ToArray();
        }
        public static DirectoryInfo[] InfoDirectories(DirectoryInfo d) { return GetDirectories(d.ToString()).Select(f => new DirectoryInfo(f)).ToArray(); }

        // Program.HandleException shows a second window with the report; on a handheld it only goes to the log.
        public static void ErrorWindow(Microsoft.Xna.Framework.Game g)
        {
            Console.WriteLine("[kyn] the game stopped with an error:");
            try { Console.WriteLine(File.ReadAllText("Error.txt")); } catch (Exception) { }
        }
    }
}
