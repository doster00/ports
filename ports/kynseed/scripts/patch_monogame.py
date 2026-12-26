"""Applies the GLES3/lazy changes to a pristine MonoGame v3.7.1 tree. usage: patch_monogame.py <MonoGame.Framework dir>"""
import sys, io, os
R = sys.argv[1]
def sub(f, *pairs):
    p = os.path.join(R, f); s = io.open(p, encoding='utf-8-sig', errors='surrogateescape', newline='').read(); crlf = '\r\n' in s; s = s.replace('\r\n', '\n')
    for a, b in pairs:
        assert s.count(a) == 1, (f, s.count(a), a); s = s.replace(a, b)
    if crlf: s = s.replace('\n', '\r\n')
    io.open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)

sub('Graphics/OpenGL.SDL.cs', ('BoundApi = RenderApi.GL;', 'BoundApi = RenderApi.ES;'))
sub('Graphics/OpenGL.cs',
 ('LoadFunction<ClearDepthDelegate> ("glClearDepth");\n            if (ClearDepth == null)', 'null;\n            if (ClearDepth == null)'),
 ('Uniform4fv = LoadFunction', 'Uniform4iv = LoadFunction<Uniform4ivDelegate> ("glUniform4iv");\n            Uniform4fv = LoadFunction'),
 ('        internal static Uniform4fvDelegate Uniform4fv;', '        internal static Uniform4fvDelegate Uniform4fv;\n\n        [System.Security.SuppressUnmanagedCodeSecurity ()]\n        [MonoNativeFunctionWrapper]\n        internal unsafe delegate void Uniform4ivDelegate (int location, int size, int* values);\n        internal static Uniform4ivDelegate Uniform4iv;'),
 ('GetProgram(programId, GetProgramParameterName.LogLength, out length);\n            var sb = new StringBuilder();', 'GetProgram(programId, GetProgramParameterName.LogLength, out length);\n            var sb = new StringBuilder(length + 1);'),
 ('GetShader(shaderId, ShaderParameter.LogLength, out length);\n            var sb = new StringBuilder();', 'GetShader(shaderId, ShaderParameter.LogLength, out length);\n            var sb = new StringBuilder(length + 1);'))
sub('Graphics/States/RasterizerState.OpenGL.cs', ('GL.PolygonMode(MaterialFace.FrontAndBack, PolygonMode.Fill);', '{ }'), ('GL.PolygonMode(MaterialFace.FrontAndBack, PolygonMode.Line);', '{ }'))
sub('GraphicsDeviceManager.SDL.cs',
 ('Sdl.GL.SetAttribute(Sdl.GL.Attribute.ContextMajorVersion, 2);', 'Sdl.GL.SetAttribute((Sdl.GL.Attribute)21, 4); // ES\n            Sdl.GL.SetAttribute(Sdl.GL.Attribute.ContextMajorVersion, 3);'),
 ('Attribute.ContextMinorVersion, 1)', 'Attribute.ContextMinorVersion, 0)'))
sub('Graphics/GraphicsCapabilities.OpenGL.cs',
 ('SupportsNonPowerOfTwo = GL.Ext', 'SupportsNonPowerOfTwo = device.glMajorVersion >= 3 || GL.Ext'),
 ('SupportsDepth24 = GL.Ext', 'SupportsDepth24 = device.glMajorVersion >= 3 || GL.Ext'),
 ('SupportsPackedDepthStencil = GL.Ext', 'SupportsPackedDepthStencil = device.glMajorVersion >= 3 || GL.Ext'))
sub('Graphics/GraphicsDevice.OpenGL.FramebufferHelper.cs', ('                GL.DrawBuffer(DrawBufferMode.ColorAttachment0 + iColorAttachment);\n', ''))
sub('Graphics/GraphicsDevice.OpenGL.cs',
 ('            Context.SwapBuffers();', '            KynDebug.BeforeSwap(this);\n            KynRotate.Present(this);\n            Context.SwapBuffers();\n            KynRotate.AfterSwap(this);\n            KynDebug.AfterSwap(this);'),
 ('GL.GetInteger(GetPName.MaxTextureImageUnits, out MaxTextureSlots);', 'GL.GetInteger(GetPName.MaxTextureImageUnits, out MaxTextureSlots);\n            if (MaxTextureSlots > 16) MaxTextureSlots = 16;'),
 ('            GraphicsExtensions.CheckGLError();\n\n            // Dispose of any GL resources', '            GraphicsExtensions.CheckGLError();\n            LazyTextures.EndFrame(this);\n\n            // Dispose of any GL resources'))
