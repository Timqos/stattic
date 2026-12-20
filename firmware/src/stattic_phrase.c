/* SPDX-License-Identifier: GPL-3.0-only
 * Model:Cycles / epow6oow Generative Phrase, Harmony & Melody Engine for STATTIC.
 * 100% root-anchored and scale-size-aware across all 35 scales & 12 roots.
 * CH, BS, and SY interlock on a shared 4-bar chord progression with zero semitone rubs.
 * Runs in the main loop; only bounded state copies disable IRQs. */
static int8_t stattic_phrase_micro[NSTEP];
#define NUDGE_MIN MICRO_MIN
#define NUDGE_MAX MICRO_MAX
#define SN_G_LOCKS SN_G_STYLE

static uint32_t snow_rand(uint32_t *state){uint32_t x=*state;x^=x<<13;x^=x>>17;x^=x<<5;if(!x)x=0x6d2b79f5u;return *state=x;}
static uint32_t snow_hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
static uint32_t snow_seed(const track_t *t){return (uint32_t)t->p[SN_G_SEED]|(uint32_t)t->p[SN_G_SEED_B]<<7|(uint32_t)t->p[SN_G_SEED_C]<<14|(uint32_t)t->p[SN_G_SEED_D]<<21;}
static uint32_t snow_next_seed(uint32_t s){return (s+0x09e3779bu)&0x0fffffffu;}
static void snow_seed_put(track_t *t,uint32_t s){t->p[SN_G_SEED]=s&127u;t->p[SN_G_SEED_B]=(s>>7)&127u;t->p[SN_G_SEED_C]=(s>>14)&127u;t->p[SN_G_SEED_D]=(s>>21)&127u;}
static uint32_t snow_int(uint32_t *r,uint32_t lo,uint32_t hi){return lo>=hi?lo:lo+snow_rand(r)%(hi-lo+1u);}
static int snow_prob(uint32_t *r,uint32_t pct){return snow_rand(r)%100u<pct;}

static uint32_t amb_n(const track_t *t)
{
    uint32_t m=scale_mask(t)&0xFFFu,n=0;
    for(uint32_t i=0;i<12u;i++)n+=(m>>i)&1u;
    return n?n:7u;
}
static int32_t amb_mod(int32_t d,int32_t n){d%=n;return d<0?d+n:d;}

/* Nearest note in scale_mask(t) at or below note */
static int32_t scale_snap(const track_t *t,int32_t note)
{
    uint32_t mask=scale_mask(t)&0xFFFu;
    int32_t root=(t->p[P_ROOT]%12+12)%12;
    note=clamp(note,0,127);
    if(!mask||mask==0xFFFu)return note;
    for(int32_t d=0;d<12;d++){
        if(note-d>=0&&((mask>>((uint32_t)(note-d-root+120)%12u))&1u))return note-d;
    }
    return note;
}

/* True tonic base note for a track: ALWAYS pitch class P_ROOT in the track's ideal octave.
 * Fixes the legacy SN_G_BASE=60 bug where non-C keys shifted degree 0 off the tonic! */
static int32_t st_root_base(const track_t *t,uint32_t channel)
{
    int32_t root=(t->p[P_ROOT]%12+12)%12;
    int32_t oct_shift=(t->p[SN_G_BASE]-60)/12;
    int32_t oct=channel==6u?5:4;                                     /* SY: C4..B4 (60..71); BS/CH: C3..B3 (48..59) */
    int32_t note=(oct+oct_shift)*12+root;
    if(channel==6u&&note>72)note-=12;                                /* keep high roots (G#..B) singing, not shrill */
    if(channel==5u&&note>57)note-=12;                                /* keep CH warm in middle register */
    return clamp(note,24,96);
}

/* Step along scale_mask(t) by `degree` steps from `base` (exact for any scale size 1..12) */
static int32_t snow_degree(const track_t *t,int32_t base,int32_t degree)
{
    uint32_t mask=scale_mask(t)&0xFFFu;
    int32_t root=(t->p[P_ROOT]%12+12)%12;
    int32_t note=scale_snap(t,clamp(base,0,127)),dir=degree<0?-1:1;
    if(!mask)return note;
    int32_t valid=note;
    uint32_t n=(uint32_t)(degree<0?-degree:degree);
    while(n&&note>0&&note<127){
        note+=dir;
        if((mask>>((uint32_t)(note-root+120)%12u))&1u){n--;valid=note;}
    }
    return clamp(valid,0,127);
}

/* Scale degree of MIDI note relative to P_ROOT (in octaves from base_root) */
static int32_t amb_deg_from(const track_t *t,int32_t base,int32_t note)
{
    uint32_t mask=scale_mask(t)&0xFFFu;
    int32_t root=(t->p[P_ROOT]%12+12)%12,d=0;
    base=scale_snap(t,clamp(base,0,127));
    note=scale_snap(t,clamp(note,0,127));
    if(note>=base){for(int32_t x=base+1;x<=note;x++)if((mask>>((uint32_t)(x-root+120)%12u))&1u)d++;}
    else for(int32_t x=base-1;x>=note;x--)if((mask>>((uint32_t)(x-root+120)%12u))&1u)d--;
    return d;
}

static uint64_t snow_hits(const step_t *s,uint32_t len){uint64_t m=0;for(uint32_t i=0;i<len;i++)if(s[i].time==ST_NOTE&&s[i].n)m|=(uint64_t)1u<<i;return m;}

static const step_t *amb_part(uint32_t k)
{
    const stattic_change_t *q=&stattic_change[k];
    return q->armed&&(q->what&ST_CHANGE_PATTERN)?q->value.pattern.step:trk[k].step;
}

