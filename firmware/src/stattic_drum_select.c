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
/* Model:Cycles FM Drum archetypes (Kick, Snare, Metal/Hat, Perc):
 * Clean, warm, punchy FM synthesis — zero harsh bitcrush, zero LFSR fizz, zero tank/fart kicks.
 * Kicks anchor to the song's root/5th; snares & tuned FM perc stay cleanly in scale. */
static const st_kind_t ST_KIND[]={
    /* 0 KICK, Cycles Warm Punch: deep clean sine, crisp 2-octave drop, round tight body */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     29,38,0, 22,38, 0,0, 12,26, 0,0,0,0, 0, 72,86,90, 96,118,4, 0, 10,28,1,34, 0,48,22,0, 66,84,-1800,0, 44},
    /* 1 KICK, Sub Continuum: deep meditative sine sub, gentle sweep, warm round tail */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_EXP},0,
     27,35,1, 12,24, 0,0, 18,32, 0,0,0,0, 1, 78,90,94, 100,118,3, 0, 10,24,1,30, 0,30,12,0, 68,84,-2000,0, 32},
    /* 2 KICK, Micro Click ("sundae."): surgical short IDM kick with delicate tactile click */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     31,40,0, 26,42, 0,0, 8,20, 0,0,0,0, 0, 58,74,78, 100,120,5, 0, 8,24,1,30, 16,78,18,0, 92,110,0,1600, 48},
    /* 3 KICK, Soft Pillow: gentle round deep house / ambient thump */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     29,36,0, 10,20, 0,0, 20,36, 0,0,0,0, 1, 70,84,88, 86,108,3, 0, 12,30,1,36, 0,36,14,0, 66,84,-1800,0, 28},
    /* 4 SNARE, Micro Rim / Click-Snare: razor-tight Autechre/Cycles electronic snap */
    {MW_TRI,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     62,80,0, 4,14, 12,0, 14,28, 70,104,0,0, 0, 18,36,44, 92,114,5, 0, 16,38,1,46, 50,145,10,0, 92,112,-1200,1400, 24},
    /* 5 SNARE, Tight IDM Snare: snappy FM body + crisp surgical mid-high noise */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},0,
     52,66,0, 6,16, 14,0, 16,30, 66,98,0,0, 0, 32,52,60, 88,110,5, 0, 34,56,0,64, 125,205,12,0, 88,110,-1200,1400, 26},
    /* 6 SNARE, Dry Electro Clap: crisp tight filtered burst, IDM/Braindance */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_CLAP,ME_CLAP,ME_CLAP,ME_CLAP},0,
     58,72,0, 2,8, 0,0, 16,28, 0,0,0,0, 0, 18,32,40, 90,110,5, 0, 30,50,0,58, 195,245,8,0, 92,112,-1200,0, 16},
    /* 7 SNARE, Metallic FM Ghost: delicate airy FM shimmer snare (Model:Cycles SNARE) */
    {MW_SINE,{MP_SINE,MP_DECAY,MP_SINE,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},0,
     56,72,0, 3,10, 18,0, 16,28, 76,108,0,0, 1, 20,38,46, 94,116,4, 2, 28,50,0,58, 175,235,4,0, 94,114,-1200,0, 22},
    /* 8 HAT, Cycles Micro-Tick: surgical clean short high-passed tick */
    {MW_SINE,{MP_SINE,MP_SINE,MP_DECAY,MP_SINE},{MF_HP,MF_HP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     84,102,0, 4,12, 14,0, 14,28, 76,108,0,0, 0, 18,34,58, 98,116,4, 0, 20,46,1,70, 200,248,0,0, 104,118,-1200,0, 24},
    /* 9 HAT, Soft Shaker: silky band-passed noise with gentle attack */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_BP,MF_BP,MF_HP,MF_BP},{ME_LIN,ME_LIN,ME_EXP,ME_LIN},0,
     84,100,0, 4,10, 10,0, 16,30, 72,102,0,0, 0, 18,32,56, 94,110,5, 4, 28,50,0,72, 230,255,0,0, 100,116,-1200,0, 16},
    /* 10 HAT, Cycles Metal Shimmer: classic Model:Cycles METAL FM clang + airy HP */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_HP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     82,98,0, 4,10, 22,0, 16,30, 78,112,0,0, 0, 22,46,66, 98,116,4, 0, 22,50,1,74, 125,205,0,0, 104,118,-1200,1000, 26},
    /* 11 HAT, Glassy Bell Hat: high FM metallic ping + crisp air */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     86,104,0, 4,10, 18,0, 14,28, 82,114,0,0, 0, 20,42,62, 100,118,5, 0, 20,42,1,68, 150,220,0,0, 104,118,-1200,800, 22},
    /* 12 PERC, Micro Click / Impulse (Clicks & Cuts / Autechre): razor-short digital FM tick */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     74,96,0, 8,24, 16,0, 8,18, 76,112,0,0, 0, 16,32,42, 98,118,4, 0, 14,28,1,38, 24,110,6,0, 96,116,-1000,1000, 28},
    /* 13 PERC, Metallic FM Ping (Model:Cycles METAL/PERC): crisp inharmonic FM shimmer */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     68,92,0, 4,10, 22,0, 14,28, 74,114,0,0, 0, 30,54,64, 96,116,4, 0, 16,34,1,44, 18,76,4,0, 92,114,-1200,1200, 26},
    /* 14 PERC, Dark Sub Pulse (Autechre/SAW): deep muted dark FM low pulse */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     38,52,1, 4,12, 0,0, 24,40, 0,0,0,0, 1, 52,70,76, 66,90,3, 0, 14,28,1,38, 0,24,8,0, 60,80,-1400,0, 18},
    /* 15 PERC, Glassy FM Chime (Rei Harakami / Aphex): delicate crystalline FM ping in key */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     68,92,0, 2,8, 16,0, 16,32, 66,108,0,0, 0, 44,68,76, 94,114,4, 0, 12,26,1,36, 0,28,4,0, 86,110,-1200,1000, 20},
    /* 16 PERC, Liquid Sine Drop ("continuum."): clean upward/downward pitch-swept droplet */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     58,84,0, -18,30, 0,0, 18,34, 0,0,0,0, 1, 32,52,60, 88,110,4, 0, 12,24,1,34, 0,28,4,0, 82,106,-1200,0, 34},
    /* 17 PERC, Tape Air Puff (Boards of Canada): soft filtered atmospheric noise breath */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_LIN,ME_EXP,ME_LIN,ME_LIN},0,
     64,86,0, 2,8, 8,0, 18,30, 58,96,0,0, 2, 24,40,48, 88,112,5, 5, 34,54,0,62, 210,250,0,0, 88,110,-1200,0, 14},
    /* 18 PERC, FM Glitch Chirp: surgical short pitched FM chirp/tick */
    {MW_TRI,{MP_SINE,MP_DECAY,MP_SINE,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},0,
     66,92,0, 6,18, 18,0, 10,24, 72,110,0,0, 0, 18,36,46, 92,114,4, 0, 12,26,1,36, 16,74,6,0, 88,112,-1200,800, 22},
    /* 19 PERC, Hollow Electronic Tick (Model:Cycles PERC): dry muted plastic/rubber impulse */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     64,84,0, 3,12, 10,0, 10,22, 64,98,0,0, 0, 22,38,48, 92,112,4, 0, 12,24,1,34, 8,54,4,0, 84,108,-1200,800, 16},
    /* 20 KICK, Warm Punchy Drive: subtle rounded harmonic saturation, tight low end */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     28,36,0, 20,36, 0,0, 12,26, 0,0,0,0, 0, 66,80,84, 86,110,5, 0, 10,28,1,34, 0,40,36,0, 64,96,-1800,1000, 44},
    /* 21 KICK, Woody Triangle: warm hollow triangle kick, snappy and clean */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     29,37,0, 22,38, 0,0, 10,24, 0,0,0,0, 0, 62,78,82, 96,118,4, 0, 10,26,1,32, 0,38,18,0, 64,84,-2000,0, 44},
    /* 22 KICK, Tight Minimal: fast clean drop, short punchy tail */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     30,38,0, 24,40, 0,0, 10,22, 0,0,0,0, 0, 60,76,80, 98,118,5, 0, 10,26,1,32, 8,56,24,0, 72,96,-1600,800, 46},
    /* 23 KICK, FM Knock: brief crisp top transient over deep sine */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     29,37,0, 26,42, 0,0, 10,24, 0,0,0,0, 0, 64,80,84, 92,116,5, 0, 10,28,1,34, 14,72,26,0, 88,108,-1400,1200, 48},
    /* 24 KICK, Deep Round: warm low sub with gentle snap */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     27,35,1, 14,28, 0,0, 16,30, 0,0,0,0, 1, 74,88,92, 88,112,4, 0, 12,28,1,34, 0,34,16,0, 66,86,-1800,0, 36},
};
/* each instrument's kinds, by the genome's GF_WAVE field (a kind twice: twice as often); the percussion's last: one
 * of its effects (zap, whoosh, glitch), by GF_FORM */
