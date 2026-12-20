/* SPDX-License-Identifier: GPL-3.0-only
 * Model:Cycles / epow6oow Generative Drum Groove Engine ("continuum." & "sundae.").
 * 8 cohesive 4-bar (64-step) groove archetypes on a locked 1/16 grid, with A-A'-A-B fills,
 * subtle pocket microtiming, expressive Model:Cycles p-locks, and zero hard clipping. */

static uint32_t dp_euclid16(uint32_t pulses,uint32_t off)
{
    uint32_t m=0,bucket=0;
    for(uint32_t i=0;i<16u;i++){bucket+=pulses;if(bucket>=16u){bucket-=16u;m|=1u<<i;}}
    off&=15u;
    return off?((m<<off)|(m>>(16u-off)))&0xFFFFu:m;
}

static uint32_t dp_lv(uint32_t lo,uint32_t span,uint32_t *r)
{
    uint32_t v=lo+snow_int(r,0,span);
    return v>=88u?LV_HARD:v>=62u?LV_NORM:v>=42u?LV_SOFT:LV_GHOST;
}

static void dp_put(stattic_pattern_t *p,uint32_t s,uint32_t len,uint32_t lane,uint32_t which,uint32_t lv,uint32_t rat)
{
    if(s>=len||!((which>>ST_LANE_CATEGORY[lane&15u])&1u))return;
    dstep_set(&p->drum[s],lane,lv,ST_LANE_CATEGORY[lane&15u]?rat:0u);
}

