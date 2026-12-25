// On-demand textures and sounds. The game preloads ~840 MB of RGBA and ~370 MB of WAV; here only the
// header is read at load time and the data goes to the GPU/OpenAL on first use, with an LRU budget.
using System;
using System.Collections.Generic;
using System.IO;
using System.Runtime.InteropServices;
using Microsoft.Xna.Framework.Audio;
using MonoGame.OpenGL;

namespace Microsoft.Xna.Framework.Graphics
{
    internal static class KynNative
    {
        [DllImport("kynnative")] public static extern IntPtr kyn_png_load(byte[] path, out int w, out int h);
        [DllImport("kynnative")] public static extern void kyn_free(IntPtr p);
        static bool _missing;

        public static IntPtr LoadPng(string path, out int w, out int h)
        {
            w = h = 0;
            if (_missing) return IntPtr.Zero;
            try { return kyn_png_load(System.Text.Encoding.UTF8.GetBytes(path + "\0"), out w, out h); }
            catch (DllNotFoundException) { _missing = true; Console.WriteLine("[kyn] libkynnative missing, using managed PNG decoder"); }
            catch (EntryPointNotFoundException) { _missing = true; }
            return IntPtr.Zero;
        }
    }

    internal static class LazyTextures
    {
        internal static readonly bool Enabled = Environment.GetEnvironmentVariable("KYN_LAZY") != "0";
        internal static readonly bool Log = Environment.GetEnvironmentVariable("KYN_LOG") == "1";
        static readonly long Budget = EnvInt("KYN_TEX_MB", 200) * 1048576L;
        static readonly List<Texture2D> Resident = new List<Texture2D>();
        internal static IEnumerable<Texture2D> Loaded { get { return Resident; } }
        static long _bytes;
        internal static int Frame;
        internal static long ResidentMB { get { return _bytes >> 20; } }
        internal static int Loads;

        internal static int EnvInt(string n, int d) { int v; return int.TryParse(Environment.GetEnvironmentVariable(n), out v) ? v : d; }

        internal static bool PngSize(Stream s, out int w, out int h)
        {
            w = h = 0;
            if (!s.CanSeek) return false;
            long pos = s.Position; var b = new byte[24]; int n = 0, r;
            while (n < 24 && (r = s.Read(b, n, 24 - n)) > 0) n += r;
            s.Position = pos;
            if (n < 24 || b[0] != 0x89 || b[1] != 0x50 || b[2] != 0x4E || b[3] != 0x47 || b[12] != 'I' || b[13] != 'H') return false;
            w = b[16] << 24 | b[17] << 16 | b[18] << 8 | b[19]; h = b[20] << 24 | b[21] << 16 | b[22] << 8 | b[23];
            return w > 0 && h > 0;
        }

        // Main thread only.
        internal static void Touch(Texture2D t)
        {
            t.lazyFrame = Frame;
            if (t.glTexture > 0) return;
            var sw = System.Diagnostics.Stopwatch.StartNew();
            t.LazyUpload(); Loads++;
            Resident.Add(t); _bytes += (long)t.Width * t.Height * 4;
            if (Log) Console.WriteLine("[kyn] tex " + Path.GetFileName(t.lazyPath) + " " + t.Width + "x" + t.Height + " " + sw.ElapsedMilliseconds + " ms, resident " + (_bytes >> 20) + " MB");
        }

        internal static void Forget(Texture2D t)
        {
            if (!Threading.IsOnUIThread()) { lock (Dead) Dead.Add(t); return; }
            if (Resident.Remove(t)) _bytes -= (long)t.Width * t.Height * 4;
        }
        static readonly List<Texture2D> Dead = new List<Texture2D>();

