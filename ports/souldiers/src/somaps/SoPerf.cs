// Souldiers port (doster00): less work per frame, the same picture. Switches read once from the environment:
//  SO_MESH  1 (default): a scenery mesh covers a whole level (up to 65000 vertices); its quads, which never overlap, are sorted by column
//             once and only the columns some camera sees are drawn. 2: the same, the CPU copy kept. 0: off
//  SO_ANIM  1 (default): scenery Animators no renderer of which is seen stop (CullCompletely); never one with a script or animation events. 0: off
//  SO_PROPCULL 1 (default): scenery whose own graph rests while unseen is also culled whole. 0: off
//  SO_KEYS  1 (default): the keyboard's bindings are only polled in a frame where some key went down. 0: off
//  SO_AXIS  1 (default): each input axis is read once a frame. 0: off
//  SO_MENU  1 (default): the Animator of an in-game menu that is closed and at rest is off until the menu gets a trigger. 0: off
//  SO_LAYERS 1 (default): sorting layers in a row lit by the same lights are drawn in one go, with one light texture (URP 10 and later do this;
//             a light with a shadow, a volume or a normal map keeps its layers apart). 0: off
//  SO_BLOOM n: at most n bloom levels (0, default: the game's own)
//  SO_BLOOMHQ 0: bloom added with bilinear instead of bicubic sampling (1, default: as the game asks)
//  SO_BLOOMEVERY n: the bloom (19 passes) is made every n-th frame and kept for the others (2, default; 1: every frame)
//  SO_LUT   1 (default): the colour grading table is computed when an input of it changes and copied in the other frames. 0: off
//  SO_LOG   1: what was found, and the ranges drawn
using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Experimental.Rendering.Universal;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using UnityEngine.SceneManagement;

public static class SoPerf
{
    const int Step = 32;   // quads a table entry
    sealed class Wide
    {
        public Mesh mesh; public SubMeshDescriptor sub; public float[] min; public float width; public int quads;
        public int from, to = -1; public readonly List<Renderer> users = new List<Renderer>(); public readonly List<Transform> at = new List<Transform>();
    }
    static readonly Dictionary<int, Wide> wide = new Dictionary<int, Wide>();
    static readonly List<Wide> all = new List<Wide>();
    static readonly Dictionary<int, bool> seen = new Dictionary<int, bool>();
    static bool New(UnityEngine.Object o) { int i = o.GetInstanceID(); if (seen.ContainsKey(i)) return false; seen[i] = true; return true; }
    static int mesh, anim, menu, keys, bloom, log, rescan, frame; static bool started, broken;

    static int Env(string n, int d) { int v; return int.TryParse(Environment.GetEnvironmentVariable(n), out v) ? v : d; }

    public static void Init()
    { SoJit.Start();
        if (started) return;
        started = true;
        mesh = Env("SO_MESH", 1); anim = Env("SO_ANIM", 1); menu = Env("SO_MENU", 1); log = Env("SO_LOG", 0); propCull = Env("SO_PROPCULL", 1); maxDt = Env("SO_MAXDT", 100) / 1000f;
        Debug.Log("[soperf] mesh " + mesh + " anim " + anim + " keys " + Env("SO_KEYS", 1) + " bloom " + Env("SO_BLOOM", 0));
        SceneManager.sceneLoaded += (s, m) => { rescan = frame + 2; };
        RenderPipelineManager.beginFrameRendering += Frame;
        census = Env("SO_CENSUS", 0); actors = Env("SO_ACTORS", 0); actGraph = Env("SO_ACTGRAPH", 0);
        var off = Environment.GetEnvironmentVariable("SO_CAMOFF");
        if (!string.IsNullOrEmpty(off)) camOff = new List<string>(off.Split(','));
        if (census != 0)
        {
            RenderPipelineManager.beginCameraRendering += (c, cam) => { camAt[cam.GetInstanceID()] = clock.ElapsedTicks; };
            RenderPipelineManager.endCameraRendering += (c, cam) =>
            {
                long t0; if (!camAt.TryGetValue(cam.GetInstanceID(), out t0)) return;
                string k = cam.name; double[] v; if (!camMs.TryGetValue(k, out v)) camMs[k] = v = new double[2];
                v[0] += (clock.ElapsedTicks - t0) * 1000.0 / System.Diagnostics.Stopwatch.Frequency; v[1]++;
            };
        }
        if (census + actors + actGraph != 0 || camOff != null) Debug.Log("[soperf] census " + census + " actors " + actors + " actgraph " + actGraph + " camoff " + off);
    }

