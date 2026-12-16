/* SPDX-License-Identifier: GPL-3.0-only
 * Snow 0.4: role-aware random phrases and a separate parameter-lock generator.
 * Interaction reference: the user's Grbox.html (GEN RND / GEN PARM / PARM AMT).
 * All generation runs in the main loop. Only bounded state copies disable IRQs. */
static int8_t stattic_phrase_micro[NSTEP];
static int32_t scale_snap(const track_t *t,int32_t note)
{
    uint32_t mask=scale_mask(t);int32_t root=t->p[P_ROOT];
    while(note>0&&!((mask>>((uint32_t)(note-root+120)%12u))&1u))note--;
    return note;
}
#define NUDGE_MIN MICRO_MIN
#define NUDGE_MAX MICRO_MAX
#define SN_G_LOCKS SN_G_STYLE

static uint32_t snow_rand(uint32_t *state){uint32_t x=*state;x^=x<<13;x^=x>>17;x^=x<<5;return *state=x;}
static uint32_t snow_hash(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
static uint32_t snow_seed(const track_t *t){return (uint32_t)t->p[SN_G_SEED]|(uint32_t)t->p[SN_G_SEED_B]<<7|(uint32_t)t->p[SN_G_SEED_C]<<14|(uint32_t)t->p[SN_G_SEED_D]<<21;}
static uint32_t snow_next_seed(uint32_t s){return (s+0x09e3779bu)&0x0fffffffu;} /* 268 million states */
static void snow_seed_put(track_t *t,uint32_t s){t->p[SN_G_SEED]=s&127u;t->p[SN_G_SEED_B]=(s>>7)&127u;t->p[SN_G_SEED_C]=(s>>14)&127u;t->p[SN_G_SEED_D]=(s>>21)&127u;}
static int32_t snow_degree(const track_t *t,int32_t base,int32_t degree)
{
    uint32_t mask=scale_mask(t),root=(uint32_t)t->p[P_ROOT]%12u;
    int32_t note=scale_snap(t,clamp(base,0,127)),dir=degree<0?-1:1;
    while(note<0)note+=12;
    int32_t valid=note;
    uint32_t n=(uint32_t)(degree<0?-degree:degree);
    while(n && note>0 && note<127) {
        note+=dir;
        if((mask>>((uint32_t)(note+12-(int32_t)root)%12u))&1u){n--;valid=note;}
    }
    return clamp(valid,0,127);
}

static uint32_t snow_int(uint32_t *r,uint32_t lo,uint32_t hi){return lo+snow_rand(r)%(hi-lo+1u);}
static int snow_prob(uint32_t *r,uint32_t pct){return snow_rand(r)%100u<pct;}
static void snow_euclid(step_t *s,uint32_t len,uint32_t pulses,uint32_t offset,uint32_t *rng,uint32_t lo,uint32_t hi)
{
    uint32_t bucket=0;
    for(uint32_t i=0;i<len;i++) {
        bucket+=pulses;
        if(bucket>=len){bucket-=len;uint32_t at=(i+offset)%len;s[at].time=ST_NOTE;s[at].n=1;s[at].vel=(uint8_t)snow_int(rng,lo,hi);}
    }
}
static uint32_t snow_pulses(uint32_t *r,uint32_t low,uint32_t high,uint32_t len,uint32_t density)
{
    uint32_t base=(snow_int(r,low,high)*len+16u)/32u;if(!base)base=1;
    return density<=50u?(base*density+25u)/50u:base+((len-base)*(density-50u)+25u)/50u;
}
static uint64_t snow_hits(const step_t *s,uint32_t len){uint64_t m=0;for(uint32_t i=0;i<len;i++)if(s[i].time==ST_NOTE&&s[i].n)m|=(uint64_t)1u<<i;return m;}
/* Four independently varied bars. Only bar 1 -> bar 3 may repeat. Retain
 * explicit 0/100% density and MELODY's user-owned rhythm in snow_phrase. */
static void snow_four_bars(step_t *out,uint32_t channel,uint32_t *rng,int repeat13)
{
    uint32_t masks[4];
    for(uint32_t b=0;b<4;b++){
        step_t *bar=out+b*16u;
        if(b==2u&&repeat13)memcpy(bar,out,16u*sizeof *out);
        uint32_t start=snow_int(rng,0,15);
        for(uint32_t attempt=0;attempt<17u;attempt++){
            uint32_t mask=(uint32_t)snow_hits(bar,16),same=!mask;
            for(uint32_t p=0;p<b;p++)if(!(b==2u&&p==0u)&&mask==masks[p])same=1;
            if(!same){masks[b]=mask;break;}
            uint32_t at=(start+attempt*5u)&15u;
            if(channel==5u)at=(at&3u)*4u;
            if(channel==0u&&!at)at=15u;      /* Keep the kick's downbeat foundation. */
            memset(&bar[at],0,sizeof bar[at]);
            if(!(mask&(1u<<at))){bar[at].time=ST_NOTE;bar[at].n=1;bar[at].vel=(uint8_t)snow_int(rng,channel==2u?45:80,115);}
            else bar[at].time=ST_REST;
        }
        masks[b]=(uint32_t)snow_hits(bar,16);
    }
}
/* (2026-11-09, the owner: an AMBIENT generator next to the energetic one, GENERATE = AMBIENT in EVOLVE)
 * (2026-11-10, the owner: "variety without end, but harmony and the style kept") Few, long, slow notes, and
 * the parts listen to each other. Every bar has a chord of the scale: CH builds it over the bass it hears
 * (on the bass's note, or with the bass as its third or fifth), BS plays under the chords it hears (their
 * root, sometimes the third or the fifth), SY sings over CH's chords (or BS's), chord notes on its strong
 * beats. A part with nobody to hear walks a progression of its own, drawn anew each time. Then each part
 * draws its manner: BS whole notes, a fifth on the 3, a walk into the next bar, a dub figure, octaves, a
 * pickup, a drone; CH held, struck again, broken, floated, held over two bars, voiced next to the chord
 * before, sometimes with a 7th or suspended; SY a motif (one of 24 rhythms, ten shapes) developed bar by
 * bar: moved to the next chord, turned upside down, shifted, cut short, answered an octave up, rested or
 * replaced. Bar 3 may return bar 1. Every note is tied on (SY: a while) */
static uint32_t amb_n(const track_t *t){uint32_t m=scale_mask(t),n=0;for(uint32_t i=0;i<12u;i++)n+=(m>>i)&1u;return n?n:7u;}
static int32_t amb_mod(int32_t d,int32_t n){d%=n;return d<0?d+n:d;}
static int32_t amb_deg(const track_t *t,int32_t note)        /* scale steps from the BASE NOTE */
{
    uint32_t mask=scale_mask(t),root=(uint32_t)t->p[P_ROOT]%12u;
    int32_t base=scale_snap(t,clamp(t->p[SN_G_BASE],0,127)),d=0;note=scale_snap(t,clamp(note,0,127));
    if(note>=base){for(int32_t x=base+1;x<=note;x++)if((mask>>((uint32_t)(x+120-(int32_t)root)%12u))&1u)d++;}
    else for(int32_t x=base-1;x>=note;x--)if((mask>>((uint32_t)(x+120-(int32_t)root)%12u))&1u)d--;
    return d;
}
static const step_t *amb_part(uint32_t k)                     /* what a part plays (a pattern waiting first) */
{
    const stattic_change_t *q=&stattic_change[k];
    return q->armed&&(q->what&ST_CHANGE_PATTERN)?q->value.pattern.step:trk[k].step;
}
/* the degrees (mod n) sounding in bar b of a part, and its lowest note at the bar's start (else its first) */
static int amb_bar(const track_t *t,const step_t *s,uint32_t b,uint32_t blen,uint32_t *dm,int32_t *low)
{
    uint32_t start=b*blen,n=amb_n(t),got=0;int32_t first=999;*dm=0;*low=999;
    if(start>=NSTEP)return 0;
    int32_t i=(int32_t)start;while(i>0&&s[i].time==ST_TIE)i--;
    for(uint32_t x=(uint32_t)i;x<start+blen&&x<NSTEP;x++){
        if(x<start&&x!=(uint32_t)i)continue;
        if(!(s[x].time==ST_NOTE&&s[x].n))continue;
        int32_t lowest=999;
        for(uint32_t j=0;j<s[x].n&&j<4u;j++){int32_t d=amb_deg(t,s[x].note[j]);*dm|=1u<<amb_mod(d,(int32_t)n);if(d<lowest)lowest=d;got=1;}
        if(x<=start){if(lowest<*low)*low=lowest;}
        else if(first==999)first=lowest;
    }
    if(*low==999)*low=first==999?0:first;
    return got;
}
static int32_t amb_root(uint32_t dm,int32_t low,int32_t n)   /* the chord a set of degrees spells */
{
    int32_t best=amb_mod(low,n),score=-1;
    for(int32_t r=0;r<n;r++)if((dm>>r)&1u){
        int32_t sc=2*(int32_t)((dm>>amb_mod(r+2,n))&1u)+(int32_t)((dm>>amb_mod(r+4,n))&1u)+(r==amb_mod(low,n));
        if(sc>score){score=sc;best=r;}
    }
    return best;
}
static uint16_t amb_pc(const track_t *t,int32_t d){return (uint16_t)(1u<<(snow_degree(t,t->p[SN_G_BASE],d)%12));}
static uint16_t amb_triad(const track_t *t,int32_t r){return (uint16_t)(amb_pc(t,r)|amb_pc(t,r+2)|amb_pc(t,r+4));}
static int amb_rubs(uint16_t a,uint16_t ctx)                 /* a pitch a semitone from one in ctx (and not in it) */
{
    if(a&ctx)return 0;
    uint16_t near=(uint16_t)(((a<<1)|(a>>11)|(a>>1)|(a<<11))&0xFFFu);
    return (near&ctx)!=0;
}
/* the pitches sounding in bar b of a part */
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
/* (no long semitone rubs) a note that grates on the chord or on the others goes to the nearest chord note */
static int32_t amb_fit(const track_t *t,int32_t d,int32_t r,uint16_t ctx,uint32_t n)
{
    if(!amb_rubs(amb_pc(t,d),(uint16_t)(ctx|amb_triad(t,r))))return d;
    int32_t best=r,bd=1<<30;
    for(int32_t q=0;q<3;q++)for(int32_t o=-1;o<=1;o++){int32_t w=r+2*q+o*(int32_t)n,dd=w-d;if(dd<0)dd=-dd;
        if(dd<bd&&!amb_rubs(amb_pc(t,w),ctx)){bd=dd;best=w;}}
    return best;
}
static void amb_progression(int32_t *h,uint32_t bars,uint32_t *rng)
{
    static const int8_t next_of[7][5]={{3,4,5,1,2},{4,6,3,4,5},{5,3,0,1,3},{4,0,1,6,0},{0,5,3,2,0},{3,1,4,2,0},{0,2,5,3,0}};
    int32_t hold=snow_prob(rng,35)?2:1;
    h[0]=snow_prob(rng,70)?0:snow_prob(rng,50)?5:3;
    for(uint32_t b=1;b<bars;b++)h[b]=(b%(uint32_t)hold)?h[b-1]:next_of[h[b-1]%7][snow_int(rng,0,4)];
    if(bars==4u&&snow_prob(rng,30))h[3]=4;                   /* (now and then a turn home) */
}
static uint8_t stattic_amb_lead;                      /* (HOME 2 K1 on every part: the others follow CH) */
static void amb_note(step_t *s,uint32_t vel){*s=(step_t){.time=ST_NOTE,.n=1,.vel=(uint8_t)vel};}
static void snow_ambient(track_t *t,uint32_t channel,uint32_t seed,step_t *out,uint32_t len,uint32_t density,uint32_t *rng)
{
    uint8_t fast_bar[4]={0,0,0,0};                         /* (BS, CH: a bar in a fast manner: its notes short) */
    static const uint8_t cells[24][5]={{1,0},{1,8},{1,4},{1,2},{2,0,8},{2,0,6},{2,0,10},{2,2,8},{2,4,12},{2,0,12},{2,6,14},{2,0,3},
        {3,0,3,8},{3,0,6,12},{3,0,4,10},{3,2,6,12},{3,0,8,14},{3,0,10,12},{3,4,8,11},{4,0,4,8,12},{4,0,3,6,12},{4,0,2,8,10},{4,0,6,8,14},{4,2,4,10,12}};
    static const int8_t shapes[10][3]={{2,2,3},{-2,-2,-3},{1,1,1},{-1,-1,-1},{1,-1,0},{2,-2,2},{4,-1,-1},{0,0,7},{-1,2,-1},{3,-1,-2}};
    uint32_t bars=len>=16u?len/16u:1u,blen=len>=16u?16u:len,n=amb_n(t);
    if(bars>4u)bars=4u;
    int32_t harm[4]={0,0,0,0},span=clamp(t->p[SN_G_SPAN],1,24);
    uint32_t heard=channel==5u?0u:2u,also=channel==6u?0u:0xFFu,have=0;      /* CH hears BS; BS and SY hear CH (SY then BS) */
    for(uint32_t pass=0;pass<2u&&!have;pass++){
        uint32_t k=pass?also:heard;if(k>2u)continue;
        const step_t *s=amb_part(k);
        for(uint32_t b=0;b<bars;b++){
            uint32_t dm;int32_t low;
            if(!amb_bar(t,s,b,blen,&dm,&low)){harm[b]=b?harm[b-1]:0;continue;}
            have=1;
            if(channel==5u){                                     /* CH over the bass: on it, or the bass its 3rd / 5th */
                int32_t bd=amb_mod(low,(int32_t)n),r=bd;uint32_t c=snow_int(rng,0,99);
                if(n==7u&&c>=55u)r=amb_mod(bd-(c<80u?2:4),7);
                if(n==7u&&r==6)r=bd;                             /* (no diminished chord) */
                {uint16_t bp=amb_pcs(s,b,blen);                  /* (2026-12-13: nor one grating on the bass's arp) */
                 if(amb_rubs(amb_triad(t,r),bp)||(amb_triad(t,r)&bp)!=bp){static const int8_t alt[3]={0,-2,-4};
                    for(uint32_t q=0;q<3u;q++){int32_t rr=amb_mod(bd+alt[q],7);if(rr==6&&n==7u)continue;
                        if(!amb_rubs(amb_triad(t,rr),bp)){r=rr;if((amb_triad(t,rr)&bp)==bp)break;}}}}
                harm[b]=r;
            }else harm[b]=k==0u?amb_mod(low,(int32_t)n):amb_root(dm,low,(int32_t)n);
        }
    }
    if(channel==5u&&stattic_amb_lead&&snow_prob(rng,40))have=0;   /* (all parts made at once: CH may lead anew) */
    /* (2026-12-13, the owner) CH: notes nine times in ten (SCAPE ARP PAD MICRO-ARP OSTINATO, or a motif as SY's was),
     * chords (6) one in ten */
    uint32_t chs=0;
    if(channel==5u){static const uint8_t w[7]={20,20,14,16,12,8,10};uint32_t x=snow_int(rng,0,99);while(chs<6u&&x>=w[chs]){x-=w[chs];chs++;}}
    if(!have)amb_progression(harm,bars,rng);
    uint16_t ctx[4]={0,0,0,0};
    for(uint32_t b=0;b<bars;b++){
        if(channel!=4u)ctx[b]|=amb_pcs(amb_part(0),b,blen);
        if(channel!=5u&&have)ctx[b]|=amb_pcs(amb_part(2),b,blen);
    }
    for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
    int32_t base=0;
    if(channel==4u){                                             /* ---- BS ---- */
        /* (2026-12-13, the owner: "the bass more interesting, every style") eighteen manners, chosen by DENSITY (low:
         * mostly the slow ones, the default: half and half, high: mostly arps): 0 whole notes, 1 a fifth on the 3,
         * 2 a walk into the next bar, 3 a dub figure, 4 octaves, 5 a pickup, 6 a drone; 7 an arp in 8ths (up, down,
         * up-down), 8 a gated 16th arp, 9 an octave pump, 10 rolling 16ths, 11 a broken IDM arp on a Euclid grid,
         * 12 a dotted-8th arp (three notes on six hits), 13 an acid line (16ths, accents, slides, octave jumps), 14 a
         * riff of its own moved to every chord, 15 a Berlin-school sequence, 16 offbeats, 17 a syncopated funk figure.
         * Every note a chord note (or one that does not grate on CH: amb_fit); a bar now and then in another manner,
         * bar 3 may return bar 1. The slow ones are held legato, the fast ones played short */
        static const int8_t cells[3][8]={{0,4,7,4,2,4,7,4},{0,7,4,7,0,9,4,7},{0,2,4,7,4,2,0,-3}};
        uint32_t arp_p=density<30u?20u:density<65u?55u:80u;
        uint32_t style=snow_prob(rng,arp_p)?7u+snow_int(rng,0,10):snow_int(rng,0,6);
        uint32_t dir=snow_int(rng,0,2),cell=snow_int(rng,0,2),ek=snow_int(rng,5,7),erot=snow_int(rng,0,15);
        int8_t riff_pos[6],riff_deg[6];uint32_t riff_n=snow_int(rng,3,6);
        for(uint32_t i=0;i<riff_n;i++){riff_pos[i]=(int8_t)(i*16u/riff_n+(i&&snow_prob(rng,50)?1u:0u));
            static const int8_t pool[8]={0,0,7,4,2,9,-3,6};riff_deg[i]=pool[i?snow_int(rng,0,7):0];}
        int32_t prev=harm[0]>3?harm[0]-7:harm[0];
        for(uint32_t b=0;b<bars;b++){
            step_t *bar=out+b*blen;uint32_t st=style;
            if(b&&snow_prob(rng,18))st=style>=7u?7u+snow_int(rng,0,10):snow_int(rng,0,6);   /* (a bar in another manner) */
            if(b==2u&&bars==4u&&snow_prob(rng,30)&&harm[2]==harm[0]){memcpy(bar,out,blen*sizeof *out);continue;}
            int32_t r=harm[b],d=r;uint32_t c=snow_int(rng,0,99);
            if(have&&st<7u&&c>=70u)d=r+(c<85u?2:4);              /* (the chord's 3rd or 5th in the bass) */
            if(d-prev>3)d-=(int32_t)n;else if(prev-d>3)d+=(int32_t)n;
            if(d>5)d-=(int32_t)n;
            if(d<-6)d+=(int32_t)n;
            prev=d;int32_t nx=b+1u<bars?harm[b+1u]:harm[0];if(nx-d>3)nx-=(int32_t)n;else if(d-nx>3)nx+=(int32_t)n;
            int32_t o=(int32_t)n;                                  /* (an octave in degrees) */
#define BPUT(pos,deg,vel) do{uint32_t p_=(pos);if(p_<blen){amb_note(&bar[p_],(vel));bar[p_].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],amb_fit(t,(deg),r,ctx[b],n));}}while(0)
            if(st==6u&&(!b||harm[b]!=harm[b-1u]))st=0;           /* (a drone only over the same chord) */
            if(st<7u){
                d=amb_fit(t,d,r,ctx[b],n);amb_note(&bar[0],snow_int(rng,84,108));bar[0].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],d);
                if(st==1u&&blen>8u)BPUT(8,d+(snow_prob(rng,70)?4:-3),snow_int(rng,70,96));
                else if(st==2u&&blen>14u)BPUT(snow_prob(rng,50)?12u:14u,nx+(nx>=d?-1:1),snow_int(rng,64,90));
                else if(st==3u&&blen>10u)BPUT(snow_prob(rng,50)?10u:6u,snow_prob(rng,60)?d:d+4,snow_int(rng,60,86));
                else if(st==4u&&blen>8u){amb_note(&bar[8],snow_int(rng,66,90));bar[8].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],d+o);}
                else if(st==5u&&b+1u<bars&&blen>14u)BPUT(14,nx,snow_int(rng,62,84));
                else if(st==6u&&b){memset(&bar[0],0,sizeof bar[0]);bar[0].time=ST_REST;}   /* (a drone: the note before goes on) */
                continue;
            }
            static const int8_t tones[4]={0,2,4,7};
            switch(st){
            case 7:for(uint32_t i=0;i<8u;i++){uint32_t j=dir==0u?i%4u:dir==1u?3u-i%4u:(i%6u<4u?i%6u:6u-i%6u);
                    BPUT(i*2u,d+tones[j]+(j==3u?o-7:0),i%2u?snow_int(rng,58,80):snow_int(rng,80,104));}break;
            case 8:for(uint32_t i=0;i<16u;i++)if(!(i%4u)||snow_prob(rng,80)){static const int8_t g[4]={0,4,7,4};
                    BPUT(i,d+g[i%4u]+(g[i%4u]==7?o-7:0),i%4u?snow_int(rng,50,74):snow_int(rng,84,104));}break;
            case 9:for(uint32_t i=0;i<8u;i++)BPUT(i*2u,d+(i%2u?o:0),i%2u?snow_int(rng,64,86):snow_int(rng,86,108));break;
            case 10:for(uint32_t i=0;i<16u;i++)if(i%4u!=1u||snow_prob(rng,50))BPUT(i,d+(i%4u==3u&&snow_prob(rng,40)?o:0),i%4u==0u?snow_int(rng,90,110):snow_int(rng,46,72));break;
            case 11:for(uint32_t i=0;i<16u;i++)if((((i+erot)%16u)*ek)%16u<ek)BPUT(i,d+tones[snow_int(rng,0,3)]+(snow_prob(rng,15)?o:0),snow_int(rng,58,100));break;
            case 12:for(uint32_t i=0;i<6u;i++){static const int8_t g[3]={0,4,7};BPUT(i*3u,d+g[i%3u]+(i%3u==2u?o-7:0),i?snow_int(rng,60,88):snow_int(rng,86,106));}break;
            case 13:for(uint32_t i=0;i<16u;i++)if(!i||snow_prob(rng,68)){
                    uint32_t q=snow_int(rng,0,99);int32_t dd=d+(q<50u?0:q<65u?o:q<78u?4:q<88u?2:-1);
                    BPUT(i,dd,snow_prob(rng,30)?snow_int(rng,96,116):snow_int(rng,52,80));
                    if(i+1u<16u&&snow_prob(rng,15)){bar[i+1u].time=ST_TIE;i++;}         /* (a slide) */
                }break;
            case 14:for(uint32_t i=0;i<riff_n;i++)BPUT((uint32_t)riff_pos[i],d+riff_deg[i],i?snow_int(rng,62,92):snow_int(rng,86,108));break;
            case 15:for(uint32_t i=0;i<16u;i++){int8_t g=cells[cell][i%8u];BPUT(i,d+g+(g>=7?o-7:0),i%4u?snow_int(rng,52,76):snow_int(rng,80,100));}break;
            case 16:if(snow_prob(rng,50))BPUT(0,d,snow_int(rng,80,100));
                for(uint32_t i=0;i<4u;i++)BPUT(i*4u+2u,d+(i%2u&&snow_prob(rng,50)?o:0),snow_int(rng,76,100));break;
            default:{static const uint8_t pos[5]={0,3,6,10,12};static const int8_t g[5]={0,0,7,4,0};
                for(uint32_t i=0;i<5u;i++)BPUT(pos[i],d+g[i]+(g[i]==7?o-7:0)+(i==4u&&snow_prob(rng,40)?o:0),i?snow_int(rng,60,92):snow_int(rng,88,110));}break;
            }
