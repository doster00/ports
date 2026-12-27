// SlainFix: alivio de CPU para portateis (box64). Suspende o que esta longe da camera e retoma antes de aparecer.
// Medido no R36S (sonda src/probe): o jogo simula a fase inteira (378 animators, 158 particulas, 75 rigidbodies) o tempo todo.
// Desliga com SLAIN_FIX=0. SLAIN_FIX_LOG=arquivo grava fps a cada 5 s.
using System; using System.IO; using System.Collections.Generic; using System.Reflection; using UnityEngine;
public class SlainFix : MonoBehaviour {
  const float MX=6f, MY=5f;          // margem alem do centro da camera (meia tela = 2,5 x 1,9)
  const int SLICES=8;
  class Item { public Transform t; public float r; public Behaviour anim; public Rigidbody2D rb; public ParticleSystem ps; public MovingPlatform mp; public float t0; public bool off; }
  static bool made; List<Item> items=new List<Item>(); int slice; float nextScan; Transform cam; string log; float lt; int lf; int nOff;
  Dictionary<int,bool> seen=new Dictionary<int,bool>();
  public static void Init(){
    if(made||Environment.GetEnvironmentVariable("SLAIN_FIX")=="0") return; made=true;
    var g=new GameObject("SlainFix"); DontDestroyOnLoad(g); g.AddComponent<SlainFix>();
  }
  void Awake(){
    // passo original 0,01 s (100/s, ate 15 por quadro). 1/60: queda maxima 4,5 u/s x 1/60 = 0,075, o alcance do raio de chao do jogo.
    Time.fixedDeltaTime=1f/60f; Time.maximumDeltaTime=0.1f; log=Environment.GetEnvironmentVariable("SLAIN_FIX_LOG");
  }
  void Start(){ Scan(); }
  void OnLevelWasLoaded(int n){ items.Clear(); seen.Clear(); cam=null; nOff=0; Scan(); }
  static float Radius(Transform t){ float r=0; var p=t.position; foreach(var s in t.GetComponentsInChildren<Renderer>()){ if(s is ParticleSystemRenderer) continue; var b=s.bounds;
      r=Mathf.Max(r,Mathf.Max(Mathf.Abs(b.center.x-p.x)+b.extents.x,Mathf.Abs(b.center.y-p.y)+b.extents.y)); } return Mathf.Min(r,60f); }
  void Animators(){
    foreach(var a in FindObjectsOfType<Animator>()){
      int id=a.GetInstanceID(); if(seen.ContainsKey(id)) continue; seen[id]=true;
      if(a.updateMode==AnimatorUpdateMode.AnimatePhysics) a.updateMode=AnimatorUpdateMode.Normal;   // 1x por quadro, nao por passo
      // cenario: velocidade variada, ou so Transform+SpriteRenderer+Animator sem filhos (rosas, plantas, velas); armadilhas tem filhos
      bool scenery=a.GetComponent<VaryAnimationSpeed>()!=null||(a.transform.childCount==0&&a.GetComponent<SpriteRenderer>()!=null&&a.GetComponents<Component>().Length==3), enemy=a.GetComponent<EnemyAnimation>()!=null;
      if(a.cullingMode==AnimatorCullingMode.AlwaysAnimate) a.cullingMode=scenery?AnimatorCullingMode.CullCompletely:AnimatorCullingMode.CullUpdateTransforms;
      if((scenery||enemy)&&a.enabled) items.Add(new Item{t=a.transform,r=Radius(a.transform),anim=a});
    }
  }
  // chuva, neve e folhas: 2.000 a 9.400 particulas minusculas na tela, ~6 us cada no R36S (25 a 30 ms por quadro). Densidade
  // reduzida so nos sistemas em loop, pequenos e com mais de 300; nevoa, sangue e golpes ficam como sao. SLAIN_PARTICLES=1: original.
  static bool fullPs=Environment.GetEnvironmentVariable("SLAIN_PARTICLES")=="1";
  static void Thin(ParticleSystem p){
    if(fullPs||!p.loop||p.startSize>=0.3f) return; float life=Mathf.Max(0.01f,p.startLifetime), full=Mathf.Min(p.maxParticles,p.emissionRate*life);
    if(full<=300f) return; int t=(int)Mathf.Clamp(full*0.35f,300f,900f);
    p.emissionRate=t/life; int n=p.particleCount;
    if(n>t){ var a=new ParticleSystem.Particle[n]; n=p.GetParticles(a); for(int k=0;k<t;k++) a[k]=a[(int)((long)k*n/t)]; p.SetParticles(a,t); }
    p.maxParticles=t;
  }
  void Scan(){
    nextScan=Time.realtimeSinceStartup+4f; if(Application.loadedLevel<5) { Animators(); items.Clear(); return; }   // so fases
    Animators();
    foreach(var b in FindObjectsOfType<Rigidbody2D>()) if(b.isKinematic&&b.simulated&&b.GetComponent<Player>()==null&&b.GetComponentInParent<Player>()==null&&b.GetComponent<MovingPlatform>()==null)
      items.Add(new Item{t=b.transform,r=Radius(b.transform),rb=b});
    foreach(var m in FindObjectsOfType<MovingPlatform>()) if(m.enabled) items.Add(new Item{t=m.transform,r=Radius(m.transform)+2f*Mathf.Abs((float)fRad.GetValue(m)),mp=m});
    foreach(var p in FindObjectsOfType<ParticleSystem>()) if(p.loop){ Thin(p); var rr=p.GetComponent<Renderer>(); float r=1f; if(rr!=null&&rr.bounds.size.x<200f){ var bd=rr.bounds; var q=p.transform.position; if(bd.size.x>0) r=Mathf.Max(Mathf.Abs(bd.center.x-q.x)+bd.extents.x,Mathf.Abs(bd.center.y-q.y)+bd.extents.y); }
      items.Add(new Item{t=p.transform,r=Mathf.Clamp(r,1f,60f)+2f,ps=p}); }
  }
  // plataformas: ~11 ms por quadro no R36S (20 na 1.a fase, movidas a cada passo). Ao voltar, avanca o ciclo pelo tempo parado,
  // para manter a sincronia entre elas.
  const BindingFlags BF=BindingFlags.Instance|BindingFlags.NonPublic|BindingFlags.Public;
  static FieldInfo fDir=typeof(MovingPlatform).GetField("Dir",BF), fDur=typeof(MovingPlatform).GetField("Duration",BF), fRad=typeof(MovingPlatform).GetField("Radius",BF);
  static PropertyInfo pTc=typeof(MovingPlatform).GetProperty("TimeCounter",BF);
  static void CatchUp(MovingPlatform m,float secs){
    float d=(float)fDur.GetValue(m); if(d<=0f) return; double tc=(float)pTc.GetValue(m,null)+secs/d; int turns=(int)tc; 
    if((turns&1)==1) fDir.SetValue(m,-(int)fDir.GetValue(m)); pTc.SetValue(m,(float)(tc-turns),null);
  }
  void Set(Item i,bool off){
    if(i.off==off) return;
    if(i.anim!=null){ if(off&&!i.anim.enabled) return; i.anim.enabled=!off; }
    else if(i.rb!=null){ if(off&&!i.rb.simulated) return; i.rb.simulated=!off; }
    else if(i.mp!=null){ if(off){ if(!i.mp.enabled) return; i.t0=Time.time; i.mp.enabled=false; } else { CatchUp(i.mp,Time.time-i.t0); i.mp.enabled=true; } }
    else if(i.ps!=null){ if(off){ if(!i.ps.isPlaying) return; i.ps.Pause(false); } else if(i.ps.isPaused) i.ps.Play(false); }
    i.off=off; nOff+=off?1:-1;
  }
  static int[] TL={13,16,17}; float tour=-1f; int tl;
  void OnGUI(){ if(log==null) return; if(tour<0){ tour=Time.realtimeSinceStartup+4f; tl=Application.loadedLevel; }
    if(Time.realtimeSinceStartup>tour&&Application.loadedLevel>=5&&tl<99){ int q=Array.IndexOf(TL,Application.loadedLevel); tl=q+1<TL.Length?TL[q+1]:99; tour=Time.realtimeSinceStartup+22f;
      if(tl<Application.levelCount){ File.AppendAllText(log,"== carregar "+tl+" de "+Application.levelCount+" mono "+(GC.GetTotalMemory(false)>>20)+"\n"); Application.LoadLevel(tl); } } }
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