/* Scale degrees (mod n) sounding in bar b of part s, and its lowest degree */
static int amb_bar(const track_t *t,int32_t base,const step_t *s,uint32_t b,uint32_t blen,uint32_t *dm,int32_t *low)
{
    uint32_t start=b*blen,n=amb_n(t),got=0;int32_t first=999;*dm=0;*low=999;
    if(start>=NSTEP)return 0;
    int32_t i=(int32_t)start;while(i>0&&s[i].time==ST_TIE)i--;
    for(uint32_t x=(uint32_t)i;x<start+blen&&x<NSTEP;x++){
        if(x<start&&x!=(uint32_t)i)continue;
        if(!(s[x].time==ST_NOTE&&s[x].n))continue;
        int32_t lowest=999;
        for(uint32_t j=0;j<s[x].n&&j<4u;j++){
            int32_t d=amb_deg_from(t,base,s[x].note[j]);
            *dm|=1u<<amb_mod(d,(int32_t)n);
            if(d<lowest)lowest=d;
            got=1;
        }
        if(x<=start){if(lowest<*low)*low=lowest;}
        else if(first==999)first=lowest;
    }
    if(*low==999)*low=first==999?0:first;
    return got;
}

static uint16_t amb_pc(const track_t *t,int32_t base,int32_t d){return (uint16_t)(1u<<(snow_degree(t,base,d)%12));}

/* Pitch classes sounding in bar b of part s */
static uint16_t amb_pcs(const step_t *s,uint32_t b,uint32_t blen)
{
    uint32_t start=b*blen;uint16_t m=0;if(start>=NSTEP)return 0;
    int32_t i=(int32_t)start;while(i>0&&s[i].time==ST_TIE)i--;
    for(uint32_t x=(uint32_t)i;x<start+blen&&x<NSTEP;x++){
        if(x<start&&x!=(uint32_t)i)continue;
        if(s[x].time==ST_NOTE)for(uint32_t j=0;j<s[x].n&&j<4u;j++)m|=(uint16_t)(1u<<(s[x].note[j]%12u));
    }
    return m;
}

/* True if pitch class `a` clashes by a minor second (1 semitone) with any pitch in `ctx` */
static int amb_rubs(uint16_t a,uint16_t ctx)
{
    if(a&ctx)return 0;
    uint16_t near=(uint16_t)(((a<<1)|(a>>11)|(a>>1)|(a<<11))&0xFFFu);
    return (near&ctx)!=0;
}

/* Scale-size-aware consonant chord builder!
 * Works for 5-note (pentatonic/Hirajoshi/Insen), 6-note (blues/whole), 7-note (modes), 8+ note (dim/Messiaen).
 * Returns 3 scale-degree offsets in `out[0..2]` (out[0] = r). */
static void st_chord_tones(const track_t *t,int32_t base,int32_t r,int32_t *out,uint32_t colour)
{
    int32_t n=(int32_t)amb_n(t);
    out[0]=r;
    if(n==7){
        /* Classic diatonic: triad (0,2,4), sus2 (0,1,4), sus4 (0,3,4), or open 7th drop-5 (0,2,6) */
        if(colour==1u){out[1]=r+1;out[2]=r+4;}
        else if(colour==2u){out[1]=r+3;out[2]=r+4;}
        else if(colour==3u){out[1]=r+2;out[2]=r+6;}
        else{out[1]=r+2;out[2]=r+4;}
        /* Avoid harsh minor-2nd internal rub on sus/7th voicings */
        int32_t n0=snow_degree(t,base,out[0]),n1=snow_degree(t,base,out[1]),n2=snow_degree(t,base,out[2]);
        if(n1-n0==1||n2-n1==1||(n2-n0)%12==11){out[1]=r+2;out[2]=r+4;}
    }else if(n==5){
        /* Pentatonic / Japanese 5-note scales: lush open voicings (avoid semitone clusters!) */
        out[1]=r+(colour==1u?1:2);
        out[2]=r+(colour==2u?4:3);
        int32_t n0=snow_degree(t,base,out[0]),n1=snow_degree(t,base,out[1]),n2=snow_degree(t,base,out[2]);
        if(n1-n0==1)out[1]=r+2;
        if(n2-n1==1)out[2]=r+4;
    }else{
        /* 6, 8, 9, 10, 12-note scales: pick most consonant 3rd/4th (3..5 semi) and 5th/6th (7..9 semi) */
        int32_t n0=snow_degree(t,base,r),b1=r+1,b2=r+2,s1=99,s2=99;
        for(int32_t d=1;d<n;d++){
            int32_t iv=snow_degree(t,base,r+d)-n0;
            int32_t e1=iv==4?0:iv==3?1:iv==5?2:iv==2?4:20;
            int32_t e2=iv==7?0:iv==8?2:iv==9?2:iv==10?3:iv==5?4:20;
            if(e1<s1){s1=e1;b1=r+d;}
            if(e2<s2&&r+d!=b1){s2=e2;b2=r+d;}
        }
        out[1]=b1;out[2]=b2;
    }
}

static uint16_t st_chord_pc(const track_t *t,int32_t base,int32_t r)
{
    int32_t c[3];st_chord_tones(t,base,r,c,0);
    return (uint16_t)(amb_pc(t,base,c[0])|amb_pc(t,base,c[1])|amb_pc(t,base,c[2]));
}

/* Detect the chord root degree from sounding degrees `dm` for any scale size `n` */
static int32_t amb_root(const track_t *t,int32_t base,uint32_t dm,int32_t low)
{
    int32_t n=(int32_t)amb_n(t),best=amb_mod(low,n),score=-1;
    for(int32_t r=0;r<n;r++)if((dm>>r)&1u){
        int32_t c[3];st_chord_tones(t,base,r,c,0);
        int32_t sc=2*(int32_t)((dm>>amb_mod(c[1],n))&1u)+(int32_t)((dm>>amb_mod(c[2],n))&1u)+(r==amb_mod(low,n));
        if(sc>score){score=sc;best=r;}
    }
    return best;
}

