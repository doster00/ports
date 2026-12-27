// Souldiers port (doster00), 24/12/2026: what the game loads the first time it shows it, in the middle of play, loaded behind the loading screen.
// ParticleManager.GetParticlePrefab and GUIManager.LoadLayer call LoadAssetAsync(...).WaitForCompletion(): the main thread stands until the bundle is
// read, and until every scene being streamed in at that moment has finished too. Which effects and layers a player meets is remembered in
// so_seen.txt (persistent data) and these are loaded, one at a time and never waited for, from ParticleManager.Init on (the loading screen).
//  SO_FX 1 (default); 0: off
using System;
using System.Collections;
using System.Collections.Generic;
using System.IO;
using System.Threading;
using UnityEngine;
using UnityEngine.AddressableAssets;
using UnityEngine.ResourceManagement.AsyncOperations;

public static class SoFx
{
    // what every game meets in its first minutes (names of the game's enum), before there is a history
    static readonly string[] seed = { "dust_jump", "dust_jumpland", "dust_run", "dust_roll", "dust_brake", "sword_hit", "monster_death", "item_shine", "collectitem_fx",
        "lifeitemrecover_fx", "lifeitemrecover_trail_fx", "taunt_shine", "attack_air_strong_fx", "attack_air_strong_charge_fx", "emotion_thinking_fx", "emotion_question_fx", "emotion_atenttion_fx",
        "intro_portal_fx", "cave_particle_branch_agitate", "cave_particle_branch_break",
        // 25/12/2026: met in the first cave and the first fights of a real session, each one a 0.03-0.17 s wait plus its first instance
        "slime_trail", "slime_attackfx", "skillupitem_fx", "skillupitem_trail_fx", "dust_fall_land", "shield_block", "openchest", "hit_effect", "getitem", "item_potion",
        "cerbatana_trail", "cerbatana_fail", "dust_ladder", "dust_rope", "cave_dropwater", "cave_ceildust", "cave_particle_grassdestroy", "cave_particle_grasspass" };
    // layers that come and go in play and are unloaded each time (one more Addressables reference is no way: the AssetReference then counts as loaded
    // and answers null to the game's next load)
    static readonly HashSet<string> keep = new HashSet<string> { "GUILayer_HUD", "GUILayer_Dialog", "GUILayer_Cutscene", "GUILayer_ItemNotifier", "GUILayer_PickedItem", "GUILayer_CustomTutorial" };
    const int Most = 64;
    static int on = -1, log; static string file; static readonly List<string> seen = new List<string>(); static readonly HashSet<string> known = new HashSet<string>();
    static bool running;

    static bool On()
    {
        if (on >= 0) return on == 1;
        on = Environment.GetEnvironmentVariable("SO_FX") == "0" ? 0 : 1; log = Environment.GetEnvironmentVariable("SO_LOG") == "1" ? 1 : 0;
        if (on == 0) return false;
        try
        {
            file = Path.Combine(Application.persistentDataPath, "so_seen.txt");
            if (File.Exists(file)) foreach (var l in File.ReadAllLines(file)) if (l.Length > 0 && known.Add(l)) seen.Add(l);
        }
        catch (Exception e) { Debug.Log("[sofx] no history: " + e.Message); }
        return true;
    }

    static void Remember(string n)
    {
        if (!known.Add(n)) return;
        seen.Add(n); string f = file;
        if (f != null) ThreadPool.QueueUserWorkItem(_ => { lock (known) try { File.AppendAllText(f, n + "\n"); } catch (Exception) { } });   // (never the card on the main thread)
    }

    /// GetParticlePrefab's first line.
    public static void Particle(ParticleManager pm, EnumParticles t) { if (pm.m_vLoadedPrefabs[(int)t] == null && On()) Remember(t.ToString()); }

    /// GUIManager.LoadLayer's first line.
    public static void Layer(GUIManager g, EnumGUILayers l)
    {
        if (!On()) return;
        string n = l.ToString();
        if (!keep.Contains(n)) return;
        if (!g.m_vPreloadedLayers.Contains(l)) g.m_vPreloadedLayers.Add(l);   // the game's own list of layers whose resources are never unloaded
    }


    /// ParticleManager.Init's last line.
    public static void Start(ParticleManager pm, ParticleManagerPrefabs all) { if (On() && !running && all != null) { running = true; pm.StartCoroutine(Run(pm, all)); } }

    static IEnumerator Run(ParticleManager pm, ParticleManagerPrefabs all)
    {
        float t0 = Time.realtimeSinceStartup; int n = 0; var pool = pm.GetComponentInChildren<ParticlePool>();
        var names = new List<string>(seed);
        for (int i = seen.Count - 1; i >= 0; i--) if (!names.Contains(seen[i])) names.Add(seen[i]);   // the latest met first
        if (names.Count > Most) names.RemoveRange(Most, names.Count - Most);
        foreach (var s in names)
        {
            EnumParticles p;
            if (!Enum.TryParse(s, out p) || (int)p <= 0 || (int)p >= all.m_vParticlesList.Length || pm.m_vLoadedPrefabs[(int)p] != null) continue;
            var h = Addressables.LoadAssetAsync<GameObject>(all.m_vParticlesList[(int)p].m_cParticlePrefabRef.RuntimeKey);   // (a handle of its own: the AssetReference stays free for the game)
            while (!h.IsDone) yield return null;
            if (h.Status != AsyncOperationStatus.Succeeded || h.Result == null) continue;
            if (pm.m_vLoadedPrefabs[(int)p] == null) pm.m_vLoadedPrefabs[(int)p] = h.Result;
            List<ParticleManager.ParticleInstance> list;
            if (pool != null && pool.m_vPool.TryGetValue(p, out list) && list.Count == 0)   // the first instance, as CreateParticleInstance makes it (its constructor puts it to sleep)
            {
                list.Add(new ParticleManager.ParticleInstance(p, UnityEngine.Object.Instantiate(h.Result, pool.transform)));
                pool.m_iCurrentPooledParticles++; pool.m_iMaxPParticles++;
            }
            n++;
            yield return null;
        }
        running = false;
        if (Environment.GetEnvironmentVariable("SO_SHWARM") == "1")   // every variant the loaded shaders keep, compiled (or read from Unity's program cache) here and not at its first draw
        {
            float t1 = Time.realtimeSinceStartup; Shader.WarmupAllShaders();
            Debug.Log("[sofx] shaders warmed up in " + (Time.realtimeSinceStartup - t1).ToString("0.0") + " s (" + Resources.FindObjectsOfTypeAll<Shader>().Length + " shaders)");
        }
        Debug.Log("[sofx] " + n + " effects ready in " + (Time.realtimeSinceStartup - t0).ToString("0.0") + " s");
    }
}
