/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner's ideal: Patternarium, where Microtonic's drums and rhythms are bred, not picked) DR's four
 * sounds are made: each instrument's sound is a genome of three 32-bit words (stattic_drum_dna[c], [4 + c], [8 + c]),
 * its fields the knobs of one Microtonic drum (stattic_mt.c): the oscillator's wave, pitch, modulation (mode, amount,
 * rate), attack, decay; the noise's filter (mode, frequency, Q), envelope (mode, attack, decay), its source (white,
 * now and then a bit formula or an LFSR: the owner's Fractal Bits seasoning); the mix, distortion, an EQ band, a
 * crush; and its own level (measured in: every sound as loud as its instrument should be). Each instrument reads the
 * fields in its own ranges (a kick sweeps down from far above to a deep sine; a hat is noise and metal up high; a
 * snare a body and noise; the percussion anything from low toms to bells, glitches and claps: its KINDS below), so any genome is a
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
/* (2026-12-16 15:14, the owner: "the drums shorter: minimal, deep, techno, microdrumming, groove breaks; in the
 * percussion now and then effects: synth percussion, noises, toms, bongos; smooth, not harsh sounds; and above all
 * variety, millions of sounds"; 15:15: "a kick like a tank or a fart: never") each instrument is one of its KINDS,
 * the genome's first field (GF_WAVE) choosing it, and every other field is read in that kind's own ranges: a kick is
 * always swept down fast to a low note with a short tail (tight techno, a deep sub, a short click, a round
 * boom; and, 14:30, with something mixed in: driven, a body of bit noise, a triangle, lo-fi, a zap), never a long ringing mid tone, never a buzzing low saw or a slow wobble; the snare a rim, a snap, a soft
 * snare, a clap, a brush; the hat a soft tick, a shaker, a gentle metal, bits; the percussion a tom, a bongo, a wood
 * block, a bell, a zap, a whoosh, a glitch, a shaker. Filters' Q, drive, crush and EQ boosts kept gentle.
 * Ranges: MIDI notes; DECAY_K indexes (to -60 dB: 20 ~14 ms, 32 ~27, 44 ~51, 56 ~95, 68 ~180, 80 ~340, 92 ~630);
 * CUTOFF_HZ indexes (60 583 Hz, 72 1 kHz, 84 1.9 kHz, 96 3.5 kHz, 108 6.6 kHz, 120 12.5 kHz) */