/* Snap any note that rubs by 1 semitone against `ctx` to the nearest consonant chord tone */
static int32_t amb_fit(const track_t *t,int32_t base,int32_t d,int32_t r,uint16_t ctx)
{
    int32_t n=(int32_t)amb_n(t);
    uint16_t ch=st_chord_pc(t,base,r);
    if(!amb_rubs(amb_pc(t,base,d),(uint16_t)(ctx|ch)))return d;
    int32_t c[3];st_chord_tones(t,base,r,c,0);
    int32_t best=c[0],bd=1<<30;
    for(int32_t q=0;q<3;q++)for(int32_t o=-1;o<=1;o++){
        int32_t w=c[q]+o*n,dd=w-d;if(dd<0)dd=-dd;
        if(dd<bd&&!amb_rubs(amb_pc(t,base,w),ctx)){bd=dd;best=w;}
    }
    return best;
}

/* 14 Emotional Model:Cycles / epow6oow 4-bar chord progressions, mapped cleanly to any scale size n */
static void st_progression(const track_t *t,int32_t *h,uint32_t bars,uint32_t *rng)
{
    /* Normalized 7-step harmonic archetypes (mapped proportionally to n for 5/6/8+ note scales) */
    static const uint8_t P7[14][4]={
        {0,5,2,6},{0,3,5,4},{0,4,5,3},{0,6,5,6},{1,4,0,5},{0,2,3,5},{0,3,1,4},
        {0,0,5,3},{0,4,5,2},{0,2,5,3},{0,3,0,4},{0,5,3,4},{0,0,3,3},{0,5,0,6}
    };
    static const uint8_t P5[8][4]={
        {0,3,2,4},{0,2,3,4},{0,0,3,2},{0,4,3,2},{0,2,0,3},{0,3,4,0},{0,1,3,2},{0,0,2,4}
    };
    int32_t n=(int32_t)amb_n(t);
    if(n==5){
        uint32_t pick=snow_int(rng,0,7);
        for(uint32_t b=0;b<bars;b++)h[b]=P5[pick][b&3u];
    }else if(n==7){
        uint32_t pick=snow_int(rng,0,13);
        int32_t base=st_root_base(t,5u);
        for(uint32_t b=0;b<bars;b++){
            int32_t r=P7[pick][b&3u];
            /* Avoid diminished triad (root -> 5th == 6 semitones): substitute tonic or IV */
            int32_t iv5=snow_degree(t,base,r+4)-snow_degree(t,base,r);
            if(iv5==6)r=(b&1u)?3:0;
            h[b]=r;
        }
    }else{
        uint32_t pick=snow_int(rng,0,13);
        for(uint32_t b=0;b<bars;b++)h[b]=(int32_t)((uint32_t)P7[pick][b&3u]*(uint32_t)n/7u)%n;
    }
}

static uint8_t stattic_amb_lead;
static void amb_note(step_t *s,uint32_t vel){*s=(step_t){.time=ST_NOTE,.n=1,.vel=(uint8_t)vel};}

/* ============================================================================
 * CH (Track 2): Model:Cycles CHORD — 8 musical playing manners with voice leading
 * ============================================================================ */
