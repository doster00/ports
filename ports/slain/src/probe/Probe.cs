using System; using System.IO; using System.Collections; using UnityEngine; using System.Text;
public class SlainProbe : MonoBehaviour {
  static bool made;
  public static void Init(){ if(made) return; made=true; var g=new GameObject("SlainProbe"); DontDestroyOnLoad(g); g.AddComponent<SlainProbe>(); }
  int fx; void FixedUpdate(){ fx++; }
  static void Log(string s){ File.AppendAllText("/tmp/slain-probe.txt", s+"\n"); }
  IEnumerator M(string n){ yield return new WaitForSeconds(0.6f); float t=Time.realtimeSinceStartup, g=Time.time; int f=Time.frameCount; fx=0; while(Time.realtimeSinceStartup-t<3f) yield return null;
    float d=Time.realtimeSinceStartup-t; int k=Time.frameCount-f; Log(string.Format("{0,-34} fps {1,5:0.0} quadro {2,6:0.0} ms  passos/q {3:0.0}  vel {4:0.00}", n, k/d, d*1000/k, (float)fx/k, (Time.time-g)/d)); }
  static T[] F<T>() where T:UnityEngine.Object { return FindObjectsOfType<T>(); }
  static void On(Behaviour[] a, bool b){ foreach(var x in a) if(x) x.enabled=b; }
  void Start(){ StartCoroutine(Run()); }
  IEnumerator Run(){
    while(!File.Exists("/tmp/slain-probe.go")) yield return new WaitForSeconds(0.5f);
    File.Delete("/tmp/slain-probe.go");
    var an=F<Animator>(); var ps=F<ParticleSystem>(); var li=F<Light>(); var ec=F<EnemyControl>(); var sp=F<SpriteParallaxer>(); var ea=F<EnemyAnimation>(); var sr=F<SpriteRenderer>(); var rb=F<Rigidbody2D>(); var mb=F<MonoBehaviour>();
    int vis=0; foreach(var s in sr) if(s.isVisible) vis++;
    Log(string.Format("cena {0} anim {1} part {2} luz {3} inim {4} sprites {5} visiveis {6} rb {7} mono {8} fixed {9}",Application.loadedLevel,an.Length,ps.Length,li.Length,ec.Length,sr.Length,vis,rb.Length,mb.Length,Time.fixedDeltaTime));
    var um=new AnimatorUpdateMode[an.Length]; for(int i=0;i<an.Length;i++) um[i]=an[i].updateMode;
    yield return StartCoroutine(M("base"));
    foreach(var a in an) a.updateMode=AnimatorUpdateMode.Normal; yield return StartCoroutine(M("anim 1x por quadro"));
    foreach(var a in an) a.cullingMode=AnimatorCullingMode.CullUpdateTransforms; yield return StartCoroutine(M(" + culling 1"));
    foreach(var a in an) a.cullingMode=AnimatorCullingMode.CullCompletely; yield return StartCoroutine(M(" + culling 2"));
    On(ec,false); yield return StartCoroutine(M(" + sem EnemyControl")); 
    foreach(var r in rb) if(r) r.simulated=false; yield return StartCoroutine(M(" + sem rigidbody")); 
    foreach(var p in ps) if(p) p.gameObject.SetActive(false); yield return StartCoroutine(M(" + sem particulas"));
    On(li,false); yield return StartCoroutine(M(" + sem luzes"));
    On(an,false); yield return StartCoroutine(M(" + sem animators"));
    foreach(var m in mb) if(m && m!=this && !(m is UnityEngine.EventSystems.UIBehaviour)) m.enabled=false; yield return StartCoroutine(M(" + sem scripts"));
    foreach(var c in F<Canvas>()) c.enabled=false; yield return StartCoroutine(M(" + sem UI"));
    foreach(var s in sr) if(s) s.enabled=false; yield return StartCoroutine(M(" + sem sprites"));
    Log("fim");
  }
}