        internal static void EndFrame(GraphicsDevice gd)
        {
            Frame++;
            lock (Dead) { foreach (var d in Dead) if (Resident.Remove(d)) _bytes -= (long)d.Width * d.Height * 4; Dead.Clear(); }
            bool any = false;
            while (_bytes > Budget)
            {
                Texture2D old = null;
                foreach (var t in Resident) if (t.lazyFrame < Frame - 3 && (old == null || t.lazyFrame < old.lazyFrame)) old = t;
                if (old == null) break;
                Resident.Remove(old); _bytes -= (long)old.Width * old.Height * 4;
                if (Log) Console.WriteLine("[kyn] evict " + Path.GetFileName(old.lazyPath) + " idle " + (Frame - old.lazyFrame));
                old.LazyEvict(); any = true;
            }
            if (any) gd.Textures.Dirty();
        }
    }

    public partial class Texture2D
    {
        internal string lazyPath;
        internal int lazyFrame;
        internal bool lazyBlank;

        internal void CreateBlank()
        {
            if (!lazyBlank) return;
            lazyBlank = false;
            var previous = GraphicsExtensions.GetBoundTexture2D();
            GenerateGLTextureIfRequired();
            GL.TexImage2D(TextureTarget.Texture2D, 0, glInternalFormat, width, height, 0, glFormat, glType, IntPtr.Zero);
            GraphicsExtensions.CheckGLError();
            GL.BindTexture(TextureTarget.Texture2D, previous);
        }

        // Header-only constructor: no GL object until the texture is drawn.
        private Texture2D(GraphicsDevice device, int w, int h, string path)
        {
            GraphicsDevice = device; width = w; height = h; ArraySize = 1; TexelWidth = 1f / w; TexelHeight = 1f / h;
            _format = SurfaceFormat.Color; _levelCount = 1;
            glTarget = TextureTarget.Texture2D;
            SurfaceFormat.Color.GetGLFormat(device, out glInternalFormat, out glFormat, out glType);
            lazyPath = path;
        }

        internal void LazyUpload()
        {
            int w, h; var p = KynNative.LoadPng(lazyPath, out w, out h);
            GenerateGLTextureIfRequired(); // leaves the new texture bound
            GL.PixelStore(PixelStoreParameter.UnpackAlignment, 4);
            if (p != IntPtr.Zero && w == width && h == height)
                GL.TexImage2D(TextureTarget.Texture2D, 0, glInternalFormat, w, h, 0, glFormat, glType, p);
            else
            {
                var data = DecodeFile(lazyPath);
                var pin = GCHandle.Alloc(data, GCHandleType.Pinned);
                GL.TexImage2D(TextureTarget.Texture2D, 0, glInternalFormat, width, height, 0, glFormat, glType, pin.AddrOfPinnedObject());
                pin.Free();
            }
            GraphicsExtensions.CheckGLError();
            if (p != IntPtr.Zero) KynNative.kyn_free(p);
        }

        internal void LazyEvict()
        {
            if (glTexture > 0) { int t = glTexture; GL.DeleteTextures(1, ref t); }
            glTexture = -1; glLastSamplerState = null;
        }

        static byte[] DecodeFile(string path)
        {
            using (var s = File.OpenRead(path)) return DecodeRgba(s, out _dw, out _dh);
        }
        [ThreadStatic] static int _dw; [ThreadStatic] static int _dh;

        // One decoded file is kept for games that call GetData several times in a row.
        static WeakReference _cpu; static string _cpuPath; static readonly object _cpuLock = new object();

        internal byte[] LazyPixels()
        {
            lock (_cpuLock)
            {
                var hit = _cpu == null || _cpuPath != lazyPath ? null : _cpu.Target as byte[];
                if (hit != null) return hit;
                int w, h; byte[] d; var p = KynNative.LoadPng(lazyPath, out w, out h);
                if (p != IntPtr.Zero && w == width && h == height) { d = new byte[w * h * 4]; Marshal.Copy(p, d, 0, d.Length); }
                else d = DecodeFile(lazyPath);
                if (p != IntPtr.Zero) KynNative.kyn_free(p);
                _cpu = new WeakReference(d); _cpuPath = lazyPath;
                return d;
            }
        }

