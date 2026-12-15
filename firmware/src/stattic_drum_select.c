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
/* crush: low nibble the bits dropped, high nibble the sample-and-hold - 1 (decimation) */
static const uint8_t ST_CRUSH[8]={0x00,0x00,0x06,0x14,0x25,0x37,0x58,0x99};
/* the loudness of a sound, by its role and fields, in 1/4 dB (fitted on the host: tests/stattic_dr_level.c) */
#include "stattic_dr_trim.h"
/* lane's sound for genome g into d; returns its crush, *stut its stutter (repeats | gap in ms << 8) */
static uint32_t stattic_fx_make(dsnd_t *d,uint32_t lane,uint32_t g,uint32_t *stut)
{
    uint32_t role=ST_LANE_CATEGORY[lane&15u]&3u;
    uint32_t A=st_gf(g,GF_BODY),P=st_gf(g,GF_PITCH),D=st_gf(g,GF_DECAY),B=st_gf(g,GF_BEND),T=st_gf(g,GF_BTIME),
             N=st_gf(g,GF_NOISE),F=st_gf(g,GF_FILTER),C=st_gf(g,GF_CRUSH),S=st_gf(g,GF_STUT),G=st_gf(g,GF_GAP),R=st_gf(g,GF_COLOR);
    uint32_t crush=ST_CRUSH[C],reps=0,gap=50;
    memset(d,0,sizeof *d);
    d->fine=(uint8_t)(st_mix32(g^lane*0x9e3779b9u)&15u);
    if(role==ST_ROLE_KICK){                                        /* a deep kick: a sine (tri, FM) falling fast */
        static const uint8_t w[8]={DW_SINE,DW_SINE,DW_SINE,DW_SINE,DW_TRI,DW_TRI,DW_FM,DW_SINE};
        d->wave=w[A];d->pitch=(uint8_t)(28u+P*12u/31u);
        d->bend=(uint8_t)(16u+B*5u);d->btime=(uint8_t)(16u+T*7u);
        d->hold=(uint8_t)(D/4u);d->decay=(uint8_t)(56u+D*2u);d->tlev=127;
        if(R==3u){d->t2=50;d->t2lev=40;}
        d->click=(uint8_t)(15u+R*18u);
        d->drive=(uint8_t)(A==7u?50u:F*5u);
        if(N>=5u){d->src=DN_WHITE;d->nlev=(uint8_t)(30u+(N-5u)*15u);d->ndec=22;d->flt=DF_LP;d->fcut=(uint8_t)(70u+F*4u);}
        crush=C==7u?0x16u:C==6u?0x04u:0u;
    }else if(role==ST_ROLE_SNARE){                                 /* a body and its noise: white, chip, metal, a clap */
        static const uint8_t w[8]={DW_TRI,DW_TRI,DW_TRI,DW_SINE,DW_SINE,DW_FM,DW_SQUARE,DW_BELL};
        static const uint8_t n[8]={DN_WHITE,DN_WHITE,DN_WHITE,DN_WHITE,DN_CHIP,DN_CHIP,DN_METAL,DN_WHITE|DN_CLAP};
        d->wave=w[A];d->pitch=(uint8_t)(45u+P*22u/31u);
        d->bend=(uint8_t)(2u+B*3u);d->btime=(uint8_t)(14u+T*6u);
        d->decay=(uint8_t)(30u+D*2u);d->tlev=(uint8_t)(A>=6u?55u:85u);
        d->src=n[N];d->nlev=105;d->ndec=(uint8_t)(36u+D*2u+(N==7u?6u:0u));d->nhold=(uint8_t)(D/5u);
        d->chip=st_u7(96+(int32_t)P);
        if(F<4u){d->flt=(uint8_t)(DF_BP|(R*5u)<<3);d->fcut=(uint8_t)(78u+F*6u);}
        else{d->flt=DF_HP;d->fcut=(uint8_t)(68u+(F-4u)*8u);}
        d->hpf=40;d->click=(uint8_t)(30u+R*15u);
        reps=S>=2u?S-1u:0u;gap=50u+G*12u;
    }else if(role==ST_ROLE_HAT){                                   /* metal, chip or white noise, high-passed, short */
        static const uint8_t n[8]={DN_METAL,DN_METAL,DN_METAL,DN_CHIP,DN_CHIP,DN_WHITE,DN_WHITE,DN_CYM};
        d->src=n[A];d->pitch=(uint8_t)(50u+P/2u);d->chip=st_u7(104+(int32_t)(P*23u/31u));
        d->nlev=110;d->ndec=(uint8_t)(16u+D*3u+(lane==9u?8u:0u));
        d->flt=(uint8_t)(DF_HP|(R*4u)<<3);d->fcut=(uint8_t)(96u+F*3u);d->hpf=(uint8_t)(80u+F*2u);
        d->click=(uint8_t)(10u+R*10u);
        reps=S>=2u?S-1u:0u;gap=35u+G*9u;
    }else{                                                         /* the zoo: blips, zaps, bells, chips, metal */
        static const uint8_t w[8]={DW_SINE,DW_TRI,DW_SQUARE,DW_FM,DW_BELL,DW_FM,DW_NONE,DW_NONE};
        static const uint8_t bend[8]={0,2,5,9,14,20,28,40},t2[4]={0,64,88,113};
        int32_t base=lane==1u?31:40+(int32_t)lane*2,note=base+(int32_t)(P*26u/31u);
        if(lane==1u)note=31+(int32_t)(P*16u/31u);
        d->wave=w[A];d->pitch=st_u7(note);
        d->bend=bend[B];d->btime=(uint8_t)(8u+T*9u);
        d->decay=(uint8_t)(21u+D*3u+(lane==1u?10u:0u));
        d->tlev=(uint8_t)(A==2u?80u:A==4u?90u:110u);
        d->t2=t2[R];d->t2lev=70;
        d->chip=st_u7(note+30);
        if(A==5u){d->src=DN_WHITE;d->nlev=50;d->ndec=st_u7((int32_t)d->decay-6);}
        else if(A==6u){d->src=DN_CHIP;d->nlev=110;d->ndec=d->decay;}
        else if(A==7u){d->src=DN_METAL;d->nlev=110;d->ndec=d->decay;}
        else if(A==4u){}                                          /* (the bell: no noise, it would carry it) */
        else if(N==5u){d->src=DN_WHITE;d->nlev=40;d->ndec=18;}
        else if(N==6u){d->src=DN_CHIP;d->nlev=60;d->ndec=st_u7((int32_t)d->decay-8);}
        else if(N==7u){d->src=DN_METAL;d->nlev=50;d->ndec=st_u7((int32_t)d->decay-8);}
        if(F==3u||F==4u){d->flt=(uint8_t)(DF_BP|DF_ALL|(2u+F)<<3);d->fcut=st_u7(54+(note+12-69)*7/6+(int32_t)(F-3u)*10);}
        else if(F==5u){d->flt=DF_LP|DF_ALL;d->fcut=85;}
        else if(F>=6u&&lane==1u){d->flt=DF_LP|DF_ALL;d->fcut=(uint8_t)(60u+(F-6u)*10u);}   /* (the low one: darker) */
        else if(F>=6u){d->flt=DF_HP;d->fcut=(uint8_t)(70u+(F-6u)*15u);}
        d->drive=(uint8_t)(A==2u||A==3u?20u:0u);
        d->click=(uint8_t)(5u+R*8u);
        reps=S==3u?2u+(G>>1):S==2u?1u:0u;gap=45u+G*9u;
    }
    d->level=(uint8_t)clamp(128+stattic_dr_trim(lane,A,N,C,D,F),0,255);
    *stut=reps|gap<<8;
    return crush;
}
/* a new genome for lane: every field drawn, the stutter and the heaviest crush rarer, the kick seldom crushed */
static uint32_t stattic_dna_new(uint32_t lane,uint32_t *r)
{
    uint32_t x=*r,role=ST_LANE_CATEGORY[lane&15u]&3u,g;
    x^=x<<13;x^=x>>17;x^=x<<5;if(!x)x=0x6d2b79f5u;g=st_mix32(x^lane*0x85ebca77u);
    uint32_t y=st_mix32(g+0x9e3779b9u),s=y%100u;
    static const uint8_t stp[4]={30,15,15,35};                    /* (percent that stutter: kick never) */
    g=st_gf_put(g,GF_STUT,role==ST_ROLE_KICK||s>=stp[role]?(y>>8)&1u:2u+((y>>9)&1u));
    if(role!=ST_ROLE_PERC&&st_gf(g,GF_CRUSH)>=5u&&((y>>12)&3u))g=st_gf_put(g,GF_CRUSH,(y>>14)&3u);
    if(role==ST_ROLE_KICK&&st_gf(g,GF_CRUSH)>=6u&&((y>>16)&3u))g=st_gf_put(g,GF_CRUSH,0);
    *r=x;
    return g;
}
/* genome g mutated a little: n fields, each one step up or down (the body and the noise, kinds: now and then
 * another); the pitch, decay, filter and crush most often */