sub('Graphics/TextureCollection.OpenGL.cs',
 ('            if (_dirty == 0)\n                return;\n', '            var ps = device.PixelShader;\n            int used = ps == null || _applyToVertexStage ? 0 : ps.TextureMask;\n            if ((_dirty & used) == 0)\n                return;\n'),
 ('if ((_dirty & mask) == 0)', 'if ((_dirty & used & mask) == 0)'),
 ('GL.BindTexture(tex.glTarget, tex.glTexture);', 'var lazy = tex as Texture2D;\n                    if (lazy != null && lazy.lazyPath != null) LazyTextures.Touch(lazy);\n                    else if (lazy != null && lazy.lazyBlank) lazy.CreateBlank();\n                    GL.BindTexture(tex.glTarget, tex.glTexture);'),
 ('            _dirty = 0;\n        }\n    }', '        }\n    }'))
sub('Graphics/SamplerStateCollection.OpenGL.cs',
 ('            for (var i = 0; i < _actualSamplers.Length; i++)\n            {\n                var sampler = _actualSamplers[i];', '            var ps = device.PixelShader;\n            if (ps == null) return;\n            for (var i = 0; i < device.MaxTextureSlots; i++)\n            {\n                if ((ps.TextureMask & (1 << i)) == 0) continue;\n                var sampler = _actualSamplers[ps.SamplerForTexture[i]];'))
sub('Graphics/Texture2D.OpenGL.cs',
 ('            Threading.BlockOnUIThread(() =>\n            {\n                GenerateGLTextureIfRequired();\n                int w = width;',
  '            if (type == SurfaceType.Texture && !mipmap && !Threading.IsOnUIThread() && glFormat != (PixelFormat)GLPixelFormat.CompressedTextureFormats)\n            {\n                lazyBlank = true; // storage is created on first use, so loader threads never wait for the main one\n                return;\n            }\n            Threading.BlockOnUIThread(() =>\n            {\n                GenerateGLTextureIfRequired();\n                int w = width;'),
 ('            GetSizeForLevel(Width, Height, level, out w, out h);\n', '            GetSizeForLevel(Width, Height, level, out w, out h);\n            if (lazyPath != null) lazyPath = null; // whole image replaced\n            if (lazyBlank) Threading.BlockOnUIThread(CreateBlank);\n'),
 ('int startIndex, int elementCount) where T : struct\n        {\n            Threading.BlockOnUIThread(() =>\n            {\n                var elementSizeInByte', 'int startIndex, int elementCount) where T : struct\n        {\n            Threading.BlockOnUIThread(() =>\n            {\n                LazyPin();\n                if (lazyBlank) CreateBlank();\n                var elementSizeInByte'),
 ('            Threading.EnsureUIThread();\n\n#if GLES', '            if (lazyPath != null) { LazyGetData(rect, data, startIndex); return; }\n            Threading.EnsureUIThread();\n            if (lazyBlank) CreateBlank();\n\n#if GLES'),
 ('TextureTarget.Texture2D, this.glTexture, 0);\n            GraphicsExtensions.CheckGLError();\n\n            GL.ReadPixels(rect.X, rect.Y, rect.Width, rect.Height, this.glFormat, this.glType, data);\n            GraphicsExtensions.CheckGLError();\n            GraphicsDevice.DisposeFramebuffer(framebufferId);',
  'TextureTarget.Texture2D, this.glTexture, level);\n            GraphicsExtensions.CheckGLError();\n            GL.PixelStore(PixelStoreParameter.PackAlignment, 1);\n            var pin = GCHandle.Alloc(data, GCHandleType.Pinned);\n            GL.ReadPixelsInternal(rect.X, rect.Y, rect.Width, rect.Height, this.glFormat, this.glType,\n                new IntPtr(pin.AddrOfPinnedObject().ToInt64() + (long)startIndex * ReflectionHelpers.SizeOf<T>.Get()));\n            pin.Free();\n            GraphicsExtensions.CheckGLError();\n            GL.BindFramebuffer(FramebufferTarget.Framebuffer, previous);\n            GL.DeleteFramebuffers(1, ref framebufferId);'),
 ('            var framebufferId = 0;\n', '            var framebufferId = 0;\n            int previous; GL.GetInteger(0x8CA6, out previous);\n'),
 ('        private unsafe static Texture2D PlatformFromStream(GraphicsDevice graphicsDevice, Stream stream)\n        {\n            int width, height, channels;\n',
  '''        private static Texture2D PlatformFromStream(GraphicsDevice graphicsDevice, Stream stream)
        {
            int width, height; var file = stream as FileStream;
            if (file != null && LazyTextures.Enabled && LazyTextures.PngSize(stream, out width, out height) )
                return new Texture2D(graphicsDevice, width, height, Path.GetFullPath(file.Name));
            var data = DecodeRgba(stream, out width, out height);
            var texture = new Texture2D(graphicsDevice, width, height);
            texture.SetData(data);
            return texture;
        }

        private unsafe static byte[] DecodeRgba(Stream stream, out int width, out int height)
        {
            int channels;
'''),
 ('            Texture2D texture = null;\n            texture = new Texture2D(graphicsDevice, width, height);\n            texture.SetData(data);\n\n            return texture;\n', '            return data;\n'),
 ('GL.TexParameter(TextureTarget.Texture2D, TextureParameterName.TextureWrapT, (int)wrap);\n                GraphicsExtensions.CheckGLError();\n                // Set', 'GL.TexParameter(TextureTarget.Texture2D, TextureParameterName.TextureWrapT, (int)wrap);\n                GraphicsExtensions.CheckGLError();\n                glLastSamplerState = null;\n                // Set'))
