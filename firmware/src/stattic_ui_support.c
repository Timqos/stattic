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
static uint16_t st_name_shown;static uint8_t st_name_mode;static uint32_t st_name_ms;
static void stattic_drum_kit_name(char *b)
{
    uint32_t h=0x811c9dc5u,rtm=stattic_dr_rtm_ms&&fm1_ms-stattic_dr_rtm_ms<1800u;
    if(rtm){
        const stattic_change_t *q=&stattic_change[TRK_DRUM];
        const dstep_t *d=q->armed&&(q->what&ST_CHANGE_PATTERN)?q->value.pattern.drum:TDRUM->dstep;
        for(uint32_t s=0;s<NSTEP;s++)h=st_mix32(h^dstep_mask(&d[s])^s<<16);
    }else for(uint32_t c=0;c<12u;c++)h=st_mix32(h^stattic_drum_dna[c]);
    uint16_t want=(uint16_t)h;
    if(st_name_mode!=rtm){st_name_mode=(uint8_t)rtm;st_name_shown=(uint16_t)(want^0x9696u);}
    if(st_name_shown!=want){
        if(fm1_ms-st_name_ms>=30u){
            st_name_ms=fm1_ms;
            for(uint32_t i=0;i<16u;i+=4u)if(((st_name_shown^want)>>i)&15u)
                st_name_shown=(uint16_t)((st_name_shown&~(15u<<i))|((((st_name_shown>>i)+1u)&15u)<<i));
        }
        stattic_ui_dirty=1;                             /* (rolling: drawn again) */
    }
    static const char hex[]="0123456789ABCDEF";
    const char *w=rtm?"RTM ":"BITS ";uint32_t n=0;
    while(w[n]){b[n]=w[n];n++;}
    for(uint32_t i=0;i<4u;i++)b[n+i]=hex[(st_name_shown>>(12u-4u*i))&15u];
    b[n+4u]=0;
}
static void stattic_sound_name(const track_t *t,char *b)
{
    if(is_drum(t)){stattic_drum_kit_name(b);return;}   /* (2026-12-16: BITS and its genomes' hex) */
    if(t==&trk[1]){int32_t f=t->p[SN_RATIO3]-100;str_cpy(b,f>=0&&f<12?ST_SY_NAMES[f]:"PERCUSSION",20);return;}   /* (2026-12-13) SY */
    if(t==&trk[2]){int32_t f=t->p[SN_RATIO3]-100;if(f>=0&&f<16){str_cpy(b,ST_CH_NAMES[f],20);return;}}   /* (2026-12-13) CH */
    if(t->user&&up_used(t->user-1u)){up_name(t->user-1u,b);return;}
    const engine_t *e=ENGINES[t->eng_req%NENGINES];str_cpy(b,e->presets[t->preset%e->npresets].name,20);
}
