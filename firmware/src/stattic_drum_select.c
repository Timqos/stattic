/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner: "a drum channel like Fractal Bits": billions of short glitchy digital sounds, few deep
 * kicks, FM, bit-crush, decimation, an inner stutter) DR's sounds are made, not picked. Each of the 16 lanes holds a
 * 32-bit genome (stattic_drum_dna); its fields are read by the lane's role (stattic_drum_catalog.h) into one sound of
 * the drum synth (drum_synth.c), its crush (bits, sample-and-hold) and its stutter (2-4 hits ~45-90 ms apart, each
 * softer). A field is a small musical step (a pitch, a decay, a crush...), so a mutation (one field one step) is a
 * small change of the sound; a new genome a new sound. The same genome is always the same sound (a project, a
 * snapshot, the history) */
static uint32_t st_mix32(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
static uint8_t st_u7(int32_t v){return (uint8_t)clamp(v,0,127);}
/* the genome's fields: body, pitch, decay, bend, bend time, noise, filter, crush, stutter, its gap, colour */
enum { GF_BODY, GF_PITCH, GF_DECAY, GF_BEND, GF_BTIME, GF_NOISE, GF_FILTER, GF_CRUSH, GF_STUT, GF_GAP, GF_COLOR, GF_N };
static const uint8_t ST_GF_SH[GF_N]={0,3,8,12,15,17,20,23,26,28,30},ST_GF_BITS[GF_N]={3,5,4,3,2,3,3,3,2,2,2};
static uint32_t st_gf(uint32_t g,uint32_t f){return (g>>ST_GF_SH[f])&((1u<<ST_GF_BITS[f])-1u);}
static uint32_t st_gf_put(uint32_t g,uint32_t f,uint32_t v)
{
    uint32_t m=((1u<<ST_GF_BITS[f])-1u)<<ST_GF_SH[f];
    return (g&~m)|((v<<ST_GF_SH[f])&m);
}
/* the loudness of a sound, by its role and fields, in 1/4 dB (fitted on the host: tests/stattic_dr_level.c) */
#include "stattic_dr_trim.h"
#include "stattic_bits.c"
/* (2026-12-16, the owner's Fractal Bits video) lane's sound for genome g into voice s: the formula, its numbers,
 * the rate, the gate, the crush, by the lane's role. vel the hit, tune16 1/16 semitones, bendm / lenm HOME 1
 * BEND and LENGTH (-64 .. 63) */
static const uint8_t DB_MUL[8]={1,3,5,7,2,9,11,13},DB_SH[8]={1,1,2,2,3,4,6,8},DB_DROP[8]={0,0,0,1,2,3,4,5};
static const int16_t DB_LP[4]={32767,22000,14000,8000},DB_HP[4]={1500,3000,5500,9000};
/* (2026-12-16, the owner: four instruments again) each lane plays its instrument's sound moved: semitones, and
 * DECAY_K steps (kick 2 lower; clap higher, shorter; the open hat long, the pedal short; the toms, crash, ride,
 * shaker, conga, cowbell: the percussion pitched about) */
static const int8_t ST_LANE_SEMI[16]={0,-3,0,3,0,0,0,7,-3,-5,2,12,9,14,4,11},ST_LANE_DEC[16]={0,4,0,-2,0,18,-6,-6,-3,4,0,10,6,-6,0,-2};
static const uint8_t ST_DR_REP[4]={0,2,6,11};             /* (the lane each instrument's sound is made on) */
static const uint8_t ST_DR_MEAS[4]={0,2,4,14};            /* (a lane of each, little moved: its loudness checked there) */
static void stattic_bits_make(dbits_t *s,uint32_t lane,uint32_t g,uint32_t vel,int32_t tune16,int32_t bendm,int32_t lenm)
{
    uint32_t role=ST_LANE_CATEGORY[lane&15u]&3u;
    int32_t semi=ST_LANE_SEMI[lane&15u];
    lenm+=ST_LANE_DEC[lane&15u]*3;lane=ST_DR_REP[role];
    uint32_t A=st_gf(g,GF_BODY),P=st_gf(g,GF_PITCH),D=st_gf(g,GF_DECAY),B=st_gf(g,GF_BEND),T=st_gf(g,GF_BTIME),
             N=st_gf(g,GF_NOISE),F=st_gf(g,GF_FILTER),C=st_gf(g,GF_CRUSH),S=st_gf(g,GF_STUT),G=st_gf(g,GF_GAP),R=st_gf(g,GF_COLOR);
    static const uint8_t bend[8]={0,3,7,12,19,24,36,48};
    /* lengths: lo .. hi ms, and their decay (DECAY_K index, -60 dB) */
    static const uint16_t lo[5]={180,70,20,50,120},hi[5]={600,320,160,450,500};
    static const uint8_t ilo[5]={68,50,26,44,60},ihi[5]={91,79,66,86,88};
    uint32_t k=lane==1u?4u:role;
    int32_t ms=(int32_t)(lo[k]+(uint32_t)(hi[k]-lo[k])*D*D/225u),idx=(int32_t)(ilo[k]+(uint32_t)(ihi[k]-ilo[k])*D/15u);
    if(lane==9u)ms=ms*8/5,idx+=8;                      /* (D4: the longer hat) */
    ms=ms*(128+lenm)/128;idx+=lenm/3;
    int32_t blocks=ms*(int32_t)FS/1000/CTL;if(blocks<2)blocks=2;
    int32_t note;
    memset(s,0,sizeof *s);
    s->lfsr=st_mix32(g^0x2545f491u)|1u;
    s->form=(uint8_t)A;s->p1=DB_MUL[R+4u*(G&1u)];s->p2=(uint8_t)(3u+N);s->p3=(uint8_t)(6u+G*2u);
    s->mask=(uint8_t)(0xFFu&~((1u<<DB_DROP[C])-1u));s->sh=DB_SH[C];s->ka=32767;
    s->bend=bend[B]*16;s->kpe=(int32_t)ds_k32(10u+T*10u);
    if(role==ST_ROLE_KICK){                                     /* a deep sine falling, some bits on top */
        s->kind=DB_KICK;note=28+(int32_t)(P*12u/31u);
        s->bend=(16+(int32_t)B*5)*16;s->kpe=(int32_t)ds_k32(16u+T*7u);
        s->click=6000+(int32_t)R*3000;s->grit=(uint8_t)(A>=5u?(A-4u)*80u:0u);
        s->p1=DB_MUL[R];s->p2=(uint8_t)(5u+N);
        s->att=1;s->kdec=(int32_t)ds_k32((uint32_t)clamp(idx,0,127));
    }else{
        if(role==ST_ROLE_SNARE){note=40+(int32_t)(P*24u/31u);s->noise=(uint8_t)(A<4u?4u:2u);}
        else if(role==ST_ROLE_HAT){note=64+(int32_t)(P*24u/31u);s->noise=(uint8_t)(A<3u?6u:A<5u?3u:1u);s->kh=6000+(int32_t)F*2500;}
        else{note=lane==1u?12+(int32_t)(P*20u/31u):20+(int32_t)(P*50u/31u);s->noise=(uint8_t)(N==7u?3u:0u);
            if(G==3u)s->bend=-s->bend;}                       /* (now and then rising) */
        if(role!=ST_ROLE_HAT){if(F<4u)s->ka=DB_LP[F];else s->kh=DB_HP[F-4u];}
        s->click=role==ST_ROLE_HAT?0:2000+(int32_t)R*1500;
        s->kdec=(int32_t)ds_k32((uint32_t)clamp(idx,0,127));
        if(S==0u)s->att=1;                                        /* a hit */
        else if(S==1u){s->att=1;s->hold=(uint16_t)(blocks*4/5);s->rel=20000;}   /* a block cut hard */
        else if(S==2u){s->att=(uint16_t)(blocks*3/10);s->kdec=(int32_t)ds_k32((uint32_t)clamp(idx-10,0,127));}   /* a swell */
        else{s->att=1;s->hold=(uint16_t)(blocks*2/5);s->kdec=(int32_t)ds_k32((uint32_t)clamp(idx-8,0,127));}  /* held, then falling */
        if(!s->att)s->att=1;
    }
    if(bendm>0)s->bend+=s->bend>=0?bendm*8:-bendm*8;else if(bendm<0)s->bend=s->bend*(64+bendm)/64;
    s->base16=(note+semi)*16+(int32_t)(st_mix32(g)&15u)+tune16;
    s->tph=(((st_mix32(g^0x68e31da4u)>>8)&0x1FFFu)|(1u<<s->p3)|(1u<<s->p2))<<16;   /* (t starts on: its slow bits already set) */
    s->pe=s->bend?32767:0;
    s->blk=1;s->env=0;s->env_to=(int32_t)(32767u/s->att);
    db_pitch(s);
    s->gain=(int32_t)vel*258;
    s->lg=db_q10((uint32_t)clamp(128+stattic_dr_trim(lane,A,N,C,D,F),0,255));
}
/* the loudest 10 ms of lane's sound g (its first 150 ms), in dB from its role's middle (tests/stattic_dr_level.c):
 * a draw far off it (a formula silent there, a dark crush) is drawn again */
static const int16_t ST_DR_MID[5]={370,345,330,346,346};             /* (1/4 dB: kick, snare, hat, percussion, the low one) */
static int32_t stattic_dna_level(uint32_t lane,uint32_t g)
{
    static dbits_t s;int32_t buf[CTL];uint64_t win[14]={0},best=0;uint32_t k=ST_LANE_CATEGORY[lane&15u]&3u;
    stattic_bits_make(&s,lane,g,110,0,0,0);
    for(uint32_t b=0;b<206u;b++){
        uint64_t e=0;int alive=db_render(&s,buf,CTL);
        for(uint32_t i=0;i<CTL;i++)e+=(uint64_t)((int64_t)buf[i]*buf[i])>>8;
        win[b%14u]=e;uint64_t sum=0;for(uint32_t j=0;j<14u;j++)sum+=win[j];if(sum>best)best=sum;
        if(!alive)break;
    }
    int32_t q=0;while(best>1u){best>>=1;q++;}                /* (log2, a step 3 dB) */
    return q*12-ST_DR_MID[k];
}
/* a new genome for lane: every field drawn */
static uint32_t stattic_dna_new(uint32_t cat,uint32_t *r)  /* (cat: kick, snare, hat, percussion) */
{
    uint32_t x=*r,g=0,lane=ST_DR_MEAS[cat&3u];
    for(uint32_t t=0;t<10u;t++){                                /* (none silent, none blaring) */
        x^=x<<13;x^=x>>17;x^=x<<5;if(!x)x=0x6d2b79f5u;g=st_mix32(x^lane*0x85ebca77u);
#ifndef ST_DR_LEVEL_FREE
        int32_t lv=stattic_dna_level(lane,g);if(lv>=-24&&lv<=18)break;
#endif
    }
    *r=x;
    return g;
}
static int stattic_dna_ok(uint32_t cat,uint32_t g)
{
    int32_t lv=stattic_dna_level(ST_DR_MEAS[cat&3u],g);return lv>=-24&&lv<=18;
}
/* genome g mutated a little: n fields, each one step up or down (the body and the noise, kinds: now and then
 * another); the pitch, decay, filter and crush most often */
static uint32_t stattic_dna_mutate(uint32_t g,uint32_t n,uint32_t *r)
{
    /* (2026-12-16, the owner: "the sounds do not change") steps that are heard: the pitch 2-4, the length 1-3,
     * the others one; the formula and the gate kinds more often */
    static const uint8_t w[GF_N]={4,5,4,3,1,3,3,3,2,1,2};         /* (weights, of 31) */
    for(uint32_t k=0;k<n;k++){
        uint32_t x=*r;x^=x<<13;x^=x>>17;x^=x<<5;*r=x;
        uint32_t pick=x%31u,f=0;while(pick>=w[f]){pick-=w[f];f++;}
        int32_t top=(int32_t)(1u<<ST_GF_BITS[f])-1,v=(int32_t)st_gf(g,f);
        int32_t step=f==GF_PITCH?2+(int32_t)((x>>10)%3u):f==GF_DECAY?1+(int32_t)((x>>10)%3u):1;
        if(f==GF_BODY||f==GF_STUT)v=(v+1+(int32_t)((x>>8)%(uint32_t)top))&top;   /* (a kind: any other) */
        else v=v+step>top?v-step:v-step<0?v+step:(x>>8)&1u?v+step:v-step;
        g=st_gf_put(g,f,(uint32_t)clamp(v,0,top));
    }
    return g;
}
/* every instrument of mask (bit 0 kick .. 3 percussion): a new sound */
static void stattic_drum_random(uint32_t *dna,uint32_t mask,uint32_t *state)
{
    for(uint32_t c=0;c<4u;c++)if((mask>>c)&1u){
        uint32_t g;do g=stattic_dna_new(c,state);while(g==dna[c]);
        dna[c]=g;
    }
}
static uint32_t stattic_dr_rtm_ms;                   /* (K1 / K2 turned: the header's RTM number, stattic_ui_support.c) */