p = os.path.join(R, 'Graphics/Texture2D.OpenGL.cs'); s = io.open(p, encoding='utf-8', errors='surrogateescape', newline='').read()
s = s.replace('#if !ANDROID', '#if KYN_FINISH'); io.open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
sub('Graphics/Texture.OpenGL.cs', ('            if (!IsDisposed)\n            {\n                DeleteGLTexture();', '            if (!IsDisposed)\n            {\n                var lazy = this as Texture2D;\n                if (lazy != null && lazy.lazyPath != null && glTexture > 0) LazyTextures.Forget(lazy);\n                DeleteGLTexture();'))

sub('Graphics/Shader/Shader.cs',
 ('internal int HashKey { get; private set; }', 'internal int HashKey { get; private set; }\n\n        internal int TextureMask;\n        internal readonly int[] SamplerForTexture = new int[16];'),
 ('internal Shader(GraphicsDevice device, BinaryReader reader)', 'internal Shader(GraphicsDevice device, BinaryReader reader, bool directX)'),
 ('PlatformConstruct(isVertexShader, shaderBytecode);', 'PlatformConstruct(isVertexShader, shaderBytecode, directX);'))
sub('Graphics/Shader/Shader.OpenGL.cs',
 ('PlatformConstruct(bool isVertexShader, byte[] shaderBytecode)', 'PlatformConstruct(bool isVertexShader, byte[] shaderBytecode, bool directX)'),
 ('            _glslCode = System.Text.Encoding.ASCII.GetString(shaderBytecode);\n', '''            if (directX)
            {
                var r = Dxbc.Translate(shaderBytecode, isVertexShader, CBuffers);
                _glslCode = r.Glsl; Attributes = r.Attributes.ToArray(); TextureMask = r.TextureMask;
                Array.Copy(r.SamplerForTexture, SamplerForTexture, 16);
                var extra = new System.Collections.Generic.List<SamplerInfo>();
                for (var t = 0; t < 16; t++)
                    if ((TextureMask & (1 << t)) != 0) extra.Add(new SamplerInfo { name = "t" + t, textureSlot = t });
                _units = extra.ToArray();
            }
            else
            {
                _glslCode = Dxbc.Upgrade(System.Text.Encoding.ASCII.GetString(shaderBytecode), isVertexShader);
                foreach (var s in Samplers) { TextureMask |= 1 << s.textureSlot; SamplerForTexture[s.textureSlot] = s.samplerSlot; }
                _units = Samplers;
            }
'''),
 ('private string _glslCode;', 'private string _glslCode;\n        private SamplerInfo[] _units;'),
 ('foreach (var sampler in Samplers)\n            {\n                var loc', 'foreach (var sampler in _units)\n            {\n                var loc'),
 ('Debug.WriteLine(log);', 'Console.WriteLine("[kyn] shader: " + log + "\\n" + _glslCode);'))