#undef BPUT
            if(bar[0].time!=ST_NOTE&&st!=16u){amb_note(&bar[0],snow_int(rng,84,104));bar[0].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],amb_fit(t,d,r,ctx[b],n));}
            fast_bar[b]=1;
        }
        if(out[0].time!=ST_NOTE&&out[2].time!=ST_NOTE){amb_note(&out[0],96);out[0].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],harm[0]>3?harm[0]-7:harm[0]);}
    }else if(channel==5u&&chs<5u){                               /* ---- CH, notes ---- */
        /* (2026-12-13, the owner: CH plays notes nine times in ten) on each bar's chord (its notes, nothing grating
         * on BS): 0 SCAPE (one or two long notes a bar), 1 ARP (8ths or 16ths over two octaves of chord notes, up,
         * down or both), 2 PAD (a held note a bar, the nearest to the one before), 3 MICRO-ARP (two or three tiny
         * bursts of 16ths a bar, soft), 4 OSTINATO (a cell of two or three notes in 8ths, moved to every chord).
         * Never high: degrees -3..9 over the base. A bar now and then in another manner */
        uint32_t adir=snow_int(rng,0,2),a16=snow_prob(rng,45);int32_t prevn=harm[0]+4;
        int8_t cellv[3]={4,2,7};uint32_t celln=snow_int(rng,2,3);
        for(uint32_t i=0;i<3u;i++){static const int8_t pool[6]={0,2,4,7,4,2};cellv[i]=pool[snow_int(rng,0,5)];}
        for(uint32_t b=0;b<bars;b++){
            step_t *bar=out+b*blen;uint32_t st=chs;int32_t r=harm[b];
            if(b&&snow_prob(rng,18))st=snow_int(rng,0,4);
            if(b==2u&&bars==4u&&snow_prob(rng,30)&&harm[2]==harm[0]){memcpy(bar,out,blen*sizeof *out);fast_bar[b]=fast_bar[0];continue;}
            int32_t up[6]={r,r+2,r+4,r+7,r+9,r+11},nu=0;
#define CPUT(pos,deg,vel) do{uint32_t p_=(pos);int32_t g_=(deg);while(g_>9)g_-=(int32_t)n;while(g_<-3)g_+=(int32_t)n;\
                if(p_<blen){amb_note(&bar[p_],(vel));bar[p_].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],amb_fit(t,g_,r,ctx[b],n));}}while(0)
            (void)nu;
            switch(st){
            case 0:{int32_t g=up[snow_int(rng,0,3)];CPUT(0,g,snow_int(rng,56,84));
                if(snow_prob(rng,55))CPUT(snow_prob(rng,50)?8u:10u,up[snow_int(rng,0,4)],snow_int(rng,46,72));}break;
            case 1:{uint32_t stp=a16?1u:2u,cnt=blen/stp;
                for(uint32_t i=0;i<cnt;i++){uint32_t j=adir==0u?i%5u:adir==1u?4u-i%5u:(i%8u<5u?i%8u:8u-i%8u);
                    CPUT(i*stp,up[j],i%4u?snow_int(rng,44,70):snow_int(rng,66,90));}fast_bar[b]=1;}break;
            case 2:{int32_t g=up[0],bd=1<<30;for(uint32_t q=0;q<4u;q++){int32_t dd=up[q]-prevn;if(dd<0)dd=-dd;if(dd<bd){bd=dd;g=up[q];}}
                CPUT(0,g,snow_int(rng,58,82));prevn=g;}break;
            case 3:{uint32_t bursts=snow_int(rng,2,3);
                for(uint32_t k2=0;k2<bursts;k2++){uint32_t at=snow_int(rng,0,blen>5u?blen-5u:0u),ln=snow_int(rng,3,5),dn=snow_prob(rng,50);
                    for(uint32_t i=0;i<ln&&at+i<blen;i++)CPUT(at+i,up[dn?ln-1u-i:i]+(k2&1u?2:0),snow_int(rng,36,62));}
                fast_bar[b]=1;}break;
            default:for(uint32_t i=0;i<8u;i++)CPUT(i*2u,r+cellv[i%celln],i%celln?snow_int(rng,46,70):snow_int(rng,64,86));
                fast_bar[b]=1;break;
            }
