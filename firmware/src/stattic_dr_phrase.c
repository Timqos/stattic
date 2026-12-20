/* SPDX-License-Identifier: GPL-3.0-only
 * Model:Cycles / epow6oow IDM, Braindance, Clicks-and-Cuts & Ambient Techno Drum Engine.
 * Inspired by Autechre, Aphex Twin (SAW), Boards of Canada, Rei Harakami & Cycles-core.
 * Zero Latin/pop tresillo cliches: true asymmetric breaks, polymetric 5/7/9/11/13-step cycles,
 * surgical micro-ticks, breathing space, x2 ghost micro-ratchets, and clean p-locks. */

static uint32_t dp_euclid(uint32_t len,uint32_t pulses,uint32_t off)
{
    uint32_t m=0,bucket=0;
    if(!len)return 0;
    if(len>32u)len=32u;
    for(uint32_t i=0;i<len;i++){bucket+=pulses;if(bucket>=len){bucket-=len;m|=1u<<i;}}
    off%=len;
    if(!off)return m;
    uint32_t mask=len==32u?0xFFFFFFFFu:((1u<<len)-1u);
    return ((m<<off)|(m>>(len-off)))&mask;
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

/* 8 Authentic IDM / Braindance / Ambient Techno / Polymetric Cycles Groove Archetypes (64 steps) */
static void stattic_dr_phrase(stattic_pattern_t *p,uint32_t len,uint32_t which,uint32_t dens,uint32_t cx,uint32_t *r)
{
    if(!len)len=16u;
    if(len>NSTEP)len=NSTEP;
    for(uint32_t s=0;s<NSTEP;s++)for(uint32_t l=0;l<16u;l++)
        if((which>>ST_LANE_CATEGORY[l])&1u)dstep_clr(&p->drum[s],l);

    /* Electronic micro-perc lanes (high ticks, metallic pings, chimes, liquid drops — never Latin conga spam) */
    static const uint8_t pl[8]={7,10,11,12,13,14,15,9};
    uint32_t style=snow_int(r,0,7);
    if(dens<28u&&snow_prob(r,55))style=snow_prob(r,50)?1u:7u;
    uint32_t sn=snow_prob(r,60)?2u:7u;                               /* tight IDM snare or micro-rim */
    uint32_t sn2=sn==2u?(snow_prob(r,55)?7u:8u):2u;                  /* ghost rim / metallic snare */
    uint32_t hat=4u,hat2=snow_prob(r,65)?6u:5u;
    uint32_t p1=pl[snow_int(r,0,7)],p2;do p2=pl[snow_int(r,0,7)];while(p2==p1);

    /* Polymetric cycle lengths for Model:Cycles evolving phase shifts across 64 steps! */
    static const uint8_t POLY_H[5]={7,9,11,13,15};
    static const uint8_t POLY_P[5]={5,7,9,11,13};
    uint32_t h_cyc=POLY_H[snow_int(r,0,4)],p1_cyc=POLY_P[snow_int(r,0,4)],p2_cyc=POLY_P[snow_int(r,0,4)];
    uint32_t h_pat=dp_euclid(h_cyc,snow_int(r,2,h_cyc/2u+1u),snow_int(r,0,h_cyc-1u));
    uint32_t p1_pat=dp_euclid(p1_cyc,snow_int(r,1,2+(cx>50u)),snow_int(r,0,p1_cyc-1u));
    uint32_t p2_pat=dp_euclid(p2_cyc,snow_int(r,1,2),snow_int(r,0,p2_cyc-1u));

    /* 2-bar (32-step) asymmetric IDM/Braindance kick & snare templates (ZERO 0-6-10 Latin tresillo!) */
    static const uint32_t K_IDM[4]={
        (1u<<0)|(1u<<11)|(1u<<14)|(1u<<16)|(1u<<27),                 /* 0,11,14 | 16,27 — fractured Autechre */
        (1u<<0)|(1u<<7)|(1u<<10)|(1u<<16)|(1u<<22)|(1u<<29),         /* 0,7,10 | 16,22,29 — asymmetric skip */
        (1u<<0)|(1u<<10)|(1u<<11)|(1u<<16)|(1u<<19)|(1u<<26),        /* 0,10,11 | 16,19,26 — stuttered double */
        (1u<<0)|(1u<<5)|(1u<<13)|(1u<<16)|(1u<<24)|(1u<<30),         /* 0,5,13 | 16,24,30 — off-axis IDM */
    };
    static const uint32_t S_IDM[4]={
        (1u<<4)|(1u<<13)|(1u<<20)|(1u<<28),                          /* 4,13 | 20,28 — shifted late snare */
        (1u<<5)|(1u<<12)|(1u<<20)|(1u<<29),                          /* 5,12 | 20,29 — Autechre micro-shift */
        (1u<<8)|(1u<<24)|(1u<<27),                                   /* 8 | 24,27 — half-time + late ghost */
        (1u<<4)|(1u<<11)|(1u<<22)|(1u<<28),                          /* 4,11 | 22,28 — fractured braindance */
    };
    static const uint32_t K_BRK[3]={
        (1u<<0)|(1u<<10)|(1u<<18)|(1u<<26),                          /* classic Aphex/Warp broken amen feel */
        (1u<<0)|(1u<<2)|(1u<<10)|(1u<<16)|(1u<<22)|(1u<<26),         /* double-kick braindance break */
        (1u<<0)|(1u<<10)|(1u<<14)|(1u<<16)|(1u<<23)|(1u<<26),        /* syncopated micro-breakbeat */
    };
    static const uint32_t K_BOC[3]={
        (1u<<0)|(1u<<3)|(1u<<11)|(1u<<16)|(1u<<19)|(1u<<26),         /* Boards of Canada dusty half-time */
        (1u<<0)|(1u<<10)|(1u<<14)|(1u<<16)|(1u<<27),                 /* heavy downtempo pocket */
        (1u<<0)|(1u<<5)|(1u<<10)|(1u<<16)|(1u<<21)|(1u<<30),         /* warm tape trip-IDM */
    };

    uint32_t k32=0,k2_32=0,s32=0,s2_32=0;
    uint32_t pick=snow_int(r,0,3);
    int lazy_timing=0;

    switch(style){
    case 0:                                                          /* AUTECHRE / CLICKS & CUTS */
        k32=K_IDM[pick];
        k2_32=(1u<<snow_int(r,6,9))|(1u<<snow_int(r,21,25));
        s32=S_IDM[snow_int(r,0,3)];
        s2_32=(1u<<7)|(1u<<15)|(1u<<23)|(1u<<31);
        break;
    case 1:                                                          /* CONTINUUM AMBIENT TECHNO */
        k32=snow_prob(r,60)?0x11111111u:0x01010101u;                 /* steady deep hypnotic pulse (4/4 or 2/4) */
        k2_32=snow_prob(r,50)?((1u<<14)|(1u<<30)):(1u<<27);
        s32=snow_prob(r,55)?((1u<<12)|(1u<<28)):((1u<<8)|(1u<<24));  /* spacious minimal rim/snare */
        s2_32=(1u<<snow_int(r,6,11))|(1u<<snow_int(r,22,27));
        break;
    case 2:                                                          /* APHEX / BRAINDANCE BREAKBEAT */
        k32=K_BRK[pick%3u];
        k2_32=(1u<<15)|(1u<<31);
        s32=(1u<<4)|(1u<<12)|(1u<<20)|(1u<<28);
        s2_32=(1u<<7)|(1u<<9)|(1u<<15)|(1u<<23)|(1u<<25)|(1u<<30);   /* crisp breakbeat ghost snares */
        break;
    case 3:                                                          /* BOARDS OF CANADA DOWNTEMPO */
        k32=K_BOC[pick%3u];
        k2_32=(1u<<13)|(1u<<29);
        s32=(1u<<8)|(1u<<24);                                        /* heavy hypnotic half-time */
        s2_32=(1u<<6)|(1u<<15)|(1u<<22)|(1u<<31);
        lazy_timing=1;
        break;
    case 4:                                                          /* SUNDAE MICRO-IDM (REI HARAKAMI) */
        k32=(1u<<0)|(1u<<7)|(1u<<14)|(1u<<16)|(1u<<21)|(1u<<26);
        k2_32=(1u<<11)|(1u<<29);
        s32=(1u<<4)|(1u<<11)|(1u<<20)|(1u<<28);
        s2_32=(1u<<2)|(1u<<9)|(1u<<15)|(1u<<19)|(1u<<27);
        break;
    case 5:                                                          /* POLYRHYTHMIC CYCLES (5/7/11/13) */
        k32=dp_euclid(16u,snow_int(r,3,5),0u)|(dp_euclid(16u,snow_int(r,3,5),snow_int(r,0,3))<<16);
        k32|=1u;
        s32=dp_euclid(11u,2u,3u)|(dp_euclid(11u,2u,6u)<<16);         /* drifting off-meter snare */
        s2_32=dp_euclid(9u,2u,1u)|(dp_euclid(9u,2u,4u)<<16);
        break;
    case 6:                                                          /* MINIMAL DUB / HYPNOTIC PULSE */
        k32=0x11111111u;
        k2_32=(1u<<14)|(1u<<30);
        s32=(1u<<12)|(1u<<28);                                       /* sparse dub back-rim */
        s2_32=(1u<<7)|(1u<<22);
        break;
    default:                                                         /* FRACTURED GLITCH-PULSE (SPACIOUS) */
        k32=(1u<<0)|(1u<<11)|(1u<<16)|(1u<<25);
        k2_32=(1u<<14)|(1u<<30);
        s32=(1u<<8)|(1u<<20)|(1u<<29);
        s2_32=(1u<<5)|(1u<<15)|(1u<<23);
        break;
    }

    /* Generate all 64 steps with true 4-bar evolution, silence pockets & polymetric hats/perc */
    uint32_t drop_bar=snow_prob(r,45)?snow_int(r,1,3):99u;           /* occasional breathing drop-out */
    uint32_t drop_start=snow_int(r,8,12);
    for(uint32_t s=0;s<len;s++){
        uint32_t b=s>>4,i=s&15u,idx32=s&31u;
        /* Short 2-3 step silence pocket in one bar for dramatic IDM breathing room */
        if(b==drop_bar&&i>=drop_start&&i<drop_start+3u&&s!=0u)continue;

        /* Bar 3-4 subtle variation (never a rigid 1-bar clone!) */
        int k_on=(int)((k32>>idx32)&1u);
        int k2_on=(int)((k2_32>>idx32)&1u);
        int s_on=(int)((s32>>idx32)&1u);
        int s2_on=(int)((s2_32>>idx32)&1u);

        if(b==2u&&idx32==10u&&snow_prob(r,35))k_on^=1;
        if(b==3u){
            if(i>=12u&&snow_prob(r,45))k_on=0;                       /* open space before bar 1 return */
            if(i==14u&&snow_prob(r,65))s2_on=1;                      /* micro turnaround tick */
            if(i==15u&&snow_prob(r,55))s2_on=1;
        }

        if(k_on&&(s==0u||dens>=32u||snow_prob(r,dens*2u+25u)))
            dp_put(p,s,len,0u,which,s==0u||i==0u?LV_HARD:dp_lv(74,26,r),0);
        else if(k2_on&&snow_prob(r,32u+dens/2u))
            dp_put(p,s,len,1u,which,dp_lv(44,32,r),0);

        if(s_on&&(dens>=18u||snow_prob(r,78)))
            dp_put(p,s,len,sn,which,dp_lv(74,26,r),0);
        else if(s2_on&&snow_prob(r,30u+cx/2u))
            dp_put(p,s,len,sn2,which,dp_lv(28,36,r),(cx>45u&&snow_prob(r,18))?1u:0u);

        /* Hats: clicks-and-cuts bursts OR polymetric cycle OR minimal dub offbeats (NEVER busy pop shaker) */
        int h_hit=0,h2_hit=0;
        if(style==1u||style==6u){                                    /* Ambient Techno / Minimal Dub */
            h_hit=(i%4u==2u)||(snow_prob(r,18)&&(i&1u));
            h2_hit=(s%h_cyc==0u)&&snow_prob(r,55);
        }else if(style==0u||style==4u||style==7u){                   /* Clicks & Cuts / Rei Harakami / Glitch-Pulse */
            h_hit=(int)((h_pat>>(s%h_cyc))&1u);
            /* Surgical 2-step micro-flurry followed by air */
            if((i==6u||i==7u||i==14u||i==15u)&&snow_prob(r,22u+cx/4u))h2_hit=1;
        }else{                                                       /* Braindance / BoC / Polymetric Cycles */
            h_hit=(int)((h_pat>>(s%h_cyc))&1u)||((i%4u==2u)&&snow_prob(r,55));
            h2_hit=(i==14u||i==6u)&&snow_prob(r,35);
        }
        if(h_hit&&snow_prob(r,45u+dens/2u))
            dp_put(p,s,len,hat,which,(i%4u==2u)?dp_lv(56,26,r):dp_lv(26,38,r),(style==2u||style==4u)&&snow_prob(r,10)?1u:0u);
        if(h2_hit&&snow_prob(r,40u+cx/2u))
            dp_put(p,s,len,hat2,which,dp_lv(38,34,r),0);

        /* Electronic micro-perc: sparse polymetric 5/7/9/11/13-step cycles (Model:Cycles signature!) */
        if(((p1_pat>>(s%p1_cyc))&1u)&&snow_prob(r,32u+dens/2u))
            dp_put(p,s,len,p1,which,dp_lv(38,42,r),0);
        if(((p2_pat>>(s%p2_cyc))&1u)&&snow_prob(r,22u+cx/3u))
            dp_put(p,s,len,p2,which,dp_lv(30,38,r),0);

        /* Organic IDM / BoC microtiming pocket (straighter on techno, lazily drifted on BoC/IDM) */
        int32_t m=0;
        if(lazy_timing){
            if(s_on)m=(int32_t)snow_int(r,1,3);                      /* laid-back Boards of Canada snare */
            else if(i&1u)m=(int32_t)snow_int(r,0,3)-1;
        }else if(style!=1u&&style!=6u){
            if(i&1u)m=(int32_t)snow_int(r,0,2);
        }
        p->micro[s]=(int8_t)clamp(m,MICRO_MIN,MICRO_MAX);
    }

    /* Guarantee beat 1 anchor when kick is generated */
    if((which&1u)&&!dstep_has(&p->drum[0],0))dstep_set(&p->drum[0],0,LV_HARD,0);
}

/* Rock-solid 1/16 sync across 4 bars (64 steps) */
static void stattic_dr_tempo_grid(int16_t *pp,uint32_t *r)
{
    (void)r;
    pp[P_SDIV]=2;
    pp[P_SLEN]=64;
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

/* Expressive, bold Elektron/Model:Cycles DR step parameter locks (never P_E2 drive!) */
static plock_t stattic_dr_lock_make(const track_t *t,const int16_t *base,uint32_t step,uint32_t cat,uint32_t *r)
{
    uint32_t x=snow_int(r,0,99);
    uint32_t id=cat==0u?(x<45u?P_E4:x<82u?P_E3:P_E1):
                cat==1u?(x<28u?P_E1:x<54u?P_E4:x<78u?P_REV:P_E3):
                cat==2u?(x<38u?P_PAN:x<70u?P_E4:x<88u?P_E1:P_TFLT):
                (x<26u?P_E3:x<52u?P_E4:x<74u?P_PAN:x<88u?P_REV:P_E1);
    int32_t sp=id==P_PAN?54:id==P_E4?48:id==P_E1?56:id==P_REV?70:id==P_TFLT?40:44;
    int32_t dir=id==P_E1?-1:id==P_REV?1:0;
    return (plock_t){(uint8_t)step,(uint8_t)id,stattic_lock_val(track_desc(t,id),base[id],sp,dir,r)};
}

static void stattic_dr_locks(const track_t *t,stattic_pattern_t *p,const int16_t *base,uint32_t which,uint32_t len,uint32_t *r)
{
    uint32_t style=(uint32_t)clamp(base[SN_G_STYLE],0,100);
    uint32_t chance=style?(32u+style*48u/100u):0u;                   /* bold ~51% at default 40, up to 80% */
    for(uint32_t i=0;i<NLOCK;i++){
        plock_t *l=&p->lock[i];
        if(l->step<NSTEP&&((stattic_dr_cats(&p->drum[l->step])&which)||l->step>=len))l->step=LOCK_FREE;
    }
    if(!chance)return;
    for(uint32_t s=0;s<len;s++){
        uint32_t c=stattic_dr_cats(&p->drum[s])&which;
        if(!c||!snow_prob(r,chance))continue;
        uint32_t cat=0;while(!((c>>cat)&1u))cat++;
        if(cat&&snow_prob(r,20)){                                    /* clean x2 micro-ratchet on hat/snare/perc, never kick */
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
        if(cat&&snow_prob(r,30)){                                    /* dual p-lock on accented snare/perc hits */
            uint32_t slot2=slot+1u;
            while(slot2<NLOCK&&p->lock[slot2].step!=LOCK_FREE)slot2++;
            if(slot2<NLOCK){
                plock_t l2=stattic_dr_lock_make(t,base,s,cat,r);
                if(l2.param!=p->lock[slot].param)p->lock[slot2]=l2;
            }
        }
    }
}
