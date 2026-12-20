/* SPDX-License-Identifier: GPL-3.0-only
 * Model:Cycles / epow6oow IDM & Braindance Harmony, Bass & Melody Engine for STATTIC.
 * Inspired by Autechre, Boards of Canada, Aphex Twin (SAW), Rei Harakami & Cycles-core.
 * 100% root-anchored & scale-size-aware across all 35 scales & 12 roots; zero Latin-pop cliches.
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

/* True tonic base note for a track: ALWAYS pitch class P_ROOT in the track's ideal octave */
static int32_t st_root_base(const track_t *t,uint32_t channel)
{
    int32_t root=(t->p[P_ROOT]%12+12)%12;
    int32_t oct_shift=(t->p[SN_G_BASE]-60)/12;
    int32_t oct=channel==6u?5:4;
    int32_t note=(oct+oct_shift)*12+root;
    if(channel==6u&&note>72)note-=12;
    if(channel==5u&&note>57)note-=12;
    return clamp(note,24,96);
}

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

static int amb_rubs(uint16_t a,uint16_t ctx)
{
    if(a&ctx)return 0;
    uint16_t near=(uint16_t)(((a<<1)|(a>>11)|(a>>1)|(a<<11))&0xFFFu);
    return (near&ctx)!=0;
}

/* Warp / Boards of Canada / Aphex melancholic chord voicings (sus2, min7/maj7 drop-5, open 5th+9th, triads).
 * 100% scale-size-aware across 5-, 6-, 7-, and 8+ note scales! */