sub('Graphics/Shader/ShaderProgramCache.cs',
 ('Dictionary<int, ShaderProgram> _programCache = new Dictionary<int, ShaderProgram>()', 'Dictionary<long, ShaderProgram> _programCache = new Dictionary<long, ShaderProgram>()'),
 ('var key = vertexShader.HashKey | pixelShader.HashKey;', 'var key = ((long)vertexShader.HashKey << 32) | (uint)pixelShader.HashKey;'),
 ('public readonly int Program;', 'public readonly int Program;\n\n        // Which buffer object last wrote each uniform array of this program.\n        internal readonly Dictionary<string, ConstantBuffer> Applied = new Dictionary<string, ConstantBuffer>();'))
sub('Graphics/Shader/ConstantBuffer.OpenGL.cs',
 ('        static ConstantBuffer _lastConstantBufferApplied = null;', '        private int _location2;'),
 ('''                var location = program.GetUniformLocation(_name);
                if (location == -1)''', '''                int location, location2 = -1;
                if (_directX)
                {
                    location = program.GetUniformLocation("p_" + _name);
                    location2 = program.GetUniformLocation("v_" + _name);
                }
                else
                    location = program.GetUniformLocation(_name);
                if (location == -1 && location2 == -1)'''),
 ('                _location = location;\n', '                _location = location;\n                _location2 = location2;\n'),
 ('if (!Object.ReferenceEquals(this, _lastConstantBufferApplied))', 'ConstantBuffer last;\n            if (!program.Applied.TryGetValue(_name, out last) || !Object.ReferenceEquals(this, last))'),
 ('GL.Uniform4(_location, _buffer.Length / 16, (float*)bytePtr);', '''if (_directX)
                {
                    if (_location != -1) GL.Uniform4iv(_location, _buffer.Length / 16, (int*)bytePtr);
                    if (_location2 != -1) GL.Uniform4iv(_location2, _buffer.Length / 16, (int*)bytePtr);
                }
                else
                    GL.Uniform4(_location, _buffer.Length / 16, (float*)bytePtr);'''),
 ('_lastConstantBufferApplied = this;', 'program.Applied[_name] = this;'))
sub('Graphics/Shader/ConstantBuffer.cs',
 ('private readonly string _name;', 'private readonly string _name;\n\n        private readonly bool _directX;'),
 ('_name = cloneSource._name;', '_name = cloneSource._name;\n            _directX = cloneSource._directX;'),
 ('string name)\n', 'string name,\n                              bool directX = false)\n'),
 ('            _name = name;\n', '            _name = name;\n            _directX = directX;\n'))
