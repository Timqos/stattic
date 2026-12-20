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
/* 56 radically diverse FM / Cycles / Syndrum / 8-Bit / Lo-Fi / Vapor / Micro-IDM Drum Archetypes!
 * Keeps all clean Model:Cycles punches/pings AND adds huge timbral range:
 *   0..9   KICK  (10): Cycles, Sub, Micro-Click, Pillow, Woody Tri, Syndrum Laser, 8-Bit NES, Lo-Fi SP-1200, FM Knock, Deep Dub
 *  10..21  SNARE (12): Micro-Rim, Tight IDM, Electro Clap, FM Ghost, Long Vapor Hiss, 8-Bit NES Chip, Lo-Fi Crushed, Syndrum Drop, Fractal Bits, Brushed Swell, Deep FM Tom-Snare, Metallic Double-Clap
 *  22..33  HAT   (12): Micro-Tick, Soft Shaker, Cycles Metal, Glassy Bell, Long Vapor Shhh, 8-Bit Chip Cymbal, Lo-Fi Dusty Vinyl, Long Metal Ride, Glitch Grain Hat, Reverse-Swell Brush, Fractal Sparkle, Sustained Bell Ride
 *  34..55  PERC  (22): Micro-Click, Metal FM Ping, Dark Sub Pulse, Glassy Chime, Liquid Drop, Tape Air Puff, FM Chirp, Hollow Tick, Syndrum Sweep, Syndrum Rising Boing, Long Vapor Whoosh, 8-Bit Coin Blip, 8-Bit Laser Zap, Lo-Fi Vinyl Crunch, Fractal Telemetry, S&H Glitch Bubbles, Long Singing FM Bell, Metallic Spring Twang, Cycles Shimmer Chord, Sizzling Brush Tail, Resonant Dub Tom, Underwater Sonar Ping
 * ZERO harsh cutting saws (MW_SINE & MW_TRI only); anti-screech post-crush smoothing in stattic_mt.c. */