    // ---- measurement and tests of 23/12/2026 (SO_CENSUS, SO_ACTORS, SO_ACTGRAPH, SO_CAMOFF) ----
    //  SO_CENSUS 1: every 300 frames the cameras (type, stack, target, mask, post, main-thread ms each) and the active Animators are logged
    //  SO_ACTORS 1: every 60 frames each active Animator in CullUpdateTransforms becomes CullCompletely (Unity then skips it while none of
    //            its renderers is seen); 2: AlwaysAnimate ones too (a ceiling, not a setting: an AlwaysAnimate is the game's choice)
    //  SO_ACTGRAPH 1: the playable graph of a SimpleAnimation (enemies, NPCs) rests while none of its renderers is seen
    //  SO_CAMOFF a,b: the cameras with these names are turned off (a test of what a camera costs)
    static int census, actors, actGraph; static List<string> camOff;
    static readonly System.Diagnostics.Stopwatch clock = System.Diagnostics.Stopwatch.StartNew();
    static readonly Dictionary<int, long> camAt = new Dictionary<int, long>();
    static readonly Dictionary<string, double[]> camMs = new Dictionary<string, double[]>();
    static readonly HashSet<int> actSeen = new HashSet<int>();
    static int actCulled, actGraphs;

    static string Path(Transform t) { string s = t.name; for (int i = 0; i < 3 && t.parent != null; i++) { t = t.parent; s = t.name + "/" + s; } return s; }
    static string Group(Transform t)
    {
        string n = t.root.name; int k = n.IndexOf(" ("); if (k > 0) n = n.Substring(0, k);
        if (n.EndsWith("(Clone)")) n = n.Substring(0, n.Length - 7);
        string a = t.name; k = a.IndexOf(" ("); if (k > 0) a = a.Substring(0, k);
        return n == a ? n : n + ">" + a;
    }

    static void Census()
    {
        var sb = new System.Text.StringBuilder();
        foreach (var c in Resources.FindObjectsOfTypeAll<Camera>())
        {
            if (!c.gameObject.scene.IsValid()) continue;
            var d = c.GetComponent<UniversalAdditionalCameraData>();
            sb.Length = 0;
            sb.Append("[census] cam ").Append(Path(c.transform)).Append(c.isActiveAndEnabled ? " ON" : " off").Append(" depth ").Append(c.depth);
            if (d != null)
            {
                sb.Append(' ').Append(d.renderType).Append(" post ").Append(d.renderPostProcessing ? 1 : 0);
                var f = typeof(UniversalAdditionalCameraData).GetField("m_RendererIndex", System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic);
                if (f != null) sb.Append(" renderer ").Append(f.GetValue(d));
                if (d.renderType == CameraRenderType.Base && d.cameraStack != null && d.cameraStack.Count > 0)
                { sb.Append(" stack["); foreach (var o in d.cameraStack) sb.Append(o == null ? "null" : o.name + (o.isActiveAndEnabled ? "" : "(off)")).Append(','); sb.Append(']'); }
            }
            var rt = c.targetTexture;
            sb.Append(" target ").Append(rt == null ? "screen" : rt.name + " " + rt.width + "x" + rt.height + " d" + rt.depth);
            sb.Append(" clear ").Append(c.clearFlags).Append(" ortho ").Append(c.orthographic ? c.orthographicSize.ToString("0.##") : "no");
            sb.Append(" mask");
            for (int i = 0; i < 32; i++) if ((c.cullingMask & (1 << i)) != 0) { string ln = LayerMask.LayerToName(i); sb.Append(' ').Append(string.IsNullOrEmpty(ln) ? i.ToString() : ln); }
            double[] v; if (camMs.TryGetValue(c.name, out v) && v[1] > 0) sb.Append(" | cpu ").Append((v[0] / v[1]).ToString("0.00")).Append(" ms x").Append(v[1]);
            Debug.Log(sb.ToString());
        }
        camMs.Clear();

        int total = 0, on = 0, seen = 0, always = 0, upd = 0, cull = 0, simple = 0, cand = 0, graphs = 0;
        var groups = new Dictionary<string, int[]>();
        foreach (var a in UnityEngine.Object.FindObjectsOfType<Animator>())
        {
            total++;
            if (!a.isActiveAndEnabled) continue;
            on++;
            bool vis = false;
            foreach (var r in a.GetComponentsInChildren<Renderer>()) if (r.isVisible) { vis = true; break; }
            if (vis) seen++;
            var m = a.cullingMode;
            if (m == AnimatorCullingMode.AlwaysAnimate) always++; else if (m == AnimatorCullingMode.CullUpdateTransforms) upd++; else cull++;
            bool own = a.GetComponent("SimpleAnimation") != null; if (own) simple++;
            if (own && a.playableGraph.IsValid() && a.playableGraph.IsPlaying()) graphs++;
            if (!vis && m != AnimatorCullingMode.CullCompletely) cand++;
            string g = Group(a.transform) + (own ? " [S]" : "") + (m == AnimatorCullingMode.AlwaysAnimate ? " [A]" : m == AnimatorCullingMode.CullCompletely ? " [C]" : "");
            int[] x; if (!groups.TryGetValue(g, out x)) groups[g] = x = new int[2];
            x[0]++; if (!vis) x[1]++;
        }
        Debug.Log("[census] animators " + total + ", active " + on + ", seen " + seen + "; always " + always + " cullupdate " + upd + " cullcompletely " + cull
            + "; simpleanimation " + simple + " (graphs playing " + graphs + "); unseen and not culled " + cand + "; actors culled so far " + actCulled + " graphs held " + actGraphs);
        var l = new List<KeyValuePair<string, int[]>>(groups); l.Sort((p, q) => q.Value[0] - p.Value[0]);
        sb.Length = 0; sb.Append("[census] groups (active/unseen):");
        for (int i = 0; i < l.Count && i < 25; i++) sb.Append(' ').Append(l[i].Key).Append(' ').Append(l[i].Value[0]).Append('/').Append(l[i].Value[1]).Append(';');
        Debug.Log(sb.ToString());
    }

