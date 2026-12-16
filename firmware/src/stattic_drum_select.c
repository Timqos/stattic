/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner's ideal: Patternarium, where Microtonic's drums and rhythms are bred, not picked) DR's four
 * sounds are made: each instrument's sound is a genome of three 32-bit words (stattic_drum_dna[c], [4 + c], [8 + c]),
 * its fields the knobs of one Microtonic drum (stattic_mt.c): the oscillator's wave, pitch, modulation (mode, amount,
 * rate), attack, decay; the noise's filter (mode, frequency, Q), envelope (mode, attack, decay), its source (white,
 * now and then a bit formula or an LFSR: the owner's Fractal Bits seasoning); the mix, distortion, an EQ band, a
 * crush; and its own level (measured in: every sound as loud as its instrument should be). Each instrument reads the
 * fields in its own ranges (a kick sweeps down from far above to a deep sine; a hat is noise and metal up high; a
 * snare a body and noise; the percussion anything from low toms to bells, glitches and claps), so any genome is a
 * drum of its kind, and there are billions. A field moved a step (K3 / K4) is a small change of the sound; the same
 * genome is always the same sound (a project, a snapshot, the history) */
static uint32_t st_mix32(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;}
static uint8_t st_u7(int32_t v){return (uint8_t)clamp(v,0,127);}
#include "stattic_mt.c"
enum { GF_WAVE, GF_NOTE, GF_PMODE, GF_PAMT, GF_PRATE, GF_OATK, GF_ODEC,                       /* word 0: the oscillator */
       GF_NFLT, GF_NFREQ, GF_NQ, GF_NENV, GF_NATK, GF_NDEC, GF_NSRC, GF_FORM, GF_CRUSH,      /* word 1: the noise */
       GF_MIX, GF_DIST, GF_EQF, GF_EQG, GF_VAR, GF_LVL, GF_N };                              /* word 2: the rest */
static const uint8_t ST_GF_W[GF_N]   ={0,0,0,0,0,0,0, 1,1,1,1,1,1,1,1,1, 2,2,2,2,2,2};
static const uint8_t ST_GF_SH[GF_N]  ={0,3,9,12,18,24,26, 0,2,8,12,14,17,23,26,29, 0,6,11,16,20,25};
static const uint8_t ST_GF_BITS[GF_N]={3,6,3,6,6,2,6, 2,6,4,2,3,6,3,3,3, 6,5,5,4,5,7};
typedef struct { uint32_t w[3]; } st_gene_t;
static uint32_t st_gf(const st_gene_t *g,uint32_t f){return (g->w[ST_GF_W[f]]>>ST_GF_SH[f])&((1u<<ST_GF_BITS[f])-1u);}
static void st_gf_put(st_gene_t *g,uint32_t f,uint32_t v)
{
    uint32_t m=((1u<<ST_GF_BITS[f])-1u)<<ST_GF_SH[f];
    g->w[ST_GF_W[f]]=(g->w[ST_GF_W[f]]&~m)|((v<<ST_GF_SH[f])&m);
}
static st_gene_t st_gene_get(const uint32_t *dna,uint32_t c){st_gene_t g={{dna[c&3u],dna[4u+(c&3u)],dna[8u+(c&3u)]}};return g;}
static void st_gene_set(uint32_t *dna,uint32_t c,const st_gene_t *g){dna[c&3u]=g->w[0];dna[4u+(c&3u)]=g->w[1];dna[8u+(c&3u)]=g->w[2];}
/* each instrument's reading of the fields: tables for the kinds, ranges for the rest (MIDI notes, DECAY_K indexes:
 * 26 ~20 ms, 44 ~50, 57 ~100, 70 ~200, 83 ~400, 96 ~800, 109 ~1.6 s to -60 dB; CUTOFF_HZ indexes: 60 583 Hz,
 * 72 1 kHz, 84 1.9 kHz, 96 3.5 kHz, 108 6.6 kHz, 120 12.5 kHz) */