static const st_kind_t ST_KIND[]={
    /* ==================== KICKS (0..9) ==================== */
    /* 0 KICK, Cycles Warm Punch */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     29,38,0, 22,38, 0,0, 12,26, 0,0,0,0, 0, 72,86,90, 96,118,4, 0, 10,28,1,34, 0,48,22,0, 66,84,-1800,0, 44},
    /* 1 KICK, Sub Continuum */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_EXP},0,
     27,35,1, 12,24, 0,0, 18,32, 0,0,0,0, 1, 78,90,94, 100,118,3, 0, 10,24,1,30, 0,30,12,0, 68,84,-2000,0, 32},
    /* 2 KICK, Micro Click ("sundae.") */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     31,40,0, 26,42, 0,0, 8,20, 0,0,0,0, 0, 58,74,78, 100,120,5, 0, 8,24,1,30, 16,78,18,0, 92,110,0,1600, 48},
    /* 3 KICK, Soft Pillow */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     29,36,0, 10,20, 0,0, 20,36, 0,0,0,0, 1, 70,84,88, 86,108,3, 0, 12,30,1,36, 0,36,14,0, 66,84,-1800,0, 28},
    /* 4 KICK, Woody Triangle */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     29,37,0, 22,38, 0,0, 10,24, 0,0,0,0, 0, 62,78,82, 96,118,4, 0, 10,26,1,32, 0,38,18,0, 64,84,-2000,0, 44},
    /* 5 KICK, Syndrum Laser Kick (dramatic Simmons/Syncussion punchy pitch dive) */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     29,37,0, 34,48, 0,0, 18,30, 0,0,0,0, 0, 68,84,88, 90,114,5, 0, 8,22,1,28, 8,44,24,0, 74,98,-1200,1200, 52},
    /* 6 KICK, 8-Bit NES Punch (triangle sub + brief filtered LFSR chip snap) */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},6,
     30,38,0, 24,40, 0,0, 10,22, 0,0,0,0, 0, 60,76,82, 78,104,4, 0, 8,22,1,28, 18,68,16,0, 70,92,-1600,800, 44},
    /* 7 KICK, Lo-Fi SP-1200 Thump (warm subtle drive + gentle vintage transient dust) */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},4,
     28,36,0, 18,34, 0,0, 12,26, 0,0,0,0, 0, 68,82,88, 72,98,4, 0, 10,26,1,32, 14,56,30,1, 64,86,-1600,1000, 40},
    /* 8 KICK, FM Knock (crisp upper knock transient -> pure sub tail) */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},3,
     29,37,0, 26,42, 0,0, 10,24, 0,0,0,0, 0, 64,80,84, 92,116,5, 0, 10,26,1,32, 16,74,26,0, 88,108,-1400,1200, 48},
    /* 9 KICK, Deep Dub Boom (meditative longer warm sub tail) */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_EXP},0,
     27,34,1, 12,26, 0,0, 16,30, 0,0,0,0, 1, 80,92,96, 74,98,3, 0, 10,26,1,32, 0,34,18,0, 62,82,-1800,0, 34},

    /* ==================== SNARES (10..21) ==================== */
    /* 10 SNARE, Micro Rim / Click-Snare */
    {MW_TRI,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     62,80,0, 4,14, 12,0, 14,28, 70,104,0,0, 0, 18,36,44, 92,114,5, 0, 16,38,1,46, 50,145,10,0, 92,112,-1200,1400, 24},
    /* 11 SNARE, Tight IDM Snare */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},0,
     52,66,0, 6,16, 14,0, 16,30, 66,98,0,0, 0, 32,52,62, 88,110,5, 0, 34,58,0,68, 125,205,12,0, 88,110,-1200,1400, 26},
    /* 12 SNARE, Dry Electro Clap */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_CLAP,ME_CLAP,ME_CLAP,ME_CLAP},0,
     58,72,0, 2,8, 0,0, 16,28, 0,0,0,0, 0, 18,32,42, 90,110,5, 0, 32,58,0,70, 195,245,8,0, 92,112,-1200,0, 16},
    /* 13 SNARE, Metallic FM Ghost (Model:Cycles SNARE) */
    {MW_SINE,{MP_SINE,MP_DECAY,MP_SINE,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},0,
     56,72,0, 3,10, 18,0, 16,28, 76,108,0,0, 1, 22,44,54, 94,116,4, 2, 32,58,0,70, 170,235,4,0, 94,114,-1200,0, 22},
    /* 14 SNARE, Long Vapor Hiss Snare (airy 250-550 ms breathy steam tail) */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_LIN,ME_EXP,ME_LIN},0,
     50,64,0, 4,14, 10,0, 18,32, 62,92,0,0, 1, 30,52,64, 84,110,6, 3, 74,94,0,98, 185,245,6,0, 86,108,-1200,800, 20},
    /* 15 SNARE, 8-Bit NES / GameBoy Chip Snare (warm filtered LFSR + tri body) */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_SINE,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},8,
     54,70,0, 8,22, 12,0, 12,26, 68,98,0,0, 0, 26,48,58, 74,102,5, 0, 34,62,0,74, 140,225,10,1, 80,104,-1400,800, 28},
    /* 16 SNARE, Lo-Fi Crushed SP-1200 Clap/Snare (warm filtered vintage sampler grit) */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_CLAP,ME_EXP,ME_LIN},3,
     50,66,0, 6,16, 12,0, 16,28, 64,94,0,0, 0, 30,54,64, 70,96,5, 0, 40,68,0,78, 130,215,16,2, 76,98,-1400,600, 24},
    /* 17 SNARE, Syndrum Pitch-Drop Snare (electronic Simmons boing + crisp air) */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},0,
     48,62,0, 18,36, 0,0, 22,38, 0,0,0,0, 0, 44,68,78, 86,108,5, 0, 38,66,0,76, 95,185,12,0, 82,106,-1000,1000, 40},
    /* 18 SNARE, Fractal Bits Glitch Snare (smooth BP-filtered bytebeat texture) */
    {MW_TRI,{MP_SINE,MP_RAND,MP_DECAY,MP_SINE},{MF_BP,MF_LP,MF_BP,MF_HP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},8,
     56,74,0, 6,18, 16,14, 14,28, 68,104,58,92, 0, 24,48,60, 76,104,6, 1, 36,68,0,78, 150,235,8,1, 82,106,-1400,800, 26},
    /* 19 SNARE, Long Brushed Tape Swell (silky slow-attack atmospheric brush) */
    {MW_SINE,{MP_SINE,MP_DECAY,MP_SINE,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_LIN,ME_EXP,ME_LIN,ME_LIN},0,
     54,68,0, 2,10, 10,0, 18,32, 60,92,0,0, 2, 26,48,60, 82,106,5, 5, 70,92,0,96, 200,250,4,0, 84,106,-1200,0, 18},
    /* 20 SNARE, Deep Hollow FM Tom-Snare (resonant low-mid Cycles body) */
    {MW_SINE,{MP_SINE,MP_DECAY,MP_SINE,MP_DECAY},{MF_BP,MF_LP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},2,
     44,58,1, 8,20, 18,0, 18,34, 58,92,0,0, 0, 44,70,80, 78,104,6, 0, 34,62,0,72, 65,155,14,0, 74,98,-1200,1000, 28},
    /* 21 SNARE, Metallic Double-Clap (ME_CLAP + ringing Cycles FM overtone) */
    {MW_SINE,{MP_SINE,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_CLAP,ME_CLAP,ME_CLAP,ME_EXP},3,
     60,78,0, 4,14, 22,0, 14,26, 74,110,0,0, 0, 34,58,68, 86,112,5, 0, 48,74,0,84, 155,225,8,1, 88,110,-1200,800, 26},

    /* ==================== HATS & CYMBALS / SHHH (22..33) ==================== */
    /* 22 HAT, Cycles Micro-Tick */
    {MW_SINE,{MP_SINE,MP_SINE,MP_DECAY,MP_SINE},{MF_HP,MF_HP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     84,102,0, 4,12, 14,0, 14,28, 76,108,0,0, 0, 18,34,58, 98,116,4, 0, 20,46,1,70, 200,248,0,0, 104,118,-1200,0, 24},
    /* 23 HAT, Soft Shaker */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_BP,MF_BP,MF_HP,MF_BP},{ME_LIN,ME_LIN,ME_EXP,ME_LIN},0,
     84,100,0, 4,10, 10,0, 16,30, 72,102,0,0, 0, 18,32,56, 94,110,5, 4, 28,54,0,76, 230,255,0,0, 100,116,-1200,0, 16},
    /* 24 HAT, Cycles Metal Shimmer */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_HP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     82,98,0, 4,10, 22,0, 16,30, 78,112,0,0, 0, 22,48,72, 98,116,4, 0, 22,52,1,78, 125,205,0,0, 104,118,-1200,1000, 26},
    /* 25 HAT, Glassy Bell Hat */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     86,104,0, 4,10, 18,0, 14,28, 82,114,0,0, 0, 20,44,68, 100,118,5, 0, 20,46,1,72, 150,220,0,0, 104,118,-1200,800, 22},
    /* 26 HAT, Long Open Vapor Shhh (silky 300-750 ms airy open hiss/steam) */
    {MW_SINE,{MP_SINE,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_LIN,ME_EXP,ME_LIN},0,
     82,98,0, 2,8, 12,0, 18,32, 74,104,0,0, 1, 34,66,90, 88,112,5, 3, 74,98,0,104, 210,255,0,0, 96,114,-1400,400, 18},
    /* 27 HAT, 8-Bit Chip Cymbal / Hi-Hat (filtered NES/GameBoy LFSR metallic hiss) */
    {MW_TRI,{MP_SINE,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},8,
     80,98,0, 4,12, 18,0, 14,28, 76,108,0,0, 0, 22,48,74, 86,110,5, 0, 26,64,1,84, 180,248,0,1, 92,112,-1400,600, 22},
    /* 28 HAT, Lo-Fi Dusty Vinyl Hat (warm BP-filtered SP-1200/tape crackle hat) */
    {MW_SINE,{MP_SINE,MP_DECAY,MP_SINE,MP_SINE},{MF_BP,MF_LP,MF_BP,MF_HP},{ME_EXP,ME_LIN,ME_EXP,ME_LIN},4,
     78,94,0, 4,12, 14,0, 16,28, 70,100,0,0, 1, 20,42,66, 76,102,5, 2, 24,58,1,80, 180,245,6,2, 86,108,-1400,400, 20},
    /* 29 HAT, Long Metallic Ride / Gong Shimmer (350-850 ms Cycles FM metal wash) */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},2,
     76,94,0, 2,8, 24,0, 16,30, 80,114,0,0, 0, 72,96,104, 92,114,5, 1, 72,96,0,104, 95,180,4,0, 94,114,-1200,800, 28},
    /* 30 HAT, Glitch Grain Hat (MP_RAND rapid micro-pitched IDM digital ticks) */
    {MW_SINE,{MP_RAND,MP_SINE,MP_RAND,MP_RAND},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},4,
     82,102,0, 4,12, 16,22, 12,24, 78,112,70,108, 0, 22,50,74, 92,114,5, 0, 22,52,1,76, 130,220,0,1, 96,116,-1200,600, 26},
    /* 31 HAT, Reverse-Style Swelling Brush (slow airy whoosh swell into gentle fade) */
    {MW_SINE,{MP_SINE,MP_DECAY,MP_SINE,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_LIN,ME_EXP,ME_LIN,ME_LIN},0,
     80,98,0, 2,8, 12,0, 18,32, 72,102,0,0, 2, 26,48,72, 88,112,6, 6, 48,76,0,88, 220,255,0,0, 94,114,-1400,400, 18},
    /* 32 HAT, Fractal Bits Sparkle Hat (smooth high-passed bytebeat shimmer) */
    {MW_TRI,{MP_SINE,MP_SINE,MP_RAND,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},8,
     82,100,0, 4,10, 20,16, 14,28, 78,112,68,104, 0, 24,52,76, 90,112,5, 0, 28,64,1,84, 155,235,0,1, 94,114,-1200,600, 24},
    /* 33 HAT, Sustained FM Bell Ride (crystalline ringing Cycles bell ~650 ms) */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_EXP},0,
     78,96,0, 2,8, 20,0, 16,30, 82,116,0,0, 0, 72,96,102, 94,114,5, 0, 42,74,0,90, 55,135,0,0, 92,112,-1000,800, 24},

    /* ==================== PERCUSSION & FX (34..55 — 22 WORLDS!) ==================== */
    /* 34 PERC, Micro Click / Impulse (Autechre Clicks & Cuts) */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     74,96,0, 8,24, 16,0, 8,18, 76,112,0,0, 0, 18,34,46, 98,118,4, 0, 16,30,1,42, 24,110,6,0, 96,116,-1000,1000, 28},
    /* 35 PERC, Metallic FM Ping (Model:Cycles METAL/PERC) */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     68,92,0, 4,10, 22,0, 14,28, 74,114,0,0, 0, 32,58,72, 96,116,4, 0, 18,36,1,48, 18,76,4,0, 92,114,-1200,1200, 26},
    /* 36 PERC, Dark Sub Pulse (Autechre/SAW) */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     38,52,1, 4,12, 0,0, 24,40, 0,0,0,0, 1, 52,72,82, 66,90,3, 0, 16,30,1,42, 0,24,8,0, 60,80,-1400,0, 18},
    /* 37 PERC, Glassy FM Chime (Rei Harakami / Aphex) */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     68,92,0, 2,8, 16,0, 16,32, 66,108,0,0, 0, 48,74,84, 94,114,4, 0, 16,30,1,40, 0,28,4,0, 86,110,-1200,1000, 20},
    /* 38 PERC, Liquid Sine Drop ("continuum.") */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     58,84,0, -18,30, 0,0, 18,34, 0,0,0,0, 1, 36,60,72, 88,110,4, 0, 14,28,1,38, 0,28,4,0, 82,106,-1200,0, 34},
    /* 39 PERC, Tape Air Puff (Boards of Canada) */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_LIN,ME_EXP,ME_LIN,ME_LIN},0,
     64,86,0, 2,8, 8,0, 18,30, 58,96,0,0, 2, 26,48,60, 84,110,6, 5, 42,68,0,78, 210,250,0,0, 88,110,-1200,0, 14},
    /* 40 PERC, FM Glitch Chirp */
    {MW_TRI,{MP_SINE,MP_DECAY,MP_SINE,MP_DECAY},{MF_HP,MF_BP,MF_HP,MF_BP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},3,
     66,92,0, 6,18, 18,0, 10,24, 72,110,0,0, 0, 20,42,54, 90,112,5, 0, 16,32,1,44, 16,78,6,1, 88,112,-1200,800, 22},
    /* 41 PERC, Hollow Electronic Tick (Model:Cycles PERC) */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_DECAY},{MF_BP,MF_HP,MF_BP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     64,84,0, 3,12, 10,0, 10,22, 64,98,0,0, 0, 24,42,54, 92,112,4, 0, 14,28,1,38, 8,54,4,0, 84,108,-1200,800, 16},
    /* 42 PERC, Syndrum Classic Sweep (Simmons / Syncussion resonant analog pitch-drop 200-550 ms!) */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_LP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     46,66,0, 22,42, 0,0, 26,48, 0,0,0,0, 0, 64,86,96, 78,104,6, 0, 24,52,0,66, 12,72,14,0, 74,100,-1000,1200, 46},
    /* 43 PERC, Syndrum Rising Boing (liquid upward -30..-10 semi synth-drum sweep!) */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_BP,MF_LP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     54,78,0, -30,-10, 0,0, 24,44, 0,0,0,0, 1, 56,82,92, 76,102,5, 0, 18,40,0,54, 0,48,10,0, 78,104,-1000,1000, 36},
    /* 44 PERC, Long Vapor / Steam Whoosh (slow airy swell + 450-1000 ms atmospheric hiss!) */
    {MW_SINE,{MP_SINE,MP_DECAY,MP_SINE,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_LIN,ME_EXP,ME_LIN,ME_EXP},2,
     58,82,0, -12,12, 10,0, 24,42, 48,84,0,0, 3, 52,82,96, 74,106,7, 7, 80,104,0,108, 215,255,0,0, 78,106,-1400,600, 18},
    /* 45 PERC, 8-Bit FM Coin / Blip (warm filtered NES/C64 triangle + LFSR chip perc) */
    {MW_TRI,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},8,
     64,88,0, -16,24, 18,0, 14,28, 66,102,0,0, 0, 34,64,76, 76,104,5, 0, 24,54,1,68, 36,135,8,1, 80,104,-1200,800, 30},
    /* 46 PERC, 8-Bit NES Laser Zap (snappy retro downward zap + filtered chip fizz) */
    {MW_TRI,{MP_DECAY,MP_DECAY,MP_DECAY,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_LIN,ME_EXP,ME_LIN},7,
     48,72,0, 24,44, 0,0, 18,34, 0,0,0,0, 0, 48,74,86, 74,102,5, 0, 26,56,0,70, 24,110,12,1, 76,102,-1200,800, 48},
    /* 47 PERC, Lo-Fi Dusty Vinyl Crunch (creamy warm SP-1200 bitcrushed retro sampler perc) */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_RAND,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_CLAP,ME_LIN,ME_EXP},5,
     52,78,0, 6,20, 14,16, 16,32, 60,96,52,88, 0, 34,62,76, 68,98,5, 1, 34,68,0,80, 70,190,14,3, 72,98,-1400,600, 24},
    /* 48 PERC, Fractal Bits Telemetry (BP-filtered bytebeat micro-data texture, Autechre style) */
    {MW_SINE,{MP_RAND,MP_SINE,MP_RAND,MP_DECAY},{MF_BP,MF_LP,MF_BP,MF_HP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},8,
     62,88,0, 8,22, 16,20, 12,26, 66,104,62,102, 0, 30,62,78, 76,106,6, 0, 36,72,0,84, 150,245,6,2, 80,106,-1200,800, 26},
    /* 49 PERC, Glitch S&H Bubble Burst (liquid random-pitch sine bubbles, Aphex / Cycles!) */
    {MW_SINE,{MP_RAND,MP_RAND,MP_RAND,MP_SINE},{MF_BP,MF_LP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_LIN,ME_EXP},2,
     58,86,0, 4,14, 16,26, 14,28, 66,104,46,84, 0, 48,78,90, 78,106,5, 0, 22,48,1,62, 0,58,6,0, 80,106,-1000,800, 30},
    /* 50 PERC, Long Singing FM Bell / Bowl (450-1000 ms resonant harmonic FM chime in scale!) */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_EXP},0,
     62,88,0, 2,8, 18,0, 18,34, 70,112,0,0, 0, 84,104,108, 84,110,4, 1, 34,64,0,78, 0,44,4,0, 84,108,-1000,1000, 22},
    /* 51 PERC, Metallic Spring / Coil Twang (low-mid Cycles FM spring vibration 350-800 ms!) */
    {MW_TRI,{MP_SINE,MP_SINE,MP_SINE,MP_DECAY},{MF_BP,MF_LP,MF_BP,MF_HP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},2,
     46,68,0, 6,18, 24,0, 20,36, 52,86,0,0, 0, 76,98,104, 74,102,6, 0, 30,60,0,74, 12,74,14,1, 74,100,-1200,1000, 28},
    /* 52 PERC, Cycles Shimmer Chord Perc (inharmonic airy FM swell/ring 400-850 ms) */
    {MW_SINE,{MP_SINE,MP_SINE,MP_SINE,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_LIN,ME_EXP,ME_EXP},1,
     64,86,0, 2,6, 22,0, 18,32, 74,110,0,0, 2, 78,100,106, 86,112,5, 2, 54,82,0,92, 32,115,4,0, 86,110,-1200,800, 24},
    /* 53 PERC, Airy Sizzling Brush Tail (long 400-950 ms soft resonant sizzle/shhh!) */
    {MW_SINE,{MP_SINE,MP_DECAY,MP_SINE,MP_SINE},{MF_BP,MF_HP,MF_BP,MF_HP},{ME_EXP,ME_LIN,ME_EXP,ME_LIN},4,
     70,92,0, 2,8, 12,0, 18,32, 68,104,0,0, 1, 36,62,76, 86,112,6, 4, 78,102,0,106, 200,255,0,1, 90,112,-1400,400, 16},
    /* 54 PERC, Deep Resonant Dub Tom (warm low-mid dub-techno pitched tom 250-600 ms) */
    {MW_SINE,{MP_DECAY,MP_DECAY,MP_SINE,MP_DECAY},{MF_LP,MF_BP,MF_LP,MF_BP},{ME_EXP,ME_EXP,ME_EXP,ME_LIN},0,
     42,56,1, 8,22, 10,0, 22,40, 50,78,0,0, 0, 70,92,100, 68,94,5, 0, 24,48,0,62, 4,46,16,0, 66,90,-1400,800, 26},
    /* 55 PERC, Underwater Sonar Ping (pure meditative long 450-1000 ms FM ping!) */
    {MW_SINE,{MP_DECAY,MP_SINE,MP_DECAY,MP_SINE},{MF_BP,MF_LP,MF_BP,MF_LP},{ME_EXP,ME_EXP,ME_EXP,ME_EXP},0,
     64,84,0, -6,8, 8,0, 24,42, 64,96,0,0, 1, 86,104,108, 78,104,5, 2, 26,52,0,66, 0,32,4,0, 82,106,-1000,800, 14},
};
/* Map 3-word genome evenly across ALL 56 archetypes (10 kicks, 12 snares, 12 hats, 22 perc/FX) */
static const st_kind_t *st_kind(uint32_t role,const st_gene_t *g)
{
    uint32_t idx=(st_gf(g,GF_WAVE)<<3)|st_gf(g,GF_FORM);
    switch(role&3u){
    case 0u:{
        static const uint8_t km[16]={0,1,2,3,4,5,6,7,8,9,0,2,5,6,7,9};
        return &ST_KIND[km[idx&15u]];
    }
    case 1u: return &ST_KIND[10u+(idx%12u)];
    case 2u: return &ST_KIND[22u+(idx%12u)];
    default: return &ST_KIND[34u+((idx+st_gf(g,GF_VAR))%22u)];
    }
}
typedef struct { int8_t loud; } st_role_t;        /* perceptual K-weighted target dBFS (a hit at 110) */
static const st_role_t ST_ROLE[4]={{-2},{-4},{-9},{-5}};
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
/* Perceptual K-weighted loudness of lane's sound g (first ~320 ms), in half dB from full scale (LVL as 0 dB).
 * Weights 2.5-10 kHz hiss/sizzle like human hearing (+5 dB shelf) and includes integrated tail energy so long
 * hissy snares, brushes, open vapor hats and steam whooshes sit smoothly in the mix instead of jumping out. */
