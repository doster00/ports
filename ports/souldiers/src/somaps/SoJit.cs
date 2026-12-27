// Souldiers port (doster00), 24/12/2026: ua_host compiles ahead the methods the game has needed before (data/jitwarm.txt), except those that touch a
// class whose static constructor has not run: these waited for the class's first use, which is the very frame that then compiled them (first blow of
// a session: 160 ms of compiling in a 260 ms frame). SoCctors lists the game's classes whose static constructor only makes values for its own fields
// (IL checked by scripts/cctors): run here, before the first scene is up, nothing of the game can tell, and the methods no longer wait.
//  SO_JIT 1 (default); 0: off
using System;
using System.Collections.Generic;
using System.Reflection;
using System.Runtime.CompilerServices;
using UnityEngine;

public static class SoJit
{
    static bool done;
    public static void Start()
    {
        if (done || Environment.GetEnvironmentVariable("SO_JIT") == "0") return;
        done = true;
        float t0 = Time.realtimeSinceStartup; int n = 0, missing = 0;
        var asm = new Dictionary<string, Assembly>();
        foreach (var a in AppDomain.CurrentDomain.GetAssemblies()) asm[a.GetName().Name] = a;
        foreach (var l in SoCctors.List)
        {
            int s = l.IndexOf(' '); Assembly a; Type t = null;
            if (asm.TryGetValue(l.Substring(0, s), out a)) t = a.GetType(l.Substring(s + 1), false);
            if (t == null) { missing++; continue; }
            try { RuntimeHelpers.RunClassConstructor(t.TypeHandle); n++; } catch (Exception e) { Debug.Log("[sojit] " + l + ": " + e.Message); }
        }
        Debug.Log("[sojit] " + n + " static constructors run ahead, " + missing + " not found, " + ((Time.realtimeSinceStartup - t0) * 1000).ToString("0") + " ms");
    }
}