typedef struct {
    uint8_t wave, pmode[4], nflt[4], nenv[4];
    uint8_t bits;                                 /* of 8: how many noise sources are a bit formula or the LFSR */
    uint8_t note_lo, note_hi, note_low;           /* (note_low: the low notes more often) */
    int8_t damt_lo, damt_hi;                      /* decaying: semitones at the hit (below 0: from under, rising) */
    uint8_t samt_hi, ramt_hi;                     /* sine, random: semitones */
    uint8_t drate_lo, drate_hi;                   /* decaying: the fall's DECAY_K index */
    int8_t srate_lo, srate_hi, rrate_lo, rrate_hi; /* sine, random: the rate as a note (below 0: octaves under 8 Hz) */
    uint8_t oatk_hi;                              /* the oscillator's attack: up to this many blocks (a soft hit) */
    uint8_t odec_lo, odec_hi, odec_max;           /* the oscillator's decay; the most, with the lane and DECAY */
    uint8_t nfreq_lo, nfreq_hi, nq_hi;            /* the noise filter; its Q field read 0 .. nq_hi of 15 */
    uint8_t natk_hi;                              /* the noise's attack table index, at most (7: a slow swell) */
    uint8_t ndec_lo, ndec_hi, ndec_short, ndec_max;
    uint8_t mix_lo, mix_hi, dist_hi, crush_hi;    /* the noise's share 0..255; the most drive; the most crush (0..3) */
    uint8_t eqf_lo, eqf_hi;                       /* the EQ band's centre (CUTOFF_HZ index) */
    int16_t eq_lo, eq_hi;                         /* its gain (Q12 of the band added): cut .. boost */
    uint8_t amt_max;                              /* the pitch modulation's most, SWEEP included (semitones) */
} st_kind_t;
static const st_kind_t ST_KIND[]={
    /* 0 KICK, tight techno: a sine from 2-3 octaves above down in ~15 ms to E1-C2, ~250-450 ms; a short click */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},3,
     28,36,0, 24,40, 0,0, 12,28, 0,0,0,0, 0, 74,88,90, 96,120,5, 0, 14,36,1,40, 0,64,34,0, 64,84,-2400,0, 48},
    /* 1 KICK, deep / sub (minimal, dub techno): lower, a gentler sweep, a round tail */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_HP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},2,
     26,33,1, 12,26, 0,0, 18,34, 0,0,0,0, 1, 80,92,94, 100,120,4, 0, 12,30,1,34, 0,40,16,0, 66,84,-2400,0, 36},
    /* 2 KICK, short click (microhouse, microdrumming): higher, a fast big sweep, short */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},4,
     30,38,0, 30,46, 0,0, 8,22, 0,0,0,0, 0, 60,76,80, 96,118,6, 0, 14,32,1,38, 20,110,30,1, 92,110,0,2000, 52},
    /* 3 KICK, round boom (deep house, groove breaks): little sweep, a soft start */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},2,
     29,35,0, 10,20, 0,0, 22,38, 0,0,0,0, 1, 72,86,88, 84,108,3, 0, 16,38,1,40, 0,50,20,0, 64,84,-2400,0, 30},
    /* 4 SNARE, rim / snap: a short high body, a little bright noise */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_DECAY,MP_SINE},{MF_BP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},1,
     62,78,0, 3,14, 3,0, 14,30, 60,90,0,0, 0, 24,42,50, 88,108,7, 0, 24,46,1,54, 50,150,14,0, 90,110,-1400,2000, 24},
    /* 5 SNARE, soft (deep house): a low body snapping down, a warm band of noise */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},1,
     48,62,0, 6,18, 0,0, 18,34, 0,0,0,0, 1, 44,62,68, 82,102,6, 1, 48,68,0,74, 120,205,16,0, 84,108,-1400,2000, 30},
    /* 6 SNARE, clap: bursts of band-passed noise, a short tail */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_BP,MF_BP,MF_HP},{ME_CLAP,ME_CLAP,ME_CLAP,ME_CLAP},1,
     56,70,0, 2,8, 0,0, 18,30, 0,0,0,0, 0, 22,38,46, 86,102,7, 0, 42,62,0,70, 200,250,10,0, 90,110,-1400,0, 16},
    /* 7 SNARE, brush / noise: noise with a soft attack, linear or exponential */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_LIN,ME_EXP,ME_LIN,ME_EXP},1,
     52,66,0, 2,8, 0,0, 18,30, 0,0,0,0, 1, 26,44,50, 88,110,5, 4, 40,62,0,68, 205,245,6,0, 90,110,-1400,0, 16},
    /* 8 HAT, soft tick: high-passed noise, short, a gentle Q */
    {MW_SINE,{MP_SINE,MP_SINE,MP_DECAY,MP_SINE},{MF_HP,MF_HP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},1,
     84,100,0, 4,14, 10,0, 16,30, 70,100,0,0, 0, 12,32,60, 96,112,5, 0, 14,48,1,74, 215,255,0,0, 104,118,-1400,0, 24},
    /* 9 HAT, shaker: band-passed noise, a soft attack, linear */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_BP,MF_BP,MF_HP,MF_BP},{ME_LIN,ME_LIN,ME_EXP,ME_LIN},1,
     84,100,0, 4,10, 8,0, 16,30, 70,100,0,0, 0, 10,26,56, 92,108,6, 5, 28,52,0,76, 235,255,0,0, 100,116,-1400,0, 16},
    /* 10 HAT, gentle metal: a sine FM'd at audio rates under the noise */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_HP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},1,
     82,98,0, 4,10, 18,0, 16,30, 72,104,0,0, 0, 16,40,62, 96,114,5, 0, 16,48,1,74, 150,220,0,0, 104,118,-1400,0, 24},
    /* 11 HAT, bits: a bit formula or the LFSR, high-passed, short (the owner's Fractal Bits) */
    {MW_SINE,{MP_SINE,MP_RAND,MP_SINE,MP_RAND},{MF_HP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},8,
     84,100,0, 4,10, 8,8, 16,30, 70,100,40,90, 0, 12,30,56, 96,110,4, 0, 12,40,1,70, 215,255,0,1, 104,118,-1400,0, 16},
    /* 12 PERC, tom: a sine falling a few semitones, low to mid, a soft hit */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     40,58,1, 4,12, 0,0, 26,42, 0,0,0,0, 1, 58,78,84, 70,96,4, 0, 16,34,1,44, 0,40,12,0, 60,84,-1400,0, 20},
    /* 13 PERC, bongo / conga: higher, a quick small drop, short and round */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_LP,MF_BP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     60,78,0, 2,8, 0,0, 14,28, 0,0,0,0, 1, 46,64,70, 80,100,4, 0, 12,28,1,40, 0,40,8,0, 72,96,-1400,1400, 14},
    /* 14 PERC, wood block / clave: high and short */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     74,92,0, 1,6, 2,0, 10,24, 60,90,0,0, 0, 28,44,52, 96,112,5, 0, 10,24,1,36, 0,40,8,0, 96,112,-1400,0, 10},
    /* 15 PERC, bell / synth percussion: a sine FM'd (a ratio of notes), mid to high, a shorter ring */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},2,
     64,88,0, 2,10, 12,0, 14,30, 56,100,0,0, 1, 46,68,74, 90,110,5, 0, 12,30,1,40, 0,50,8,0, 84,108,-1400,1400, 16},
    /* 16 PERC, zap (an effect): a big fast sweep down, or up from under */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},2,
     52,76,0, -20,40, 0,0, 22,42, 0,0,0,0, 1, 40,60,66, 84,108,6, 0, 12,30,1,40, 0,60,12,0, 80,104,-1400,0, 44},
    /* 17 PERC, whoosh (an effect): noise swelling in and out, filtered, a breath */
    {MW_SINE,{MP_RAND,MP_SINE,MP_DECAY,MP_RAND},{MF_BP,MF_BP,MF_HP,MF_LP},{ME_LIN,ME_EXP,ME_LIN,ME_LIN},2,
     60,84,0, 2,8, 6,12, 18,30, 30,70,40,80, 3, 30,46,54, 84,110,7, 7, 46,64,0,70, 220,255,0,0, 88,108,-1400,0, 12},
    /* 18 PERC, glitch (an effect): grains of random pitch, bits, a light crush */
    {MW_TRI,{MP_RAND,MP_RAND,MP_SINE,MP_RAND},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},6,
     60,86,0, 2,10, 12,14, 14,30, 40,90,60,100, 0, 30,50,58, 88,110,5, 0, 14,34,1,44, 60,190,8,2, 84,108,-1400,0, 16},
    /* 19 PERC, shaker / noise: band-passed noise, a soft attack, linear */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_BP,MF_HP,MF_BP},{ME_LIN,ME_LIN,ME_EXP,ME_CLAP},2,
     70,90,0, 2,6, 0,0, 14,30, 0,0,0,0, 0, 16,30,40, 90,112,6, 5, 30,52,0,60, 235,255,0,0, 96,112,-1400,0, 10},
    /* (14:30, the owner: "not one dull kick preset: it keeps its interesting admixtures") the kick's characters with
     * something mixed in, still swept down fast with a short tail so none rings hollow or buzzes: */
    /* 20 KICK, driven (techno rumble, hard): the sine pushed into the clipper, a little noise */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},3,
     27,35,0, 24,40, 0,0, 12,28, 0,0,0,0, 0, 66,82,86, 84,110,6, 0, 14,34,1,40, 0,60,80,0, 64,100,-2400,1400, 48},
    /* 21 KICK, textured: a body of noise, mostly a bit formula or the LFSR, filtered low, under the sine */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},5,
     28,36,0, 20,36, 0,0, 14,30, 0,0,0,0, 0, 68,84,88, 70,104,9, 1, 30,58,0,64, 60,150,30,1, 72,100,-2400,1400, 44},
    /* 22 KICK, triangle: a harder tone, a little shorter */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},2,
     28,35,0, 24,42, 0,0, 10,24, 0,0,0,0, 0, 62,78,82, 96,118,5, 0, 12,30,1,36, 0,50,30,0, 64,84,-2400,0, 48},
    /* 23 KICK, lo-fi: bits, crushed a little, a gritty click */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},6,
     29,37,0, 20,40, 0,0, 12,28, 0,0,0,0, 0, 60,78,82, 90,116,6, 0, 14,36,1,44, 20,110,40,2, 88,108,-1400,1400, 48},
    /* 24 KICK, zap: a saw swept down far and fast, short (a laser in the click) */
    {MW_SAW,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},2,
     28,36,0, 30,46, 0,0, 8,20, 0,0,0,0, 0, 56,70,74, 96,118,5, 0, 12,30,1,36, 0,40,20,0, 92,112,-2400,0, 52},
};
/* each instrument's kinds, by the genome's GF_WAVE field (a kind twice: twice as often); the percussion's last: one
 * of its effects (zap, whoosh, glitch), by GF_FORM */