typedef struct {
    uint8_t wave[8], pmode[8], nflt[4], nenv[4], nsrc[8], crush[8];
    uint8_t note_lo, note_hi, note_low;           /* (note_low: the low notes more often) */
    int8_t damt_lo, damt_hi;                      /* decaying: semitones at the hit */
    uint8_t samt_hi, ramt_hi;                     /* sine, random: semitones */
    uint8_t drate_lo, drate_hi;                   /* decaying: the fall's DECAY_K index */
    int8_t srate_lo, srate_hi, rrate_lo, rrate_hi; /* sine, random: the rate as a note (below 0: octaves under 8 Hz) */
    uint8_t odec_lo, odec_hi, nfreq_lo, nfreq_hi, ndec_lo, ndec_hi, ndec_short;
    uint8_t mix_lo, mix_hi, dist_hi;              /* the noise's share 0..255; the most drive */
    int8_t loud;                                  /* dBFS of its loudest 10 ms (a hit at 110) */
} st_role_t;
static const st_role_t ST_ROLE[4]={
    {   /* KICK: a sine (now and then a triangle, a saw) swept down from 1-4 octaves above, a deep tail; a click of
         * noise; drive */
        {MW_SINE,MW_SINE,MW_SINE,MW_SINE,MW_SINE,MW_TRI,MW_TRI,MW_SAW},
        {MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY,MP_SINE,MP_RAND},
        {MF_LP,MF_BP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},
        {MN_WHITE,MN_WHITE,MN_WHITE,MN_WHITE,MN_WHITE,MN_WHITE,MN_BITS,MN_CHIP},{0,0,0,0,0,0,1,2},
        23,40,0, 18,66, 9,6, 6,50, -30,40,50,110, 82,120,70,118,12,56,1, 0,70,90, 0},
    {   /* SNARE: a body 80-400 Hz snapping down (or wobbling, or FM), noise band- or high-passed, sometimes a clap */
        {MW_TRI,MW_TRI,MW_SINE,MW_SINE,MW_SINE,MW_SINE,MW_SAW,MW_TRI},
        {MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY,MP_SINE,MP_SINE,MP_SINE,MP_RAND},
        {MF_BP,MF_HP,MF_LP,MF_BP},{ME_EXP,ME_EXP,ME_CLAP,ME_LIN},
        {MN_WHITE,MN_WHITE,MN_WHITE,MN_WHITE,MN_WHITE,MN_BITS,MN_BITS,MN_CHIP},{0,0,0,0,0,1,2,3},
        40,68,0, 4,36, 24,24, 0,40, 10,100,30,120, 26,72,70,118,30,92,1, 100,235,100, -4},
    {   /* HAT: noise high up, a metal of an FM'd saw or triangle, closed mostly, open now and then */
        {MW_SAW,MW_SAW,MW_TRI,MW_SINE,MW_SAW,MW_TRI,MW_SINE,MW_SAW},
        {MP_SINE,MP_SINE,MP_SINE,MP_RAND,MP_RAND,MP_DECAY,MP_DECAY,MP_SINE},
        {MF_HP,MF_HP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},
        {MN_WHITE,MN_WHITE,MN_WHITE,MN_WHITE,MN_WHITE,MN_BITS,MN_CHIP,MN_CHIP},{0,0,0,0,0,1,2,3},
        76,116,0, 6,36, 30,30, 0,30, 70,124,80,127, 10,50,96,124,12,72,1, 170,255,60, -12},
    {   /* PERCUSSION: anything struck: low toms with harmonics, blips, bells and claves (FM), glitches (random),
         * claps and shakers */
        {MW_SINE,MW_TRI,MW_SAW,MW_SINE,MW_TRI,MW_SAW,MW_SINE,MW_TRI},
        {MP_DECAY,MP_DECAY,MP_DECAY,MP_SINE,MP_SINE,MP_SINE,MP_RAND,MP_RAND},
        {MF_BP,MF_BP,MF_LP,MF_HP},{ME_EXP,ME_EXP,ME_CLAP,ME_LIN},
        {MN_WHITE,MN_WHITE,MN_WHITE,MN_WHITE,MN_BITS,MN_BITS,MN_CHIP,MN_WHITE},{0,0,0,0,0,1,2,3},
        36,100,1, -10,36, 36,36, 0,60, -24,110,20,127, 20,96,50,120,10,70,1, 0,130,90, -5},
};
static int32_t st_lerp(int32_t lo,int32_t hi,uint32_t v,uint32_t top){return lo+(hi-lo)*(int32_t)v/(int32_t)top;}
static int32_t st_ms(int32_t idx)                 /* (DECAY_K index -> ms to -60 dB, about 5 x e^(idx/19)) */
{
    int32_t e=idx<0?0:idx,ms=5;while(e>=19){ms=ms*27/10;e-=19;}return ms*(19+e)/19;
}
static uint32_t st_rate_inc(int32_t note)          /* (a modulator's rate: notes, below 0 octaves under 8 Hz) */
{
    return note>=0?pitch_inc((uint32_t)clamp(note,0,127)*16u):pitch_inc((uint32_t)(note+48)*16u)>>4;
}
/* (2026-12-16 13:59, the owner: "is it in the scale chosen on the SCALE page?") a drum's pitch: the nearest note of
 * the song's key (DR carries it: stattic_key_set), the lower one on a tie */
