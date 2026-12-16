/* SPDX-License-Identifier: GPL-3.0-only */
#include "snow_font.h"
#define T_BG 0u
#define T_TEXT 0xffffu
#define T_THEME C_WHITE
#define T_INK 0u
#define T_MID RGB(176,172,168)
enum { SN_HOME_GEN,SN_HOME_SYNTH,   /* (2026-12-16 14:02, the owner: GEN first, the sound's page second) */
       SN_HOME_MIX,SN_HOME_PAT,SN_HOME_MS,SN_HOME_PROJ,SN_HOME_KEY,SN_HOME_COUNT };
static void cv_frame(int32_t x,int32_t y,int32_t w,int32_t h,uint16_t ink)
{
    cv_rect(x,y,w,1,ink);cv_rect(x,y+h-1,w,1,ink);cv_rect(x,y,1,h,ink);cv_rect(x+w-1,y,1,h,ink);
}
static int32_t snow_text(int32_t x,int32_t y,const char *s,uint16_t ink,uint32_t max)
{
    for(uint32_t n=0;*s&&n<max;n++,x+=6){
        uint32_t c=(uint8_t)*s++;if(c>='a'&&c<='z')c-=32;if(c<32||c>95)c='?';
        for(uint32_t r=0;r<7;r++)for(uint32_t b=0;b<5;b++)if((SN_FONT[c-32][r]>>(4-b))&1u)cv_rect(x+b,y+r,1,1,ink);
    }
    return x;
}
static uint32_t stattic_param_position(const track_t *t,uint32_t id)
{
    const param_desc_t *d=track_desc(t,id);int32_t v=stattic_base_value(t,id);
    return d->max>d->min?(uint32_t)clamp((v-d->min)*1000/(d->max-d->min),0,1000):0;
}
static uint32_t stattic_pattern_pending(uint32_t k)
{
    return stattic_change[k].armed&&(stattic_change[k].what&ST_CHANGE_PATTERN)?stattic_change[k].slot:ST_PATTERNS;
}
static uint32_t stattic_pattern_current(uint32_t k)
{
    uint32_t p=stattic_pattern_pending(k);return p<ST_PATTERNS?p:stattic_current[k];
}
static uint32_t stattic_pending_mute_bits(void)
{
    uint32_t now=0;for(uint32_t k=0;k<NTRK;k++)now|=(uint32_t)!!trk[k].p[P_MUTE]<<k;
    return stattic_ms_pending?now^stattic_ms_mute:0;
}
static uint32_t stattic_pending_solo_bits(void) { return stattic_ms_pending?song.solo^stattic_ms_solo:0; }
/* (2026-12-16, the owner: "the digits must run with the knob, not jump to the number") DR's name in the header:
 * BITS and four hex digits of its sounds' genomes, or, a while after K1 / K2 turned, RTM and four of the rhythm
 * (the one waiting for its bar); each digit rolls, a step every 30 ms, to the number it is to show */
static uint16_t st_name_shown[NTRK];static uint8_t st_name_mode[NTRK];static uint32_t st_name_ms[NTRK];
/* (2026-12-16 14:49 / 14:59, the owner: "random codes instead of preset names on BS, SY, CH, running as I turn the
 * knobs 1-4: only while I turn them, never by themselves") each part's code moves only by the GEN knobs: every detent
 * rolls one to three of its four hex digits a step (right forward, left back); the prefix names the knob turned last
 * (K1 SEQ, K2 SND, K3 LFO, K4 FX). Nothing else changes it */