static const uint8_t ST_KINDS[4][8]={{0,0,1,2,3,254,254,254},{4,4,5,5,6,7,7,4},{8,8,10,10,11,9,8,10},{12,13,15,19,12,13,14,255}};
static const st_kind_t *st_kind(uint32_t role,const st_gene_t *g)
{
    uint32_t k=ST_KINDS[role&3u][st_gf(g,GF_WAVE)];
    return &ST_KIND[k<254u?k:k==254u?20u+st_gf(g,GF_FORM)%5u:16u+st_gf(g,GF_FORM)%3u];
}
typedef struct { int8_t loud; } st_role_t;        /* dBFS of its loudest 10 ms (a hit at 110) */
static const st_role_t ST_ROLE[4]={{-2},{-6},{-12},{-7}};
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
/* Kick anchored cleanly to song tonic (or 5th when in scale) so low end always locks with BS & CH */
static int32_t st_snap_kick(int32_t target,uint32_t lane,uint32_t v)
{
    uint32_t m=scale_mask(TDRUM);int32_t root=TDRUM->p[P_ROOT]%12;
    int32_t pc=(v>=44u&&((m>>7)&1u))?(root+7)%12:root;
    int32_t k1=24+pc;
    if(k1<28)k1+=12;
    if(k1>40&&k1-12>=26)k1-=12;
    if((lane&15u)==0u)return k1;
    int32_t k2=st_snap(k1-3);
    if(k2>=k1)k2=st_snap(k1-4);
    while(k2>=k1&&k2>12)k2=st_snap(k2-1);
    (void)target;
    return k2;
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
    int32_t raw_note=st_lerp(R->note_lo,R->note_hi,v,63)+semi;
    s->base16=(role==0u?st_snap_kick(raw_note,lane,v):st_snap(raw_note))*16+tune16;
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
        if(s->pmode==MP_SINE){                                        /* Model:Cycles FM hammer decay on metal/perc/snare */
            s->kpe=ds_k32((uint32_t)clamp(st_lerp(24,52,st_gf(g,GF_VAR)&31u,31),0,127));
            s->pe=32767;
        }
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