static uint32_t scale_mask(const track_t *t);
static int32_t st_snap(int32_t note)
{
    uint32_t m=scale_mask(TDRUM);int32_t root=TDRUM->p[P_ROOT];
    if((m&0xFFFu)==0xFFFu||!(m&0xFFFu))return note;
    for(int32_t d=0;d<12;d++){
        if((m>>((uint32_t)(note-d-root+120)%12u))&1u)return note-d;
        if((m>>((uint32_t)(note+d-root+120)%12u))&1u)return note+d;
    }
    return note;
}
static const uint8_t DB_MUL[8]={1,3,5,7,2,9,11,13};
/* (2026-12-16, the owner: four instruments) each lane plays its instrument's sound moved: semitones, and DECAY_K
 * steps (kick 2 lower; clap higher, shorter; the open hat long, the pedal short; the toms, crash, ride, shaker,
 * conga, cowbell: the percussion pitched about) */
static const int8_t ST_LANE_SEMI[16]={0,-3,0,3,0,0,0,7,-3,-5,2,12,9,14,4,11},ST_LANE_DEC[16]={0,4,0,-2,0,18,-6,-6,-3,4,0,10,6,-6,0,-2};
static const uint8_t ST_DR_MEAS[4]={0,2,4,14};            /* (a lane of each, little moved: its loudness measured there) */
/* lane's sound for genome g into voice s: vel the hit, tune16 1/16 semitones, bendm / lenm HOME DR's SWEEP and
 * DECAY (-64 .. 63; SWEEP scales the pitch modulation), seed the noise's */
