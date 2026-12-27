// Souldiers port (doster00): the maps' fog of war with one shared scratch texture instead of two full-size
// ARGB32 textures per map kept for the whole game (71 MB on the GPU and 71 MB in the CPU's memory).
// The checkpoint of each map is kept run-length coded; every pixel written back is the one that was read.
using System;
using System.Collections.Generic;
using Unity.Collections;
using Unity.Collections.LowLevel.Unsafe;
using UnityEngine;

public static class SoMaps
{
    static readonly Dictionary<int, uint[]> saved = new Dictionary<int, uint[]>();   // render texture -> (count, pixel) pairs
    static Texture2D scratch;
    static uint[] work = new uint[4096];

    /// The scratch texture, at the map's size (kept between Scratch and Free, whatever LoadImage made of it).
    public static Texture2D Scratch(RenderTexture rt)
    {
        if (scratch == null) scratch = new Texture2D(rt.width, rt.height, TextureFormat.ARGB32, false);
        return scratch;
    }

    public static void Free()
    {
        if (scratch != null) UnityEngine.Object.DestroyImmediate(scratch);
        scratch = null;
    }

    /// toTexture2D without the upload: only the CPU's copy is used afterwards.
    public static void Read(RenderTexture rt, Texture2D to)
    {
        RenderTexture.active = rt;
        to.ReadPixels(new Rect(0f, 0f, rt.width, rt.height), 0, 0);
    }

    public static void ClearSaved(RenderTexture rt) { saved.Remove(rt.GetInstanceID()); }

    public static unsafe void Save(RenderTexture rt)
    {
        Free();
        Texture2D t = Scratch(rt);
        Read(rt, t);
        NativeArray<byte> raw = t.GetRawTextureData<byte>();
        uint* p = (uint*)NativeArrayUnsafeUtility.GetUnsafeReadOnlyPtr(raw);
        uint* end = p + raw.Length / 4;
        int n = 0;
        while (p < end)
        {
            uint v = *p; uint* q = p + 1;
            while (q < end && *q == v) q++;
            if (n + 2 > work.Length) Array.Resize(ref work, work.Length * 2);
            work[n++] = (uint)(q - p); work[n++] = v;
            p = q;
        }
        uint[] r = new uint[n];
        Array.Copy(work, r, n);
        if (work.Length > 65536) work = new uint[4096];
        saved[rt.GetInstanceID()] = r;
        Free();
    }

    /// The saved checkpoint in the scratch texture (zeros when there is none, as a cleared one).
    public static unsafe Texture2D Load(RenderTexture rt)
    {
        Free();
        Texture2D t = Scratch(rt);
        NativeArray<byte> raw = t.GetRawTextureData<byte>();
        uint* p = (uint*)NativeArrayUnsafeUtility.GetUnsafePtr(raw);
        uint* end = p + raw.Length / 4;
        uint[] r;
        if (saved.TryGetValue(rt.GetInstanceID(), out r))
            for (int i = 0; i + 1 < r.Length; i += 2)
                for (uint c = r[i], v = r[i + 1]; c > 0 && p < end; c--) *p++ = v;
        while (p < end) *p++ = 0;
        t.Apply(false);
        return t;
    }
}
