/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner's video: a rhythm played by hand on four drums) DR's rhythm: a phrase, not a grid filled
 * by each drum on its own. Mostly one drum a step, as fingers play: a short motif (3-8 steps) of runs (one drum
 * once, twice, three or four times in a row: kick kick, perc perc perc), rests between, the motif again and again
 * with a drum changed here and there, a second motif now and then (A A B A, A B A B, A A A B...), a turn every
 * fourth time; a hat or a percussion on top of a kick now and then. The steps are mostly quarter notes from 120
 * BPM (DR's DIV: 1/4 seven times in ten, 1/8, now and then 1/16), so it walks, it does not rattle; below 120
 * mostly eighths. Every pattern draws its own weights of the four drums (some without hats, some mostly kick and
 * percussion...), its motif lengths (3, 5, 7 against the bar: cycles), its runs, rests, accents, which lanes of a
 * drum it uses (kick 2, clap, the open and the pedal hat, the toms walking down...), its parameter locks, and
 * now and then an echo for the hat or the percussion (one of them). Millions of rhythms, each its own */
#define DP_REST 4u
typedef struct { uint8_t inst, lane, lvl; } dp_ev_t;
typedef struct { uint8_t w[4], rest, run[4], kick1, layer, lanes[4][3], nl[4]; } dp_style_t;
static uint32_t dp_pick(const uint8_t *w,uint32_t avoid,uint32_t *r)
{
    uint32_t t=0;for(uint32_t i=0;i<4u;i++)if(i!=avoid)t+=w[i];
    if(!t)return avoid<4u?avoid:0u;
    uint32_t x=snow_int(r,0,t-1u);
    for(uint32_t i=0;i<4u;i++){if(i==avoid)continue;if(x<w[i])return i;x-=w[i];}
    return 0;
}
static uint32_t dp_lane(const dp_style_t *st,uint32_t inst,uint32_t k,uint32_t *r)
{
    if(inst==0u)return k&&snow_prob(r,25)?1u:0u;                   /* (in a run: kick 2 now and then) */
    return st->lanes[inst][st->nl[inst]>1u&&k?(k+snow_int(r,0,1))%st->nl[inst]:0u];
}
/* a motif of m steps */
static void dp_motif(dp_ev_t *e,uint32_t m,const dp_style_t *st,uint32_t *r)
{
    uint32_t i=0,prev=4u;
    while(i<m){
        if(i&&snow_prob(r,st->rest)){e[i++].inst=DP_REST;continue;}
        uint32_t inst=i==0u&&snow_prob(r,st->kick1)?0u:dp_pick(st->w,snow_prob(r,70)?prev:4u,r);
        uint32_t x=snow_int(r,0,99),run=x<st->run[0]?1u:x<st->run[1]?2u:x<st->run[2]?3u:4u;
        for(uint32_t k=0;k<run&&i<m;k++,i++){
            e[i].inst=(uint8_t)inst;e[i].lane=(uint8_t)dp_lane(st,inst,k,r);
            e[i].lvl=(uint8_t)(k==0u?(snow_prob(r,15)?LV_HARD:LV_NORM):snow_prob(r,15)?LV_GHOST:LV_SOFT);
        }
        prev=inst;
    }
}
/* a step or two of a copy changed: a drum other, a rest, a hit where there was none */
static void dp_vary(dp_ev_t *e,uint32_t m,const dp_style_t *st,uint32_t n,uint32_t *r)
{
    for(uint32_t k=0;k<n;k++){
        uint32_t i=snow_int(r,0,m-1u),x=snow_int(r,0,99);
        if(x<45u&&e[i].inst!=DP_REST){uint32_t in=dp_pick(st->w,e[i].inst,r);e[i].inst=(uint8_t)in;e[i].lane=(uint8_t)dp_lane(st,in,0,r);}
        else if(x<70u&&i)e[i].inst=DP_REST;
        else{uint32_t in=dp_pick(st->w,4u,r);e[i].inst=(uint8_t)in;e[i].lane=(uint8_t)dp_lane(st,in,0,r);e[i].lvl=LV_SOFT;}
    }
}
static void dp_style(dp_style_t *st,uint32_t dens,uint32_t *r)
{
    static const uint8_t perc[8]={7,9,10,11,12,13,14,15};
    st->w[0]=(uint8_t)snow_int(r,25,60);st->w[1]=(uint8_t)snow_int(r,10,40);
    st->w[2]=(uint8_t)(snow_prob(r,25)?0u:snow_int(r,5,35));st->w[3]=(uint8_t)snow_int(r,8,40);
    st->rest=(uint8_t)clamp(45-(int32_t)dens*35/100+(int32_t)snow_int(r,0,10),4,55);
    uint32_t a=snow_int(r,30,65),b=a+snow_int(r,15,30),c=b+snow_int(r,5,15);
    st->run[0]=(uint8_t)a;st->run[1]=(uint8_t)clamp((int32_t)b,0,99);st->run[2]=(uint8_t)clamp((int32_t)c,0,99);
    st->kick1=(uint8_t)snow_int(r,40,90);st->layer=(uint8_t)snow_int(r,0,25);
    st->lanes[0][0]=0;st->nl[0]=1;
    st->lanes[1][0]=(uint8_t)(snow_prob(r,65)?2u:snow_prob(r,60)?3u:8u);st->lanes[1][1]=8;st->nl[1]=(uint8_t)(snow_prob(r,40)?2u:1u);
    st->lanes[2][0]=(uint8_t)(snow_prob(r,70)?4u:6u);st->lanes[2][1]=(uint8_t)(snow_prob(r,50)?5u:6u);st->nl[2]=(uint8_t)(snow_prob(r,40)?2u:1u);
    st->nl[3]=(uint8_t)snow_int(r,1,3);
    for(uint32_t i=0;i<st->nl[3];i++)st->lanes[3][i]=perc[snow_int(r,0,7)];
    if(st->nl[3]==3u&&snow_prob(r,50)){st->lanes[3][0]=10;st->lanes[3][1]=14;st->lanes[3][2]=9;}   /* (the toms walking down) */
}
/* the drums of which (bit 0 kick .. 3 percussion) written anew on p (their old hits gone), the others kept; the
 * new hits mostly on steps the others leave free. p's length len */
static void stattic_dr_phrase(stattic_pattern_t *p,uint32_t len,uint32_t which,uint32_t dens,uint32_t cx,uint32_t *r)
{
    dp_style_t st;dp_style(&st,dens,r);
    for(uint32_t i=0;i<4u;i++)if(!((which>>i)&1u))st.w[i]=st.w[i]/3u+1u;   /* (the others: their places kept below) */
    uint8_t busy[NSTEP]={0};
    for(uint32_t s=0;s<NSTEP;s++)for(uint32_t l=0;l<16u;l++)if(dstep_has(&p->drum[s],l)){
        if((which>>ST_LANE_CATEGORY[l])&1u)dstep_clr(&p->drum[s],l);else busy[s]=1;
    }
    static const uint8_t ms[10]={3,4,4,4,5,6,6,7,8,8};
    uint32_t m=ms[snow_int(r,0,9)],m2=ms[snow_int(r,0,9)];
    dp_ev_t a[8],b[8],cur[8];
    dp_motif(a,m,&st,r);dp_motif(b,m2,&st,r);
    static const char *const forms[6]={"AAAB","AABA","ABAB","AAAA","ABAC","AAAB"};
    const char *form=forms[snow_int(r,0,5)];
    uint32_t s=0,rep=0,var=10u+cx*6u/10u;
    while(s<len){
        char f=form[rep%4u];
        uint32_t n=f=='A'?m:m2;
        memcpy(cur,f=='A'?a:b,sizeof cur);
        if(f=='C'){dp_motif(cur,m2,&st,r);}
        if(rep&&snow_prob(r,var))dp_vary(cur,n,&st,snow_prob(r,30)?2u:1u,r);
        if(rep%4u==3u&&snow_prob(r,40u+cx/3u))dp_vary(cur,n,&st,2,r);   /* (a turn) */
        for(uint32_t i=0;i<n&&s<len;i++,s++){
            const dp_ev_t *e=&cur[i];
            if(e->inst==DP_REST||!((which>>e->inst)&1u))continue;
            if(busy[s]&&!snow_prob(r,st.layer))continue;
            dstep_set(&p->drum[s],e->lane,e->lvl,0);
            if(e->inst==0u&&snow_prob(r,st.layer)){              /* (a hat or a percussion on top of the kick) */
                uint32_t on=st.w[2]&&snow_prob(r,50)?2u:3u;
                if((which>>on)&1u)dstep_set(&p->drum[s],st.lanes[on][0],LV_SOFT,0);
            }
        }
        rep++;
    }
}
/* (from 120 BPM mostly quarters, below mostly eighths) DR's DIV and LENGTH for a new rhythm */
static void stattic_dr_tempo_grid(int16_t *pp,uint32_t *r)
{
    uint32_t bpm=(uint32_t)song.g[G_BPM],x=snow_int(r,0,99),div;
    if(bpm>=120u)div=x<70u?0u:x<92u?1u:2u;
    else div=x<30u?0u:x<85u?1u:2u;
    static const uint8_t lens[3][3]={{16,16,32},{16,32,32},{32,64,64}};
    pp[P_SDIV]=(int16_t)div;pp[P_SLEN]=lens[div][snow_int(r,0,2)];
}
/* (2026-12-16, the owner: "now and then a delay on the hat or the percussion, one of them") DR's echo
 * (drums.c stattic_echo_hit): none four times in ten, else the hat's or the percussion's, its time, repeats,
 * feedback and colour */
static void stattic_dr_echo(int16_t *pp,uint32_t *r)
{
    if(snow_prob(r,40)){pp[SN_SUB]=0;pp[SN_MIX]=0;return;}
    static const uint8_t times[10]={0,0,1,1,1,2,2,3,4,5};
    uint32_t cat=snow_prob(r,50)?1u:2u,t=snow_prob(r,85)?times[snow_int(r,0,9)]:snow_int(r,6,7);
    pp[SN_SUB]=(int16_t)(cat|t<<2);
    pp[SN_MIX]=(int16_t)(snow_int(r,0,3)|snow_int(r,0,3)<<2|snow_int(r,0,3)<<4);
}
/* DR's parameter locks of the drums of which: their steps' locks made anew (PARM AMT how many); a lock acts on
 * its whole step. Kick LENGTH BEND DRIVE, snare FILTER LENGTH DRIVE, hat FILTER LENGTH PAN, percussion PAN BEND
 * FILTER; FILTER only closes, DRIVE only adds */
static const uint8_t ST_DR_LOCK_IDS[4][3]={{P_E4,P_E3,P_E2},{P_E1,P_E4,P_E2},{P_E1,P_E4,P_PAN},{P_PAN,P_E3,P_E1}};
static plock_t stattic_dr_lock_make(const track_t *t,const int16_t *base,uint32_t step,uint32_t cat,uint32_t *r)
{
    uint32_t id=ST_DR_LOCK_IDS[cat&3u][snow_int(r,0,2)];
    int32_t sp=id==P_PAN?14:id==P_E4?28:id==P_E1?42:24,dir=id==P_E1?-1:id==P_E2?1:0;
    return (plock_t){(uint8_t)step,(uint8_t)id,stattic_lock_val(track_desc(t,id),base[id],sp,dir,r)};
}
static uint32_t stattic_dr_cats(const dstep_t *d)              /* (the drums a step plays: bits 0..3) */
{
    uint32_t m=dstep_mask(d),c=0;
    for(uint32_t l=0;l<16u;l++)if((m>>l)&1u)c|=1u<<ST_LANE_CATEGORY[l];
    return c;
}
static void stattic_dr_locks(const track_t *t,stattic_pattern_t *p,const int16_t *base,uint32_t which,uint32_t len,uint32_t *r)
{
    uint32_t chance=10u+(uint32_t)clamp(base[SN_G_STYLE],0,100)*45u/100u;
    for(uint32_t i=0;i<NLOCK;i++){plock_t *l=&p->lock[i];if(l->step<NSTEP&&(stattic_dr_cats(&p->drum[l->step])&which||l->step>=len))l->step=LOCK_FREE;}
    for(uint32_t s=0;s<len;s++){
        uint32_t c=stattic_dr_cats(&p->drum[s])&which;
        if(!c||!snow_prob(r,chance))continue;
        uint32_t slot=0,taken=0;
        for(uint32_t i=0;i<NLOCK;i++)taken|=p->lock[i].step==s;
        if(taken)continue;
        while(slot<NLOCK&&p->lock[slot].step!=LOCK_FREE)slot++;
        if(slot==NLOCK)break;
        uint32_t cat=0;while(!((c>>cat)&1u))cat++;
        p->lock[slot]=stattic_dr_lock_make(t,base,s,cat,r);
    }
}