static void stattic_mt_make(mtv_t *s,uint32_t lane,const st_gene_t *g,uint32_t vel,int32_t tune16,int32_t bendm,int32_t lenm,uint32_t seed)
{
    uint32_t role=ST_LANE_CATEGORY[lane&15u]&3u,v;
    const st_role_t *R=&ST_ROLE[role];
    int32_t semi=ST_LANE_SEMI[lane&15u],amt,len;
    lenm+=ST_LANE_DEC[lane&15u]*3;len=lenm/3;
    memset(s,0,sizeof *s);
    s->wave=R->wave[st_gf(g,GF_WAVE)];
    v=st_gf(g,GF_NOTE);if(R->note_low)v=v*v/63u;
    s->base16=st_snap(st_lerp(R->note_lo,R->note_hi,v,63)+semi)*16+tune16;
    s->pmode=R->pmode[st_gf(g,GF_PMODE)];
    v=st_gf(g,GF_PAMT);
    amt=s->pmode==MP_DECAY?st_lerp(R->damt_lo,R->damt_hi,v,63):st_lerp(1,s->pmode==MP_SINE?R->samt_hi:R->ramt_hi,v,63);
    amt=amt*(64+bendm)/64;
    s->pamt16=amt*16;
    v=st_gf(g,GF_PRATE);
    if(s->pmode==MP_DECAY){
        s->kpe=ds_k32((uint32_t)clamp(st_lerp(R->drate_lo,R->drate_hi,v,63),0,127));
        s->pe=amt?32767:0;
    }else{
        s->linc=st_rate_inc(s->pmode==MP_SINE?st_lerp(R->srate_lo,R->srate_hi,v,63):st_lerp(R->rrate_lo,R->rrate_hi,v,63));
    }
    s->binc=pitch_inc((uint32_t)clamp(s->base16,0,2047));
    if(s->pmode==MP_SINE){                        /* (the sine's depth: the increment swung as far as amt semitones) */
        uint32_t up=pitch_inc((uint32_t)clamp(s->base16+s->pamt16,0,2047)),dn=pitch_inc((uint32_t)clamp(s->base16-s->pamt16,0,2047));
        uint32_t bq=s->binc>>11;s->fmd=(int32_t)((up-dn)/(bq?bq:1u));   /* (Q12 of the increment: 32-bit, no libgcc divide) */
    }
    s->inc=s->inc_to=pitch_inc((uint32_t)clamp(s->base16+((s->pe*s->pamt16)>>15),0,2047));
    {static const uint8_t oatk[4]={0,0,0,3};s->oatk=oatk[st_gf(g,GF_OATK)];}
    s->ko=ds_k32((uint32_t)clamp(st_lerp(R->odec_lo,R->odec_hi,st_gf(g,GF_ODEC),63)+len,0,127));
    /* the noise */
    s->fmode=R->nflt[st_gf(g,GF_NFLT)];
    s->fk=8192-(int32_t)st_gf(g,GF_NQ)*2*245;
    mt_svf((st_lerp(R->nfreq_lo,R->nfreq_hi,st_gf(g,GF_NFREQ),63)<<8)+semi*300+((int32_t)vel-110)*40,s->fk,&s->a1,&s->a2,&s->a3);
    s->nenv=R->nenv[st_gf(g,GF_NENV)];
    v=st_gf(g,GF_NDEC);if(R->ndec_short)v=v*v/63u;
    {
        int32_t nidx=clamp(st_lerp(R->ndec_lo,R->ndec_hi,v,63)+len,0,127),na=(int32_t)st_gf(g,GF_NATK);
        static const uint8_t natk[8]={0,0,0,0,1,3,8,20};
        s->kn=ds_k32((uint32_t)nidx);
        if(s->nenv==ME_CLAP){s->bursts=(uint8_t)(3u+(na&1u));s->ngap=(uint16_t)(9+(na>>1)*2);}
        else s->natk=natk[na];
        if(s->nenv==ME_LIN){int32_t b=st_ms(nidx)/2*(int32_t)FS/1000/CTL;s->nlin=32767/(b<1?1:b);}
    }
    s->nsrc=R->nsrc[st_gf(g,GF_NSRC)];
    v=st_gf(g,GF_VAR);
    s->form=(uint8_t)st_gf(g,GF_FORM);s->p1=DB_MUL[v&7u];s->p2=(uint8_t)(3u+(v>>3));s->p3=(uint8_t)(6u+(v&3u)*2u);
    s->tinc=pitch_inc((uint32_t)(18u+s->form*6u)*16u)>>8;
    s->tph=(((st_mix32(g->w[1])>>8)&0x1FFFu)|(1u<<s->p3))<<16;
    {uint32_t ci=pitch_inc((uint32_t)(64u+s->form*7u)*16u);s->cinc=ci>=0x20000000u?0xFFFFFFFFu:ci<<3;}
    s->lfsr=0x4001u;
    {static const uint8_t cb[4]={0,6,8,10},ch[4]={0,0,1,3};uint32_t c=R->crush[st_gf(g,GF_CRUSH)];s->cbits=cb[c];s->chold=ch[c];}
    /* the mix, the drive, the EQ, the level */
    {int32_t ns=st_lerp(R->mix_lo,R->mix_hi,st_gf(g,GF_MIX),63);s->mn=ns*128;s->mo=(255-ns)*128;}
    v=st_gf(g,GF_DIST);s->drive=v<12u?0:(int32_t)(v-11u)*R->dist_hi/20;
    {
        static const int16_t eg[16]={0,0,0,0,0,0,0,0,-2400,-1400,2000,4000,6000,9000,13000,0};
        s->eg=eg[st_gf(g,GF_EQG)];
        if(s->eg)mt_svf(st_lerp(36,112,st_gf(g,GF_EQF),31)<<8,4096,&s->ea1,&s->ea2,&s->ea3);
    }
    s->rnd=(int32_t)(st_mix32(g->w[0]^g->w[1]*3u^g->w[2]^seed)|1u);
    s->blk=0;s->oa=0;s->oa_to=s->oatk?0:32767;s->na=0;s->na_to=s->natk?0:32767;
    if(!s->oatk)s->oa=32767;
    if(!s->natk)s->na=32767;
    if(s->nenv==ME_CLAP)s->bursts--;              /* (the first burst is the hit) */
    s->gain=(int32_t)vel*258;
    s->lg=db_q10((uint32_t)clamp(128+((int32_t)st_gf(g,GF_LVL)-64)*2,0,255));
}
/* the loudest 10 ms of lane's sound g (its first 150 ms), in half dB from full scale (its LVL as 0 dB) */
static mtv_t st_meas_v __attribute__((section(".pool")));
static int32_t stattic_mt_loud(uint32_t lane,st_gene_t g)
{
    int32_t buf[CTL];uint64_t win[14]={0},best=0,sum=0;
    st_gf_put(&g,GF_LVL,64u);
    stattic_mt_make(&st_meas_v,lane,&g,110,0,0,0,0);
    for(uint32_t b=0;b<206u;b++){
        uint64_t e=0;int alive=mt_render(&st_meas_v,buf,CTL);
        for(uint32_t i=0;i<CTL;i++)e+=(uint64_t)((int64_t)buf[i]*buf[i]);
        sum+=e-win[b%14u];win[b%14u]=e;if(sum>best)best=sum;
        if(!alive)break;
    }
    if(best<16u)return -400;
    int32_t l=63;while(!(best>>l))l--;
    int32_t l16=l*16+(int32_t)((best>>(l-4))&15u);
    return ((l16*1541)>>12)-234;                  /* (20 log10(E / (448 x 2^30)), E a 10 ms window's energy) */
}
/* g's level field set so its instrument sounds as loud as it should; 0 when it cannot be (silent, or far over) */
static int stattic_mt_fit(uint32_t cat,st_gene_t *g)
{
    int32_t l=stattic_mt_loud(ST_DR_MEAS[cat&3u],*g),lv=64+ST_ROLE[cat&3u].loud*2-l;
    if(lv<4||lv>123)return 0;
    st_gf_put(g,GF_LVL,(uint32_t)lv);
    return 1;
}
static uint32_t st_x32(uint32_t *r){uint32_t x=*r;x^=x<<13;x^=x>>17;x^=x<<5;if(!x)x=0x6d2b79f5u;*r=x;return x;}
/* a new sound of instrument cat (kick, snare, hat, percussion): every field drawn */
static st_gene_t stattic_dna_new(uint32_t cat,uint32_t *r)
{
    st_gene_t g;
    for(uint32_t t=0;t<12u;t++){
        for(uint32_t w=0;w<3u;w++)g.w[w]=st_mix32(st_x32(r)^(cat*0x85ebca77u+w));
        if(stattic_mt_fit(cat,&g))break;
    }
    return g;
}
/* g changed a little: n fields, each a step or a few (a kind: now and then another), its level fitted again */
static const uint8_t ST_GF_WT[GF_N]={2,5,2,5,5,1,5, 2,5,3,2,2,5,1,1,1, 4,3,2,2,1,0};   /* (weights: the pitch,
                                                  * the sweep, the lengths, the noise's colour, the mix most often) */