    static void Actors()
    {
        foreach (var a in UnityEngine.Object.FindObjectsOfType<Animator>())
        {
            if (!actSeen.Add(a.GetInstanceID())) continue;
            var m = a.cullingMode;
            if (actors >= 1 && m == AnimatorCullingMode.CullUpdateTransforms || actors >= 2 && m == AnimatorCullingMode.AlwaysAnimate) { a.cullingMode = AnimatorCullingMode.CullCompletely; actCulled++; }
            if (actGraph != 0 && a.GetComponent("SimpleAnimation") != null)
            {
                var rs = a.GetComponentsInChildren<Renderer>(true);
                if (rs.Length > 0) { props.Add(new Prop { a = a, rs = rs, on = true }); actGraphs++; }
            }
        }
    }

    static void CamOff()
    {
        foreach (var c in Resources.FindObjectsOfTypeAll<Camera>())
            if (c.enabled && c.gameObject.scene.IsValid() && camOff.Contains(c.name)) { c.enabled = false; Debug.Log("[soperf] camera off: " + Path(c.transform)); }
    }

    /// Keyboard bindings: nothing can have gone down when no key did.
    public static bool NoKeyDown() { if (keys == 0) keys = Env("SO_KEYS", 1) + 1; return keys == 2 && !Input.anyKeyDown; }

    static int axis = -1, axisFrame = -1; static readonly Dictionary<string, float> axes = new Dictionary<string, float>(), raws = new Dictionary<string, float>();
    static Dictionary<string, float> Fresh(Dictionary<string, float> d) { int f = Time.frameCount; if (f != axisFrame) { axisFrame = f; axes.Clear(); raws.Clear(); } return d; }

    /// Input.GetAxis and GetAxisRaw: the engine looks an axis up by walking its whole table; an axis does not change within a frame.
    public static float GetAxis(string n)
    {
        if (axis < 0) axis = Env("SO_AXIS", 1);
        if (axis == 0 || n == null) return Input.GetAxis(n);
        float v; var d = Fresh(axes);
        if (!d.TryGetValue(n, out v)) d[n] = v = Input.GetAxis(n);
        return v;
    }

    public static float GetAxisRaw(string n)
    {
        if (axis < 0) axis = Env("SO_AXIS", 1);
        if (axis == 0 || n == null) return Input.GetAxisRaw(n);
        float v; var d = Fresh(raws);
        if (!d.TryGetValue(n, out v)) d[n] = v = Input.GetAxisRaw(n);
        return v;
    }

    sealed class Menu { public Animator a; public MonoBehaviour layer; public System.Reflection.FieldInfo shown; public int calm; }
    static readonly List<Menu> menus = new List<Menu>();

    /// The game's menus call this for Animator.SetTrigger.
    public static void Trigger(Animator a, string n)
    {
        for (int i = 0; i < menus.Count; i++) if (menus[i].a == a) { menus[i].calm = 0; if (!a.enabled) a.enabled = true; break; }
        a.SetTrigger(n);
    }

    static void Menus()
    {
        for (int i = menus.Count - 1; i >= 0; i--)
        {
            var m = menus[i];
            if (m.a == null || m.layer == null) { menus.RemoveAt(i); continue; }
            if ((bool)m.shown.GetValue(m.layer)) { m.calm = 0; if (!m.a.enabled) m.a.enabled = true; continue; }
            if (!m.a.enabled || !m.a.isActiveAndEnabled || m.a.IsInTransition(0) || m.a.GetCurrentAnimatorStateInfo(0).normalizedTime < 1f) { m.calm = 0; continue; }
            if (++m.calm < 8) continue;
            m.a.enabled = false;
            if (log != 0) Debug.Log("[soperf] menu at rest: " + m.a.name);
        }
    }