static void st_gen_ch(track_t *t,step_t *out,uint32_t len,uint32_t density,const int32_t *harm,const uint16_t *ctx,uint32_t *rng)
{
    uint32_t blen=len>=16u?16u:len,bars=len/blen;if(!bars)bars=1u;if(bars>4u)bars=4u;
    int32_t n=(int32_t)amb_n(t),base=st_root_base(t,5u);
    /* Pick one of 8 Model:Cycles chord manners based on density + seed */
    uint32_t style;
    if(density<30u)style=snow_prob(rng,50)?5u:snow_prob(rng,60)?0u:4u;
    else if(density>70u)style=snow_prob(rng,40)?1u:snow_prob(rng,50)?2u:snow_prob(rng,50)?3u:6u;
    else style=snow_int(rng,0,7);

    uint32_t colour=snow_prob(rng,55)?0u:snow_int(rng,1,3);
    int32_t last[3]={0,2,4};uint32_t lastn=0;
    uint8_t short_bar[4]={0,0,0,0};
    uint32_t stab_pat=snow_int(rng,0,3);

    for(uint32_t b=0;b<bars;b++){
        step_t *bar=out+b*blen;
        uint32_t st=style;
        if(b==2u&&bars==4u&&snow_prob(rng,35)&&harm[2]==harm[0]){
            memcpy(bar,out,blen*sizeof *out);short_bar[b]=short_bar[0];continue;
        }
        if(b&&snow_prob(rng,16)&&style!=5u)st=snow_int(rng,0,7);
        int32_t r=harm[b],c[3];
        st_chord_tones(t,base,r,c,colour);
        /* Voice-leading: choose inversion with smallest movement from previous bar's chord */
        int32_t best[3]={c[0],c[1],c[2]},bestcost=1<<30;
        for(uint32_t inv=0;inv<3u;inv++){
            int32_t v[3],cost=0;
            for(uint32_t k=0;k<3u;k++){
                v[k]=c[k]+(k<inv?n:0);
                while(v[k]>n+2)v[k]-=n;
                while(v[k]<-2)v[k]+=n;
            }
            for(uint32_t k=0;k<3u&&lastn;k++){int32_t dd=v[k]-last[k];cost+=dd<0?-dd:dd;}
            cost+=(int32_t)snow_int(rng,0,2);
            if(cost<bestcost){bestcost=cost;memcpy(best,v,sizeof v);}
        }
        /* Keep chord notes ascending and avoid rubbing against BS */
        for(uint32_t k=0;k<3u;k++)best[k]=amb_fit(t,base,best[k],r,ctx[b]);
        for(uint32_t a=1;a<3u;a++)for(uint32_t j=a;j>0&&best[j-1u]>best[j];j--){int32_t tmp=best[j];best[j]=best[j-1u];best[j-1u]=tmp;}
        memcpy(last,best,sizeof last);lastn=3u;

        uint8_t notes[3];
        for(uint32_t k=0;k<3u;k++)notes[k]=(uint8_t)snow_degree(t,base,best[k]);
        /* Deduplicate if scale snapping collapsed two tones */
        uint32_t m=1u;
        if(notes[1]!=notes[0])notes[m++]=notes[1];
        if(notes[2]!=notes[0]&&notes[2]!=notes[1])notes[m++]=notes[2];

#define CH_PUT(pos_,vel_,cnt_) do{uint32_t p_=(pos_);if(p_<blen){\
            bar[p_]=(step_t){.time=ST_NOTE,.n=(uint8_t)(cnt_),.vel=(uint8_t)(vel_)};\
            for(uint32_t q_=0;q_<(cnt_);q_++)bar[p_].note[q_]=notes[q_];}}while(0)

        switch(st){
        case 0:                                                      /* SUSTAINED VOICE-LED CHORD */
            CH_PUT(0,snow_int(rng,64,86),m);
            if(blen>10u&&snow_prob(rng,30))CH_PUT(snow_prob(rng,65)?8u:10u,snow_int(rng,48,68),m);
            break;
        case 1:{                                                     /* SUNDAE BOUNCY STABS (epow6oow signature!) */
            static const uint8_t pats[4][4]={{0,6,10,14},{0,3,8,14},{0,6,12,255},{0,3,10,255}};
            for(uint32_t i=0;i<4u&&pats[stab_pat][i]<blen;i++){
                if(i>1u&&snow_prob(rng,30))continue;
                CH_PUT(pats[stab_pat][i],i==0u?snow_int(rng,74,94):snow_int(rng,50,74),m);
            }
            short_bar[b]=1;
            break;}
        case 2:{                                                     /* BROKEN HARP / KALIMBA CHORD ARP */
            uint32_t step=snow_prob(rng,65)?2u:1u;
            for(uint32_t i=0;i*step<blen;i++){
                if(i>0&&snow_prob(rng,18))continue;
                uint32_t idx=i%(m*2u);if(idx>=m)idx=m-1u-(idx-m);
                amb_note(&bar[i*step],i%4u==0u?snow_int(rng,70,88):snow_int(rng,46,68));
                bar[i*step].note[0]=notes[idx];
            }
            short_bar[b]=1;
            break;}
        case 3:                                                      /* FLOATING DOTTED CHORD PULSE (3/16 or 6/16) */
            for(uint32_t p=0;p<blen;p+=(snow_prob(rng,50)?3u:6u)){
                CH_PUT(p,p==0u?snow_int(rng,72,90):snow_int(rng,48,70),m);
            }
            short_bar[b]=1;
            break;
        case 4:                                                      /* CALL & RESPONSE (full chord -> airy upper dyad) */
            CH_PUT(0,snow_int(rng,68,88),m);
            if(blen>10u){
                uint32_t at=snow_prob(rng,55)?10u:12u;
                bar[at]=(step_t){.time=ST_NOTE,.n=(uint8_t)(m>=2u?2u:1u),.vel=(uint8_t)snow_int(rng,46,66)};
                bar[at].note[0]=notes[m>=2u?1u:0u];
                if(m>=2u)bar[at].note[1]=notes[m-1u];
            }
            break;
        case 5:                                                      /* 2-BAR CONTINUUM SWELL */
            if((b&1u)&&harm[b]==harm[b-1u])break;
            CH_PUT(0,snow_int(rng,60,80),m);
            break;
        case 6:                                                      /* PULSING 8TH / QUARTER FM EP */
            for(uint32_t p=0;p<blen;p+=4u){
                CH_PUT(p,p==0u?snow_int(rng,74,92):snow_int(rng,52,72),m);
                if(p+2u<blen&&snow_prob(rng,35))CH_PUT(p+2u,snow_int(rng,38,56),m>=2u?2u:1u);
            }
            short_bar[b]=1;
            break;
        default:{                                                    /* OPEN DYAD + MOVING TOP VOICE */
            uint32_t dn=m>=2u?2u:1u;
            CH_PUT(0,snow_int(rng,64,84),dn);
            if(blen>12u){
                uint32_t at=snow_prob(rng,50)?6u:8u;
                amb_note(&bar[at],snow_int(rng,52,72));
                bar[at].note[0]=(uint8_t)snow_degree(t,base,best[2]+(snow_prob(rng,50)?1:0));
                if(snow_prob(rng,55)){
                    amb_note(&bar[12],snow_int(rng,46,66));
                    bar[12].note[0]=notes[m-1u];
                }
            }
            break;}
        }
#undef CH_PUT
    }
    /* Ensure at least one note in bar 0 and hold/tie appropriately */
    if(out[0].time!=ST_NOTE){
        int32_t c[3];st_chord_tones(t,base,harm[0],c,0);
        out[0]=(step_t){.time=ST_NOTE,.n=3,.vel=74};
        for(uint32_t k=0;k<3u;k++)out[0].note[k]=(uint8_t)snow_degree(t,base,c[k]);
    }
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
        uint32_t b=(i/blen)&3u;
        uint32_t hold=short_bar[b]?snow_int(rng,1,2):len;
        for(uint32_t j=1;j<hold&&i+j<len&&out[i+j].time==ST_REST;j++){
            memset(&out[i+j],0,sizeof out[i+j]);out[i+j].time=ST_TIE;
        }
    }
}