static int stattic_dna_mutate(uint32_t cat,st_gene_t *g,uint32_t n,uint32_t *r)
{
    st_gene_t o=*g;
    for(uint32_t tr=0;tr<8u;tr++){
        st_gene_t m=o;
        for(uint32_t k=0;k<n;k++){
            uint32_t x=st_x32(r),tot=0,f=0;
            for(uint32_t i=0;i<GF_N;i++)tot+=ST_GF_WT[i];
            uint32_t pick=x%tot;while(pick>=ST_GF_WT[f]){pick-=ST_GF_WT[f];f++;}
            int32_t top=(int32_t)(1u<<ST_GF_BITS[f])-1,v=(int32_t)st_gf(&m,f);
            int32_t step=ST_GF_BITS[f]>=6u?2+(int32_t)((x>>10)%5u):1+(int32_t)((x>>10)&1u);
            if(f==GF_WAVE||f==GF_PMODE||f==GF_NFLT||f==GF_NENV||f==GF_NSRC||f==GF_FORM||f==GF_CRUSH||f==GF_OATK)
                v=(v+1+(int32_t)((x>>8)%(uint32_t)top))&top;
            else v=v+step>top?v-step:v-step<0?v+step:(x>>8)&1u?v+step:v-step;
            st_gf_put(&m,f,(uint32_t)clamp(v,0,top));
        }
        if(memcmp(&m,&o,sizeof m)&&stattic_mt_fit(cat,&m)){*g=m;return 1;}
    }
    return 0;
}
/* every instrument of mask (bit 0 kick .. 3 percussion): a new sound */
static void stattic_drum_random(uint32_t *dna,uint32_t mask,uint32_t *state)
{
    for(uint32_t c=0;c<4u;c++)if((mask>>c)&1u){
        st_gene_t g=stattic_dna_new(c,state);
        st_gene_set(dna,c,&g);
    }
}
static uint32_t stattic_dr_rtm_ms;                   /* (K1 / K2 turned: the header's RTM number, stattic_ui_support.c) */