static int32_t stattic_mt_loud(uint32_t lane,st_gene_t g)
{
    mtv_t st_meas_v;int32_t buf[CTL],lp=0,pk=0;uint64_t win[14]={0},best=0,sum=0,tot=0;
    uint32_t cat=ST_LANE_CATEGORY[lane&15u]&3u;
    st_gf_put(&g,GF_LVL,64u);
    stattic_mt_make(&st_meas_v,lane,&g,110,0,0,0,0);
    for(uint32_t b=0;b<420u;b++){
        uint64_t e=0;int alive=mt_render(&st_meas_v,buf,CTL);
        for(uint32_t i=0;i<CTL;i++){
            int32_t x=buf[i],a=x<0?-x:x;
            if(a>pk)pk=a;
            lp+=(x-lp)>>2;
            int32_t kw=cat==0u?x:x+(x-lp);        /* kicks keep pure sub weight; snare/hat/perc use K-weight */
            e+=(uint64_t)((int64_t)kw*kw);
        }
        sum+=e-win[b%14u];win[b%14u]=e;if(sum>best)best=sum;
        tot+=e;
        if(!alive)break;
    }
    if(cat!=0u){                                  /* sustained hiss/tail energy + transient spike guard */
        uint64_t tail_eq=(tot>>1)+(tot>>2);       /* 0.75x total hit energy (~20 ms equiv window, no div!) */
        if(tail_eq>best)best=tail_eq;
        uint64_t pk_eq=(uint64_t)((int64_t)pk*pk)*112u;
        if(pk_eq>best)best=pk_eq;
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
static const uint8_t ST_GF_WT[GF_N]={5,5,2,5,5,1,5, 2,5,3,2,2,5,2,4,2, 4,3,2,2,2,0};   /* (weights: explore kinds (GF_WAVE/GF_FORM),
                                                  * pitch, sweep, lengths, noise colour, bits/crush, and mix richly!) */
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
