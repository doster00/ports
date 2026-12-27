// SoLoc: LocalizationManager.SplitCsvGrid do Souldiers sem Regex (23/12/2026).
//
// O jogo parte cada linha dos CSV de localização (~4 MB, todos os idiomas) com
//   Regex.Matches(line, "(((?<x>(?=[~\r\n]+))|\"(?<x>([^\"]|\"\")+)\"|(?<x>[^~\r\n]+))~?)", ExplicitCapture)
// e chama isso duas vezes por linha (uma só para contar colunas): 46% da carga inicial no R36S (perfil p1).
// SplitLine reproduz a Regex passo a passo, inclusive o recuo da repetição gulosa entre aspas;
// conferido contra a Regex em todas as linhas dos 13 CSV do jogo e em linhas aleatórias (scripts/verify-soloc).
// SO_LOC=0 volta à Regex do jogo.
using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.RegularExpressions;

public static class SoLoc
{
    static int mode = -1;
    static bool On()
    {
        if (mode < 0) { int v; mode = int.TryParse(Environment.GetEnvironmentVariable("SO_LOC"), out v) ? v : 1; }
        return mode != 0;
    }

    const string Pattern = "(((?<x>(?=[~\\r\\n]+))|\"(?<x>([^\"]|\"\")+)\"|(?<x>[^~\\r\\n]+))~?)";

    // a linha como a Regex do jogo a parte
    public static string[] SplitLineRegex(string line)
    {
        return (from Match m in Regex.Matches(line, Pattern, RegexOptions.ExplicitCapture) select m.Groups[1].Value).ToArray();
    }

    static bool Sep(char c) { return c == '~' || c == '\r' || c == '\n'; }

    public static string[] SplitLine(string s)
    {
        var r = new List<string>();
        int n = s.Length, p = 0;
        var ends = new List<int>();          // fim de cada item da repetição entre aspas
        var pair = new List<bool>();         // o item era ""
        while (p < n)
        {
            char c = s[p];
            // 1ª alternativa: vazio antes de ~ / CR / LF, depois ~?
            if (Sep(c))
            {
                r.Add("");
                if (c == '~') p++;
                else p++;                    // casamento vazio: a próxima busca começa uma posição adiante
                continue;
            }
            // 2ª alternativa: "(([^"]|"")+)"~?
            if (c == '"')
            {
                ends.Clear(); pair.Clear();
                int i = p + 1;
                while (i < n)
                {
                    if (s[i] != '"') { i++; ends.Add(i); pair.Add(false); }
                    else if (i + 1 < n && s[i + 1] == '"') { i += 2; ends.Add(i); pair.Add(true); }
                    else break;
                }
                int close = -1, k = ends.Count;
                if (i < n) { if (k >= 1) close = i; }          // s[i] é a aspa que fecha
                else
                {
                    // fim da linha: a repetição recua item a item até sobrar uma aspa logo depois
                    while (k > 0)
                    {
                        k--;
                        int start = k == 0 ? p + 1 : ends[k - 1];
                        if (pair[k] && k >= 1) { close = start; break; }
                    }
                }
                if (close >= 0)
                {
                    r.Add(s.Substring(p + 1, close - p - 1));
                    p = close + 1;
                    if (p < n && s[p] == '~') p++;
                    continue;
                }
            }
            // 3ª alternativa: [^~\r\n]+ ~?
            int e = p;
            while (e < n && !Sep(s[e])) e++;
            r.Add(s.Substring(p, e - p));
            p = e;
            if (p < n && s[p] == '~') p++;
        }
        return r.ToArray();
    }

    // LocalizationColors.ApplyColorReplacement começa com Regex.Match(text, "<color=(.*?)>") em cada texto de cada idioma.
    // Sem "<color=" no texto a Regex não casa e o método devolve o texto como veio (a lista estática que ele limpa é
    // privada e só usada ali): o patch devolve o texto direto quando isto dá true.
    public static bool NoColorTag(string s)
    {
        return On() && (s == null || s.IndexOf("<color=", StringComparison.Ordinal) < 0);
    }

    // LocalizationManager.SplitCsvGrid com cada linha partida uma vez
    public static string[,] SplitCsvGrid(string csvText)
    {
        string[] lines = csvText.Split(new string[1] { "\r\n" }, StringSplitOptions.None);
        bool fast = On();
        var rows = new string[lines.Length][];
        int num = 0;
        for (int i = 0; i < lines.Length; i++)
        {
            rows[i] = fast ? SplitLine(lines[i]) : SplitLineRegex(lines[i]);
            if (rows[i].Length > num) num = rows[i].Length;
        }
        var grid = new string[num + 1, lines.Length + 1];
        for (int j = 0; j < lines.Length; j++)
        {
            string[] row = rows[j];
            for (int k = 0; k < row.Length; k++) grid[k, j] = row[k].Replace("\"\"", "\"");
        }
        return grid;
    }
}