static void st_chord_tones(const track_t *t,int32_t base,int32_t r,int32_t *out,uint32_t colour)
{
    int32_t n=(int32_t)amb_n(t);
    out[0]=r;
    if(n==7){
        if(colour==1u){out[1]=r+1;out[2]=r+4;}                       /* nostalgic sus2 */
        else if(colour==2u){out[1]=r+2;out[2]=r+6;}                  /* dreamy min7 / maj7 (drop-5) */
        else if(colour==3u){out[1]=r+4;out[2]=r+8;}                  /* open 5th + 9th (Aphex SAW / BoC!) */
        else{out[1]=r+2;out[2]=r+4;}
        int32_t n0=snow_degree(t,base,out[0]),n1=snow_degree(t,base,out[1]),n2=snow_degree(t,base,out[2]);
        if(n1-n0==1||n2-n1==1||(n2-n0)%12==11){out[1]=r+2;out[2]=r+4;}
    }else if(n==5){
        out[1]=r+(colour==1u?1:2);
        out[2]=r+(colour==2u?4:3);
        int32_t n0=snow_degree(t,base,out[0]),n1=snow_degree(t,base,out[1]),n2=snow_degree(t,base,out[2]);
        if(n1-n0==1)out[1]=r+2;
        if(n2-n1==1)out[2]=r+4;
    }else{
        int32_t n0=snow_degree(t,base,r),b1=r+1,b2=r+2,s1=99,s2=99;
        for(int32_t d=1;d<n;d++){
            int32_t iv=snow_degree(t,base,r+d)-n0;
            int32_t e1=iv==3?0:iv==4?1:iv==5?2:iv==2?3:20;
            int32_t e2=iv==7?0:iv==10?1:iv==9?2:iv==8?3:iv==5?4:20;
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

/* Melancholic, nostalgic, hypnotic Warp / Boards of Canada / Aphex / epow6oow progressions */
static void st_progression(const track_t *t,int32_t *h,uint32_t bars,uint32_t *rng)
{
    static const uint8_t P7[12][4]={
        {0,0,5,5},{0,5,3,3},{0,3,5,4},{0,6,5,6},{0,2,5,3},{0,0,3,5},
        {0,5,2,6},{0,4,5,3},{1,4,0,5},{0,3,0,5},{0,5,0,6},{0,0,6,5}
    };
    static const uint8_t P5[8][4]={
        {0,0,3,3},{0,3,2,4},{0,2,3,4},{0,4,3,2},{0,0,2,3},{0,3,0,4},{0,2,0,3},{0,1,3,2}
    };
    int32_t n=(int32_t)amb_n(t);
    if(n==5){
        uint32_t pick=snow_int(rng,0,7);
        for(uint32_t b=0;b<bars;b++)h[b]=P5[pick][b&3u];
    }else if(n==7){
        uint32_t pick=snow_int(rng,0,11);
        int32_t base=st_root_base(t,5u);
        for(uint32_t b=0;b<bars;b++){
            int32_t r=P7[pick][b&3u];
            int32_t iv5=snow_degree(t,base,r+4)-snow_degree(t,base,r);
            if(iv5==6)r=(b&1u)?3:0;
            h[b]=r;
        }
    }else{
        uint32_t pick=snow_int(rng,0,11);
        for(uint32_t b=0;b<bars;b++)h[b]=(int32_t)((uint32_t)P7[pick][b&3u]*(uint32_t)n/7u)%n;
    }
}

static uint8_t stattic_amb_lead;
static void amb_note(step_t *s,uint32_t vel){*s=(step_t){.time=ST_NOTE,.n=1,.vel=(uint8_t)vel};}

/* ============================================================================
 * CH (Track 2): Warm Nostalgic IDM / BoC / Aphex SAW / Dub-Techno Chords
 * ZERO Latin-pop stabs! Hazy sustains, asymmetric bar-crossing changes, dub hits,
 * delicate Rei Harakami broken voicings, and polymetric 7-step drifts.
 * ============================================================================ */
static void st_gen_ch(track_t *t,step_t *out,uint32_t len,uint32_t density,const int32_t *harm,const uint16_t *ctx,uint32_t *rng)
{
    uint32_t blen=len>=16u?16u:len,bars=len/blen;if(!bars)bars=1u;if(bars>4u)bars=4u;
    int32_t n=(int32_t)amb_n(t),base=st_root_base(t,5u);
    uint32_t style;
    if(density<30u)style=snow_prob(rng,60)?0u:snow_prob(rng,50)?1u:3u;
    else if(density>72u)style=snow_prob(rng,45)?4u:snow_prob(rng,50)?5u:6u;
    else style=snow_int(rng,0,7);

    /* Favor nostalgic BoC/SAW colours (sus2, 7th, open 5+9) 70% of the time */
    uint32_t colour=snow_prob(rng,70)?snow_int(rng,1,3):0u;
    int32_t last[3]={0,2,4};uint32_t lastn=0;
    uint8_t short_bar[4]={0,0,0,0};
    uint32_t poly_len=snow_prob(rng,55)?7u:5u;

    for(uint32_t b=0;b<bars;b++){
        step_t *bar=out+b*blen;
        uint32_t st=style;
        if(b==2u&&bars==4u&&snow_prob(rng,30)&&harm[2]==harm[0]){
            memcpy(bar,out,blen*sizeof *out);short_bar[b]=short_bar[0];continue;
        }
        int32_t r=harm[b],c[3];
        st_chord_tones(t,base,r,c,colour);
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
        for(uint32_t k=0;k<3u;k++)best[k]=amb_fit(t,base,best[k],r,ctx[b]);
        for(uint32_t a=1;a<3u;a++)for(uint32_t j=a;j>0&&best[j-1u]>best[j];j--){int32_t tmp=best[j];best[j]=best[j-1u];best[j-1u]=tmp;}
        memcpy(last,best,sizeof last);lastn=3u;

        uint8_t notes[3];
        for(uint32_t k=0;k<3u;k++)notes[k]=(uint8_t)snow_degree(t,base,best[k]);
        uint32_t m=1u;
        if(notes[1]!=notes[0])notes[m++]=notes[1];
        if(notes[2]!=notes[0]&&notes[2]!=notes[1])notes[m++]=notes[2];

#define CH_PUT(pos_,vel_,cnt_) do{uint32_t p_=(pos_);if(p_<blen){\
            bar[p_]=(step_t){.time=ST_NOTE,.n=(uint8_t)(cnt_),.vel=(uint8_t)(vel_)};\
            for(uint32_t q_=0;q_<(cnt_);q_++)bar[p_].note[q_]=notes[q_];}}while(0)

        switch(st){
        case 0:                                                      /* 2-BAR CONTINUUM DRIFT */
            if((b&1u)&&harm[b]==harm[b-1u])break;
            CH_PUT(0,snow_int(rng,56,78),m);
            break;
        case 1:                                                      /* 1-BAR SUSTAINED WARM PAD */
            CH_PUT(0,snow_int(rng,60,82),m);
            if(blen>12u&&snow_prob(rng,25))CH_PUT(12,snow_int(rng,44,62),m);
            break;
        case 2:{                                                     /* ASYMMETRIC BAR-CROSSING CHORDS (BoC/Autechre) */
            if(b==0u)CH_PUT(0,snow_int(rng,62,82),m);
            else if(b==1u)CH_PUT(snow_prob(rng,55)?6u:10u,snow_int(rng,52,74),m);
            else if(b==2u)CH_PUT(snow_prob(rng,55)?0u:4u,snow_int(rng,58,78),m);
            else CH_PUT(snow_prob(rng,50)?8u:12u,snow_int(rng,48,68),m);
            break;}
        case 3:{                                                     /* SPARSE DUB / MINIMAL FM CHORD (echo space) */
            uint32_t at=b==0u?0u:(snow_prob(rng,50)?10u:snow_prob(rng,50)?6u:12u);
            CH_PUT(at,snow_int(rng,64,86),m);
            short_bar[b]=1;
            break;}
        case 4:{                                                     /* REI HARAKAMI DELICATE BROKEN VOICING */
            static const uint8_t pos[4]={0,3,7,12};
            for(uint32_t i=0;i<4u&&pos[i]<blen;i++){
                if(i>0&&snow_prob(rng,28))continue;
                amb_note(&bar[pos[i]],i==0u?snow_int(rng,66,84):snow_int(rng,44,68));
                bar[pos[i]].note[0]=notes[i%m];
            }
            break;}
        case 5:{                                                     /* POLYMETRIC 5/7-STEP FLOATING CELL */
            for(uint32_t i=0;i<blen;i++){
                uint32_t gs=b*blen+i;
                if((gs%poly_len)==0u){
                    CH_PUT(i,i==0u?snow_int(rng,64,84):snow_int(rng,46,68),(gs/poly_len)%2u?m:(m>=2u?2u:1u));
                }
            }
            short_bar[b]=1;
            break;}
        case 6:                                                      /* BREATHING HALF-BAR PULSE */
            CH_PUT(0,snow_int(rng,62,82),m);
            if(blen>10u){
                uint32_t at=snow_prob(rng,55)?10u:8u;
                bar[at]=(step_t){.time=ST_NOTE,.n=(uint8_t)(m>=2u?2u:1u),.vel=(uint8_t)snow_int(rng,42,62)};
                bar[at].note[0]=notes[m>=2u?1u:0u];
                if(m>=2u)bar[at].note[1]=notes[m-1u];
            }
            break;
        default:{                                                    /* NOSTALGIC OPEN FIFTHS + SLOW TOP DRIFT */
            uint32_t dn=m>=2u?2u:1u;
            CH_PUT(0,snow_int(rng,58,78),dn);
            if(blen>12u){
                uint32_t at=snow_prob(rng,50)?7u:11u;
                amb_note(&bar[at],snow_int(rng,46,66));
                bar[at].note[0]=notes[m-1u];
            }
            break;}
        }
#undef CH_PUT
    }
    if(out[0].time!=ST_NOTE){
        int32_t c[3];st_chord_tones(t,base,harm[0],c,colour);
        out[0]=(step_t){.time=ST_NOTE,.n=3,.vel=70};
        for(uint32_t k=0;k<3u;k++)out[0].note[k]=(uint8_t)snow_degree(t,base,c[k]);
    }
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
        uint32_t b=(i/blen)&3u;
        uint32_t hold=short_bar[b]?snow_int(rng,2,4):len;
        for(uint32_t j=1;j<hold&&i+j<len&&out[i+j].time==ST_REST;j++){
            memset(&out[i+j],0,sizeof out[i+j]);out[i+j].time=ST_TIE;
        }
    }
}