static uint32_t stattic_dna_mutate(uint32_t g,uint32_t n,uint32_t *r)
{
    static const uint8_t w[GF_N]={1,5,5,3,2,2,4,3,2,2,2};         /* (weights, of 31) */
    for(uint32_t k=0;k<n;k++){
        uint32_t x=*r;x^=x<<13;x^=x>>17;x^=x<<5;*r=x;
        uint32_t pick=x%31u,f=0;while(pick>=w[f]){pick-=w[f];f++;}
        uint32_t top=(1u<<ST_GF_BITS[f])-1u,v=st_gf(g,f);
        if(f==GF_BODY||f==GF_NOISE)v=(v+1u+(x>>8)%top)&top;      /* (a kind: any other) */
        else if(v==0u)v=1u;else if(v==top)v=top-1u;else v=(x>>8)&1u?v+1u:v-1u;
        g=st_gf_put(g,f,v);
    }
    return g;
}
/* every lane of mask: a new sound */
static void stattic_drum_random(uint32_t *dna,uint32_t mask,uint32_t *state)
{
    for(uint32_t lane=0;lane<16u;lane++)if((mask>>lane)&1u){
        uint32_t g;do g=stattic_dna_new(lane,state);while(g==dna[lane]);
        dna[lane]=g;
    }
}
/* the kit's name: BITS and four hex digits of its genomes (as Fractal Bits shows its seed) */
static void stattic_drum_kit_name(char *b)
{
    uint32_t h=0x811c9dc5u;
    for(uint32_t l=0;l<16u;l++)h=st_mix32(h^stattic_drum_dna[l]);
    static const char hex[]="0123456789ABCDEF";
    b[0]='B';b[1]='I';b[2]='T';b[3]='S';b[4]=' ';
    for(uint32_t i=0;i<4u;i++)b[5u+i]=hex[(h>>(12u-4u*i))&15u];
    b[9]=0;
}