    public static int BloomLevels(int n) { if (bloom == 0) bloom = Env("SO_BLOOM", 0) + 1; return bloom > 1 && n > bloom - 1 ? bloom - 1 : n; }

    static int every = -1, bloomAt = -9, bloomCalls = -9; static bool bloomNow; static RenderTexture bloomKept; static CommandBuffer bloomReal, bloomIdle;
    static System.Reflection.FieldInfo bloomFormat, bloomSize;

    /// SetupBloom's command buffer: a list nobody runs in the frames that use the kept bloom.
    public static CommandBuffer BloomCmd(CommandBuffer cmd)
    {
        if (every < 0) every = Math.Max(1, Env("SO_BLOOMEVERY", 2));
        int f = Time.frameCount;
        if (f == bloomCalls && every > 1) { every = 1; Debug.Log("[soperf] two cameras with bloom: made every time"); }
        bloomNow = every == 1 || bloomKept == null || !bloomKept.IsCreated() || f - bloomCalls > 1 || f - bloomAt >= every;
        bloomCalls = f; bloomReal = cmd;
        if (bloomNow) return cmd;
        if (bloomIdle == null) bloomIdle = new CommandBuffer(); else bloomIdle.Clear();
        return bloomIdle;
    }

    /// SetupBloom's SetGlobalTexture(_Bloom_Texture, the finished bloom).
    public static void BloomTexture(CommandBuffer ignored, int name, RenderTargetIdentifier made, object pass)
    {
        if (every == 1) { bloomReal.SetGlobalTexture(name, made); return; }
        if (bloomNow)
        {
            if (bloomSize == null) { var b = System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic; bloomSize = pass.GetType().GetField("m_Descriptor", b); bloomFormat = pass.GetType().GetField("m_DefaultHDRFormat", b); }
            var d = (RenderTextureDescriptor)bloomSize.GetValue(pass); int w = d.width >> 1, h = d.height >> 1;
            if (bloomKept == null || bloomKept.width != w || bloomKept.height != h)
            {
                if (bloomKept != null) UnityEngine.Object.Destroy(bloomKept);
                bloomKept = new RenderTexture(w, h, 0, (UnityEngine.Experimental.Rendering.GraphicsFormat)bloomFormat.GetValue(pass)) { name = "SoPerf_Bloom", filterMode = FilterMode.Bilinear, wrapMode = TextureWrapMode.Clamp, useMipMap = false };
                bloomKept.Create();
                if (log != 0) Debug.Log("[soperf] bloom kept " + w + "x" + h + " " + bloomKept.graphicsFormat);
            }
            bloomReal.Blit(made, bloomKept); bloomAt = bloomCalls;
        }
        bloomReal.SetGlobalTexture(name, bloomKept);
    }

    static int hq = -1, lut = -1, lutHash, lutMade; static RenderTexture lutKept; static int[] lutVectors;
    static int told;

    public static bool BloomHQ(bool wanted) { if (hq < 0) hq = Env("SO_BLOOMHQ", 1); return wanted && hq != 0; }

