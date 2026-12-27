// PCM16 -> IMA ADPCM do FSB5 (Xbox IMA: blocos de 36 bytes por canal = 64 amostras, palavras de 4 bytes intercaladas)
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
static const int T[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const int I[8]={-1,-1,-1,-1,2,4,6,8};
static int nib(int s,int*h,int*x){int st=T[*x],d=s-*h,n=0;if(d<0){n=8;d=-d;}int v=st>>3;if(d>=st){n|=4;d-=st;v+=st;}if(d>=st>>1){n|=2;d-=st>>1;v+=st>>1;}if(d>=st>>2){n|=1;v+=st>>2;}
 int o=*h+((n&8)?-v:v);if(o>32767)o=32767;if(o<-32768)o=-32768;*h=o;*x+=I[n&7];if(*x<0)*x=0;if(*x>88)*x=88;return n;}
long enc(const int16_t*p,long frames,int ch,uint8_t*out){long blocks=(frames+63)/64;int x[2]={0,0};
 for(long b=0;b<blocks;b++){for(int c=0;c<ch;c++){int16_t s[64];for(int i=0;i<64;i++){long f=b*64+i;s[i]=f<frames?p[f*ch+c]:0;}
  int best=x[c];long long be=-1;int cand[7]={x[c],x[c]-8,x[c]+8,x[c]-16,x[c]+16,x[c]+24,20};
  int h0=(b*64>0)?p[(b*64-1)*ch+c]:s[0];
  for(int k=0;k<7;k++){int q=cand[k];if(q<0)q=0;if(q>88)q=88;int h=h0,y=q;long long e=0;for(int i=0;i<64;i++){nib(s[i],&h,&y);long long d=h-s[i];e+=d*d;}if(be<0||e<be){be=e;best=q;}}
  int h=h0,y=best;uint8_t*o=out+b*36*ch+c*4;o[0]=h0&255;o[1]=(h0>>8)&255;o[2]=best;o[3]=0;
  for(int w=0;w<8;w++){uint8_t*q=out+b*36*ch+(w+1)*4*ch+c*4;for(int i=0;i<4;i++){int a=nib(s[w*8+i*2],&h,&y);int z=nib(s[w*8+i*2+1],&h,&y);q[i]=a|(z<<4);}}
  x[c]=y;}}return blocks*36*ch;}
#include <stdio.h>
int main(int c,char**v){FILE*l=fopen(v[1],"r");char a[512],b[512];int ch;while(fscanf(l,"%511s %d %511s",a,&ch,b)==3){FILE*f=fopen(a,"rb");fseek(f,0,2);long n=ftell(f);rewind(f);int16_t*p=malloc(n);fread(p,1,n,f);fclose(f);
 long fr=n/2/ch;uint8_t*o=malloc((fr/64+2)*72);long s=enc(p,fr,ch,o);f=fopen(b,"wb");fwrite(o,1,s,f);fclose(f);free(p);free(o);}return 0;}