sub('Graphics/Effect/Effect.cs',
 ('cloneSource.ReadEffect(reader);', 'try { cloneSource.ReadEffect(reader, header.Profile == 1); }\n                    catch (Exception e) { Console.WriteLine("[kyn] effect: " + e); throw; }'),
 ('                        foreach (var shader in _shaders)\n                                shader.Dispose();', '                        foreach (var shader in _shaders)\n                                if (shader != null) shader.Dispose();'),
 ('                        foreach (var buffer in ConstantBuffers)\n                            buffer.Dispose();', '                        foreach (var buffer in ConstantBuffers)\n                            if (buffer != null) buffer.Dispose();'),
 ('if (header.Profile != Shader.Profile)', 'if (header.Profile != 0 && header.Profile != 1) // 1 = DirectX 11, translated at load'),
 ('private void ReadEffect (BinaryReader reader)', 'private void ReadEffect (BinaryReader reader, bool directX)'),
 ('var name = reader.ReadString ();               \n', 'var name = reader.ReadString ();\n                if (directX) name = "kcb" + c;\n'),
 ('				                                name);', '				                                name, directX);'),
 ('new Shader(GraphicsDevice, reader);', 'new Shader(GraphicsDevice, reader, directX);'),
 ('Parameters = ReadParameters(reader);', 'Parameters = ReadParameters(reader, directX);'),
 ('ReadParameters(BinaryReader reader)', 'ReadParameters(BinaryReader reader, bool directX)'),
 ('var elements = ReadParameters(reader);', 'var elements = ReadParameters(reader, directX);'),
 ('var structMembers = ReadParameters(reader);', 'var structMembers = ReadParameters(reader, directX);'),
)
p = os.path.join(R, 'Graphics/Effect/Effect.cs'); s = io.open(p, encoding='utf-8', errors='surrogateescape', newline='').read().replace('\r\n', '\n')
import re
s, n = re.subn(r"#if !OPENGL\n(.*?)\{(\s*var buffer = new int.*?break;\s*\})\n#endif\n", lambda m: m.group(1) + 'if (directX) {' + m.group(2) + '\n                        goto case EffectParameterType.Single;\n', s, flags=re.S)
assert n == 1
io.open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)
p = 'Graphics/Effect/EffectParameter.cs'
s = io.open(os.path.join(R, p), encoding='utf-8-sig', errors='surrogateescape', newline='').read().replace('\r\n', '\n')
import re
s = s.replace('return ((float[])Data)[0] != 0.0f;', 'if (Data is int[]) return ((int[])Data)[0] != 0;\n            return ((float[])Data)[0] != 0.0f;')
s = s.replace('return (int)((float[])Data)[0];', 'if (Data is int[]) return ((int[])Data)[0];\n            return (int)((float[])Data)[0];')
n1 = s.count('((float[])Data)[0] = value ? 1 : 0;'); s = s.replace('((float[])Data)[0] = value ? 1 : 0;', 'if (Data is int[]) ((int[])Data)[0] = value ? 1 : 0; else\n            ((float[])Data)[0] = value ? 1 : 0;')
i = s.index('SetValue (int value)'); j = s.index('#else', i); print(s[i:j]); 
s = s[:i] + s[i:j].replace('((float[])Data)[0] = value;', 'if (Data is int[]) ((int[])Data)[0] = value; else\n            ((float[])Data)[0] = value;') + s[j:]
assert n1 == 1
s = s.replace('\n', '\r\n')
io.open(os.path.join(R, p), 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)

for old in [('SDL/SDLGameWindow.cs', 2)]:
    p = os.path.join(R, old[0]); s = io.open(p, encoding='utf-8-sig', errors='surrogateescape', newline='').read()
    assert s.count('Sdl.Patch > 4') == old[1]
    s = s.replace('Sdl.Patch > 4', '(Sdl.Major > 2 || Sdl.Minor > 0 || Sdl.Patch > 4)'); io.open(p, 'w', encoding='utf-8', errors='surrogateescape', newline='').write(s)

sub('Audio/OpenALSoundController.cs',
 ('''                throw new InvalidOperationException(message + " (Reason: " + error.ToString() + ")");
            }
        }
    }

    internal sealed''', '''                Console.WriteLine("[kyn] audio: " + message + " (" + error.ToString() + ")"); // not worth ending the game
            }
        }
    }

    internal sealed'''),
 ('MAX_NUMBER_OF_SOURCES = 256;', 'MAX_NUMBER_OF_SOURCES = 64;'),
 ('#elif DESKTOPGL\n        private static OggStreamer _oggstreamer;\n', ''),
 ('#if DESKTOPGL\n                _oggstreamer = new OggStreamer();\n#endif\n', ''),
 ('                    if(_oggstreamer != null)\n                        _oggstreamer.Dispose();\n', ''))