#undef CPUT
        }
    }else if(channel==5u&&chs==6u){                              /* ---- CH, chords ---- */
        uint32_t style=snow_int(rng,0,5),voices=3u;int32_t last[4]={0,2,4,7};uint32_t lastn=0;   /* (one in ten: chords) */
        for(uint32_t b=0;b<bars;b++){
            step_t *bar=out+b*blen;uint32_t st=snow_prob(rng,25)?snow_int(rng,0,5):style;
            if(b==2u&&bars==4u&&snow_prob(rng,30)&&harm[2]==harm[0]){memcpy(bar,out,blen*sizeof *out);continue;}
            if(st==4u&&(b&1u)&&harm[b]==harm[b-1])continue;              /* (held over two bars) */
            int32_t r=harm[b],c[4];uint32_t m=voices==1u?1u:snow_prob(rng,25)?4u:3u,colour=snow_int(rng,0,99);
            c[0]=r;c[1]=r+2;c[2]=r+4;c[3]=r+6;
            if(m==3u&&colour<12u)c[1]=r+1;else if(m==3u&&colour<22u)c[1]=r+3;   /* (sus2 / sus4) */
            if(m==3u&&c[1]!=r+2&&amb_rubs(amb_pc(t,c[1]),(uint16_t)(ctx[b]|amb_pc(t,r)|amb_pc(t,r+4))))c[1]=r+2;
            if(m==4u&&amb_rubs(amb_pc(t,c[3]),(uint16_t)(ctx[b]|amb_triad(t,r)))){c[3]=r+7+1;   /* (an added 9th) */
                if(amb_rubs(amb_pc(t,c[3]),(uint16_t)(ctx[b]|amb_triad(t,r))))m=3u;}
            if(voices==1u){c[0]=amb_fit(t,r+(int32_t)(snow_int(rng,0,2)*2u),r,ctx[b],n);}
            int32_t best[4]={c[0],c[1],c[2],c[3]},bestcost=1<<30;                              /* the voicing nearest the chord before */
            for(uint32_t inv=0;inv<3u;inv++){
                int32_t v[4],cost=0;
                for(uint32_t k=0;k<m;k++){v[k]=c[k]+(k<inv?7:0);while(v[k]>9)v[k]-=7;}
                for(uint32_t k=0;k<m&&lastn;k++){int32_t dd=v[k]-last[k<lastn?k:lastn-1u];cost+=dd<0?-dd:dd;}
                cost+=(int32_t)snow_int(rng,0,3);
                if(cost<bestcost){bestcost=cost;memcpy(best,v,sizeof v);}
            }
            memcpy(last,best,sizeof last);lastn=m;
            uint32_t at=st==5u?snow_int(rng,1,blen>6u?6u:blen-1u):0u;if(at>=blen)at=0;
            if(st==2u&&m>1u&&blen>=8u){                                  /* broken: one by one, then together */
                for(uint32_t k=0;k<m;k++){amb_note(&bar[k*2u],snow_int(rng,52,80));bar[k*2u].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],best[k]);}
                at=snow_prob(rng,50)?8u:(uint32_t)(m*2u);if(at>=blen)continue;
            }
            bar[at]=(step_t){.time=ST_NOTE,.n=(uint8_t)m,.vel=(uint8_t)snow_int(rng,58,88)};
            for(uint32_t k=0;k<m;k++)bar[at].note[k]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],best[k]);
            if(st==1u&&blen>8u&&at<8u){bar[8]=bar[at];bar[8].vel=(uint8_t)(bar[at].vel*3u/4u);}   /* struck again on the 3 */
        }
    }else{                                                       /* ---- SY ---- */
        uint32_t want=1u+density/30u;if(want>4u)want=4u;
        int32_t lift=channel!=5u&&snow_prob(rng,40)?(int32_t)n:0,ivl[3];uint32_t cell=0;
        int32_t prevstart=harm[0]+lift,prevnotes[4];uint32_t prevcount=0;uint8_t prevpos[4];
        for(uint32_t b=0;b<bars;b++){
            step_t *bar=out+b*blen;uint32_t dev=snow_int(rng,0,99);
            if(b==2u&&bars==4u&&snow_prob(rng,25)){memcpy(bar,out,blen*sizeof *out);continue;}
            int fresh=!b||dev<15u;
            if(b&&b+1u<bars&&dev>=15u&&dev<25u)continue;                       /* a bar of rest */
            if(fresh){
                do cell=snow_int(rng,0,23);while(cells[cell][0]>want);
                const int8_t *sh=shapes[snow_int(rng,0,9)];for(uint32_t k=0;k<3u;k++)ivl[k]=sh[k];
            }else if(dev<40u){for(uint32_t k=0;k<3u;k++)ivl[k]=-ivl[k];}           /* upside down */
            uint32_t cnt=cells[cell][0];uint8_t pos[4];
            for(uint32_t k=0;k<cnt;k++)pos[k]=cells[cell][1u+k];
            if(!fresh&&dev>=40u&&dev<55u){int32_t sh2=snow_prob(rng,50)?2:-2;for(uint32_t k=0;k<cnt;k++)pos[k]=(uint8_t)clamp((int32_t)pos[k]+sh2,0,(int32_t)blen-1);}
            if(!fresh&&dev>=55u&&dev<65u&&cnt>1u)cnt=(cnt+1u)/2u;               /* cut short */
            int32_t tones[3]={harm[b],harm[b]+2,harm[b]+4},start=tones[0]+lift,bd=1<<30;
            for(uint32_t k=0;k<3u;k++)for(int32_t o=-1;o<=1;o++){int32_t v=tones[k]+lift+o*(int32_t)n,dd=v-prevstart;if(dd<0)dd=-dd;if(dd<bd){bd=dd;start=v;}}
            int32_t v=start;
            for(uint32_t k=0;k<cnt&&pos[k]<blen;k++){
                if(k)v+=ivl[(k-1u)%3u];
                if(v>span+lift)v-=(int32_t)n;
                if(v<-span+lift)v+=(int32_t)n;
                if(k&&(pos[k]==8u||pos[k]==0u)){int32_t cb=v,cd=1<<30;for(uint32_t q=0;q<3u;q++)for(int32_t o=-1;o<=1;o++){int32_t w=tones[q]+o*(int32_t)n,dd=w-v;if(dd<0)dd=-dd;if(dd<cd){cd=dd;cb=w;}}v=cb;}   /* (a chord note on the 1 and the 3) */
                if(channel==5u){while(v>9)v-=(int32_t)n;while(v<-3)v+=(int32_t)n;}   /* (CH: never high) */
                v=amb_fit(t,v,harm[b],ctx[b],n);
                amb_note(&bar[pos[k]],k?snow_int(rng,46,82):snow_int(rng,60,92));
                bar[pos[k]].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],v);
                if(prevcount<4u){prevnotes[prevcount]=v;prevpos[prevcount]=pos[k];prevcount++;}
            }
            if(!fresh&&dev>=65u&&dev<75u&&b){                                    /* the bar before answered an octave up */
                for(uint32_t i=0;i<blen;i++)if(bar[(int32_t)i-(int32_t)blen].time==ST_NOTE&&bar[(int32_t)i-(int32_t)blen].n&&bar[i].time!=ST_NOTE){
                    bar[i]=bar[(int32_t)i-(int32_t)blen];bar[i].vel=(uint8_t)(bar[i].vel/2u+12u);bar[i].note[0]=(uint8_t)clamp(bar[i].note[0]+12,0,120);break;
                }
            }
            prevstart=start;prevcount=0;
        }
        (void)prevnotes;(void)prevpos;
        uint32_t lastat=len;for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n)lastat=i;
        if(lastat<len){int32_t d=amb_deg(t,out[lastat].note[0]),b=(int32_t)(lastat/blen),cb=d,cd=1<<30;   /* (the last note rests on the chord) */
            for(int32_t q=0;q<3;q++)for(int32_t o=-1;o<=1;o++){int32_t w=harm[b<4?b:3]+2*q+o*(int32_t)n,dd=w-d;if(dd<0)dd=-dd;if(dd<cd){cd=dd;cb=w;}}
            out[lastat].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],cb);}
    }
    (void)base;
    if(len==64u){                                         /* (the second half plays, and not as the first) */
        uint32_t first=64u,late=0;
        for(uint32_t i=0;i<64u;i++)if(out[i].time==ST_NOTE&&out[i].n){if(first==64u)first=i;if(i>=32u)late=1;}
        if(first==64u){first=0;out[0]=(step_t){.time=ST_NOTE,.n=1,.vel=80};out[0].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],harm[0]);}
        if(!late){out[32u+first%32u]=out[first];}
        if(!memcmp(out,out+32,32u*sizeof *out)){
            uint32_t at=48u;while(at<64u&&!(out[at].time==ST_NOTE&&out[at].n))at++;
            if(at<64u&&channel==6u)for(uint32_t k=0;k<out[at].n;k++)out[at].note[k]=(uint8_t)snow_degree(t,out[at].note[k],2);
            else if(at<56u&&out[at+8u].time!=ST_NOTE){out[at+8u]=out[at];out[at+8u].vel=(uint8_t)(out[at].vel*3u/4u);}
        }
    }
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){        /* every note held to the next */
        uint32_t limit=channel==6u||(channel==5u&&chs==5u)?snow_int(rng,4,12):(channel==4u||channel==5u)&&fast_bar[(i/(len>=16u?16u:len))&3u]?1u:len;   /* (BS's, CH's fast manners: short notes) */
        for(uint32_t j=1;j<limit&&i+j<len&&out[i+j].time==ST_REST;j++){memset(&out[i+j],0,sizeof out[i+j]);out[i+j].time=ST_TIE;}
        uint32_t human=(uint32_t)(t->p[SN_G_HUMAN]+9)/10u;
        stattic_phrase_micro[i]=(int8_t)((int32_t)snow_int(rng,0,human*2u)-(int32_t)human);
    }
    (void)seed;
}
/* (2026-12-16 13:59 / 14:07 / 14:08, the owner) SY: one bit sound playing melodies in the key, rhythmic but not
 * dense, arpeggios among them. Two lines are made for the pattern and mixed bar by bar:
 *   a melody: a rhythm cell of a bar (an Euclid, a syncopation or a free one: 2-6 hits by DENSITY) and its pitches
 *             (a walk of the chord's tones, now and then a leap, a passing step), stated, answered (its end moved),
 *             varied (a hit moved, a note changed), closed (home); most notes short, some held to the next
 *   an arpeggio: the chord's tones up, down, around (eighths mostly, dotted eighths, quarters), the chord moving each bar
 * the mix: the melody alone (40 %), the arpeggio alone (20 %), or both (40 %: bars taking turns, or the arpeggio
 * answering in a bar's second half). The chords are CH's of each bar (else BS's notes): no semitone rubs */