/* ============================================================================
 * BS (Track 0): Model:Cycles TONE Bass — 10 interlocking groove & sub manners
 * ============================================================================ */
static void st_gen_bs(track_t *t,step_t *out,uint32_t len,uint32_t density,const int32_t *harm,const uint16_t *ctx,uint32_t *rng)
{
    uint32_t blen=len>=16u?16u:len,bars=len/blen;if(!bars)bars=1u;if(bars>4u)bars=4u;
    int32_t n=(int32_t)amb_n(t),base=st_root_base(t,4u);
    /* Pick from 10 musical bass manners, weighted by density */
    uint32_t style;
    if(density<30u)style=snow_prob(rng,55)?(snow_prob(rng,50)?0u:9u):(snow_prob(rng,50)?6u:8u);
    else if(density>70u)style=snow_prob(rng,60)?snow_int(rng,1,4):snow_int(rng,5,7);
    else style=snow_int(rng,0,9);

    uint8_t short_bar[4]={0,0,0,0};
    int32_t prev=harm[0]>n/2?harm[0]-n:harm[0];

    for(uint32_t b=0;b<bars;b++){
        step_t *bar=out+b*blen;
        uint32_t st=style;
        if(b==2u&&bars==4u&&snow_prob(rng,35)&&harm[2]==harm[0]){
            memcpy(bar,out,blen*sizeof *out);short_bar[b]=short_bar[0];continue;
        }
        if(b&&snow_prob(rng,15))st=snow_int(rng,0,9);
        int32_t r=harm[b],d=r;
        /* Smooth low-register bass voice-leading */
        if(d-prev>n/2)d-=n;else if(prev-d>n/2)d+=n;
        if(d>n-2)d-=n;
        if(d<-(n-1))d+=n;
        prev=d;
        int32_t nx=b+1u<bars?harm[b+1u]:harm[0];
        if(nx-d>n/2)nx-=n;else if(d-nx>n/2)nx+=n;
        int32_t c[3];st_chord_tones(t,base,r,c,0);
        int32_t fifth=d+(c[2]-c[0]),third=d+(c[1]-c[0]);

#define BPUT(pos,deg,vel) do{uint32_t p_=(pos);if(p_<blen){\
            amb_note(&bar[p_],(vel));\
            bar[p_].note[0]=(uint8_t)snow_degree(t,base,amb_fit(t,base,(deg),r,ctx[b]));}}while(0)

        switch(st){
        case 0:                                                      /* DEEP SUSTAINED ROOT + FIFTH */
            BPUT(0,d,snow_int(rng,88,110));
            if(blen>10u&&snow_prob(rng,45))BPUT(snow_prob(rng,60)?8u:10u,snow_prob(rng,65)?fifth:d+n,snow_int(rng,66,88));
            break;
        case 1:{                                                     /* SUNDAE SYNCOPATED BOUNCE */
            static const uint8_t pos[5]={0,3,6,10,14};
            for(uint32_t i=0;i<5u;i++){
                if(i&&snow_prob(rng,22))continue;
                int32_t deg=i==0u?d:i==2u?d+n:i==3u?fifth:i==4u?(snow_prob(rng,50)?nx:third):d;
                BPUT(pos[i],deg,i==0u?snow_int(rng,92,114):snow_int(rng,60,90));
            }
            short_bar[b]=1;
            break;}
        case 2:                                                      /* OCTAVE GROOVE */
            for(uint32_t i=0;i*2u<blen;i++){
                if(i&&snow_prob(rng,20))continue;
                BPUT(i*2u,(i&1u)?d+n:d,(i&1u)?snow_int(rng,64,86):snow_int(rng,88,110));
            }
            short_bar[b]=1;
            break;
        case 3:                                                      /* DOTTED-8TH HYPNOTIC CYCLES */
            for(uint32_t i=0;i*3u<blen;i++){
                int32_t deg=i%3u==0u?d:i%3u==1u?fifth:d+n;
                BPUT(i*3u,deg,i==0u?snow_int(rng,92,112):snow_int(rng,64,90));
            }
            short_bar[b]=1;
            break;
        case 4:                                                      /* RUBBERY ELECTRO WALK + SLIDES */
            for(uint32_t i=0;i<blen;i++)if(!i||snow_prob(rng,52)){
                uint32_t q=snow_int(rng,0,99);
                int32_t deg=q<52u?d:q<72u?d+n:q<86u?fifth:third;
                BPUT(i,deg,snow_prob(rng,28)?snow_int(rng,96,118):snow_int(rng,58,86));
                if(i+1u<blen&&snow_prob(rng,18)){bar[i].flags|=SF_SLIDE;bar[i+1u].time=ST_TIE;i++;}
            }
            short_bar[b]=1;
            break;
        case 5:                                                      /* MINIMAL OFFBEAT PULSE */
            if(snow_prob(rng,55))BPUT(0,d,snow_int(rng,86,106));
            for(uint32_t p=2u;p<blen;p+=4u)BPUT(p,(p==6u||p==14u)&&snow_prob(rng,45)?d+n:d,snow_int(rng,76,100));
            short_bar[b]=1;
            break;
        case 6:                                                      /* MELODIC APPROACH LINE */
            BPUT(0,d,snow_int(rng,88,110));
            if(blen>8u)BPUT(8,fifth,snow_int(rng,72,94));
            if(blen>14u)BPUT(14,nx+(nx>=d?-1:1),snow_int(rng,66,86));
            break;
        case 7:{                                                     /* BROKEN CHORD BASS ARP */
            int32_t pat[4]={d,fifth,d+n,third};
            for(uint32_t i=0;i*2u<blen;i++){
                if(i&&snow_prob(rng,24))continue;
                BPUT(i*2u,pat[i&3u],i%4u==0u?snow_int(rng,88,108):snow_int(rng,58,84));
            }
            short_bar[b]=1;
            break;}
        case 8:                                                      /* DUB SUB FIGURE */
            BPUT(0,d,snow_int(rng,90,112));
            if(blen>10u)BPUT(snow_prob(rng,55)?10u:6u,snow_prob(rng,60)?d:fifth,snow_int(rng,68,92));
            if(blen>14u&&snow_prob(rng,35))BPUT(14,d+n,snow_int(rng,56,78));
            break;
        default:                                                     /* CONTINUUM PEDAL & FIFTH */
            if(b&&harm[b]==harm[b-1u]&&snow_prob(rng,45))break;
            BPUT(0,d,snow_int(rng,84,104));
            if(blen>12u&&snow_prob(rng,35))BPUT(12,fifth,snow_int(rng,60,82));
            break;
        }