    /// ColorGradingLutPass's Blit: the same stack as ScriptableRenderPass.Blit.
    public static void LutBlit(ScriptableRenderPass pass, CommandBuffer cmd, RenderTargetIdentifier from, RenderTargetIdentifier to, Material m, int p)
    {
        if (lut < 0)
        {
            lut = Env("SO_LUT", 1) != 0 && m.shader.name.EndsWith("LutBuilderLdr") ? 1 : 0;
            if (log != 0) Debug.Log("[soperf] lut " + lut + " " + m.shader.name);
            lutVectors = new int[18]; int n = 0;
            foreach (var s in new[] { "_Lut_Params", "_ColorBalance", "_ColorFilter", "_ChannelMixerRed", "_ChannelMixerGreen", "_ChannelMixerBlue", "_HueSatCon", "_Lift", "_Gamma", "_Gain",
                                      "_Shadows", "_Midtones", "_Highlights", "_ShaHiLimits", "_SplitShadows", "_SplitHighlights" }) lutVectors[n++] = Shader.PropertyToID(s);
            Array.Resize(ref lutVectors, n);
        }
        if (lut == 0) { pass.Blit(cmd, from, to, m, p); return; }
        int h = 17;
        foreach (int v in lutVectors) h = h * 31 + m.GetVector(v).GetHashCode();
        // (24/12/2026) the shader does not declare the curves' textures: Material.GetTexture answered null and logged 8 errors a frame, written to the
        // card by the main thread. The curves themselves are asked instead: a volume puts another TextureCurve in the stack, never edits one
        var cc = VolumeManager.instance.stack.GetComponent<ColorCurves>();
        if (cc != null)
        {
            h = h * 31 + Id(cc.master.value); h = h * 31 + Id(cc.red.value); h = h * 31 + Id(cc.green.value); h = h * 31 + Id(cc.blue.value);
            h = h * 31 + Id(cc.hueVsHue.value); h = h * 31 + Id(cc.hueVsSat.value); h = h * 31 + Id(cc.lumVsSat.value); h = h * 31 + Id(cc.satVsSat.value);
        }
        if (lutKept == null || !lutKept.IsCreated() || h != lutHash)
        {
            int size = (int)m.GetVector(lutVectors[0]).x;
            if (lutKept == null || lutKept.height != size)
            {
                if (lutKept != null) UnityEngine.Object.Destroy(lutKept);
                lutKept = new RenderTexture(size * size, size, 0, RenderTextureFormat.ARGB32, RenderTextureReadWrite.Linear) { name = "SoPerf_Lut", filterMode = FilterMode.Bilinear, useMipMap = false };
                lutKept.Create();
            }
            lutHash = h; lutMade++;
            cmd.Blit(Texture2D.whiteTexture, lutKept, m, p);
        }
        cmd.Blit(lutKept, to);
        if (log != 0 && frame % 600 == 0 && told != frame) { told = frame; Debug.Log("[soperf] colour table made " + lutMade + " times; " + Effects()); }
    }

    static int Id(object o) { return o == null ? 0 : System.Runtime.CompilerServices.RuntimeHelpers.GetHashCode(o); }

    static string Effects()
    {
        var s = VolumeManager.instance.stack; var b = s.GetComponent<Bloom>();
        return "bloom " + b.intensity.value + " hq " + b.highQualityFiltering.value + " threshold " + b.threshold.value + " scatter " + b.scatter.value + ", vignette " + s.GetComponent<Vignette>().intensity.value
            + ", grain " + s.GetComponent<FilmGrain>().intensity.value + ", chromatic " + s.GetComponent<ChromaticAberration>().intensity.value + ", lens " + s.GetComponent<LensDistortion>().intensity.value
            + ", lookup " + s.GetComponent<ColorLookup>().IsActive() + ", render scale " + UniversalRenderPipeline.asset.renderScale;
    }

    static int layers = -1, lightHash, lightCount = -1; static int[] lastLayer; static System.Reflection.FieldInfo litBy;

    /// The last sorting layer that can be drawn together with layer i. lights: Light2DManager.lights (List<Light2D> per blend style).
    public static int LastLayer(int i, SortingLayer[] all, object lights)
    {
        if (layers < 0) layers = Env("SO_LAYERS", 1);
        if (layers == 0) return i;
        if (i == 0 || lastLayer == null)
        {
            var l = (List<Light2D>[])lights; int h = 17, n = 0;
            foreach (var s in l) { for (int k = 0; k < s.Count; k++) { h = h * 31 + System.Runtime.CompilerServices.RuntimeHelpers.GetHashCode(s[k]); n++; } h = h * 31 + 7; }
            if (lastLayer == null || h != lightHash || n != lightCount) { lightHash = h; lightCount = n; Group(all, l); }
        }
        return lastLayer[i];
    }

    public static short LastValue(SortingLayer[] all, int last) { return last == all.Length - 1 ? short.MaxValue : (short)all[last].value; }

    static void Group(SortingLayer[] all, List<Light2D>[] lights)
    {
        if (litBy == null) litBy = typeof(Light2D).GetField("m_ApplyToSortingLayers", System.Reflection.BindingFlags.Instance | System.Reflection.BindingFlags.NonPublic);
        var r = new int[all.Length]; var apart = new bool[all.Length]; var split = new bool[all.Length];   // split[i]: layer i is not lit as i - 1 is
        foreach (var s in lights)
            foreach (var l in s)
            {
                var to = l == null ? null : litBy.GetValue(l) as int[];
                if (to == null) continue;
                bool special = l.volumeOpacity > 0f || l.shadowIntensity > 0f || l.useNormalMap, before = false;
                for (int i = 0; i < all.Length; i++)
                {
                    bool lit = Array.IndexOf(to, all[i].id) >= 0;
                    if (i > 0 && lit != before) split[i] = true;
                    if (lit && special) apart[i] = true;
                    before = lit;
                }
            }
        for (int i = all.Length - 1; i >= 0; i--) r[i] = i + 1 < all.Length && !split[i + 1] && !apart[i] && !apart[i + 1] ? r[i + 1] : i;
        lastLayer = r;
        if (log != 0) { string t = ""; for (int i = 0; i < r.Length; i = r[i] + 1) t += " " + all[i].name + (r[i] > i ? ".." + all[r[i]].name : "") + (apart[i] ? "*" : ""); Debug.Log("[soperf] " + lightCount + " lights, layers drawn together:" + t); }
    }

