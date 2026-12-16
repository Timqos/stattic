/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner: "look how the rhythms must be built", his DrumBox Morpher's SEQ GEN) DR's beat as that
 * generator builds it, on 32 steps, each drum twice (the main one and its second lane: kick 2, the second snare or
 * the clap, the pedal or open hat, a second percussion sound). One of four styles decides kick and snare:
 *  0  kick euclidean (5-11 hits, turned 0-4), kick 2 now and then (15 % a step); snare on 9 and 25 (beats 3),
 *     its second on 11 12 27 28 30, each by chance;
 *  1  kick euclidean (3-7), kick 2 euclidean (2-6) where the kick is not; snare euclidean (2-7, turned 1-10),
 *     ghosts by chance, now and then a pair;
 *  2  kick on 1 11 17 27, kick 2 on 15 and 31 by chance, now and then on 9 too; snare on 5 13 21 29, 13 and 29
 *     now and then a step early;
 *  3  as 1 with a kick of 4-11 hits.
 * The kick then takes the one four times in ten. Hats: euclidean, 9-28 hits turned 0-16; the second hat little
 * rolls of 2-3. Percussion: two euclidean lines of a prime number of hits (3 5 7 11 13 17), anywhere. Every hit its
 * own velocity (ghost, soft, normal, hard). Its locks and its echo below */
static uint32_t dp_euclid32(uint32_t pulses,uint32_t off)      /* (as DrumBox: a bucket, then turned right by off) */
{
    uint32_t m=0,bucket=0;
    for(uint32_t i=0;i<32u;i++){bucket+=pulses;if(bucket>=32u){bucket-=32u;m|=1u<<i;}}
    off%=32u;
    return off?(m<<off|m>>(32u-off)):m;
}
static uint32_t dp_lv(uint32_t lo,uint32_t span,uint32_t *r)    /* velocity lo .. lo+span (of 100) as a level */
{
    uint32_t v=lo+snow_int(r,0,span);
    return v>=88u?LV_HARD:v>=62u?LV_NORM:v>=42u?LV_SOFT:LV_GHOST;
}
static void dp_set(stattic_pattern_t *q,uint32_t s,uint32_t lane,uint32_t lv){if(s<32u)dstep_set(&q->drum[s],lane,lv,0);}
static void dp_drumbox(stattic_pattern_t *q,uint32_t *r)
{
    static const uint8_t pl[8]={7,9,10,11,12,13,14,15},primes[6]={3,5,7,11,13,17};
    memset(q->drum,0,sizeof q->drum);
    uint32_t style=snow_int(r,0,3),kick=0,k2=0;
    uint32_t sn=snow_prob(r,60)?2u:3u,sn2=sn==2u?(snow_prob(r,60)?8u:3u):8u;
    uint32_t hat=snow_prob(r,80)?4u:6u,hat2=hat==4u?(snow_prob(r,65)?6u:5u):5u;
    uint32_t p1=pl[snow_int(r,0,7)],p2;do p2=pl[snow_int(r,0,7)];while(p2==p1);
    if(style==0u){
        kick=dp_euclid32(snow_int(r,5,11),snow_int(r,0,4));
        for(uint32_t i=0;i<32u;i++)if(snow_prob(r,15))k2|=1u<<i;
    }else if(style==2u){
        kick=1u|1u<<10|1u<<16|1u<<26;
        if(snow_prob(r,60))k2|=1u<<14;
        if(snow_prob(r,60))k2|=1u<<30;
        if(snow_prob(r,40))kick|=1u<<8;
    }else{
        kick=dp_euclid32(style==1u?snow_int(r,3,7):snow_int(r,4,11),snow_int(r,0,15));
        k2=dp_euclid32(snow_int(r,2,6),snow_int(r,0,15))&~kick;
    }
    if(snow_prob(r,40))kick|=1u;
    for(uint32_t i=0;i<32u;i++){
        if((kick>>i)&1u)dp_set(q,i,0,style==0u?dp_lv(80,20,r):style==2u?LV_HARD:dp_lv(70,30,r));
        else if((k2>>i)&1u)dp_set(q,i,1,style==0u?dp_lv(40,40,r):style==2u?LV_NORM:dp_lv(50,40,r));
    }
    if(style==0u){
        dp_set(q,8,sn,LV_HARD);dp_set(q,24,sn,LV_HARD);
        static const uint8_t g[5]={10,11,26,27,29};
        for(uint32_t i=0;i<5u;i++)if(snow_prob(r,50))dp_set(q,g[i],sn2,dp_lv(30,40,r));
    }else if(style==2u){
        uint32_t a=snow_prob(r,50)?11u:12u,b=snow_prob(r,50)?27u:28u;
        dp_set(q,4,sn,LV_NORM);dp_set(q,a,sn,LV_NORM);dp_set(q,20,sn,LV_NORM);dp_set(q,b,sn,LV_NORM);
    }else{
        uint32_t m=dp_euclid32(snow_int(r,2,7),snow_int(r,1,10));
        for(uint32_t i=0;i<32u;i++)if((m>>i)&1u)dp_set(q,i,sn,dp_lv(70,30,r));
        for(uint32_t i=0;i<32u;i++){
            if(snow_prob(r,8))dp_set(q,i,sn2,dp_lv(30,40,r));
            if(snow_prob(r,5)&&i<31u){dp_set(q,i,sn2,LV_NORM);dp_set(q,i+1u,sn2,LV_SOFT);i++;}
        }
    }
    uint32_t hm=dp_euclid32(snow_int(r,9,28),snow_int(r,0,16));
    for(uint32_t i=0;i<32u;i++)if((hm>>i)&1u)dp_set(q,i,hat,dp_lv(30,50,r));
    for(uint32_t i=0;i<32u;i+=snow_int(r,2,5))if(snow_prob(r,35)){
        dp_set(q,i,hat2,LV_NORM);dp_set(q,i+1u,hat2,LV_SOFT);
        if(snow_prob(r,50))dp_set(q,i+2u,hat2,LV_GHOST);
    }
    uint32_t pa=dp_euclid32(primes[snow_int(r,0,5)],snow_int(r,0,31)),pb=dp_euclid32(primes[snow_int(r,0,5)],snow_int(r,0,31));
    for(uint32_t i=0;i<32u;i++){
        if((pa>>i)&1u)dp_set(q,i,p1,dp_lv(40,50,r));
        if((pb>>i)&1u)dp_set(q,i,p2,dp_lv(30,50,r));
    }
}
/* the drums of which (bit 0 kick .. 3 percussion) written anew on p from a DrumBox beat (its 32 steps again over
 * len), the others kept */
