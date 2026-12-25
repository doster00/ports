// The game always gets a landscape back buffer. dArkOS's SDL2 already turns the picture on a portrait panel (RG52 Mini) and
// reports a landscape screen: nothing to do here. If the system reports the portrait panel as it is, the frame is drawn to a
// texture and turned here. KYN_ROTATE=90|270 picks the direction in that case clockwise (default 90: what dArkOS SDL2 does with RGA ROT_90, and the same turn as RG52ROT_DIR=270, seen right on the RG52), KYN_ROTATE=180 works on any screen.
using System;
using System.Runtime.InteropServices;
using MonoGame.OpenGL;

namespace Microsoft.Xna.Framework
{
    // KYN_SCREEN=WxH, or the current display mode.
    internal static class KynScreen
    {
        internal static readonly int Width, Height;      // what the game sees
        internal static readonly int PanelW, PanelH;     // what SDL reports
        internal static readonly int Rotate;             // degrees clockwise turned here, 0 = the system does what is needed
        static KynScreen()
        {
            var e = (Environment.GetEnvironmentVariable("KYN_SCREEN") ?? "").Split('x');
            if (e.Length != 2 || !int.TryParse(e[0], out PanelW) || !int.TryParse(e[1], out PanelH))
            {
                Sdl.Display.Mode m; Sdl.Display.GetCurrentDisplayMode(0, out m);
                PanelW = m.Width; PanelH = m.Height;
            }
            int r = Graphics.LazyTextures.EnvInt("KYN_ROTATE", -1);
            if (PanelH > PanelW) Rotate = r == 270 ? 270 : 90; else if (r == 180) Rotate = 180;
            bool swap = Rotate == 90 || Rotate == 270;
            Width = swap ? PanelH : PanelW; Height = swap ? PanelW : PanelH;
            Console.WriteLine("[kyn] screen " + PanelW + "x" + PanelH + ", game " + Width + "x" + Height + ", rotation here " + Rotate);
        }
    }
}

