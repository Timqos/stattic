/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner: DR's drums short and smooth, no kick like a tank or a fart, millions of them) DR's made
 * sounds measured over many genomes: how long each rings, the kick's pitch and how pure its tail is, the hats' and
 * percussion's level, how many differ. Fails when a kick rings long, low and hollow, or rough, or anything is far too
 * long.
 *   cc -O2 -w -fwrapv -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/stattic_dr_audit.c -lm -lpthread -o build/stattic_dr_audit
 *   build/stattic_dr_audit [N] [WAVDIR]      (WAVDIR: the first sounds of each drum as .wav, to listen to) */
#define FELUCCA_STATTIC 1
#define main native_hostsim_main
#include "hostsim.c"
#undef main
#include <assert.h>
#include <math.h>

#define AMAX (FS*3)
static int32_t abuf[AMAX];
static uint32_t render(uint32_t lane,const st_gene_t *g,int32_t bend,int32_t len)
{
    static mtv_t v;uint32_t n=0;int32_t blk[CTL];
    stattic_mt_make(&v,lane,g,110,0,bend,len,7);
    while(n+CTL<=AMAX){int alive=mt_render(&v,blk,CTL);memcpy(abuf+n,blk,sizeof blk);n+=CTL;if(!alive)break;}
    return n;
}
typedef struct { double dur_ms,peak_db,tail_hz,rough,buzz,centroid; } meas_t;
static meas_t measure(uint32_t n)
{
    meas_t m={0};double best=0;uint32_t w=441,bi=0;
    double env[AMAX/441+2];uint32_t ne=0;
    for(uint32_t i=0;i+w<=n;i+=w){double e=0;for(uint32_t j=0;j<w;j++){double x=abuf[i+j];e+=x*x;}e/=w;env[ne++]=e;if(e>best){best=e;bi=ne-1;}}
    m.peak_db=best>0?10*log10(best/(32768.0*32768.0*4)):-200;
    uint32_t last=bi;for(uint32_t k=bi;k<ne;k++)if(env[k]>best*1e-4)last=k;   /* (to -40 dB) */
    m.dur_ms=(last+1)*10.0;
    /* the tail, 60 .. 153 ms (4096 samples, Hann): its strongest frequency, and how much of the tail is that
     * frequency (+-1 bin) against all of it above 25 Hz: a clean kick ~1, a rough or buzzing one far less */
    if(n>=FS*60/1000+4096u){
        static double re[4096],im[4096];uint32_t a=FS*60/1000;
        for(uint32_t i=0;i<4096u;i++){re[i]=abuf[a+i]*(0.5-0.5*cos(2*M_PI*i/4096));im[i]=0;}
        for(uint32_t i=1,j=0;i<4096u;i++){uint32_t bit=2048;for(;j&bit;bit>>=1)j^=bit;j^=bit;if(i<j){double t=re[i];re[i]=re[j];re[j]=t;}}
        for(uint32_t len=2;len<=4096u;len<<=1){double ang=-2*M_PI/len;
            for(uint32_t i=0;i<4096u;i+=len)for(uint32_t k=0;k<len/2;k++){double wr=cos(ang*k),wi=sin(ang*k);
                double xr=re[i+k+len/2]*wr-im[i+k+len/2]*wi,xi=re[i+k+len/2]*wi+im[i+k+len/2]*wr;
                re[i+k+len/2]=re[i+k]-xr;im[i+k+len/2]=im[i+k]-xi;re[i+k]+=xr;im[i+k]+=xi;}}
        double tot=0,pk=0;uint32_t pb=0,lo=(uint32_t)(25.0*4096/FS)+1;
        for(uint32_t i=lo;i<2048u;i++){double e=re[i]*re[i]+im[i]*im[i];tot+=e;if(e>pk){pk=e;pb=i;}}
        /* (harmonic: the peak's frequency and its multiples, +-2 bins each; a driven or triangle kick stays ~1, a
         * wobble, a beating, a crushed or noisy buzz falls; buzz: how much of it lies above the 4th harmonic) */
        double f0=0,hi=0;
        for(uint32_t h=1;h<=16u&&h*pb+2u<2048u;h++)for(uint32_t i=h*pb>2?h*pb-2:lo;i<=h*pb+2u;i++){double e=re[i]*re[i]+im[i]*im[i];f0+=e;}
        for(uint32_t i=pb*4u+3u;i<2048u;i++)hi+=re[i]*re[i]+im[i]*im[i];
        m.tail_hz=pb*(double)FS/4096;m.rough=tot>0?f0/tot:1;m.buzz=tot>0?hi/tot:0;
    }
    {   /* the spectral centroid (from the first difference's energy over the signal's: a rough brightness) */
        double e=0,d=0;for(uint32_t i=1;i<n;i++){double x=abuf[i],dx=abuf[i]-abuf[i-1];e+=x*x;d+=dx*dx;}
        m.centroid=e>0?FS/(2*M_PI)*sqrt(d/e):0;
    }
    return m;
}
static void wav(const char *path,uint32_t n)
{
    FILE *f=fopen(path,"wb");if(!f)return;
    uint32_t bytes=n*2,x;uint16_t s;
    fwrite("RIFF",1,4,f);x=36+bytes;fwrite(&x,4,1,f);fwrite("WAVEfmt ",1,8,f);x=16;fwrite(&x,4,1,f);
    s=1;fwrite(&s,2,1,f);fwrite(&s,2,1,f);x=FS;fwrite(&x,4,1,f);x=FS*2;fwrite(&x,4,1,f);s=2;fwrite(&s,2,1,f);s=16;fwrite(&s,2,1,f);
    fwrite("data",1,4,f);fwrite(&bytes,4,1,f);
    for(uint32_t i=0;i<n;i++){int32_t v=abuf[i]>>1;int16_t o=(int16_t)(v>32767?32767:v<-32768?-32768:v);fwrite(&o,2,1,f);}
    fclose(f);
}
static int cmpd(const void *a,const void *b){double x=*(const double*)a,y=*(const double*)b;return x<y?-1:x>y;}
int main(int argc,char **argv)
{
    uint32_t N=argc>1?(uint32_t)atoi(argv[1]):2000;const char *dir=argc>2?argv[2]:0;
    static const char *name[4]={"kick","snare","hat","perc"};
    uint32_t r=0x2026cafe,bad=0;
    memset(trk,0,sizeof trk);for(uint32_t id=0;id<P_COUNT;id++)trk[TRK_DRUM].p[id]=TP[id].def;trk[TRK_DRUM].p[P_E0]=DRUM_STATTIC;
    static double dur[4][20000],cen[4][20000];
    for(uint32_t c=0;c<4u;c++){
        uint32_t fam[NELEM(ST_KIND)]={0};double worst_dur=0,worst_rough=0,maxhz=0;
        for(uint32_t k=0;k<N;k++){
            st_gene_t g=stattic_dna_new(c,&r);
            fam[st_kind(c,&g)-ST_KIND]++;
            uint32_t n=render(ST_DR_MEAS[c],&g,0,0);meas_t m=measure(n);
            dur[c][k]=m.dur_ms;cen[c][k]=m.centroid;
            if(m.dur_ms>worst_dur)worst_dur=m.dur_ms;
            if(dir&&k<24u){char p[256];snprintf(p,sizeof p,"%s/%s%02u.wav",dir,name[c],k);wav(p,n);}
            if(c==0u){
                /* the kick at the knobs' ends too (SWEEP, DECAY full, the second kick's lane) */
                static const int32_t ends[4][3]={{0,0,0},{63,63,0},{-64,63,1},{63,-64,1}};
                for(uint32_t e=0;e<4u;e++){
                    n=render(ends[e][2],&g,ends[e][0],ends[e][1]);m=measure(n);
                    if(m.dur_ms>150&&(worst_rough==0||m.rough<worst_rough))worst_rough=m.rough;
                    if(m.dur_ms>200&&m.tail_hz>maxhz)maxhz=m.tail_hz;
                    int hollow=m.dur_ms>450&&m.tail_hz>95,farty=(m.dur_ms>150&&m.rough<0.75)||(m.dur_ms>250&&m.tail_hz<48&&m.buzz>0.2),longk=m.dur_ms>700;
                    if(hollow||farty||longk){
                        if(bad<12)printf("  kick %u kind %d ends %u: %.0f ms, tail %.0f Hz, pure %.2f buzz %.2f%s%s%s\n",k,(int)(st_kind(0,&g)-ST_KIND),e,m.dur_ms,m.tail_hz,m.rough,m.buzz,hollow?" HOLLOW":"",farty?" ROUGH":"",longk?" LONG":"");
                        bad++;
                    }
                }
            }else if(m.dur_ms>(c==3u?1500:c==2u?1200:800)){if(bad<12)printf("  %s %u: %.0f ms\n",name[c],k,m.dur_ms);bad++;}
        }
        double d[20000],e[20000];memcpy(d,dur[c],N*sizeof *d);memcpy(e,cen[c],N*sizeof *e);qsort(d,N,sizeof *d,cmpd);qsort(e,N,sizeof *e,cmpd);
        printf("%-5s length ms: median %.0f, 90%% %.0f, max %.0f; brightness Hz: median %.0f, 90%% %.0f",name[c],d[N/2],d[N*9/10],worst_dur,e[N/2],e[N*9/10]);
        if(!c)printf("; tail purity min %.2f, ringing tail max %.0f Hz",worst_rough,maxhz);
        printf("\n  kinds:");for(uint32_t i=0;i<NELEM(ST_KIND);i++)if(fam[i])printf(" %u:%u",i,fam[i]);printf("\n");
    }
    {   /* how many differ: genomes drawn, the sounds' own parameters hashed */
        uint32_t seen=0,same=0;static uint32_t h[1u<<16];
        for(uint32_t k=0;k<40000u;k++){
            st_gene_t g=stattic_dna_new(k&3u,&r);static mtv_t v;stattic_mt_make(&v,ST_DR_MEAS[k&3u],&g,110,0,0,0,7);
            uint32_t x=st_mix32(g.w[0]^st_mix32(g.w[1]^st_mix32(g.w[2])))|1u,i=x&0xFFFFu;
            while(h[i]&&h[i]!=x)i=(i+1u)&0xFFFFu;
            if(h[i]==x)same++;else{h[i]=x;seen++;}
        }
        printf("40000 drawn: %u different, %u repeats\n",seen,same);
    }
    printf(bad?"DR audit: %u faults\n":"DR audit: no hollow, rough or long kick; lengths in range\n",bad);
    return bad?1:0;
}