static void snow_sy_melody(track_t *t,step_t *out,uint32_t len,uint32_t density,uint32_t *rng)
{
    uint32_t blen=len>=16u?16u:len,bars=len/blen;if(!bars)bars=1u;if(bars>4u)bars=4u;
    for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
    int32_t n=(int32_t)amb_n(t),harm[4]={0,0,0,0};uint32_t got=0;
    for(uint32_t pass=0;pass<2u&&!got;pass++){
        const step_t *ps=amb_part(pass?0u:2u);
        for(uint32_t b=0;b<bars;b++){uint32_t dm;int32_t low;
            if(amb_bar(t,ps,b,blen,&dm,&low)){harm[b]=pass?amb_mod(low,n):amb_root(dm,low,n);got=1;}
            else harm[b]=b?harm[b-1]:0;}
    }
    if(!got){static const int8_t prog[6][4]={{0,3,4,0},{0,5,3,4},{0,4,5,3},{0,2,3,4},{0,-2,-3,-4},{0,3,0,4}};
        uint32_t pr=snow_int(rng,0,5);for(uint32_t b=0;b<4u;b++)harm[b]=prog[pr][b];}
    /* the mix: which line each half bar plays (0 melody, 1 arpeggio) */
    uint8_t src[8]={0};uint32_t mode=snow_int(rng,0,99);
    if(mode>=40u&&mode<60u)memset(src,1,sizeof src);
    else if(mode>=60u){
        uint32_t how=snow_int(rng,0,2),odd=snow_int(rng,0,1);
        for(uint32_t b=0;b<4u;b++){
            if(how==0u){src[b*2u]=src[b*2u+1u]=(uint8_t)(((b&1u)==odd));}                  /* (bars taking turns) */
            else if(how==1u){src[b*2u+1u]=(uint8_t)(b!=3u||snow_prob(rng,50));}            /* (answered by an arpeggio) */
            else{src[b*2u]=src[b*2u+1u]=(uint8_t)(b==2u||(b==1u&&snow_prob(rng,50)));}      /* (an arpeggio in the middle) */
        }
    }
    /* the melody */
    uint32_t k=2u+(uint32_t)clamp((int32_t)density,0,100)*4u/100u;if(k>blen/2u)k=blen/2u;if(!k)k=1u;
    uint8_t cell[16]={0};uint32_t kind=snow_int(rng,0,9);
    if(kind<5u){uint32_t turn=snow_int(rng,0,blen-1u);for(uint32_t i=0;i<blen;i++)cell[(i+turn)%blen]=(uint8_t)(((i*k)%blen)<k);}
    else if(kind<8u){static const uint16_t syn[6]={0x0491,0x2449,0x1209,0x0929,0x4489,0x0A11};   /* (syncopations, 16 steps) */
        uint16_t m=syn[snow_int(rng,0,5)];for(uint32_t i=0;i<blen;i++)cell[i]=(uint8_t)((m>>(i*16u/blen))&1u);}
    else{uint32_t at=snow_int(rng,0,2);while(at<blen){cell[at]=1;at+=snow_int(rng,2,5);}}
    if(!cell[0]&&snow_prob(rng,60))cell[0]=1;
    int32_t deg[16]={0},d=(int32_t)snow_int(rng,0,2);   /* (tone index: 0 root, 1 third, 2 fifth, 3 the root above...) */
    for(uint32_t i=0;i<blen;i++)if(cell[i]){
        deg[i]=d;
        int32_t step=snow_prob(rng,75)?(int32_t)snow_int(rng,1,2)*(snow_prob(rng,50)?1:-1):(int32_t)snow_int(rng,3,4)*(snow_prob(rng,50)?1:-1);
        d=clamp(d+step,-2,6);
    }
    int32_t answer=snow_prob(rng,50)?1:snow_prob(rng,50)?2:-1;
    /* the arpeggio */
    static const int8_t shapes[6][8]={{0,1,2,3,-9},{3,2,1,0,-9},{0,1,2,3,2,1,-9},{0,2,1,3,-9},{0,1,2,1,3,2,-9},{2,1,0,1,-9}};
    uint32_t sp=snow_int(rng,0,5),rate=snow_prob(rng,65)?2u:snow_prob(rng,55)?3u:4u,cnt=0,idx=0;   /* (eighths, dotted, quarters) */
    while(cnt<8u&&shapes[sp][cnt]!=-9)cnt++;
    int32_t lift=snow_prob(rng,30)?3:0;
    for(uint32_t b=0;b<bars;b++){
        uint8_t c[16];int32_t g[16];memcpy(c,cell,sizeof c);memcpy(g,deg,sizeof g);
        uint32_t last=blen;for(uint32_t i=0;i<blen;i++)if(c[i])last=i;
        if(b==1u&&last<blen){for(uint32_t i=blen/2u;i<blen;i++)if(c[i])g[i]+=answer;}
        else if(b==2u){
            uint32_t a=snow_int(rng,1,blen-1u);if(c[a]&&a+1u<blen&&!c[a+1u]){c[a]=0;c[a+1u]=1;g[a+1u]=g[a];}
            uint32_t x=snow_int(rng,0,blen-1u);if(c[x])g[x]+=snow_prob(rng,50)?1:-1;
        }else if(b==3u&&last<blen){g[last]=snow_prob(rng,60)?0:2;if(snow_prob(rng,30)){uint32_t x=snow_int(rng,1,blen-1u);if(x!=last)c[x]=0;}}
        for(uint32_t i=0;i<blen;i++){
            uint32_t arp=src[b*2u+(i>=blen/2u?1u:0u)];int32_t ti;uint32_t vel;
            if(arp){
                if((i%rate)!=0u)continue;
                ti=shapes[sp][idx%cnt]+(((idx/cnt)&1u)?lift:0);idx++;
                vel=i==0u||i==blen/2u?snow_int(rng,96,114):snow_int(rng,68,94);
            }else{
                if(!c[i])continue;
                ti=g[i];vel=i==0u||snow_prob(rng,15)?snow_int(rng,100,118):snow_prob(rng,12)?snow_int(rng,46,60):snow_int(rng,72,98);
            }
            ti=clamp(ti,-3,7);
            int32_t dg=harm[b]+7*(ti>=0?ti/3:-((2-ti)/3))+(int32_t)((uint32_t)((ti%3+3)%3)*2u);
            if(!arp&&(i&1u)&&snow_prob(rng,8))dg+=snow_prob(rng,50)?1:-1;
            step_t *st=&out[b*blen+i];
            *st=(step_t){.time=ST_NOTE,.n=1,.vel=(uint8_t)vel};st->flags=(uint8_t)(arp?0x40u:0u);
            st->note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],clamp(dg,-7,14));
        }
    }
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){   /* (melody notes: most short, some held on) */
        uint32_t arp=out[i].flags&0x40u;out[i].flags=0;
        if(arp)continue;
        uint32_t gap=1;while(i+gap<len&&out[i+gap].time==ST_REST)gap++;
        uint32_t hold=snow_prob(rng,60)?1u:snow_prob(rng,50)?(gap+1u)/2u:gap;
        for(uint32_t j=1;j<hold;j++){memset(&out[i+j],0,sizeof out[i+j]);out[i+j].time=ST_TIE;}
    }
    uint32_t human=(uint32_t)(t->p[SN_G_HUMAN]+9)/10u;
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE)stattic_phrase_micro[i]=(int8_t)((int32_t)snow_int(rng,0,human*2u)-(int32_t)human);
}
/* (2026-12-16 13:59, the owner: CH "an ambient scape, a slow meditative melody, calm, very varied, in the key") a
 * slow chord walk (a chord a bar or two) and over it few long notes: 1-3 a bar, held 4-16 steps, rests between;
 * the chord's tones mostly, a scale step now and then; some a soft dyad (a third or a fifth under it), some a soft
 * triad; quiet velocities. The others (BS, SY) take its chords */