namespace Microsoft.Xna.Framework.Graphics
{
    internal static class KynRotate
    {
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] delegate void GenD(int n, out int id);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] delegate void OneD(int a);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] delegate byte IsD(int a);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] delegate void DrawD(int mode, int first, int count);
        [UnmanagedFunctionPointer(CallingConvention.Cdecl)] delegate void MaskD(byte r, byte g, byte b, byte a);
        static T F<T>(string n) { return (T)(object)Marshal.GetDelegateForFunctionPointer(Sdl.GL.GetProcAddress(n), typeof(T)); }

        static GenD _genVao; static OneD _bindVao, _enable, _disable; static IsD _isEnabled; static DrawD _draw; static MaskD _mask;
        static int _fbo, _tex, _prog, _vao;
        static readonly int[] Caps = { 0x0BE2, 0x0C11, 0x0B71, 0x0B90, 0x0B44 }; // blend, scissor, depth, stencil, cull

        // The texture that stands in for the screen; returns its framebuffer.
        internal static int Create()
        {
            int w = KynScreen.Width, h = KynScreen.Height, depth;
            GL.GenTextures(1, out _tex); GL.BindTexture(TextureTarget.Texture2D, _tex);
            GL.TexImage2D(TextureTarget.Texture2D, 0, PixelInternalFormat.Rgba, w, h, 0, PixelFormat.Rgba, PixelType.UnsignedByte, IntPtr.Zero);
            GL.TexParameter(TextureTarget.Texture2D, TextureParameterName.TextureMinFilter, 0x2600); GL.TexParameter(TextureTarget.Texture2D, TextureParameterName.TextureMagFilter, 0x2600);
            GL.TexParameter(TextureTarget.Texture2D, TextureParameterName.TextureWrapS, 0x812F); GL.TexParameter(TextureTarget.Texture2D, TextureParameterName.TextureWrapT, 0x812F);
            GL.BindTexture(TextureTarget.Texture2D, 0);
            GL.GenRenderbuffers(1, out depth); GL.BindRenderbuffer(RenderbufferTarget.Renderbuffer, depth);
            GL.RenderbufferStorage(RenderbufferTarget.Renderbuffer, RenderbufferStorage.Depth24Stencil8, w, h);
            GL.GenFramebuffers(1, out _fbo); GL.BindFramebuffer(FramebufferTarget.Framebuffer, _fbo);
            GL.FramebufferTexture2D(FramebufferTarget.Framebuffer, FramebufferAttachment.ColorAttachment0, TextureTarget.Texture2D, _tex, 0);
            GL.FramebufferRenderbuffer(FramebufferTarget.Framebuffer, FramebufferAttachment.DepthAttachment, RenderbufferTarget.Renderbuffer, depth);
            GL.FramebufferRenderbuffer(FramebufferTarget.Framebuffer, FramebufferAttachment.StencilAttachment, RenderbufferTarget.Renderbuffer, depth);
            _genVao = F<GenD>("glGenVertexArrays"); _bindVao = F<OneD>("glBindVertexArray"); _enable = F<OneD>("glEnable"); _disable = F<OneD>("glDisable");
            _isEnabled = F<IsD>("glIsEnabled"); _draw = F<DrawD>("glDrawArrays"); _mask = F<MaskD>("glColorMask");
            _genVao(1, out _vao);
            // q: corner of the panel, origin at the bottom left; uv: the point of the landscape frame shown there.
            string uv = KynScreen.Rotate == 90 ? "vec2(1.0 - q.y, q.x)" : KynScreen.Rotate == 270 ? "vec2(q.y, 1.0 - q.x)" : "1.0 - q";
            int vs = Compile(ShaderType.VertexShader, "#version 300 es\nout vec2 uv;\nvoid main() { vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1); uv = " + uv + "; gl_Position = vec4(q * 2.0 - 1.0, 0.0, 1.0); }\n");
            int fs = Compile(ShaderType.FragmentShader, "#version 300 es\nprecision mediump float;\nuniform sampler2D t;\nin highp vec2 uv;\nout vec4 c;\nvoid main() { c = vec4(texture(t, uv).rgb, 1.0); }\n");
            _prog = GL.CreateProgram(); GL.AttachShader(_prog, vs); GL.AttachShader(_prog, fs); GL.LinkProgram(_prog);
            return _fbo;
        }

        static int Compile(ShaderType t, string src)
        {
            int s = GL.CreateShader(t), ok; GL.ShaderSource(s, src); GL.CompileShader(s);
            GL.GetShader(s, ShaderParameter.CompileStatus, out ok);
            if (ok != 1) throw new InvalidOperationException("rotation shader: " + GL.GetShaderInfoLog(s));
            return s;
        }

        // Just before the swap: turned frame on the real screen, then the state MonoGame has cached is put back.
        internal static void Present(GraphicsDevice gd)
        {
            if (_fbo == 0) return;
            int prog, unit, tex; GL.GetInteger((GetPName)0x8B8D, out prog); GL.GetInteger((GetPName)0x84E0, out unit);
            GL.ActiveTexture(TextureUnit.Texture0); GL.GetInteger((GetPName)0x8069, out tex);
            var on = new bool[Caps.Length];
            for (int i = 0; i < Caps.Length; i++) { on[i] = _isEnabled(Caps[i]) != 0; if (on[i]) _disable(Caps[i]); }
            GL.BindFramebuffer(FramebufferTarget.Framebuffer, 0);
            GL.Viewport(0, 0, KynScreen.PanelW, KynScreen.PanelH);
            _mask(1, 1, 1, 1); _bindVao(_vao); GL.UseProgram(_prog); GL.BindTexture(TextureTarget.Texture2D, _tex);
            _draw(5, 0, 4);
            _bindVao(0); GL.UseProgram(prog); GL.BindTexture(TextureTarget.Texture2D, tex); GL.ActiveTexture((TextureUnit)unit);
            for (int i = 0; i < Caps.Length; i++) if (on[i]) _enable(Caps[i]);
            gd.KynRestoreMask(_mask);
        }

        internal static void AfterSwap(GraphicsDevice gd)
        {
            if (_fbo == 0) return;
            GL.BindFramebuffer(FramebufferTarget.Framebuffer, _fbo);
            gd.Viewport = gd.Viewport;
        }

        static void KynRestoreMask(this GraphicsDevice gd, MaskD m)
        {
            var c = gd.BlendState.ColorWriteChannels;
            m((byte)((c & ColorWriteChannels.Red) != 0 ? 1 : 0), (byte)((c & ColorWriteChannels.Green) != 0 ? 1 : 0), (byte)((c & ColorWriteChannels.Blue) != 0 ? 1 : 0), (byte)((c & ColorWriteChannels.Alpha) != 0 ? 1 : 0));
        }
    }
}
