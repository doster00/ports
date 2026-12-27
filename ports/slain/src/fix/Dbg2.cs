using System; using System.IO; using System.Collections; using System.Text;
using System.Collections.Generic; using UnityEngine;
public class SlainFix : MonoBehaviour {
  const float MX=6f, MY=5f;          // margem alem do centro da camera (meia tela = 2,5 x 1,9)
  const int SLICES=8;
  class Item { public Transform t; public float r; public Behaviour anim; public Rigidbody2D rb; public ParticleSystem ps; public bool off; }
  static bool made; List<Item> items=new List<Item>(); int slice; float nextScan; Transform cam; string log; float lt; int lf; int lx; int nOff;
  Dictionary<int,bool> seen=new Dictionary<int,bool>();
  public static void Init(){
    if(made||Environment.GetEnvironmentVariable("SLAIN_FIX")=="0") return; made=true;
    var g=new GameObject("SlainFix"); DontDestroyOnLoad(g); g.AddComponent<SlainFix>(); SlainProbe.Init();
  }
  void Awake(){
    // passo original 0,01 s (100/s, ate 15 por quadro). 1/60: queda maxima 4,5 u/s x 1/60 = 0,075, o alcance do raio de chao do jogo.
    Time.fixedDeltaTime=1f/60f; Time.maximumDeltaTime=0.1f; log=Environment.GetEnvironmentVariable("SLAIN_FIX_LOG");
  }
  void Start(){ Scan(); }
  void OnLevelWasLoaded(int n){ items.Clear(); seen.Clear(); cam=null; Scan(); }
  static float Radius(Transform t){ float r=0; var p=t.position; foreach(var s in t.GetComponentsInChildren<Renderer>()){ if(s is ParticleSystemRenderer) continue; var b=s.bounds;
      r=Mathf.Max(r,Mathf.Max(Mathf.Abs(b.center.x-p.x)+b.extents.x,Mathf.Abs(b.center.y-p.y)+b.extents.y)); } return Mathf.Min(r,60f); }
  void Animators(){
    foreach(var a in FindObjectsOfType<Animator>()){
      int id=a.GetInstanceID(); if(seen.ContainsKey(id)) continue; seen[id]=true;
      if(a.updateMode==AnimatorUpdateMode.AnimatePhysics) a.updateMode=AnimatorUpdateMode.Normal;   // 1x por quadro, nao por passo
      bool scenery=a.GetComponent<VaryAnimationSpeed>()!=null, enemy=a.GetComponent<EnemyAnimation>()!=null;
      if(a.cullingMode==AnimatorCullingMode.AlwaysAnimate) a.cullingMode=scenery?AnimatorCullingMode.CullCompletely:AnimatorCullingMode.CullUpdateTransforms;
      if((scenery||enemy)&&a.enabled) items.Add(new Item{t=a.transform,r=Radius(a.transform),anim=a});
    }
  }
  void Scan(){
    nextScan=Time.realtimeSinceStartup+4f; if(Application.loadedLevel<5) { Animators(); items.Clear(); return; }   // so fases
    Animators();
    foreach(var b in FindObjectsOfType<Rigidbody2D>()) if(b.isKinematic&&b.simulated&&b.GetComponent<Player>()==null&&b.GetComponentInParent<Player>()==null&&b.GetComponent<MovingPlatform>()==null)
      items.Add(new Item{t=b.transform,r=Radius(b.transform),rb=b});
    foreach(var p in FindObjectsOfType<ParticleSystem>()) if(p.loop){ var rr=p.GetComponent<Renderer>(); float r=1f; if(rr!=null&&rr.bounds.size.x<200f){ var bd=rr.bounds; var q=p.transform.position; if(bd.size.x>0) r=Mathf.Max(Mathf.Abs(bd.center.x-q.x)+bd.extents.x,Mathf.Abs(bd.center.y-q.y)+bd.extents.y); }
      items.Add(new Item{t=p.transform,r=Mathf.Clamp(r,1f,60f)+2f,ps=p}); }
  }
  void Set(Item i,bool off){
    if(i.off==off) return;
    if(i.anim!=null){ if(off&&!i.anim.enabled) return; i.anim.enabled=!off; }
    else if(i.rb!=null){ if(off&&!i.rb.simulated) return; i.rb.simulated=!off; }
    else if(i.ps!=null){ if(off){ if(!i.ps.isPlaying) return; i.ps.Pause(false); } else if(i.ps.isPaused) i.ps.Play(false); }
    i.off=off; nOff+=off?1:-1;
  }
  void Update(){
    Stage.FrameCounter=Mathf.Clamp(Time.unscaledDeltaTime,0.01667f,0.1f);   // era fixo em 1/60: fades e menus lentos abaixo de 60 fps
    if(cam==null){ if(Camera.main==null) return; cam=Camera.main.transform; }
    var c=cam.position; int n=items.Count; slice=(slice+1)%SLICES;
    for(int k=slice;k<n;k+=SLICES){ var i=items[k]; if(i.t==null) continue; var p=i.t.position;
      float dx=Mathf.Abs(p.x-c.x)-i.r, dy=Mathf.Abs(p.y-c.y)-i.r; Set(i, dx>MX||dy>MY); }
    if(Time.realtimeSinceStartup>nextScan){ nextScan=Time.realtimeSinceStartup+4f; Animators(); }
    if(log!=null){ lf++; float t=Time.realtimeSinceStartup; if(t-lt>5f){ if(lt>0) File.AppendAllText(log,string.Format("cena {0} fps {1:0.0} quadro {2:0.0} ms itens {3} suspensos {4} x {5:0.0}\n",Application.loadedLevel,lf/(t-lt),(t-lt)*1000/lf,n,nOff,c.x)); lt=t; lf=0; } }
  }
}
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
    yield return StartCoroutine(M("base (com fix)"));
    string[] nomes={"EnemyControl","EnemyAnimation","EventScript","MovingPlatform","GlowControl","DestructibleObject","SpriteParallaxer","InputManager","SoundPlayer","PlayerHUD","MoodManager","LakeHorror","DarkSoul"};
    foreach(var nm in nomes){ int q=0; foreach(var m in mb) if(m && m.GetType().Name==nm && m.enabled){ m.enabled=false; q++; } if(q>0) yield return StartCoroutine(M(" - "+nm+" "+q)); }
    int at=0; foreach(var x in an) if(x&&x.enabled&&x.GetComponent<EnemyAnimation>()==null&&x.GetComponent<PlayerAnimation>()==null&&x.GetComponentInParent<Canvas>()==null){ x.enabled=false; at++; } yield return StartCoroutine(M(" - animators soltos "+at));
    at=0; foreach(var x in rb) if(x&&x.simulated){ x.simulated=false; at++; } yield return StartCoroutine(M(" - rigidbody restantes "+at));
    at=0; foreach(var p in ps) if(p&&p.isPlaying&&!p.loop){ p.Stop(); at++; } yield return StartCoroutine(M(" - part. nao loop "+at));
    at=0; foreach(var p in ps) if(p&&p.isPlaying){ p.Pause(false); at++; } yield return StartCoroutine(M(" - part. perto (pausa) "+at));
    at=0; foreach(var p in ps) if(p){ p.gameObject.SetActive(false); at++; } yield return StartCoroutine(M(" - part. (desativa) "+at));
    On(li,false); yield return StartCoroutine(M(" - luzes"));
    at=0; foreach(var x in F<AudioSource>()) if(x.isPlaying){ Log("   som "+(x.clip?x.clip.name:"?")+" loop "+x.loop+" vol "+x.volume); x.Stop(); at++; } yield return StartCoroutine(M(" - sons "+at));
    at=0; foreach(var x in F<Collider2D>()) { x.enabled=false; at++; } yield return StartCoroutine(M(" - colisores "+at));
    foreach(var s in sr) if(s) s.enabled=false; yield return StartCoroutine(M(" - sprites"));
    Log("fim");
  }
}