/* ============================================================================
 * BS (Track 0): Deep Warm Hypnotic Sub, Braindance & Polymetric Cycles Bass
 * ZERO Latin tumbao! Deep sub sustains, asymmetric IDM anchors, BoC walks,
 * minimal dub pulses, and 5/7-step polymetric cycles.
 * ============================================================================ */
static void st_gen_bs(track_t *t,step_t *out,uint32_t len,uint32_t density,const int32_t *harm,const uint16_t *ctx,uint32_t *rng)
{
    uint32_t blen=len>=16u?16u:len,bars=len/blen;if(!bars)bars=1u;if(bars>4u)bars=4u;
    int32_t n=(int32_t)amb_n(t),base=st_root_base(t,4u);
    uint32_t style;
    if(density<30u)style=snow_prob(rng,55)?0u:5u;
    else if(density>72u)style=snow_prob(rng,45)?4u:snow_prob(rng,50)?6u:3u;
    else style=snow_int(rng,0,7);

    uint8_t short_bar[4]={0,0,0,0};
    int32_t prev=harm[0]>n/2?harm[0]-n:harm[0];
    uint32_t poly_len=snow_prob(rng,55)?7u:5u;

    for(uint32_t b=0;b<bars;b++){
        step_t *bar=out+b*blen;
        uint32_t st=style;
        if(b==2u&&bars==4u&&snow_prob(rng,30)&&harm[2]==harm[0]){
            memcpy(bar,out,blen*sizeof *out);short_bar[b]=short_bar[0];continue;
        }
        int32_t r=harm[b],d=r;
        if(d-prev>n/2)d-=n;else if(prev-d>n/2)d+=n;
        if(d>n-2)d-=n;
        if(d<-(n-1))d+=n;
        prev=d;
        int32_t nx=b+1u<bars?harm[b+1u]:harm[0];
        if(nx-d>n/2)nx-=n;else if(d-nx>n/2)nx+=n;
        int32_t c[3];st_chord_tones(t,base,r,c,0);
        int32_t fifth=d+(c[2]-c[0]),third=d+(c[1]-c[0]);

#define BPUT(pos_,deg_,vel_) do{uint32_t p_=(pos_);if(p_<blen){\
            amb_note(&bar[p_],(vel_));\
            bar[p_].note[0]=(uint8_t)snow_degree(t,base,amb_fit(t,base,(deg_),r,ctx[b]));}}while(0)

        switch(st){
        case 0:                                                      /* DEEP CONTINUUM SUB */
            BPUT(0,d,snow_int(rng,88,108));
            if(blen>12u&&snow_prob(rng,40))BPUT(snow_prob(rng,60)?12u:14u,snow_prob(rng,60)?fifth:nx,snow_int(rng,64,84));
            break;
        case 1:                                                      /* ASYMMETRIC BRAINDANCE SUB + SLIDE */
            BPUT(0,d,snow_int(rng,90,110));
            if(blen>11u&&snow_prob(rng,70)){
                uint32_t at=snow_prob(rng,50)?7u:11u;
                BPUT(at,snow_prob(rng,65)?d:fifth,snow_int(rng,68,90));
                if(snow_prob(rng,35))bar[at].flags|=SF_SLIDE;
            }
            if(blen>14u&&snow_prob(rng,50))BPUT(14,snow_prob(rng,55)?d+n:nx,snow_int(rng,62,84));
            break;
        case 2:                                                      /* BOARDS OF CANADA WARM WALK */
            BPUT(0,d,snow_int(rng,86,106));
            if(blen>8u)BPUT(8,snow_prob(rng,55)?third:fifth,snow_int(rng,72,92));
            if(blen>12u&&snow_prob(rng,55))BPUT(12,fifth,snow_int(rng,68,88));
            if(blen>14u&&snow_prob(rng,45))BPUT(14,nx+(nx>=d?-1:1),snow_int(rng,60,80));
            break;
        case 3:                                                      /* MINIMAL DUB / HYPNOTIC PULSE */
            BPUT(0,d,snow_int(rng,88,108));
            if(blen>10u&&snow_prob(rng,75))BPUT(10,d,snow_int(rng,72,94));
            if(blen>14u&&snow_prob(rng,35))BPUT(14,fifth,snow_int(rng,58,78));
            short_bar[b]=1;
            break;
        case 4:                                                      /* POLYMETRIC 5/7-STEP CYCLES BASS */
            for(uint32_t i=0;i<blen;i++){
                uint32_t gs=b*blen+i;
                if((gs%poly_len)==0u){
                    uint32_t idx=(gs/poly_len)%3u;
                    BPUT(i,idx==0u?d:idx==1u?fifth:d+n,idx==0u?snow_int(rng,88,108):snow_int(rng,64,88));
                }
            }
            short_bar[b]=1;
            break;
        case 5:                                                      /* 2-BAR DEEP MEDITATIVE PEDAL */
            if((b&1u)&&harm[b]==harm[b-1u])break;
            BPUT(0,d,snow_int(rng,84,104));
            if(blen>14u&&snow_prob(rng,30))BPUT(14,d+n,snow_int(rng,54,74));
            break;
        case 6:                                                      /* DARK ELECTRO / ACID IDM LINE */
            for(uint32_t i=0;i<blen;i++)if(!i||((i==7u||i==10u||i==13u||i==15u)&&snow_prob(rng,58))){
                uint32_t q=snow_int(rng,0,99);
                int32_t deg=q<55u?d:q<78u?d+n:fifth;
                BPUT(i,deg,i==0u?snow_int(rng,92,112):snow_int(rng,60,88));
                if(i+1u<blen&&snow_prob(rng,22)){bar[i].flags|=SF_SLIDE;bar[i+1u].time=ST_TIE;i++;}
            }
            short_bar[b]=1;
            break;
        default:                                                     /* SPARSE FLOATING PULSE (0, 6, 12) */
            BPUT(0,d,snow_int(rng,86,106));
            if(blen>6u&&snow_prob(rng,60))BPUT(6,fifth,snow_int(rng,66,86));
            if(blen>12u&&snow_prob(rng,55))BPUT(12,d,snow_int(rng,70,90));
            short_bar[b]=1;
            break;
        }