/* 8 Model:Cycles groove archetypes built over 4 bars (64 steps) with A-A'-A-B evolution */
static void stattic_dr_phrase(stattic_pattern_t *p,uint32_t len,uint32_t which,uint32_t dens,uint32_t cx,uint32_t *r)
{
    if(!len)len=16u;
    if(len>NSTEP)len=NSTEP;
    for(uint32_t s=0;s<NSTEP;s++)for(uint32_t l=0;l<16u;l++)
        if((which>>ST_LANE_CATEGORY[l])&1u)dstep_clr(&p->drum[s],l);

    static const uint8_t pl[8]={7,9,10,11,12,13,14,15};
    static const uint8_t primes[5]={3,5,7,9,11};
    uint32_t style=snow_int(r,0,7);
    if(dens<28u&&snow_prob(r,55))style=snow_prob(r,50)?1u:7u;
    uint32_t sn=snow_prob(r,65)?2u:3u,sn2=sn==2u?(snow_prob(r,60)?7u:3u):8u;
    uint32_t hat=4u,hat2=snow_prob(r,65)?6u:5u;
    uint32_t p1=pl[snow_int(r,0,7)],p2;do p2=pl[snow_int(r,0,7)];while(p2==p1);

    /* Base 16-step groove masks per archetype */
    uint32_t km=0,k2m=0,sm=0,s2m=0,hm=0,h2m=0,pm1=0,pm2=0;
    switch(style){
    case 0:                                                          /* SUNDAE IDM MICRO-GROOVE */
        km=0x0401u|(snow_prob(r,55)?0x0040u:0x0100u);                /* 0, 10 + 6 or 8 */
        if(snow_prob(r,45))k2m=0x4000u;                              /* pickup kick 2 */
        sm=0x1010u;                                                  /* crisp 4, 12 */
        s2m=(snow_prob(r,60)?0x0080u:0u)|(snow_prob(r,55)?0x8000u:0x0200u);
        hm=dp_euclid16(snow_int(r,7,13),snow_int(r,0,3));
        h2m=0x0804u;
        pm1=dp_euclid16(primes[snow_int(r,0,2)],snow_int(r,1,15));
        pm2=dp_euclid16(primes[snow_int(r,0,1)],snow_int(r,2,15));
        break;
    case 1:                                                          /* CONTINUUM MINIMAL PULSE */
        km=0x0101u|(snow_prob(r,40)?0x4000u:0u);                     /* warm deep 0, 8 */
        if(snow_prob(r,45))k2m=0x0400u;
        sm=snow_prob(r,55)?0x1010u:0x0100u;                          /* tactile rim/snare */
        s2m=snow_prob(r,50)?0x0040u:0x2000u;
        hm=0x4444u|(snow_prob(r,50)?0x0101u:0u);                     /* airy offbeat shimmer */
        h2m=snow_prob(r,60)?0x0400u:0x1000u;
        pm1=dp_euclid16(snow_int(r,3,5),snow_int(r,1,14));
        pm2=dp_euclid16(snow_int(r,2,3),snow_int(r,3,15));
        break;
    case 2:                                                          /* BROKEN 2-STEP / UKG SHUFFLE */
        km=0x0401u|(snow_prob(r,40)?0x0080u:0u);                     /* classic skippy 0, 10 */
        k2m=snow_prob(r,60)?0x4000u:0x2000u;
        sm=0x1010u;                                                  /* 4, 12 */
        s2m=0x0280u;                                                 /* 7, 9 ghosts */
        hm=0x5555u|0x0404u;                                          /* bouncy 8ths + skips */
        h2m=0x0404u;
        pm1=dp_euclid16(5u,snow_int(r,1,15));
        pm2=dp_euclid16(3u,snow_int(r,2,15));
        break;
    case 3:                                                          /* WARM MINIMAL TECHNO */
        km=0x1111u;                                                  /* steady 4-on-the-floor */
        k2m=snow_prob(r,50)?0x4000u:0x0080u;
        sm=0x1010u;
        s2m=snow_prob(r,45)?0x0200u:0u;
        hm=0x4444u|(snow_prob(r,60)?0x1111u:0u);                     /* crisp offbeat + subtle ticks */
        h2m=0x0404u;
        pm1=dp_euclid16(primes[snow_int(r,1,3)],snow_int(r,1,15));
        pm2=dp_euclid16(primes[snow_int(r,0,2)],snow_int(r,2,15));
        break;
    case 4:                                                          /* DOWNTEMPO / GLITCH-HOP BOUNCE */
        km=0x0001u|(snow_prob(r,60)?0x0040u:0x0020u)|(snow_prob(r,65)?0x0400u:0x2000u);
        k2m=snow_prob(r,55)?0x8000u:0x0008u;
        sm=0x0100u;                                                  /* laid-back half-time beat 3 */
        s2m=0x2800u|(snow_prob(r,50)?0x0010u:0u);
        hm=dp_euclid16(snow_int(r,6,11),snow_int(r,0,3));
        h2m=0x4004u;
        pm1=dp_euclid16(snow_int(r,3,6),snow_int(r,1,15));
        pm2=dp_euclid16(3u,snow_int(r,2,15));
        break;
    case 5:                                                          /* POLYRHYTHMIC CYCLES (EUCLIDEAN) */
        km=dp_euclid16(snow_int(r,3,5),0u)|1u;
        k2m=dp_euclid16(snow_int(r,2,3),snow_int(r,2,14))&~km;
        sm=dp_euclid16(snow_int(r,2,4),snow_int(r,2,6));
        s2m=dp_euclid16(snow_int(r,2,3),snow_int(r,1,15))&~sm;
        hm=dp_euclid16(snow_int(r,7,12),snow_int(r,0,7));
        h2m=dp_euclid16(3u,snow_int(r,1,15));
        pm1=dp_euclid16(5u,snow_int(r,0,15));
        pm2=dp_euclid16(7u,snow_int(r,0,15));
        break;
    case 6:                                                          /* LIQUID ELECTRO */
        km=0x0441u;                                                  /* 0, 6, 10 */
        k2m=snow_prob(r,50)?0x4000u:0u;
        sm=0x1010u;
        s2m=snow_prob(r,55)?0x0080u:0x8000u;
        hm=0x5555u|(snow_prob(r,55)?0x2222u:0u);
        h2m=0x0800u;
        pm1=dp_euclid16(snow_int(r,3,5),snow_int(r,1,15));
        pm2=dp_euclid16(3u,snow_int(r,4,15));
        break;
    default:                                                         /* AMBIENT MICRO-TEXTURE */
        km=0x0001u|(snow_prob(r,55)?0x0400u:0x0100u);
        k2m=snow_prob(r,40)?0x0040u:0u;
        sm=snow_prob(r,50)?0x1000u:0x0100u;
        s2m=0x0020u;
        hm=dp_euclid16(snow_int(r,4,7),snow_int(r,1,7));
        h2m=0x0400u;
        pm1=dp_euclid16(3u,snow_int(r,1,15));
        pm2=dp_euclid16(2u,snow_int(r,4,15));
        break;
    }

    uint32_t bars=(len+15u)/16u;
    for(uint32_t b=0;b<bars;b++){
        uint32_t bk=km,bk2=k2m,bs=sm,bs2=s2m,bh=hm,bh2=h2m,bp1=pm1,bp2=pm2;
        /* A - A' - A - B 4-bar evolution */
        if(b==1u){                                                   /* A': subtle syncopation shift */
            if(snow_prob(r,55))bk2|=1u<<snow_int(r,11,14);
            if(snow_prob(r,50))bs2|=1u<<snow_int(r,7,15);
            bp1=((bp1<<2)|(bp1>>14))&0xFFFFu;
        }else if(b==2u){                                             /* A'': hat & perc variation */
            if(snow_prob(r,45))bh2|=1u<<snow_int(r,6,14);
            bp2=((bp2<<3)|(bp2>>13))&0xFFFFu;
        }else if(b==3u){                                             /* B: tasteful turnaround fill */
            if(snow_prob(r,65))bs2|=0xC000u;                         /* snare pickup on 14-15 */
            if(snow_prob(r,70))bp1|=0xA000u;                         /* perc turnaround */
            if(snow_prob(r,45))bh2|=0x4000u;                         /* open hat lift */
            if(snow_prob(r,40))bk&=~0x1000u;                         /* drop last beat kick for breath */
        }
        /* Scale density gently */
        for(uint32_t i=0;i<16u;i++){
            uint32_t s=b*16u+i;if(s>=len)break;
            if(((bk>>i)&1u)&&(i==0u||dens>=35u||snow_prob(r,dens*2u+25u)))
                dp_put(p,s,len,0u,which,i==0u?LV_HARD:dp_lv(74,26,r),0);
            else if(((bk2>>i)&1u)&&snow_prob(r,35u+dens/2u))
                dp_put(p,s,len,1u,which,dp_lv(48,32,r),0);
            if(((bs>>i)&1u)&&(dens>=20u||snow_prob(r,75)))
                dp_put(p,s,len,sn,which,dp_lv(76,24,r),0);
            else if(((bs2>>i)&1u)&&snow_prob(r,28u+cx/2u))
                dp_put(p,s,len,sn2,which,dp_lv(34,36,r),0);
            if(((bh>>i)&1u)&&snow_prob(r,40u+dens/2u))
                dp_put(p,s,len,hat,which,(i&3u)==2u?dp_lv(58,28,r):dp_lv(28,38,r),0);
            if(((bh2>>i)&1u)&&snow_prob(r,38u+cx/2u))
                dp_put(p,s,len,hat2,which,dp_lv(46,34,r),0);
            if(((bp1>>i)&1u)&&snow_prob(r,36u+dens/2u))
                dp_put(p,s,len,p1,which,dp_lv(46,42,r),0);
            if(((bp2>>i)&1u)&&snow_prob(r,28u+cx/2u))
                dp_put(p,s,len,p2,which,dp_lv(36,42,r),0);
            /* Subtle Model:Cycles offbeat swing pocket */
            p->micro[s]=(int8_t)((i&1u)?snow_int(r,1,2):0);
        }
    }
    /* Ensure beat 1 kick exists when kick is generated */
    if((which&1u)&&!dstep_has(&p->drum[0],0))dstep_set(&p->drum[0],0,LV_HARD,0);
}

