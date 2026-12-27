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
  void Scan(){
    nextScan=Time.realtimeSinceStartup+4f; if(Application.loadedLevel<5) { Animators(); items.Clear(); return; }   // so fases
    Animators();
    foreach(var b in FindObjectsOfType<Rigidbody2D>()) if(b.isKinematic&&b.simulated&&b.GetComponent<Player>()==null&&b.GetComponentInParent<Player>()==null&&b.GetComponent<MovingPlatform>()==null)
      items.Add(new Item{t=b.transform,r=Radius(b.transform),rb=b});
    foreach(var m in FindObjectsOfType<MovingPlatform>()) if(m.enabled) items.Add(new Item{t=m.transform,r=Radius(m.transform)+2f*Mathf.Abs((float)fRad.GetValue(m)),mp=m});
    foreach(var p in FindObjectsOfType<ParticleSystem>()) if(p.loop){ var rr=p.GetComponent<Renderer>(); float r=1f; if(rr!=null&&rr.bounds.size.x<200f){ var bd=rr.bounds; var q=p.transform.position; if(bd.size.x>0) r=Mathf.Max(Mathf.Abs(bd.center.x-q.x)+bd.extents.x,Mathf.Abs(bd.center.y-q.y)+bd.extents.y); }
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
  static int[] TL={10,11,14,16,6}; int ti=0, st=-1; float tn=-1f; int fc; List<Behaviour> offB=new List<Behaviour>(); List<Renderer> offR=new List<Renderer>(); List<ParticleSystem> offP=new List<ParticleSystem>(); List<Rigidbody2D> offG=new List<Rigidbody2D>();
  void L(string x){ File.AppendAllText(log,x+"\n"); }
  void Restore(){ foreach(var b in offB) if(b!=null) b.enabled=true; foreach(var r in offR) if(r!=null) r.enabled=true; foreach(var p in offP) if(p!=null) p.Play(false); foreach(var g in offG) if(g!=null) g.simulated=true; offB.Clear(); offR.Clear(); offP.Clear(); offG.Clear(); }
  void B<T>(Func<T,bool> f) where T:Behaviour { foreach(var b in FindObjectsOfType<T>()) if(b.enabled&&f(b)){ b.enabled=false; offB.Add(b);} }
  static string[] N={"base","simulacao pausada","render off","metade das particulas","base2"};
  void Probe(){
    if(ti>TL.Length||Application.loadedLevel<5) return; float now=Time.realtimeSinceStartup; if(tn<0) tn=now+4f; fc++; if(now<tn) return;
    if(st>=0){ L(string.Format("  {0}: {1:0.0} ms  (n {2})",N[st],(now-t1)*1000/fc,offB.Count+offR.Count+offP.Count+offG.Count)); }
    Restore();
    if(st<0||st==N.Length-1){ if(st>=0||Application.loadedLevel!=TL[0]){ if(st>=0) ti++; if(ti>=TL.Length){ ti=99; L("fim"); return; } st=-1; tn=now+18f; L("== cena "+TL[ti]); if(Application.loadedLevel!=TL[ti]){ Application.LoadLevel(TL[ti]); return; } } }
    st++; 
    if(st==1) foreach(var p in FindObjectsOfType<ParticleSystem>()) if(p.isPlaying){ p.Pause(false); offP.Add(p); }
    if(st==2) foreach(var p in FindObjectsOfType<ParticleSystem>()) if(p.isPlaying){ var r=p.GetComponent<Renderer>(); if(r.enabled){ r.enabled=false; offR.Add(r);} }
    if(st==3) foreach(var p in FindObjectsOfType<ParticleSystem>()) if(p.isPlaying){ int n0=p.particleCount; p.maxParticles=Mathf.Max(1,n0/2); var a=new ParticleSystem.Particle[n0]; int k=p.GetParticles(a); p.SetParticles(a,k/2); }
    if(st==0){ var ls=new List<ParticleSystem>(); foreach(var p in FindObjectsOfType<ParticleSystem>()) if(p.isPlaying) ls.Add(p); ls.Sort((a,b)=>b.particleCount-a.particleCount); int tot=0; foreach(var p in ls) tot+=p.particleCount; L("  sistemas "+ls.Count+" particulas "+tot);
      for(int z=0;z<ls.Count&&z<14;z++){ var p=ls[z]; var r=(ParticleSystemRenderer)p.GetComponent<Renderer>(); L(string.Format("   {0} n {1} max {2} taxa {3} loop {4} vida {5} tam {6} modo {7} vis {8} colis {9} b {10} sh {11}",p.name,p.particleCount,p.maxParticles,p.emissionRate,p.loop,p.startLifetime,p.startSize,r.renderMode,r.isVisible,p.collision.enabled,r.bounds.size,r.sharedMaterial!=null?r.sharedMaterial.shader.name:"-")); } int v=0,mv=0; var h=new Dictionary<string,int>(); foreach(var r in FindObjectsOfType<Renderer>()) if(r.isVisible&&r.enabled){ v++; string k=r.GetType().Name+" "+(r.sharedMaterial!=null?r.sharedMaterial.shader.name:"-"); int q; h.TryGetValue(k,out q); h[k]=q+1; }
      string o=""; foreach(var k in h) o+=k.Key+"="+k.Value+"; "; L("  visiveis "+v+" ["+o+"] cameras "+Camera.allCamerasCount); foreach(var c in Camera.allCameras){ string u=""; foreach(var m in c.GetComponents<Component>()) u+=m.GetType().Name+","; L("   cam "+c.name+" rt "+(c.targetTexture!=null)+" "+c.renderingPath+" "+u); } }
    t1=Time.realtimeSinceStartup; fc=0; tn=t1+5f;
  }
  float t1;
  void Update(){ if(log!=null) Probe();
    Stage.FrameCounter=Mathf.Clamp(Time.unscaledDeltaTime,0.01667f,0.1f);   // era fixo em 1/60: fades e menus lentos abaixo de 60 fps
    if(cam==null){ if(Camera.main==null) return; cam=Camera.main.transform; }
    var c=cam.position; int n=items.Count; slice=(slice+1)%SLICES;
    for(int k=slice;k<n;k+=SLICES){ var i=items[k]; if(i.t==null) continue; var p=i.t.position;
      float dx=Mathf.Abs(p.x-c.x)-i.r, dy=Mathf.Abs(p.y-c.y)-i.r; Set(i, dx>MX||dy>MY); }
    if(Time.realtimeSinceStartup>nextScan){ nextScan=Time.realtimeSinceStartup+4f; Animators(); }
    if(log!=null){ lf++; float t=Time.realtimeSinceStartup; if(t-lt>5f){ if(lt>0) File.AppendAllText(log,string.Format("cena {0} fps {1:0.0} quadro {2:0.0} ms itens {3} suspensos {4} x {5:0.0}\n",Application.loadedLevel,lf/(t-lt),(t-lt)*1000/lf,n,nOff,c.x)); lt=t; lf=0; } }
  }
}