    static void Frame(ScriptableRenderContext ctx, Camera[] cams)
    {
        frame++;
        // the game catches up to 0.3 s of movement in the frame after a long one, which is then long too: up to 0.1 s here (below 10 fps it slows down instead)
        if (maxDt > 0f && Time.maximumDeltaTime > maxDt + 0.001f) Time.maximumDeltaTime = maxDt;
        try
        {
            if (rescan != 0 && frame >= rescan) { rescan = 0; Scan(); }
            if (mesh != 0 && !broken && all.Count > 0) Ranges(cams);
            if (props.Count > 0) Props();
            if (menus.Count > 0 && frame % 8 == 0) Menus();
        }
        catch (Exception e) { broken = true; Restore(); foreach (var m in menus) if (m.a != null) m.a.enabled = true; menus.Clear(); props.Clear(); Debug.Log("[soperf] off: " + e); }
        try
        {
            if ((actors != 0 || actGraph != 0) && frame % 60 == 30) Actors();
            if (camOff != null && frame % 60 == 15) CamOff();
            if (census != 0 && frame % 300 == 0) Census();
        }
        catch (Exception e) { census = actors = actGraph = 0; camOff = null; Debug.Log("[soperf] census/actors off: " + e); }
    }

    static void Restore() { foreach (var w in all) if (w.mesh != null) try { w.mesh.SetSubMesh(0, w.sub, Flags); } catch (Exception) { } }

    const MeshUpdateFlags Flags = MeshUpdateFlags.DontRecalculateBounds | MeshUpdateFlags.DontValidateIndices | MeshUpdateFlags.DontNotifyMeshUsers;

    static void Scan()
    {
        float t = Time.realtimeSinceStartup; int found = 0, calm = 0;
        for (int i = all.Count - 1; i >= 0; i--)   // scenes gone
        {
            var w = all[i];
            for (int k = w.users.Count - 1; k >= 0; k--) if (w.users[k] == null) { w.users.RemoveAt(k); w.at.RemoveAt(k); }
            if (w.mesh == null) { all.RemoveAt(i); }
        }
        if (mesh != 0)
            foreach (var f in Resources.FindObjectsOfTypeAll<MeshFilter>())
            {
                var m = f.sharedMesh;
                if (m == null || m.vertexCount < 3000 || !f.gameObject.scene.IsValid()) continue;
                var r = f.GetComponent<MeshRenderer>();
                if (r == null || !New(r)) continue;
                Wide w;
                if (!wide.TryGetValue(m.GetInstanceID(), out w) || w != null && w.mesh != m)
                {
                    w = m.isReadable ? Sort(m) : null;
                    wide[m.GetInstanceID()] = w;
                    if (w != null) { all.Add(w); found++; }
                    else if (log != 0) Debug.Log("[soperf] left alone: " + m.name + " readable " + m.isReadable + " vertices " + m.vertexCount);
                }
                if (w != null) { w.users.Add(r); w.at.Add(r.transform); }
            }
        if (anim != 0)
            foreach (var a in Resources.FindObjectsOfTypeAll<Animator>())
            {
                if (!a.gameObject.scene.IsValid() || !New(a)) continue;
                if (menu != 0 && a.name.StartsWith("GUILayer_"))
                    foreach (var l in a.GetComponents<MonoBehaviour>())
                    {
                        var f = l == null ? null : l.GetType().GetField("m_bIsLayerVisible");
                        if (f == null || f.FieldType != typeof(bool) || !l.GetType().Name.StartsWith("GUILayer_")) continue;
                        a.keepAnimatorControllerStateOnDisable = true; menus.Add(new Menu { a = a, layer = l, shown = f }); break;
                    }
                if ( a.cullingMode != AnimatorCullingMode.CullUpdateTransforms) continue;
                bool own; string why = Busy(a, out own);
                if (why == null && own) { var rs = a.GetComponentsInChildren<Renderer>(true); if (rs.Length == 0 || rs.Length > 4) why = rs.Length + " renderers"; else { props.Add(new Prop { a = a, rs = rs, on = true }); calm++; } }
                else if (why == null) { a.cullingMode = AnimatorCullingMode.CullCompletely; calm++; }
                else if (log != 0) Debug.Log("[soperf] animator kept: " + (a.transform.parent != null ? a.transform.parent.name + "/" : "") + a.name + ": " + why);
            }
        if (found + calm > 0 || log != 0) Debug.Log("[soperf] " + found + " wide meshes (" + all.Count + " in all), " + calm + " scenery animators, " + ((Time.realtimeSinceStartup - t) * 1000f).ToString("0") + " ms");
    }