/* Rock-solid 1/16 sync across 4 bars (64 steps) — never randomly desyncs to 8T! */
static void stattic_dr_tempo_grid(int16_t *pp,uint32_t *r)
{
    (void)r;
    pp[P_SDIV]=2;                                                    /* locked 1/16 grid */
    pp[P_SLEN]=64;                                                   /* full 4-bar groove */
}

static void stattic_dr_echo(int16_t *pp,uint32_t *r)
{
    (void)r;pp[SN_SUB]=0;pp[SN_MIX]=0;
}

static uint32_t stattic_dr_cats(const dstep_t *d)
{
    uint32_t m=dstep_mask(d),c=0;
    for(uint32_t l=0;l<16u;l++)if((m>>l)&1u)c|=1u<<ST_LANE_CATEGORY[l];
    return c;
}

/* Expressive Model:Cycles DR parameter locks: P_E1 (tone/filter), P_E3 (sweep/pitch), P_E4 (decay), P_PAN (stereo!).
 * Never locks P_E2 (drive), keeping drums punchy and clip-free! */
static plock_t stattic_dr_lock_make(const track_t *t,const int16_t *base,uint32_t step,uint32_t cat,uint32_t *r)
{
    uint32_t x=snow_int(r,0,99);
    uint32_t id=cat==0u?(x<55u?P_E4:P_E3):
                cat==2u?(x<45u?P_PAN:x<75u?P_E4:P_E1):
                x<35u?P_E3:x<68u?P_E4:x<85u?P_PAN:P_E1;
    int32_t sp=id==P_PAN?26:id==P_E4?30:id==P_E1?36:24;
    int32_t dir=id==P_E1?-1:0;
    return (plock_t){(uint8_t)step,(uint8_t)id,stattic_lock_val(track_desc(t,id),base[id],sp,dir,r)};
}

static void stattic_dr_locks(const track_t *t,stattic_pattern_t *p,const int16_t *base,uint32_t which,uint32_t len,uint32_t *r)
{
    uint32_t chance=(uint32_t)clamp(base[SN_G_STYLE],0,100)*42u/100u;
    for(uint32_t i=0;i<NLOCK;i++){
        plock_t *l=&p->lock[i];
        if(l->step<NSTEP&&((stattic_dr_cats(&p->drum[l->step])&which)||l->step>=len))l->step=LOCK_FREE;
    }
    for(uint32_t s=0;s<len;s++){
        uint32_t c=stattic_dr_cats(&p->drum[s])&which;
        if(!c||!snow_prob(r,chance))continue;
        uint32_t cat=0;while(!((c>>cat)&1u))cat++;
        if(cat&&snow_prob(r,22)){                                    /* clean x2 micro-ratchet on hat/snare/perc, never kick */
            for(uint32_t l=0;l<16u;l++)if(ST_LANE_CATEGORY[l]==cat&&dstep_has(&p->drum[s],l)){
                dstep_set(&p->drum[s],l,dstep_lvl(&p->drum[s],l),1);break;
            }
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
