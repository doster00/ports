// Test aids, all off by default. KYN_SHOT=<dir> + KYN_SHOT_EVERY=<frames>: back buffer (and render targets with KYN_SHOT_RT=1) as PPM.
using System;
using System.IO;
using System.Runtime.InteropServices;
using MonoGame.OpenGL;

namespace Microsoft.Xna.Framework.Graphics
{
    internal static class KynDebug
    {
        static readonly string Dir = Environment.GetEnvironmentVariable("KYN_SHOT");
        static readonly int Every = LazyTextures.EnvInt("KYN_SHOT_EVERY", 300);
        static readonly bool Rts = Environment.GetEnvironmentVariable("KYN_SHOT_RT") == "1";
        static readonly int TraceAt = LazyTextures.EnvInt("KYN_TRACE", 0); // frame whose sprites are listed in the log
        internal static bool Trace;
        static int _n;

        internal static void Sprite(GraphicsDevice gd, SpriteBatchItem i, Effect e)
        {
            var a = i.vertexTL; var b = i.vertexBR; var t = i.Texture;
            var rt = gd.RenderTargetCount > 0 ? gd.GetRenderTargets()[0].RenderTarget : null;
            Console.WriteLine("[spr] rt" + (rt == null ? 0 : rt.glTexture) + " " + (t == null ? "null" : (t.Name ?? "") + "#" + t.glTexture + " " + t.Width + "x" + t.Height)
                + " xy " + a.Position.X + "," + a.Position.Y + " " + b.Position.X + "," + b.Position.Y + " uv " + a.TextureCoordinate + b.TextureCoordinate + " c " + a.Color
                + " fx " + (e == null ? "-" : e.Name ?? e.GetType().Name) + (gd.RasterizerState.ScissorTestEnable ? " sc " + gd.ScissorRectangle : ""));
        }

        internal static void Write(string name, byte[] px, int w, int h, bool flip)
        {
            var o = new byte[w * h * 3];
            for (int y = 0; y < h; y++)
            {
                int s = (flip ? h - 1 - y : y) * w * 4, d = y * w * 3;
                for (int x = 0; x < w; x++, s += 4, d += 3) { o[d] = px[s]; o[d + 1] = px[s + 1]; o[d + 2] = px[s + 2]; }
            }
            using (var f = File.Create(Path.Combine(Dir, name + ".ppm")))
            {
                var hd = System.Text.Encoding.ASCII.GetBytes("P6 " + w + " " + h + " 255\n"); f.Write(hd, 0, hd.Length); f.Write(o, 0, o.Length);
            }
        }

        static void Grab(GraphicsDevice gd, string name)
        {
            int w = gd.PresentationParameters.BackBufferWidth, h = gd.PresentationParameters.BackBufferHeight;
            var px = new byte[w * h * 4]; GL.PixelStore(PixelStoreParameter.PackAlignment, 1);
            GL.ReadPixels(0, 0, w, h, PixelFormat.Rgba, PixelType.UnsignedByte, px);
            Write(name, px, w, h, true);
        }

        // KYN_STAT=1: one line every 5 s. swap = time inside SwapBuffers (GPU or vsync wait), max = longest frame.
        static readonly bool Stat = Environment.GetEnvironmentVariable("KYN_STAT") == "1";
        static readonly System.Diagnostics.Stopwatch Sw = System.Diagnostics.Stopwatch.StartNew();
        static double _t0, _last, _in, _swap, _max; static int _frames, _slow, _gc0, _gc1; static long _draws;

        static double _u0, _upd, _drawMs, _d0; static int _updates;
        internal static void Begin() { if (Stat) _u0 = Sw.Elapsed.TotalMilliseconds; }
        internal static void EndUpdate() { if (Stat) { _d0 = Sw.Elapsed.TotalMilliseconds; _upd += _d0 - _u0; _updates++; } }

        internal static void AfterSwap(GraphicsDevice gd)
        {
            if (!Stat) return;
            double t = Sw.Elapsed.TotalMilliseconds, d = t - _last; _last = t; _swap += t - _in; _frames++;
            if (d > _max) _max = d;
            if (d > 50) _slow++;
            if (t - _t0 < 5000) return;
            string rss = "";
            try { foreach (var l in File.ReadAllLines("/proc/self/status")) if (l.StartsWith("VmRSS") || l.StartsWith("RssAnon") || l.StartsWith("VmSwap")) rss += " " + l.Substring(0, l.IndexOf(':')) + " " + long.Parse(l.Substring(l.IndexOf(':') + 1).Replace("kB", "").Trim()) / 1024; } catch { }
            Console.WriteLine("[stat] t " + (int)(t / 1000) + " fps " + (_frames * 1000 / (t - _t0)).ToString("F1") + " max " + (int)_max + " ms >50ms " + _slow + " upd " + ((double)_updates / _frames).ToString("F1") + "x" + (_upd / Math.Max(1, _updates)).ToString("F1") + " draw " + ((_drawMs) / _frames).ToString("F1") + " swap " + (_swap / _frames).ToString("F1") + " draws " + _draws / _frames
                + " gc " + (GC.CollectionCount(0) - _gc0) + "/" + (GC.CollectionCount(GC.MaxGeneration) - _gc1) + " heap " + (GC.GetTotalMemory(false) >> 20) + " tex " + LazyTextures.ResidentMB + rss);
            _gc0 = GC.CollectionCount(0); _gc1 = GC.CollectionCount(GC.MaxGeneration); _t0 = t; _frames = _slow = 0; _swap = _max = 0; _draws = 0; _upd = _drawMs = 0; _updates = 0;
        }

        internal static void BeforeSwap(GraphicsDevice gd)
        {
            if (Stat) { _in = Sw.Elapsed.TotalMilliseconds; _drawMs += _in - _d0; _draws += gd.Metrics.DrawCount; }
            var shot = Input.KynPad.Poll();
            if (shot != null && Dir != null) Grab(gd, shot);
            if (Dir == null && TraceAt == 0) return;
            Trace = TraceAt != 0 && _n + 2 == TraceAt;
            if (++_n % Every != 0 || Dir == null) return;
            Grab(gd, "f" + _n.ToString("D6"));
            if (!Rts) return;
            int i = 0;
            foreach (var t in LazyTextures.Loaded) { if (i++ > 2) break; var p = new byte[t.Width * t.Height * 4]; var path = t.lazyPath; t.lazyPath = null; t.GetData(p); t.lazyPath = path; Write("tex_" + Path.GetFileName(path), p, t.Width, t.Height, false); }
            foreach (var r in gd.KynTargets())
            {
                var t = r as Texture2D; if (t == null || t.IsDisposed || t.Format != SurfaceFormat.Color) continue;
                var p = new byte[t.Width * t.Height * 4]; t.GetData(p);
                Write("f" + _n.ToString("D6") + "_rt" + (i++).ToString("D2") + "_" + t.glTexture, p, t.Width, t.Height, false);
            }
        }
    }

    public partial class GraphicsDevice
    {
        internal System.Collections.Generic.IEnumerable<Texture> KynTargets()
        {
            var seen = new System.Collections.Generic.List<Texture>();
            foreach (var k in glFramebuffers.Keys) foreach (var b in k) if (b.RenderTarget != null && !seen.Contains(b.RenderTarget)) seen.Add(b.RenderTarget);
            return seen;
        }
    }
}
