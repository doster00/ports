// Stand-in for the game's Windows helper library: same public surface, clipboard kept in memory.
using System;
using System.IO;
using System.Security.Cryptography;

namespace WindowsSpecific
{
    public static class ChecksumUtil
    {
        static string _game = "", _runtime = "";
        public const string ChecksumFile = "checksum.txt";

        public static string GetGameChecksum(string filepath = "checksum.txt")
        {
            try { return _game.Length > 0 ? _game : _game = File.ReadAllText(filepath); } catch (Exception) { return ""; }
        }

        public static string GetRuntimeChecksum(string filepath = "Kynseed.exe")
        {
            try
            {
                if (_runtime.Length > 0) return _runtime;
                using (var md5 = MD5.Create()) using (var s = File.OpenRead(filepath))
                    return _runtime = BitConverter.ToString(md5.ComputeHash(s)).Replace("-", "").ToLowerInvariant();
            }
            catch (Exception) { return ""; }
        }

        public static bool IsModded() { return GetGameChecksum() != GetRuntimeChecksum(); }
    }

    public class ClipboardWorkContainer
    {
        static string _text = "";
        const string From = "\u2018\u201E\u201B\u2019\u201C\u201D\u2013\u2014`", To = "'\"''\"\"--'";
        public string GetClipboardContents() { return ReplaceMicrosoftOfficeCharacters(_text.Replace("\r\n", "\n")); }
        public string GetRawClipboard() { return _text; }
        public void PasteToClipboard(string text) { _text = text ?? ""; }
        public static string ReplaceMicrosoftOfficeCharacters(string s)
        {
            s = s.Replace("\u2026", "...");
            for (int i = 0; i < From.Length; i++) s = s.Replace(From[i], To[i]);
            return s;
        }
        public static bool ContainsMicrosoftOfficeCharacters(string s) { return s.IndexOfAny((From.Substring(0, 8) + "\u2026").ToCharArray()) != -1; }
    }

    public static class ProfilingWrapper { public static void StartProfile() { } public static void StopProfileAndSave() { } }
    public static class WindowsUtil { public static bool IsAdminUser() { return false; } }
}