static uint16_t stattic_part_code_v[NTRK]={0x3A7Fu,0xC51Eu,0x82D4u,0};static uint8_t stattic_part_knob[NTRK]={1,1,1,1};
static void stattic_part_code_turn(uint32_t k,uint32_t knob,int32_t s)
{
    k%=NTRK;stattic_part_knob[k]=(uint8_t)(knob&3u);
    for(int32_t n=s<0?-s:s;n>0;n--){
        uint32_t h=st_mix32((uint32_t)stattic_part_code_v[k]*2654435761u^knob*0x9e3779b9u^(uint32_t)n),m=1u+h%3u;
        for(uint32_t j=0;j<m;j++){
            uint32_t i=((h>>(4u+j*3u))%4u)*4u,d=(stattic_part_code_v[k]>>i)&15u;
            d=(d+(s>0?1u:15u))&15u;
            stattic_part_code_v[k]=(uint16_t)((stattic_part_code_v[k]&~(15u<<i))|(d<<i));
        }
    }
    stattic_ui_dirty=1;
}
/* the header's code: prefix, then want's four hex digits, each rolling a step every 30 ms towards it */
static void st_code_roll(uint32_t k,uint32_t mode,uint16_t want,const char *w,char *b)
{
    k%=NTRK;
    if(st_name_mode[k]!=mode){st_name_mode[k]=(uint8_t)mode;st_name_shown[k]=(uint16_t)(want^0x9696u);}
    if(st_name_shown[k]!=want){
        if(fm1_ms-st_name_ms[k]>=30u){
            st_name_ms[k]=fm1_ms;
            for(uint32_t i=0;i<16u;i+=4u)if(((st_name_shown[k]^want)>>i)&15u)
                st_name_shown[k]=(uint16_t)((st_name_shown[k]&~(15u<<i))|((((st_name_shown[k]>>i)+1u)&15u)<<i));
        }
        stattic_ui_dirty=1;                             /* (rolling: drawn again) */
    }
    static const char hex[]="0123456789ABCDEF";
    uint32_t n=0;
    while(w[n]){b[n]=w[n];n++;}
    for(uint32_t i=0;i<4u;i++)b[n+i]=hex[(st_name_shown[k]>>(12u-4u*i))&15u];
    b[n+4u]=0;
}
/* (2026-12-16, the owner: "the digits must run with the knob, not jump to the number") DR's name in the header:
 * BITS and four hex digits of its sounds' genomes, or, a while after K1 / K2 turned, RTM and four of the rhythm
 * (the one waiting for its bar) */
static void stattic_drum_kit_name(char *b)
{
    uint32_t h=0x811c9dc5u,rtm=stattic_dr_rtm_ms&&fm1_ms-stattic_dr_rtm_ms<1800u;
    if(rtm){
        const stattic_change_t *q=&stattic_change[TRK_DRUM];
        const dstep_t *d=q->armed&&(q->what&ST_CHANGE_PATTERN)?q->value.pattern.drum:TDRUM->dstep;
        for(uint32_t s=0;s<NSTEP;s++)h=st_mix32(h^dstep_mask(&d[s])^s<<16);
    }else for(uint32_t c=0;c<12u;c++)h=st_mix32(h^stattic_drum_dna[c]);
    st_code_roll(TRK_DRUM,rtm,(uint16_t)h,rtm?"RTM ":"BITS ",b);
}
static void stattic_part_code(const track_t *t,char *b)
{
    static const char *const pre[4]={"SEQ ","SND ","LFO ","FX "};static const char hex[]="0123456789ABCDEF";
    uint32_t k=(uint32_t)(t-trk)%NTRK,n=0;const char *w=pre[stattic_part_knob[k]&3u];
    while(w[n]){b[n]=w[n];n++;}
    for(uint32_t i=0;i<4u;i++)b[n+i]=hex[(stattic_part_code_v[k]>>(12u-4u*i))&15u];
    b[n+4u]=0;
}
static void stattic_sound_name(const track_t *t,char *b)
{
    if(is_drum(t)){stattic_drum_kit_name(b);return;}   /* (2026-12-16: BITS and its genomes' hex) */
    if(t>=trk&&t<trk+NPART){stattic_part_code(t,b);return;}   /* (2026-12-16 14:49: BS, SY, CH a rolling code) */
    if(t->user&&up_used(t->user-1u)){up_name(t->user-1u,b);return;}
    const engine_t *e=ENGINES[t->eng_req%NENGINES];str_cpy(b,e->presets[t->preset%e->npresets].name,20);
}