#undef BPUT
    }
    if(out[0].time!=ST_NOTE&&out[2].time!=ST_NOTE){
        amb_note(&out[0],94);out[0].note[0]=(uint8_t)snow_degree(t,base,harm[0]>n/2?harm[0]-n:harm[0]);
    }
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
        uint32_t b=(i/blen)&3u;
        uint32_t hold=short_bar[b]?snow_int(rng,2,3):len;
        for(uint32_t j=1;j<hold&&i+j<len&&out[i+j].time==ST_REST;j++){
            memset(&out[i+j],0,sizeof out[i+j]);out[i+j].time=ST_TIE;
        }
    }
}

/* ============================================================================
 * SY (Track 1): Polymetric Cycles Cells, Rei Harakami Flurries, Aphex/SAW Melodies,
 * Autechre Pointillism & Boards of Canada Nostalgic Motifs.
 * ============================================================================ */
static void st_gen_sy(track_t *t,step_t *out,uint32_t len,uint32_t density,const int32_t *harm,const uint16_t *ctx,uint32_t *rng)
{
    uint32_t blen=len>=16u?16u:len,bars=len/blen;if(!bars)bars=1u;if(bars>4u)bars=4u;
    int32_t n=(int32_t)amb_n(t),base=st_root_base(t,6u);
    int32_t span=clamp(t->p[SN_G_SPAN],4,14);

    uint32_t style;
    if(density<28u)style=snow_prob(rng,55)?3u:2u;
    else if(density>72u)style=snow_prob(rng,45)?0u:snow_prob(rng,50)?5u:7u;
    else style=snow_prob(rng,22)?7u:snow_int(rng,0,6);

    /* Polymetric cell length (5, 7, or 9 steps — quintessential Model:Cycles trick!)
     * Strictly <= 44% density so polymetric FM pings breathe into delay/reverb. */
    static const uint8_t POLY_M[3]={5,7,9};
    uint32_t poly_n=POLY_M[snow_int(rng,0,2)];
    int32_t pcell[9];uint8_t pon[9]={0};
    uint32_t poly_max=(poly_n-1u)/2u;                                /* 2/5, 3/7, 4/9 -> <= 44% */
    pon[0]=1u;
    for(uint32_t k=1u;k<poly_max;k++){
        uint32_t pos=1u+snow_int(rng,0,poly_n-2u);
        for(uint32_t tries=0;tries<poly_n&&pon[pos];tries++)pos=1u+(pos%(poly_n-1u));
        pon[pos]=1u;
    }
    for(uint32_t i=0;i<poly_n;i++)pcell[i]=(int32_t)snow_int(rng,0,5);

    /* Asymmetric IDM rhythmic motif cells (NOT pop 4/4 clichés) */
    static const uint16_t MOTIFS[8]={
        0x0841,0x2091,0x4209,0x0485,0x1049,0x2405,0x0911,0x40A1
    };
    uint16_t cell_mask=MOTIFS[snow_int(rng,0,7)];
    if(density<35u)cell_mask&=0x1555u;
    int32_t mdeg[16]={0},cur=(int32_t)snow_int(rng,0,3);
    for(uint32_t i=0;i<16u;i++)if((cell_mask>>i)&1u){
        mdeg[i]=cur;
        int32_t step=snow_prob(rng,65)?(snow_prob(rng,50)?1:-1):(snow_prob(rng,50)?2:-2);
        cur=clamp(cur+step,-1,5);
    }
    static const int8_t ARP_SHAPES[5][8]={
        {0,2,3,4,-9},{4,2,1,0,-9},{0,1,3,2,4,-9},{3,0,2,4,-9},{0,2,4,2,1,-9}
    };
    uint32_t arp_sh=snow_int(rng,0,4),arp_len=0,arp_idx=0;
    while(arp_len<8u&&ARP_SHAPES[arp_sh][arp_len]!=-9)arp_len++;
    uint8_t is_short[NSTEP]={0};

    for(uint32_t b=0;b<bars;b++){
        step_t *bar=out+b*blen;
        int32_t r=harm[b],ct[3];
        st_chord_tones(t,base,r,ct,0);
#define CHORD_LADDER(ti) (ct[((ti)%3+3)%3]+n*((ti)>=0?(ti)/3:-((2-(ti))/3)))

        if(style==0u){                                               /* POLYMETRIC CYCLES CELL (5/7/9 steps!) */
            for(uint32_t i=0;i<blen;i++){
                uint32_t gs=b*blen+i,idx=gs%poly_n;
                if(!pon[idx])continue;
                int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(pcell[idx]),-n,span),r,ctx[b]);
                amb_note(&bar[i],idx==0u?snow_int(rng,84,104):snow_int(rng,52,80));
                bar[i].note[0]=(uint8_t)snow_degree(t,base,dg);
                is_short[gs]=1;
            }
            continue;
        }
        if(style==1u){                                               /* REI HARAKAMI CRYSTALLINE FLURRIES */
            if(b==2u&&snow_prob(rng,35))continue;                    /* atmospheric pause */
            uint32_t at=snow_int(rng,0,blen>5u?blen-5u:0u),ln=snow_int(rng,3,5);
            int32_t start=(int32_t)snow_int(rng,1,4),dir=snow_prob(rng,55)?-1:1;
            for(uint32_t k=0;k<ln&&at+k<blen;k++){
                int32_t ti=clamp(start+(int32_t)k*dir,0,5);
                int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(ti),-n,span),r,ctx[b]);
                amb_note(&bar[at+k],snow_int(rng,58,92)-(k*5u));
                bar[at+k].note[0]=(uint8_t)snow_degree(t,base,dg);
                is_short[b*blen+at+k]=1;
            }
            continue;
        }
        if(style==3u){                                               /* AUTECHRE MICRO-POINTILLISM */
            static const uint8_t slots[6]={0,3,7,11,14,15};
            for(uint32_t k=0;k<6u;k++)if(slots[k]<blen&&snow_prob(rng,28u+density/3u)){
                int32_t ti=(int32_t)snow_int(rng,0,5);
                int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(ti),-n,span),r,ctx[b]);
                amb_note(&bar[slots[k]],snow_int(rng,54,94));
                bar[slots[k]].note[0]=(uint8_t)snow_degree(t,base,dg);
                is_short[b*blen+slots[k]]=1;
            }
            continue;
        }
        if(style==5u){                                               /* FLOATING 3-OVER-4 HYPNOTIC ARP */
            uint32_t off=(b*blen)%3u;
            for(uint32_t i=(3u-off)%3u;i<blen;i+=3u){
                if(snow_prob(rng,22))continue;                       /* breathing rests */
                int32_t ti=ARP_SHAPES[arp_sh][arp_idx%arp_len];arp_idx++;
                int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(ti),-n,span),r,ctx[b]);
                amb_note(&bar[i],i<3u?snow_int(rng,80,100):snow_int(rng,52,78));
                bar[i].note[0]=(uint8_t)snow_degree(t,base,dg);
                is_short[b*blen+i]=1;
            }
            continue;
        }
        if(style==7u){                                               /* BROKEN GLASS OSTINATO (8ths w/ drops) */
            for(uint32_t i=0;i<blen;i+=2u){
                if(snow_prob(rng,28))continue;
                int32_t ti=ARP_SHAPES[arp_sh][arp_idx%arp_len];arp_idx++;
                int32_t dg=amb_fit(t,base,clamp(CHORD_LADDER(ti),-n,span),r,ctx[b]);
                amb_note(&bar[i],i%4u==0u?snow_int(rng,80,100):snow_int(rng,50,76));
                bar[i].note[0]=(uint8_t)snow_degree(t,base,dg);
                is_short[b*blen+i]=1;
            }
            continue;
        }

        /* Melancholic Singing Lead / BoC Nostalgic Motif / Counterpoint (styles 2, 4, 6) */
        uint16_t bm=cell_mask;
        int32_t bg[16];memcpy(bg,mdeg,sizeof bg);
        if(b==1u){for(uint32_t i=8u;i<16u;i++)if((bm>>i)&1u)bg[i]+=(snow_prob(rng,50)?1:-1);}
        else if(b==2u){
            if(style==6u){for(uint32_t i=0;i<16u;i++)bg[i]+=2;}      /* upper-octave echo */
            else{uint32_t x=snow_int(rng,0,15);if((bm>>x)&1u)bg[x]+=snow_prob(rng,50)?1:-1;}
        }else if(b==3u){
            uint32_t last=16u;for(uint32_t i=0;i<16u;i++)if((bm>>i)&1u)last=i;
            if(last<16u)bg[last]=snow_prob(rng,65)?0:2;
        }
        for(uint32_t i=0;i<blen;i++)if((bm>>i)&1u){
            int32_t ti=clamp(bg[i],-1,5);
            int32_t dg=CHORD_LADDER(ti);
            if((i&3u)&&snow_prob(rng,style==2u?32u:18u))dg+=snow_prob(rng,50)?1:-1;
            dg=amb_fit(t,base,clamp(dg,-n,span),r,ctx[b]);
            amb_note(&bar[i],i==0u?snow_int(rng,84,104):snow_int(rng,56,88));
            bar[i].note[0]=(uint8_t)snow_degree(t,base,dg);
        }