        void LazyGetData<T>(Rectangle rect, T[] data, int startIndex) where T : struct
        {
            var src = LazyPixels();
            int ts = MonoGame.Utilities.ReflectionHelpers.SizeOf<T>.Get(), row = rect.Width * 4;
            var pin = GCHandle.Alloc(data, GCHandleType.Pinned);
            try
            {
                long dst = pin.AddrOfPinnedObject().ToInt64() + (long)startIndex * ts;
                for (int y = 0; y < rect.Height; y++)
                    Marshal.Copy(src, ((rect.Y + y) * width + rect.X) * 4, new IntPtr(dst + (long)y * row), row);
            }
            finally { pin.Free(); }
        }

        // The game is writing into it: becomes an ordinary texture.
        void LazyPin()
        {
            if (lazyPath == null) return;
            if (glTexture <= 0) LazyUpload();
            LazyTextures.Forget(this); lazyPath = null;
        }
    }
}

namespace Microsoft.Xna.Framework.Audio
{
    public sealed partial class SoundEffect
    {
        string _lazyPath; int _lazyBytes; long _lazyUse;
        static readonly List<SoundEffect> LazyResident = new List<SoundEffect>();
        static long _lazyTotal, _lazyClock;
        static readonly long LazyBudget = Graphics.LazyTextures.EnvInt("KYN_SFX_MB", 24) * 1048576L;

        // Accepts plain PCM WAV files only; anything else takes the original path.
        bool TryLazy(Stream stream, out TimeSpan duration)
        {
            duration = TimeSpan.Zero; var fs = stream as FileStream;
            if (fs == null || !Graphics.LazyTextures.Enabled) return false;
            long start = fs.Position;
            try
            {
                var r = new BinaryReader(fs);
                if (r.ReadInt32() != 0x46464952) return false; r.ReadInt32();
                if (r.ReadInt32() != 0x45564157) return false;
                int fmt = 0, freq = 0, align = 0;
                while (fs.Position + 8 <= fs.Length)
                {
                    int id = r.ReadInt32(), size = r.ReadInt32(); long next = fs.Position + size + (size & 1);
                    if (id == 0x20746D66) { fmt = r.ReadInt16(); r.ReadInt16(); freq = r.ReadInt32(); r.ReadInt32(); align = r.ReadInt16(); }
                    else if (id == 0x61746164)
                    {
                        if (fmt != 1 || freq <= 0 || align <= 0) return false;
                        size = (int)Math.Min((uint)size, fs.Length - fs.Position);
                        duration = TimeSpan.FromSeconds((float)(size / align) / (float)freq);
                        _lazyBytes = size; _lazyPath = fs.Name; return true;
                    }
                    if (size < 0) return false;
                    fs.Position = next;
                }
                return false;
            }
            catch (EndOfStreamException) { return false; }
            finally { if (_lazyPath == null) fs.Position = start; }
        }

        internal bool EnsureBuffer()
        {
            if (_lazyPath == null) return SoundBuffer != null;
            lock (LazyResident)
            {
                _lazyUse = ++_lazyClock;
                if (SoundBuffer != null) return true;
                TimeSpan d;
                using (var s = File.OpenRead(_lazyPath)) PlatformLoadAudioStream(s, out d);
                LazyResident.Add(this); _lazyTotal += _lazyBytes;
                if (_lazyTotal > LazyBudget)
                {
                    LazyResident.Sort((a, b) => a._lazyUse.CompareTo(b._lazyUse));
                    for (int i = 0; i < LazyResident.Count - 1 && _lazyTotal > LazyBudget;)
                    {
                        var e = LazyResident[i];
                        if (e.SoundBuffer == null || e.SoundBuffer.TryDelete()) { e.SoundBuffer = null; _lazyTotal -= e._lazyBytes; LazyResident.RemoveAt(i); }
                        else i++; // still attached to a source
                    }
                }
                return true;
            }
        }

        void LazyForget()
        {
            if (_lazyPath == null) return;
            lock (LazyResident) if (LazyResident.Remove(this)) _lazyTotal -= _lazyBytes;
        }
    }
}