static void stattic_dr_phrase(stattic_pattern_t *p,uint32_t len,uint32_t which,uint32_t dens,uint32_t cx,uint32_t *r)
{
    static stattic_pattern_t q __attribute__((section(".pool")));
    (void)dens;(void)cx;
    dp_drumbox(&q,r);
    for(uint32_t s=0;s<NSTEP;s++)for(uint32_t l=0;l<16u;l++){
        if(!((which>>ST_LANE_CATEGORY[l])&1u))continue;
        dstep_clr(&p->drum[s],l);
        if(s<len&&dstep_has(&q.drum[s%32u],l))dstep_set(&p->drum[s],l,dstep_lvl(&q.drum[s%32u],l),0);
    }
}
/* (the owner: "from 120 BPM slower, so it does not rattle") DR's DIV: DrumBox plays its 32 16ths at 60-140 BPM;
 * from 120 BPM DR's steps are eighths six times in ten (the DrumBox beat at half the tempo), quarters three, 16ths
 * one; below 120 16ths mostly, eighths now and then. LENGTH 32 */
static void stattic_dr_tempo_grid(int16_t *pp,uint32_t *r)
{
    uint32_t bpm=(uint32_t)song.g[G_BPM],x=snow_int(r,0,99),div;
    if(bpm>=120u)div=x<60u?1u:x<90u?0u:2u;
    else div=x<75u?2u:1u;
    pp[P_SDIV]=(int16_t)div;pp[P_SLEN]=32;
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
/* (DrumBox's GEN PARM) DR's parameter locks of the drums of which: on each of their hits, by PARM AMT (x 0.45), a
 * lock: SWEEP (its pitch) 35 %, LENGTH (with a PAN now and then: its air) 35 %, else a clean stutter, the hit twice
 * in its step (not the kick: a LENGTH for it). A lock acts on its whole step */
static uint32_t stattic_dr_cats(const dstep_t *d)              /* (the drums a step plays: bits 0..3) */
{
    uint32_t m=dstep_mask(d),c=0;
    for(uint32_t l=0;l<16u;l++)if((m>>l)&1u)c|=1u<<ST_LANE_CATEGORY[l];
    return c;
}
static plock_t stattic_dr_lock_make(const track_t *t,const int16_t *base,uint32_t step,uint32_t cat,uint32_t *r)
{
    uint32_t x=snow_int(r,0,99),id=x<35u&&cat!=2u?P_E3:x<70u||cat==0u?P_E4:snow_prob(r,50)?P_E1:P_PAN;
    int32_t sp=id==P_PAN?20:id==P_E4?34:id==P_E1?40:30,dir=id==P_E1?-1:0;
    return (plock_t){(uint8_t)step,(uint8_t)id,stattic_lock_val(track_desc(t,id),base[id],sp,dir,r)};
}
static void stattic_dr_locks(const track_t *t,stattic_pattern_t *p,const int16_t *base,uint32_t which,uint32_t len,uint32_t *r)
{
    uint32_t chance=(uint32_t)clamp(base[SN_G_STYLE],0,100)*45u/100u;
    for(uint32_t i=0;i<NLOCK;i++){plock_t *l=&p->lock[i];if(l->step<NSTEP&&(stattic_dr_cats(&p->drum[l->step])&which||l->step>=len))l->step=LOCK_FREE;}
    for(uint32_t s=0;s<len;s++){
        uint32_t c=stattic_dr_cats(&p->drum[s])&which;
        if(!c||!snow_prob(r,chance))continue;
        uint32_t cat=0;while(!((c>>cat)&1u))cat++;
        if(cat&&snow_prob(r,30)){                               /* (a clean stutter: the hit twice in its step) */
            for(uint32_t l=0;l<16u;l++)if(ST_LANE_CATEGORY[l]==cat&&dstep_has(&p->drum[s],l)){dstep_set(&p->drum[s],l,dstep_lvl(&p->drum[s],l),1);break;}
            continue;
        }
        uint32_t slot=0,taken=0;
        for(uint32_t i=0;i<NLOCK;i++)taken|=p->lock[i].step==s;
        if(taken)continue;
        while(slot<NLOCK&&p->lock[slot].step!=LOCK_FREE)slot++;
        if(slot==NLOCK)break;
        p->lock[slot]=stattic_dr_lock_make(t,base,s,cat,r);
    }
}