#undef BPUT
    }
    if(out[0].time!=ST_NOTE&&out[2].time!=ST_NOTE){
        amb_note(&out[0],96);out[0].note[0]=(uint8_t)snow_degree(t,base,harm[0]>n/2?harm[0]-n:harm[0]);
    }
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
        uint32_t b=(i/blen)&3u;
        uint32_t hold=short_bar[b]?(snow_prob(rng,70)?1u:2u):len;
        for(uint32_t j=1;j<hold&&i+j<len&&out[i+j].time==ST_REST;j++){
            memset(&out[i+j],0,sizeof out[i+j]);out[i+j].time=ST_TIE;
        }
    }
}

/* ============================================================================
 * SY (Track 1): Model:Cycles TONE/PERC Melodic Lead, Plucks & Sparkling Arps
 * 10 expressive manners, A-A'-B-A'' 4-bar form, chord tones on strong beats
 * ============================================================================ */
static void st_gen_sy(track_t *t,step_t *out,uint32_t len,uint32_t density,const int32_t *harm,const uint16_t *ctx,uint32_t *rng)
{
    uint32_t blen=len>=16u?16u:len,bars=len/blen;if(!bars)bars=1u;if(bars>4u)bars=4u;
    int32_t n=(int32_t)amb_n(t),base=st_root_base(t,6u);
    int32_t span=clamp(t->p[SN_G_SPAN],4,14);

    /* Choose one of 10 Model:Cycles melodic manners */
    uint32_t style;
    if(density<28u)style=snow_prob(rng,60)?5u:(snow_prob(rng,50)?0u:6u);
    else if(density>72u)style=snow_prob(rng,45)?2u:snow_prob(rng,50)?3u:snow_prob(rng,50)?4u:9u;
    else style=snow_int(rng,0,9);

    /* Base rhythmic motif cell (3..6 notes per bar) */
    static const uint16_t MOTIFS[12]={
        0x0491,0x2449,0x1209,0x0929,0x4489,0x0A11,                   /* syncopated IDM pockets */
        0x1111,0x4925,0x2109,0x0845,0x1421,0x2249                    /* lyrical & dotted cells */
    };
    uint16_t cell_mask=MOTIFS[snow_int(rng,0,11)];
    if(density<35u)cell_mask&=0x1555u;                               /* sparser on low density */
    if(!(cell_mask&1u)&&snow_prob(rng,55))cell_mask|=1u;

    /* Base melodic contour (chord-tone indices: 0=root, 1=3rd, 2=5th, 3=oct, 4=oct+3rd, 5=oct+5th) */
    int32_t mdeg[16]={0},cur=(int32_t)snow_int(rng,0,3);
    for(uint32_t i=0;i<16u;i++)if((cell_mask>>i)&1u){
        mdeg[i]=cur;
        int32_t step=snow_prob(rng,72)?(snow_prob(rng,50)?1:-1):(snow_prob(rng,50)?2:-2);
        cur=clamp(cur+step,-1,5);
    }
    int32_t answer_shift=snow_prob(rng,50)?1:snow_prob(rng,50)?2:-1;
    static const int8_t ARP_SHAPES[6][8]={
        {0,1,2,3,-9},{3,2,1,0,-9},{0,1,2,3,2,1,-9},{0,2,1,3,-9},{0,1,2,4,2,1,-9},{2,1,0,2,3,-9}
    };
    uint32_t arp_sh=snow_int(rng,0,5),arp_len=0,arp_idx=0;
    while(arp_len<8u&&ARP_SHAPES[arp_sh][arp_len]!=-9)arp_len++;
    uint32_t arp_rate=snow_prob(rng,68)?2u:snow_prob(rng,55)?3u:4u;
    int32_t ost_cell[5];uint32_t ost_n=snow_int(rng,3,5);
    for(uint32_t i=0;i<ost_n;i++)ost_cell[i]=(int32_t)snow_int(rng,0,4);
    uint8_t is_arp_step[NSTEP]={0};

    for(uint32_t b=0;b<bars;b++){
        step_t *bar=out+b*blen;
        int32_t r=harm[b],ct[3];
        st_chord_tones(t,base,r,ct,0);
        /* Build 7-element chord ladder across ~2 octaves: ct[0], ct[1], ct[2], ct[0]+n, ct[1]+n, ... */
#define CHORD_LADDER(ti) (ct[((ti)%3+3)%3]+n*((ti)>=0?(ti)/3:-((2-(ti))/3)))

        if(style==2u||(style==3u&&(b&1u))){                          /* SHIMMERING CHORD ARP (or B-bar answer) */
            for(uint32_t i=0;i<blen;i+=arp_rate){
                int32_t ti=ARP_SHAPES[arp_sh][arp_idx%arp_len];arp_idx++;
                int32_t dg=clamp(CHORD_LADDER(ti),-n,span);
                dg=amb_fit(t,base,dg,r,ctx[b]);
                amb_note(&bar[i],i==0u||i==8u?snow_int(rng,86,108):snow_int(rng,58,84));
                bar[i].note[0]=(uint8_t)snow_degree(t,base,dg);
                is_arp_step[b*blen+i]=1;
            }
            continue;
        }
        if(style==4u){                                               /* POLYRHYTHMIC 3-OVER-4 CYCLES */
            uint32_t off=(b*blen)%3u;
            for(uint32_t i=(3u-off)%3u;i<blen;i+=3u){
                if(snow_prob(rng,14))continue;
                int32_t ti=ARP_SHAPES[arp_sh][arp_idx%arp_len];arp_idx++;
                int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(ti),-n,span),r,ctx[b]);
                amb_note(&bar[i],i<3u?snow_int(rng,84,104):snow_int(rng,56,82));
                bar[i].note[0]=(uint8_t)snow_degree(t,base,dg);
                is_arp_step[b*blen+i]=1;
            }
            continue;
        }
        if(style==5u){                                               /* SPARSE BELL DROPLETS ("continuum.") */
            uint32_t cnt=snow_int(rng,2,4);
            for(uint32_t k=0;k<cnt;k++){
                uint32_t at=snow_int(rng,0,blen-1u);
                if(bar[at].time==ST_NOTE)continue;
                int32_t ti=(int32_t)snow_int(rng,1,5);
                int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(ti),-n,span),r,ctx[b]);
                amb_note(&bar[at],snow_int(rng,54,86));
                bar[at].note[0]=(uint8_t)snow_degree(t,base,dg);
            }
            continue;
        }
        if(style==7u){                                               /* CASCADING FALLING PLUCKS */
            uint32_t bursts=snow_int(rng,1,2);
            for(uint32_t q=0;q<bursts;q++){
                uint32_t at=q?snow_int(rng,8,blen>4u?blen-4u:8u):snow_int(rng,0,4);
                uint32_t ln=snow_int(rng,3,4);
                int32_t top=(int32_t)snow_int(rng,3,5);
                for(uint32_t k=0;k<ln&&at+k<blen;k++){
                    int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(top-(int32_t)k),-n,span),r,ctx[b]);
                    amb_note(&bar[at+k],snow_int(rng,56,92)-k*6u);
                    bar[at+k].note[0]=(uint8_t)snow_degree(t,base,dg);
                    is_arp_step[b*blen+at+k]=1;
                }
            }
            continue;
        }
        if(style==9u){                                               /* HYPNOTIC OSTINATO (transposed to chord) */
            for(uint32_t i=0;i<blen;i+=2u){
                if(b==3u&&i>=12u&&snow_prob(rng,45))continue;        /* breathing space at bar 4 end */
                int32_t ti=ost_cell[arp_idx%ost_n];arp_idx++;
                int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(ti),-n,span),r,ctx[b]);
                amb_note(&bar[i],i%4u==0u?snow_int(rng,82,102):snow_int(rng,54,78));
                bar[i].note[0]=(uint8_t)snow_degree(t,base,dg);
                is_arp_step[b*blen+i]=1;
            }
            continue;
        }

        /* Melodic A - A' - B - A'' phrasing (styles 0, 1, 3-even, 6, 8) */
        uint16_t bm=cell_mask;
        int32_t bg[16];memcpy(bg,mdeg,sizeof bg);
        if(b==1u){                                                   /* A': answer second half */
            for(uint32_t i=8u;i<16u;i++)if((bm>>i)&1u)bg[i]+=answer_shift;
        }else if(b==2u){                                             /* B: rhythmic shift + melodic lift */
            if(style==8u){for(uint32_t i=0;i<16u;i++)bg[i]+=2;}      /* upper register answer */
            else{
                uint32_t a=snow_int(rng,1,14);
                if(((bm>>a)&1u)&&!((bm>>(a+1u))&1u)){bm&=~(uint16_t)(1u<<a);bm|=(uint16_t)(1u<<(a+1u));bg[a+1u]=bg[a];}
                uint32_t x=snow_int(rng,0,15);if((bm>>x)&1u)bg[x]+=snow_prob(rng,50)?1:-1;
            }
        }else if(b==3u){                                             /* A'': resolve cleanly onto chord root/5th */
            uint32_t last=16u;for(uint32_t i=0;i<16u;i++)if((bm>>i)&1u)last=i;
            if(last<16u)bg[last]=snow_prob(rng,65)?0:2;
        }

        for(uint32_t i=0;i<blen;i++){
            if(style==3u&&i>=blen/2u){                               /* half-bar arp answer! */
                if((i%2u)!=0u)continue;
                int32_t ti=ARP_SHAPES[arp_sh][arp_idx%arp_len];arp_idx++;
                int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(ti),-n,span),r,ctx[b]);
                amb_note(&bar[i],snow_int(rng,64,90));
                bar[i].note[0]=(uint8_t)snow_degree(t,base,dg);
                is_arp_step[b*blen+i]=1;
                continue;
            }
            if(!((bm>>i)&1u))continue;
            int32_t ti=clamp(bg[i],-2,6);
            int32_t dg=CHORD_LADDER(ti);
            /* Tasteful passing scale step on weak beats (never on beat 1 or 3!) */
            if((i&3u)&&snow_prob(rng,style==6u?35u:16u))dg+=snow_prob(rng,50)?1:-1;
            dg=amb_fit(t,base,clamp(dg,-n,span),r,ctx[b]);
            uint32_t vel=i==0u?snow_int(rng,90,112):snow_prob(rng,16)?snow_int(rng,48,66):snow_int(rng,70,96);
            amb_note(&bar[i],vel);
            bar[i].note[0]=(uint8_t)snow_degree(t,base,dg);
        }