    sealed class Prop { public Animator a; public Renderer[] rs; public bool on; }
    static float maxDt;
    static readonly List<Prop> props = new List<Prop>(); static int propCull = 1;

    /// Scenery moved by a SimpleAnimation (its own playable graph): the graph rests while nothing of it is seen, and goes on from there.
    static void Props()
    {
        for (int i = props.Count - 1 - frame % 4; i >= 0; i -= 4)
        {
            var p = props[i];
            if (p.a == null) { props[i] = props[props.Count - 1]; props.RemoveAt(props.Count - 1); continue; }
            bool see = false;
            foreach (var r in p.rs) if (r != null && r.isVisible) { see = true; break; }
            if (see == p.on) continue;
            if (!p.a.isActiveAndEnabled) continue;
            var g = p.a.playableGraph;
            if (!g.IsValid()) continue;
            if (see) g.Play(); else g.Stop();
            // (24/12/2026) its graph at rest, the Animator still cost its share of every update (145 of them); culled whole nothing is lost. SimpleAnimation may set its own mode again: asked each time
            if (!see && propCull != 0 && p.a.cullingMode == AnimatorCullingMode.CullUpdateTransforms) p.a.cullingMode = AnimatorCullingMode.CullCompletely;
            p.on = see;
        }
    }

    /// Why an Animator may matter to the game, or null: a script on it or under it, a state machine or an entity just above it, clips with
    /// events, root motion in a clip. own: driven by a SimpleAnimation.
    static string Busy(Animator a, out bool own)
    {
        own = false; MonoBehaviour simple = null; string quiet = null;
        foreach (var s in a.GetComponentsInChildren<MonoBehaviour>(true))
        {
            if (s == null) continue;
            string n = s.GetType().Name;
            if (n == "SimpleAnimation" && s.gameObject == a.gameObject) { own = true; simple = s; }
            else if ((n == "AnimationCustomEvents" || n == "PlayMakerAnimation" || n == "PropDamageHandler") && s.gameObject == a.gameObject) quiet = n;   // matter only if a clip ends or has an event
            else return "script " + n;
        }
        int up = 0;
        for (var p = a.transform.parent; p != null && up < 3; p = p.parent, up++)
            foreach (var s in p.GetComponents<MonoBehaviour>())
            {
                if (s == null) continue;
                string n = s.GetType().Name;
                if (n == "PlayMakerFSM" || n == "SimpleAnimation" || n == "NPC" || n.StartsWith("Entity") || n.EndsWith("Controller") || n.EndsWith("Handler")) return "under " + n;
            }
        if (own) return quiet == null || Endless(simple) ? null : "script " + quiet + ", clips that end or have events";
        var c = a.runtimeAnimatorController;
        if (c == null) return "no controller";
        foreach (var k in c.animationClips)
            if (k != null && (k.events.Length > 0 || a.applyRootMotion && (k.hasRootCurves || k.hasMotionCurves || k.hasGenericRootTransform))) return k.events.Length > 0 ? "events" : "root motion";
        return null;
    }

    static System.Reflection.FieldInfo states, clip;

    /// A SimpleAnimation whose clips all loop and carry no event.
    static bool Endless(MonoBehaviour s)
    {
        if (states == null) { states = s.GetType().GetField("m_States"); clip = states.FieldType.GetElementType().GetField("clip"); }
        var l = states.GetValue(s) as Array; int n = 0;
        if (l == null) return false;
        foreach (var e in l)
        {
            var k = e == null ? null : clip.GetValue(e) as AnimationClip;
            if (k == null) continue;
            if (!k.isLooping || k.events.Length > 0) return false;
            n++;
        }
        return n > 0;
    }