#undef CHORD_LADDER
    }
    /* Ensure SY plays at least a few notes even on sparse pointillism */
    uint32_t any=0;for(uint32_t i=0;i<len;i++)any+=out[i].time==ST_NOTE&&out[i].n;
    if(!any){amb_note(&out[0],80);out[0].note[0]=(uint8_t)snow_degree(t,base,harm[0]+n);}
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
        if(is_short[i])continue;
        uint32_t gap=1u;while(i+gap<len&&out[i+gap].time==ST_REST)gap++;
        uint32_t hold=style==2u?gap:snow_prob(rng,50)?1u:(gap+1u)/2u;
        if(hold>10u&&style!=2u)hold=10u;
        for(uint32_t j=1;j<hold;j++){memset(&out[i+j],0,sizeof out[i+j]);out[i+j].time=ST_TIE;}
    }
}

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
    if(channel==5u&&stattic_amb_lead)have=0;
    if(!have)st_progression(t,harm,bars,&rng);

    uint16_t ctx[4]={0,0,0,0};
    for(uint32_t b=0;b<bars;b++){
        if(channel!=4u)ctx[b]|=amb_pcs(amb_part(0),b,blen);
        if(channel!=5u&&have)ctx[b]|=amb_pcs(amb_part(2),b,blen);
    }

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

    if(len==64u){
        uint32_t first=64u,late=0;
        for(uint32_t i=0;i<64u;i++)if(out[i].time==ST_NOTE&&out[i].n){if(first==64u)first=i;if(i>=32u)late=1;}
        if(first==64u){
            first=0;out[0]=(step_t){.time=ST_NOTE,.n=1,.vel=80};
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

    uint32_t human=(uint32_t)(t->p[SN_G_HUMAN]+9)/10u;
    if(human>3u)human=3u;
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
        int32_t m=(int32_t)snow_int(&rng,0,human*2u)-(int32_t)human;
        stattic_phrase_micro[i]=(int8_t)clamp(m,NUDGE_MIN,NUDGE_MAX);
    }
}
