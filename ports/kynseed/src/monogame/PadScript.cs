// Test aid: KYN_PAD="900:A:6,1200:LX+:60,1300:Down+A:6" (first frame : buttons or LX+/LX-/LY+/LY- : frames held).
// KYN_CTL=<file>: the file is read and deleted when it appears; words in order: Down+A[:held], LX+:60, w:<frames to wait>, s:<screenshot name>.
using System;
using System.Collections.Generic;
using Microsoft.Xna.Framework.Graphics;

namespace Microsoft.Xna.Framework.Input
{
    internal static class KynPad
    {
        struct Ev { public int From, To; public string[] What; }
        static readonly List<Ev> Evs = new List<Ev>();
        internal static readonly bool Active;

        static KynPad()
        {
            foreach (var e in (Environment.GetEnvironmentVariable("KYN_PAD") ?? "").Split(','))
            {
                var f = e.Trim().Split(':'); if (f.Length < 2) continue;
                int a = int.Parse(f[0]); Evs.Add(new Ev { From = a, To = a + (f.Length > 2 ? int.Parse(f[2]) : 6), What = f[1].Split('+', ' ') });
                if (f[1].StartsWith("L")) Evs[Evs.Count - 1] = new Ev { From = a, To = Evs[Evs.Count - 1].To, What = new[] { f[1] } };
            }
            Active = Evs.Count > 0 || Ctl != null;
        }

        static readonly string Ctl = Environment.GetEnvironmentVariable("KYN_CTL");
        static readonly List<KeyValuePair<int, string>> Shots = new List<KeyValuePair<int, string>>();

        // Called once per presented frame; returns the name of a screenshot due now.
        internal static string Poll()
        {
            if (Ctl == null) return null;
            int now = LazyTextures.Frame;
            if (now % 5 == 0 && System.IO.File.Exists(Ctl))
            {
                var t = System.IO.File.ReadAllText(Ctl); System.IO.File.Delete(Ctl);
                int at = now + 1; lock (Evs) Evs.Clear();
                foreach (var w in t.Split(new[] { ' ', '\n', '\r' }, StringSplitOptions.RemoveEmptyEntries))
                {
                    var f = w.Split(':'); int n = 6;
                    if (f[0] == "s") { Shots.Add(new KeyValuePair<int, string>(at, f[1])); continue; }
                    if (f.Length > 1) n = int.Parse(f[1]);
                    if (f[0] == "w") { at += n; continue; }
                    lock (Evs) Evs.Add(new Ev { From = at, To = at + n, What = f[0].StartsWith("L") && f[0].Length == 3 ? new[] { f[0] } : f[0].Split('+') });
                    at += n + 6;
                }
            }
            if (Shots.Count == 0 || Shots[0].Key > now) return null;
            var s = Shots[0].Value; Shots.RemoveAt(0); return s;
        }

        internal static GamePadState State()
        {
            Buttons b = 0; var l = Vector2.Zero; ButtonState u = 0, d = 0, le = 0, r = 0;
            lock (Evs) foreach (var e in Evs)
                if (LazyTextures.Frame >= e.From && LazyTextures.Frame < e.To)
                    foreach (var w in e.What)
                        switch (w)
                        {
                            case "Up": u = ButtonState.Pressed; break;
                            case "Down": d = ButtonState.Pressed; break;
                            case "Left": le = ButtonState.Pressed; break;
                            case "Right": r = ButtonState.Pressed; break;
                            case "LX+": l.X = 1; break;
                            case "LX-": l.X = -1; break;
                            case "LY+": l.Y = 1; break;
                            case "LY-": l.Y = -1; break;
                            default: b |= (Buttons)Enum.Parse(typeof(Buttons), w); break;
                        }
            return new GamePadState(new GamePadThumbSticks(l, Vector2.Zero), new GamePadTriggers(0, 0), new GamePadButtons(b), new GamePadDPad(u, d, le, r));
        }
    }
}