    static Wide Sort(Mesh m)
    {
        if (m.subMeshCount != 1 || m.GetTopology(0) != MeshTopology.Quads) return null;
        var v = new List<Vector3>(); m.GetVertices(v);
        var ix = m.GetIndices(0); int q = ix.Length / 4;
        var key = new float[q]; var order = new int[q]; float width = 0f;
        for (int i = 0; i < q; i++)
        {
            float a = v[ix[4 * i]].x, b = a;
            for (int k = 1; k < 4; k++) { float x = v[ix[4 * i + k]].x; if (x < a) a = x; if (x > b) b = x; }
            key[i] = a; order[i] = i; if (b - a > width) width = b - a;
        }
        Array.Sort(key, order);
        var to = new int[q * 6];   // triangles: OpenGL ES has no quads, and Unity does not scale a quad range's start
        for (int i = 0; i < q; i++) { int s = order[i] * 4, d = i * 6; to[d] = ix[s]; to[d + 1] = ix[s + 1]; to[d + 2] = ix[s + 2]; to[d + 3] = ix[s]; to[d + 4] = ix[s + 2]; to[d + 5] = ix[s + 3]; }
        var w = new Wide { mesh = m, quads = q, width = width, min = new float[q / Step + 2] };
        for (int i = 0; i < w.min.Length; i++) w.min[i] = i * Step < q ? key[i * Step] : key[q - 1];
        m.SetIndices(to, MeshTopology.Triangles, 0, false, 0);
        w.sub = m.GetSubMesh(0);
        m.UploadMeshData(mesh == 1);
        w.from = 0; w.to = q;
        return w;
    }

    static float[] cx0 = new float[8], cx1 = new float[8], cy0 = new float[8], cy1 = new float[8]; static int[] mask = new int[8];
    static int changes; static long drawn, total;

    static void Ranges(Camera[] cams)
    {
        int n = 0; bool odd = false;
        for (int i = 0; i < cams.Length && n < 8; i++)
        {
            var c = cams[i];
            if (c == null) continue;
            if (!c.orthographic || cams.Length > 8) { odd = true; break; }
            Vector3 p = c.transform.position; float h = c.orthographicSize, x = h * c.aspect;
            cx0[n] = p.x - x - 1f; cx1[n] = p.x + x + 1f; cy0[n] = p.y - h - 1f; cy1[n] = p.y + h + 1f; mask[n] = c.cullingMask; n++;
        }
        for (int i = 0; i < all.Count; i++)
        {
            var w = all[i]; int a = int.MaxValue, b = 0;
            if (odd) { a = 0; b = w.quads; }
            else for (int u = 0; u < w.users.Count; u++)
            {
                var r = w.users[u];
                if (r == null || !r.enabled) continue;
                var go = r.gameObject;
                if (!go.activeInHierarchy) continue;
                int bit = 1 << go.layer; bool have = false; Matrix4x4 l = default(Matrix4x4);
                for (int c = 0; c < n; c++)
                {
                    if ((mask[c] & bit) == 0) continue;
                    if (!have) { l = w.at[u].worldToLocalMatrix; have = true; }
                    if (l.m02 != 0f) { a = 0; b = w.quads; break; }   // turned out of the plane
                    float x0 = l.m00 * (l.m00 < 0f ? cx1[c] : cx0[c]) + l.m01 * (l.m01 < 0f ? cy1[c] : cy0[c]) + l.m03;
                    float x1 = l.m00 * (l.m00 < 0f ? cx0[c] : cx1[c]) + l.m01 * (l.m01 < 0f ? cy0[c] : cy1[c]) + l.m03;
                    int f = First(w, x0 - w.width), t = Last(w, x1);
                    if (f < a) a = f; if (t > b) b = t;
                }
            }
            if (b <= a) continue;   // nobody looks: whatever it holds is culled
            if (log != 0) { drawn += b - a; total += w.quads; }
            if (a == w.from && b == w.to) continue;
            var d = w.sub; d.indexStart = w.sub.indexStart + a * 6; d.indexCount = (b - a) * 6;
            w.mesh.SetSubMesh(0, d, Flags);
            if (changes++ == 0 && w.mesh.GetSubMesh(0).indexCount != d.indexCount) throw new Exception("SetSubMesh was ignored");
            w.from = a; w.to = b;
        }
        if (log != 0 && frame % 300 == 0) { Debug.Log("[soperf] quads drawn " + drawn / 300 + " of " + total / 300 + " a frame, " + changes + " range changes"); drawn = total = 0; }
    }

    /// The first quad that may reach x, by table entry.
    static int First(Wide w, float x)
    {
        int lo = 0, hi = w.min.Length - 1;   // last entry whose minimum is below x
        while (lo < hi) { int m = (lo + hi + 1) >> 1; if (w.min[m] < x) lo = m; else hi = m - 1; }
        return Math.Min(lo * Step, w.quads);
    }

    static int Last(Wide w, float x)
    {
        int lo = 0, hi = w.min.Length - 1;   // first entry whose minimum is beyond x
        if (w.min[hi] <= x) return w.quads;
        while (lo < hi) { int m = (lo + hi) >> 1; if (w.min[m] > x) hi = m; else lo = m + 1; }
        return Math.Min(lo * Step, w.quads);
    }
}