#undef CHORD_LADDER
    }
    /* Musical note lengths: short crisp plucks/arps + occasional expressive sustained lead notes */
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
        if(is_arp_step[i])continue;
        uint32_t gap=1u;while(i+gap<len&&out[i+gap].time==ST_REST)gap++;
        uint32_t hold=style==6u?gap:snow_prob(rng,55)?1u:snow_prob(rng,55)?(gap+1u)/2u:gap;
        if(hold>8u&&style!=6u)hold=8u;
        for(uint32_t j=1;j<hold;j++){memset(&out[i+j],0,sizeof out[i+j]);out[i+j].time=ST_TIE;}
    }
}

/* ============================================================================
 * Main Entry Point: snow_phrase (unified across ALL tracks & modes!)
 * ============================================================================ */
static void snow_phrase(track_t *t,uint32_t channel,uint32_t seed,step_t *out)
{
    uint32_t len=(uint32_t)clamp(t->p[P_SLEN],1,NSTEP),density=(uint32_t)clamp(t->p[SN_G_DENS],0,100);
    uint32_t kind=(uint32_t)t->p[SN_G_KIND];
    uint32_t rng=snow_hash(seed^(channel+1u)*0x9e3779b9u)|1u;
    uint32_t blen=len>=16u?16u:len,bars=len/blen;if(!bars)bars=1u;if(bars>4u)bars=4u;

    memcpy(out,t->step,sizeof t->step);
    memset(stattic_phrase_micro,0,sizeof stattic_phrase_micro);
    if(!density){
        for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
        return;
    }

    /* Extract shared 4-bar chord progression from companion parts (CH leads; BS & SY lock to CH!) */
    int32_t harm[4]={0,0,0,0},n=(int32_t)amb_n(t);
    uint32_t heard=channel==5u?0u:2u,also=channel==6u?0u:0xFFu,have=0;
    for(uint32_t pass=0;pass<2u&&!have;pass++){
        uint32_t k=pass?also:heard;if(k>2u)continue;
        const step_t *ps=amb_part(k);
        int32_t ref_base=st_root_base(t,k==0u?4u:5u);
        for(uint32_t b=0;b<bars;b++){
            uint32_t dm;int32_t low;
            if(!amb_bar(t,ref_base,ps,b,blen,&dm,&low)){harm[b]=b?harm[b-1]:0;continue;}
            have=1;
            harm[b]=k==0u?amb_mod(low,n):amb_root(t,ref_base,dm,low);
        }
    }
    if(channel==5u&&stattic_amb_lead)have=0;                         /* full-scope gen: CH draws fresh progression first */
    if(!have)st_progression(t,harm,bars,&rng);

    uint16_t ctx[4]={0,0,0,0};
    for(uint32_t b=0;b<bars;b++){
        if(channel!=4u)ctx[b]|=amb_pcs(amb_part(0),b,blen);
        if(channel!=5u&&have)ctx[b]|=amb_pcs(amb_part(2),b,blen);
    }

    /* MELODY-only mode (kind == 1): keep user's existing rhythm, regenerate musical pitches in key! */
    if(kind==1u&&snow_hits(t->step,len)!=0){
        int32_t base=st_root_base(t,channel);
        int32_t walk=0,span=clamp(t->p[SN_G_SPAN],4,14);
        for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
            uint32_t b=(i/blen)&3u;
            int32_t r=harm[b],c[3];st_chord_tones(t,base,r,c,0);
            walk=clamp(walk+(int32_t)snow_int(&rng,0,2)-1,-span,span);
            int32_t dg=(i%4u==0u)?c[snow_int(&rng,0,2)]:amb_fit(t,base,r+walk,r,ctx[b]);
            for(uint32_t j=0;j<out[i].n&&j<4u;j++)
                out[i].note[j]=(uint8_t)snow_degree(t,base,dg+(int32_t)j*2);
        }
        return;
    }

    for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
    if(channel==4u)st_gen_bs(t,out,len,density,harm,ctx,&rng);
    else if(channel==5u)st_gen_ch(t,out,len,density,harm,ctx,&rng);
    else st_gen_sy(t,out,len,density,harm,ctx,&rng);

    /* Ensure 64-step patterns always play in both halves and never identically clone bar 1-2 to bar 3-4 */
    if(len==64u){
        uint32_t first=64u,late=0;
        for(uint32_t i=0;i<64u;i++)if(out[i].time==ST_NOTE&&out[i].n){if(first==64u)first=i;if(i>=32u)late=1;}
        if(first==64u){
            first=0;out[0]=(step_t){.time=ST_NOTE,.n=1,.vel=82};
            out[0].note[0]=(uint8_t)snow_degree(t,st_root_base(t,channel),harm[0]);
        }
        if(!late)out[32u+first%32u]=out[first];
        if(!memcmp(out,out+32,32u*sizeof *out)){
            uint32_t at=48u;while(at<64u&&!(out[at].time==ST_NOTE&&out[at].n))at++;
            if(at<64u&&channel==6u)out[at].note[0]=(uint8_t)snow_degree(t,out[at].note[0],2);
            else if(at<56u&&out[at+8u].time!=ST_NOTE){out[at+8u]=out[at];out[at+8u].vel=(uint8_t)(out[at].vel*3u/4u);}
            else if(at<64u)out[at].vel=(uint8_t)(out[at].vel>24u?out[at].vel-16u:out[at].vel+16u);
        }
    }

    /* Subtle Model:Cycles human microtiming & swing pocket */
    uint32_t human=(uint32_t)(t->p[SN_G_HUMAN]+9)/10u;
    if(human>3u)human=3u;
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
        int32_t m=(int32_t)snow_int(&rng,0,human*2u)-(int32_t)human;
        if((i&1u)&&channel!=4u)m+=1;                                 /* gentle offbeat pocket */
        stattic_phrase_micro[i]=(int8_t)clamp(m,NUDGE_MIN,NUDGE_MAX);
    }
}