static const uint8_t ST_KINDS[4][8]={{0,0,1,2,3,254,254,254},{4,4,5,5,6,6,7,4},{8,8,8,9,9,10,11,8},{12,13,14,15,19,12,13,255}};
static const st_kind_t *st_kind(uint32_t role,const st_gene_t *g)
{
    uint32_t k=ST_KINDS[role&3u][st_gf(g,GF_WAVE)];
    return &ST_KIND[k<254u?k:k==254u?20u+st_gf(g,GF_FORM)%5u:16u+st_gf(g,GF_FORM)%3u];
}
typedef struct { int8_t loud; } st_role_t;        /* dBFS of its loudest 10 ms (a hit at 110) */
static const st_role_t ST_ROLE[4]={{0},{-5},{-14},{-7}};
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
    const st_kind_t *R=st_kind(role,g);
    int32_t semi=ST_LANE_SEMI[lane&15u],amt,len;
    lenm+=ST_LANE_DEC[lane&15u]*3;len=lenm/3;
    memset(s,0,sizeof *s);
    s->wave=R->wave;
    v=st_gf(g,GF_NOTE);if(R->note_low)v=v*v/63u;
    s->base16=st_snap(st_lerp(R->note_lo,R->note_hi,v,63)+semi)*16+tune16;
    s->pmode=R->pmode[st_gf(g,GF_PMODE)&3u];
    v=st_gf(g,GF_PAMT);
    amt=s->pmode==MP_DECAY?st_lerp(R->damt_lo,R->damt_hi,v,63):st_lerp(1,s->pmode==MP_SINE?R->samt_hi:R->ramt_hi,v,63);
    amt=clamp(amt*(64+bendm)/64,-(int32_t)R->amt_max,(int32_t)R->amt_max);   /* (SWEEP: never past the kind's most) */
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
    s->oatk=(uint16_t)(st_gf(g,GF_OATK)*R->oatk_hi/3u);
    s->ko=ds_k32((uint32_t)clamp(st_lerp(R->odec_lo,R->odec_hi,st_gf(g,GF_ODEC),63)+len,0,R->odec_max));
    /* the noise */
    s->fmode=R->nflt[st_gf(g,GF_NFLT)];
    s->fk=8192-(int32_t)(st_gf(g,GF_NQ)*R->nq_hi/15u)*2*245;
    mt_svf((st_lerp(R->nfreq_lo,R->nfreq_hi,st_gf(g,GF_NFREQ),63)<<8)+semi*300+((int32_t)vel-110)*40,s->fk,&s->a1,&s->a2,&s->a3);
    s->nenv=R->nenv[st_gf(g,GF_NENV)];
    v=st_gf(g,GF_NDEC);if(R->ndec_short)v=v*v/63u;
    {
        int32_t nidx=clamp(st_lerp(R->ndec_lo,R->ndec_hi,v,63)+len,0,R->ndec_max),na=(int32_t)st_gf(g,GF_NATK);
        static const uint8_t natk[8]={0,0,1,1,2,3,8,20};
        s->kn=ds_k32((uint32_t)nidx);
        if(s->nenv==ME_CLAP){s->bursts=(uint8_t)(3u+(na&1u));s->ngap=(uint16_t)(9+(na>>1)*2);}
        else s->natk=(uint16_t)(natk[na<=R->natk_hi?na:R->natk_hi]*(R->natk_hi==7u?6u:1u));   /* (the whoosh: up to ~90 ms in) */
        if(s->nenv==ME_LIN){int32_t b=st_ms(nidx)/2*(int32_t)FS/1000/CTL;s->nlin=32767/(b<1?1:b);}
    }
    v=st_gf(g,GF_NSRC);s->nsrc=v<8u-R->bits?MN_WHITE:(v&1u)?MN_BITS:MN_CHIP;
    v=st_gf(g,GF_VAR);
    s->form=(uint8_t)st_gf(g,GF_FORM);s->p1=DB_MUL[v&7u];s->p2=(uint8_t)(3u+(v>>3));s->p3=(uint8_t)(6u+(v&3u)*2u);
    s->tinc=pitch_inc((uint32_t)(18u+s->form*6u)*16u)>>8;
    s->tph=(((st_mix32(g->w[1])>>8)&0x1FFFu)|(1u<<s->p3))<<16;
    {uint32_t ci=pitch_inc((uint32_t)(64u+s->form*7u)*16u);s->cinc=ci>=0x20000000u?0xFFFFFFFFu:ci<<3;}
    s->lfsr=0x4001u;
    {   /* the crush: rare, and only where the kind allows it (its most) */
        static const uint8_t cb[4]={0,6,8,10},ch[4]={0,0,1,3},cr[8]={0,0,0,0,0,1,2,3};
        uint32_t c=cr[st_gf(g,GF_CRUSH)];if(c>R->crush_hi)c=R->crush_hi;
        s->cbits=cb[c];s->chold=ch[c];
    }
    /* the mix, the drive, the EQ, the level */
    {int32_t ns=st_lerp(R->mix_lo,R->mix_hi,st_gf(g,GF_MIX),63);s->mn=ns*128;s->mo=(255-ns)*128;}
    v=st_gf(g,GF_DIST);s->drive=v<12u?0:(int32_t)(v-11u)*R->dist_hi/20;
    if(s->drive&&s->drive<16)s->drive=16;         /* (a drive under unity would only make it quieter) */
    {
        uint32_t e=st_gf(g,GF_EQG);               /* (half the values: no band; the rest the kind's cut .. boost) */
        s->eg=e<8u?0:(int16_t)st_lerp(R->eq_lo,R->eq_hi,e-8u,7);
        if(s->eg)mt_svf(st_lerp(R->eqf_lo,R->eqf_hi,st_gf(g,GF_EQF),31)<<8,4096,&s->ea1,&s->ea2,&s->ea3);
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
static int32_t stattic_mt_loud(uint32_t lane,st_gene_t g)
{
    mtv_t st_meas_v;int32_t buf[CTL];uint64_t win[14]={0},best=0,sum=0;   /* (main loop: on the stack) */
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
static const uint8_t ST_GF_WT[GF_N]={3,5,2,5,5,1,5, 2,5,3,2,2,5,1,1,1, 4,3,2,2,1,0};   /* (weights: the pitch,
                                                  * the sweep, the lengths, the noise's colour, the mix most often;
                                                  * the kind (GF_WAVE) now and then: another kind of drum) */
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
