using System; using System.IO; using UnityEngine;
public class SlainFix : MonoBehaviour { static bool made; float t0=-1f; bool done;
 public static void Init(){ if(made) return; made=true; var g=new GameObject("Ctl"); DontDestroyOnLoad(g); g.AddComponent<SlainFix>(); }
 void Update(){ if(done||Application.loadedLevel<5) return; if(t0<0) t0=Time.realtimeSinceStartup; if(Time.realtimeSinceStartup-t0>8f){ done=true; File.AppendAllText("/tmp/slfix.txt","== controle: Petra\n"); Application.LoadLevel(12); } } }