sub('Audio/OALSoundBuffer.cs', ('		public void Dispose()\n', '''        // False while the buffer is still attached to a source.
        internal bool TryDelete()
        {
            AL.GetError();
            AL.DeleteBuffers(1, ref openALDataBuffer);
            if (AL.GetError() != ALError.NoError) return false;
            _isDisposed = true; GC.SuppressFinalize(this);
            return true;
        }

		public void Dispose()
'''))
sub('Audio/SoundEffectInstance.OpenAL.cs', ('int bufferId = _effect', '_effect.EnsureBuffer();\n            int bufferId = _effect'))
sub('Audio/SoundEffect.cs', ('            PlatformLoadAudioStream(stream, out _duration);', '            if (TryLazy(stream, out _duration)) return;\n            PlatformLoadAudioStream(stream, out _duration);'))
sub('Audio/SoundEffect.OpenAL.cs', ('            if (SoundBuffer != null)\n            {\n                SoundBuffer.Dispose();', '            LazyForget();\n            if (SoundBuffer != null)\n            {\n                SoundBuffer.Dispose();'))
sub('GraphicsDeviceManager.cs',
 ('                _preferredBackBufferWidth = value;', '                _preferredBackBufferWidth = KynScreen.Width > 0 ? KynScreen.Width : value; // the panel has one size'),
 ('                _preferredBackBufferHeight = value;', '                _preferredBackBufferHeight = KynScreen.Height > 0 ? KynScreen.Height : value;'))
sub('Input/GamePad.SDL.cs',
 ('            if (!Gamepads.ContainsKey(index))\n                return new GamePadCapabilities();', '            if (index == 0 && KynPad.Active) return new GamePadCapabilities { IsConnected = true, GamePadType = GamePadType.GamePad, HasAButton = true };\n            if (!Gamepads.ContainsKey(index))\n                return new GamePadCapabilities();'),
 ('            if (!Gamepads.ContainsKey(index))\n                return GamePadState.Default;', '            if (index == 0 && KynPad.Active) return KynPad.State();\n            if (!Gamepads.ContainsKey(index))\n                return GamePadState.Default;'))
# Half-size storage of the game's 1280x720 targets on small panels (KynHalf in Half.cs)
sub('Graphics/Texture2D.OpenGL.cs',
 ('            this.glTarget = TextureTarget.Texture2D;\n', '            this.glTarget = TextureTarget.Texture2D;\n            if (type == SurfaceType.RenderTarget && !mipmap && KynHalf.Want(width, height, format)) { kynHalf = true; width /= 2; height /= 2; }\n'),
 ('            var framebufferId = 0;\n', '            if (kynHalf) { KynHalf.GetData(this, rect, data, startIndex); return; }\n            var framebufferId = 0;\n'))
sub('Graphics/GraphicsDevice.OpenGL.cs',
 ('            var stencil = 0;\n            \n', '            var stencil = 0;\n            if (((Texture2D)renderTarget).kynHalf) { width /= 2; height /= 2; preferredMultiSampleCount = 0; }\n            \n'),
 ('                GL.Viewport(value.X, value.Y, value.Width, value.Height);', '                GL.Viewport(value.X >> _kynHalf, value.Y >> _kynHalf, value.Width >> _kynHalf, value.Height >> _kynHalf);'),
 ('            this.framebufferHelper.BindFramebuffer(this.glFramebuffer);\n\n', '            this.framebufferHelper.BindFramebuffer(this.glFramebuffer);\n            _kynHalf = 0;\n\n'),
 ('            return _currentRenderTargetBindings[0].RenderTarget as IRenderTarget;', '            var first = _currentRenderTargetBindings[0].RenderTarget as Texture2D;\n            _kynHalf = first != null && first.kynHalf ? 1 : 0;\n            return _currentRenderTargetBindings[0].RenderTarget as IRenderTarget;'),
 ('            _posFixup[0] = 1.0f;\n', '            // x: part of zw that vertex shaders translated from DXBC keep (D3D11 has no half-pixel rule).\n            // Half-size target: + half a logical pixel, so that every stored pixel is the even one of the full-size image.\n            const float mg = 63.0f/64.0f; float px = mg + _kynHalf;\n            _posFixup[0] = _kynHalf / px;\n'),
 ('            _posFixup[2] = (63.0f/64.0f)/Viewport.Width;\n            _posFixup[3] = -(63.0f/64.0f)/Viewport.Height;', '            _posFixup[2] = px/Viewport.Width;\n            _posFixup[3] = -px/Viewport.Height;'),
 ('                GL.Scissor(scissorRect.X, scissorRect.Y, scissorRect.Width, scissorRect.Height);', '                if (_kynHalf != 0) scissorRect = new Rectangle(scissorRect.X >> 1, scissorRect.Y >> 1, (scissorRect.Right + 1 >> 1) - (scissorRect.X >> 1), (scissorRect.Bottom + 1 >> 1) - (scissorRect.Y >> 1));\n                GL.Scissor(scissorRect.X, scissorRect.Y, scissorRect.Width, scissorRect.Height);'),
 ('        static readonly float[] _posFixup = new float[4];', '        static readonly float[] _posFixup = new float[4];\n        int _kynHalf;'))