static void snow_ch_meditate(track_t *t,step_t *out,uint32_t len,uint32_t density,uint32_t *rng)
{
    uint32_t blen=len>=16u?16u:len,bars=len/blen;if(!bars)bars=1u;if(bars>4u)bars=4u;
    for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
    static const int8_t prog[10][4]={{0,0,3,3},{0,5,3,4},{0,3,0,4},{0,0,5,5},{0,4,5,3},{0,2,3,0},{0,-2,0,-2},{0,5,0,3},{0,3,4,4},{0,0,0,4}};
    uint32_t pr=snow_int(rng,0,9),per=snow_int(rng,1,3),dy=snow_int(rng,10,35),tri=snow_int(rng,0,20);
    int32_t ti=(int32_t)snow_int(rng,0,2);
    for(uint32_t b=0;b<bars;b++){
        int32_t root=prog[pr][b&3u];
        uint32_t notes=per+(snow_prob(rng,30)?1u:0u)-(snow_prob(rng,25)&&per>1u?1u:0u);
        if(density<30u&&notes>1u)notes--;
        if(density>75u)notes++;
        uint32_t at=snow_prob(rng,70)?0u:snow_int(rng,1,4);
        for(uint32_t j=0;j<notes&&at<blen;j++){
            step_t *st=&out[b*blen+at];
            *st=(step_t){.time=ST_NOTE,.n=1,.vel=(uint8_t)snow_int(rng,j?48:58,j?70:80)};
            int32_t dg=root+7*(ti>=0?ti/3:-((2-ti)/3))+(int32_t)((uint32_t)((ti%3+3)%3)*2u);
            if(j&&snow_prob(rng,18))dg+=snow_prob(rng,50)?1:-1;           /* (a scale step) */
            st->note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],clamp(dg,-7,12));
            if(snow_prob(rng,tri)){st->n=3;st->note[1]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],root);st->note[2]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],root+4);}
            else if(snow_prob(rng,dy)){st->n=2;st->note[1]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],clamp(dg-(snow_prob(rng,50)?2:4),-9,12));}
            ti=clamp(ti+(snow_prob(rng,70)?(snow_prob(rng,50)?1:-1):(snow_prob(rng,50)?2:-2)),-2,4);
            uint32_t room=blen-at,hold=snow_int(rng,4,12);if(hold>room)hold=room;
            for(uint32_t k=1;k<hold;k++){memset(&out[b*blen+at+k],0,sizeof out[0]);out[b*blen+at+k].time=ST_TIE;}
            at+=hold+snow_int(rng,0,3);
        }
    }
    uint32_t human=(uint32_t)(t->p[SN_G_HUMAN]+9)/10u;
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE)stattic_phrase_micro[i]=(int8_t)((int32_t)snow_int(rng,0,human*2u)-(int32_t)human);
}
static void snow_phrase(track_t *t,uint32_t channel,uint32_t seed,step_t *out)
{
    uint32_t len=(uint32_t)clamp(t->p[P_SLEN],1,NSTEP),density=(uint32_t)t->p[SN_G_DENS],kind=(uint32_t)t->p[SN_G_KIND];
    uint32_t family=snow_hash(seed)%12u,rng=snow_hash(seed^(channel+1u)*0x9e3779b9u)|1u;
    uint32_t reach=2u+(uint32_t)t->p[SN_G_VARIANT]*len/127u;if(reach>=len)reach=len-1u;
    uint32_t rotate=(uint32_t)t->p[SN_G_ROTATE],offset=snow_int(&rng,0,reach),complex=(uint32_t)t->p[SN_G_COMPLEX];
    int preserve=kind==1u&&snow_hits(t->step,len)!=0;
    memcpy(out,t->step,sizeof t->step);
    memset(stattic_phrase_micro,0,sizeof stattic_phrase_micro);
    if(channel==6u&&density>0u){snow_sy_melody(t,out,len,density,&rng);return;}   /* (2026-12-16) SY: a bit sound's melody */
    if(channel==5u&&density>0u){snow_ch_meditate(t,out,len,density,&rng);return;}   /* (2026-12-16) CH: a slow meditative melody */
    if(kind==3u&&channel>=4u&&density>0u){snow_ambient(t,channel,seed,out,len,density,&rng);return;}
    if(kind==3u)kind=2u;                               /* (AMBIENT on DR: its own generator, as ALL) */
    if(!preserve) {
        for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
        uint32_t pulses=0;
        if(channel==0u)pulses=snow_pulses(&rng,family==1||family==7?2:family==5?8:4,family==1||family==7?6:family==5?17:12,len,density);
        if(channel==1u)pulses=snow_pulses(&rng,2,7,len,density);
        if(channel==2u)pulses=snow_pulses(&rng,9,28,len,density);
        if(channel==3u){static const uint8_t primes[]={3,5,7,11,13,17};uint32_t p=primes[snow_int(&rng,0,5)];pulses=(p*len+16u)/32u;if(!pulses)pulses=1;pulses=density<=50?(pulses*density+25)/50:pulses+((len-pulses)*(density-50)+25)/50;}
        if(channel==4u)pulses=snow_pulses(&rng,family<4?3:6,family<4?9:16,len,density);
        if(channel==5u)pulses=snow_pulses(&rng,1,family<9?4:8,len,density);
        if(channel==6u)pulses=snow_pulses(&rng,4,family<6u?12:20,len,density);
        snow_euclid(out,len,pulses,(offset+rotate+(uint32_t)t->p[SN_G_SYNC]/20u)%len,&rng,channel==2u?35:channel==1u?85:65,channel==2u?105:124);
        if(channel==0u&&density>0&&density<100){
            /* Metered foundation, broken syncopation, half-time and sparse
             * phrases are independent constructions, not one stored beat. */
            if(family==0u||family==3u||family==8u){
                for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
                uint32_t stride=family==3u?8u:4u;
                for(uint32_t pos=0;pos<len;pos+=stride){
                    if(pos&&snow_prob(&rng,100u-density))continue;
                    uint32_t at=(pos+rotate)%len;out[at].time=ST_NOTE;out[at].n=1;out[at].vel=(uint8_t)snow_int(&rng,105,125);
                    if(pos+stride<len&&snow_prob(&rng,15u+complex/3u)){
                        at=(pos+snow_int(&rng,1,stride-1u)+rotate)%len;out[at].time=ST_NOTE;out[at].n=1;out[at].vel=(uint8_t)snow_int(&rng,62,105);
                    }
                }
            }else if(snow_prob(&rng,80)){
                uint32_t at=rotate%len;out[at].time=ST_NOTE;out[at].n=1;out[at].vel=(uint8_t)snow_int(&rng,109,127);
            }
        }
        /* Musical families are internal choices, with fresh probability/rotation, never a genre menu. */
        if(density>0&&density<100&&family==2u&&(channel==0u||channel==1u)) {
            for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
            static const uint8_t kick[]={0,10,16,26},snare[]={4,12,20,28};
            const uint8_t *a=channel?snare:kick;
            for(uint32_t j=0;j<4u;j++)if(snow_prob(&rng,density>=50?100:density*2u)) {
                uint32_t pos=(a[j]*len/32u+rotate)%len;
                if(channel&&pos&&snow_prob(&rng,35))pos--;
                out[pos].time=ST_NOTE;out[pos].n=1;out[pos].vel=(uint8_t)snow_int(&rng,100,124);
            }
        } else if(density>0&&density<100&&channel==1u&&family==0u) {
            for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
            for(uint32_t pos=8;pos<32;pos+=16){uint32_t i=(pos*len/32u+rotate)%len;out[i].time=ST_NOTE;out[i].n=1;out[i].vel=115;}
        }
        if(density>0&&density<100&&(channel==0u||channel==1u)) {
            for(uint32_t i=0;i<len;i++)if(out[i].time==ST_REST&&snow_prob(&rng,channel?5u+complex/12u:3u+complex/20u)) {
                out[i].time=ST_NOTE;out[i].n=1;out[i].vel=(uint8_t)snow_int(&rng,channel?30:55,channel?75:90);
            }
        }
        if(!density)for(uint32_t i=0;i<len;i++){memset(&out[i],0,sizeof out[i]);out[i].time=ST_REST;}
        if(density==100)for(uint32_t i=0;i<len;i++){out[i].time=ST_NOTE;out[i].n=1;out[i].vel=(uint8_t)snow_int(&rng,55,120);}
    }
    int repeat13=0;
    if(!preserve&&len==64u&&density>0&&density<100){repeat13=snow_prob(&rng,35);snow_four_bars(out,channel,&rng,repeat13);}
    int32_t walk=0,span=clamp(t->p[SN_G_SPAN],1,24);uint32_t note_index=0;
    static const int8_t progressions[8][4]={{0,5,3,4},{0,3,4,0},{0,4,5,3},{0,6,3,4},{0,2,5,4},{0,3,0,4},{0,5,1,4},{0,4,3,6}};
    uint32_t progression=snow_int(&rng,0,7),inversion=snow_int(&rng,0,2);
    for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n) {
        if(kind!=0u&&(channel>=3u||kind==1u)) {
            int32_t degree=0;walk=clamp(walk+(int32_t)snow_int(&rng,0,2u+(uint32_t)t->p[SN_G_VARIANT]/21u)-(int32_t)(1u+(uint32_t)t->p[SN_G_VARIANT]/42u),-span,span);
            switch(t->p[SN_G_CONTOUR]) {
            case 1:degree=(int32_t)(note_index%(uint32_t)span);break;
            case 2:degree=-(int32_t)(note_index%(uint32_t)span);break;
            case 3:{uint32_t p=note_index%(uint32_t)(span*2);degree=(int32_t)(p<(uint32_t)span?p:(uint32_t)span*2-p);break;}
            case 4:degree=(int32_t)(snow_hash(seed+(note_index%8u)*977u)%(uint32_t)(span*2+1))-span;break;
            default:degree=walk;break;
            }
            if(channel==4u){
                static const int8_t riff[]={0,0,4,2,0,7,4,-3};
                if(family<4u)degree=riff[(note_index+(seed&7u))&7u];
                else degree=clamp(degree,-(span<5?span:5),span<9?span:9);
                if(i%8u==0u&&snow_prob(&rng,80))degree=0;
                degree=clamp(degree,-span,span);
            }
            if(channel==5u)degree=progressions[progression][i*4u/len]+(int32_t)(seed%3u)-1;
            out[i].n=(uint8_t)(channel==5u&&!t->p[SN_PLAY_MODE]?(family>=8u&&snow_prob(&rng,25)?4:3):1);
            for(uint32_t n=0;n<out[i].n;n++){
                int32_t nd=degree+(int32_t)n*2;
                if(channel==5u&&out[i].n>1u&&n<inversion)nd+=7;
                if(channel==5u)while(nd>9)nd-=7;                 /* (2026-11-09, the owner: no high chords) */
                out[i].note[n]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],nd);
            }
        } else if(kind==0u&&t->step[i].n) {out[i].n=t->step[i].n;memcpy(out[i].note,t->step[i].note,sizeof out[i].note);}
        else {out[i].n=1;out[i].note[0]=(uint8_t)snow_degree(t,t->p[SN_G_BASE],0);}
        if(!preserve) {
            uint32_t human=(uint32_t)(t->p[SN_G_HUMAN]+9)/10u;
            stattic_phrase_micro[i]=(int8_t)((int32_t)snow_int(&rng,0,human*2u)-(int32_t)human);
            if(family==1u&&(i&1u))stattic_phrase_micro[i]=(int8_t)clamp(stattic_phrase_micro[i]+4,NUDGE_MIN,NUDGE_MAX);
            if(snow_prob(&rng,(uint32_t)t->p[SN_G_ACCENT]))out[i].vel=(uint8_t)snow_int(&rng,106,127);
        }
        note_index++;
    }
    if(!preserve&&channel>=4u&&density>0&&density<100){
        /* Real sequencer ties carry note-offs across steps. Do not turn a
         * bass line or a harmonic phrase into a row of drum-length triggers. */
        for(uint32_t i=0;i<len;i++)if(out[i].time==ST_NOTE&&out[i].n){
            uint32_t hold=channel==5u?snow_int(&rng,family>=9u?1u:3u,family>=9u?4u:16u):snow_int(&rng,1u,family<6u?7u:3u);
            for(uint32_t j=1;j<hold&&i+j<len&&out[i+j].time==ST_REST;j++){
                memset(&out[i+j],0,sizeof out[i+j]);out[i+j].time=ST_TIE;
            }
            if(channel==4u&&snow_prob(&rng,15))out[i].flags|=SF_SLIDE;
            if(channel==5u)out[i].vel=(uint8_t)snow_int(&rng,78,112);
        }
    }
    if(repeat13)memcpy(out+32,out,16u*sizeof *out);
}