sub('Graphics/SpriteBatcher.cs', ('                        // store the SpriteBatchItem data in our vertexArray\n', '                        if (KynDebug.Trace) KynDebug.Sprite(_device, item, effect);\n                        // store the SpriteBatchItem data in our vertexArray\n'))
sub('Graphics/GraphicsDevice.cs', ('            _graphicsMetrics = new GraphicsMetrics();\n            PlatformPresent();', '            PlatformPresent();\n            _graphicsMetrics = new GraphicsMetrics();'))
sub('Game.cs',
 ('_maxElapsedTime = TimeSpan.FromMilliseconds(500);', '_maxElapsedTime = TimeSpan.FromMilliseconds(Graphics.LazyTextures.EnvInt("KYN_MAXSTEP", 51)); // at most 3 updates per frame: slows down instead of stuttering'),
 ('        internal void DoUpdate(GameTime gameTime)\n        {\n', '        internal void DoUpdate(GameTime gameTime)\n        {\n            Graphics.KynDebug.Begin();\n            KynUpdate(gameTime);\n            Graphics.KynDebug.EndUpdate();\n        }\n\n        private void KynUpdate(GameTime gameTime)\n        {\n'))
# The window is created at the size of the panel; the game sees KynScreen.Width x Height (Rotate.cs)
sub('SDL/SDLGameWindow.cs',
 ('                Sdl.Window.SetPosition(Handle, value.X, value.Y);\n                _wasMoved = true;', '                // the game asks for 300,50: the window is the whole panel'),
 ('            _handle = Sdl.Window.Create(AssemblyHelper.GetDefaultWindowTitle(),\n                winx, winy, _width, _height, initflags);', '            _width = KynScreen.Width; _height = KynScreen.Height;\n            _handle = Sdl.Window.Create(AssemblyHelper.GetDefaultWindowTitle(),\n                winx, winy, KynScreen.PanelW, KynScreen.PanelH, initflags);'),
 ('                Sdl.Window.SetSize(Handle, clientWidth, clientHeight);', '                Sdl.Window.SetSize(Handle, KynScreen.PanelW, KynScreen.PanelH);'),
 ('        public void ClientResize(int width, int height)\n        {\n', '        public void ClientResize(int width, int height)\n        {\n            if (KynScreen.Rotate != 0) return; // the size comes from KynScreen\n'),
 ('                _width = displayRect.Width;\n                _height = displayRect.Height;', '                _width = KynScreen.Width;\n                _height = KynScreen.Height;'))
sub('Graphics/GraphicsDevice.OpenGL.cs', ('            GL.GetInteger(GetPName.MaxTextureImageUnits, out MaxTextureSlots);', '            if (KynScreen.Rotate != 0) glFramebuffer = KynRotate.Create();\n            GL.GetInteger(GetPName.MaxTextureImageUnits, out MaxTextureSlots);'))
# No hardware cursor: the game's is 64x64 and dArkOS's SDL (RG52 Mini, RG43H) rotates it past the end of its buffer: "double free or corruption"
sub('SDL/SDLGameWindow.cs', ('Sdl.Mouse.ShowCursor(visible ? 1 : 0);', 'Sdl.Mouse.ShowCursor(0);'))
sub('Input/Mouse.SDL.cs', ('            Sdl.Mouse.SetCursor(cursor.Handle);', '            // see SetCursorVisible: never shown'))
sub('Properties/AssemblyInfo.cs', ('AssemblyVersion("0.0.0.0")', 'AssemblyVersion("3.7.1.189")'))
print('ok')
