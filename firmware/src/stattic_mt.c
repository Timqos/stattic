/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner's ideal: Patternarium, Sonic Charge's evolving patterns for its Microtonic drum synth) DR's
 * voice, built as Microtonic builds every drum: one oscillator and one noise, mixed.
 *   oscillator  sine, triangle or saw (polyBLEP); its pitch modulated DECAYING (from AMOUNT semitones off down to the
 *               base: the kick's sweep from ~2 kHz to 50 Hz, the snare's snap), SINE (slow: a wobble; fast: FM, metal)
 *               or RANDOM (a new pitch at the rate: grains, glitches); its envelope an attack and an exponential decay
 *   noise       white, or (the owner's Fractal Bits, kept as a seasoning) a bit formula of time or a 15-bit LFSR; a
 *               state-variable filter (low-, band-, high-pass, its Q); its own envelope: EXPONENTIAL, LINEAR or CLAP
 *               (bursts ~7-14 ms apart, then the tail)
 *   then        the mix of the two, distortion (tanh), an EQ band (boost or cut), now and then a crush (bits, hold),
 *               a DC blocker, the level (the genome's own: tests measure it in, stattic_drum_select.c)
 * Envelopes and the pitch's decay run a block (CTL) at a time, ramped per sample; the sine / random modulators per
 * sample. ~50-70 integer ops a sample */
enum { MW_SINE, MW_TRI, MW_SAW };
enum { MP_DECAY, MP_SINE, MP_RAND };
enum { MF_LP, MF_BP, MF_HP };
enum { ME_EXP, ME_LIN, ME_CLAP };
enum { MN_WHITE, MN_BITS, MN_CHIP };
typedef struct {
    uint32_t ph, inc, inc_to, binc, lph, linc;   /* oscillator: phase, increment now / at the block's end, at the base;
                                                  * the modulator's phase and rate */
    int32_t base16, pamt16, pe, fmd;              /* pitch, the modulation's amount (1/16 semitones), the decay's
                                                  * share (Q15), the sine's depth (Q12 of the increment) */
    uint32_t kpe, ko, kn;                         /* per-block decay factors (Q16): pitch, oscillator, noise */
    int32_t oa, oa_to, na, na_to;                 /* envelopes Q15, now and at the block's end */
    int16_t nlin;                                 /* the linear fall a block */
    int32_t f1, f2, e1, e2;                       /* noise filter, EQ band: states (dsp.c's trapezoidal SVF) */
    int16_t a1, a2, a3, fk, ea1, ea2, ea3, eg;    /* their coefficients (Q13), damping (Q12), the band's gain (Q12) */
    int16_t mo, mn, drive, gain;
    int32_t rnd, lg, dcx, dcy, held, clp;
    uint32_t tph, tinc, lfsr, cacc, cinc;         /* bit formula's time, the LFSR's clock */
    uint16_t blk, oatk, natk, ngap;
    uint8_t wave, pmode, fmode, nenv, nsrc, form, p1, p2, p3, cbits, chold, holdn, bursts;
} mtv_t;
static mtv_t stattic_mtv[NDRUM] __attribute__((section(".lowram")));   /* (.lowram: app.ld, main.c; the pool keeps its 8 KiB spare) */
/* (Fractal Bits) a bit formula of time: 8 bits a sample */
static uint32_t db_formula(uint32_t f, uint32_t t, uint32_t p1, uint32_t p2, uint32_t p3)
{
    switch (f & 7u) {
    case 0: return (t * p1) & (t >> p2);
    case 1: return (t * p1) ^ (t >> p2);
    case 2: return t * (((t >> p2) | (t >> p3)) & (p1 | 8u));
    case 3: return ((t * p1) & (t >> p2)) | ((t * 3u) & (t >> p3));
    case 4: return (t * p1) & ((t >> p2) | (t >> p3));
    case 5: return (((t * p1) & 128u) ^ ((t >> p2) & 128u)) ? 255u : 0u;
    case 6: return ((t * t) >> p2) * p1;
    default: return (t * p1) | (t >> p2) | (t >> p3);
    }
}
static int32_t db_q10(uint32_t level)             /* level: 128 + 4 x dB -> Q10 */
{
    static const uint16_t QDB[24] = {1024, 1054, 1085, 1116, 1149, 1182, 1217, 1252, 1289, 1326, 1365, 1405,
                                     1446, 1488, 1532, 1576, 1622, 1669, 1718, 1768, 1820, 1873, 1928, 1984};
    int32_t e = (int32_t)level - 128 + 192, q = e / 24 - 8;
    uint32_t g = QDB[e % 24];
    return (int32_t)(q >= 0 ? g << q : g >> -q);
}
/* the SVF's coefficients: cutoff (CUTOFF_HZ index << 8), damping fk (Q12: 8192 Q 0.5 .. ~600 Q ~7) */
static void mt_svf(int32_t cut, int32_t fk, int16_t *a1, int16_t *a2, int16_t *a3)
{
    int32_t i, g, den;
    cut = clamp(cut, 0, 127 << 8);
    i = cut >> 8;
    g = SVF_G[i];
    if (i < 127)
        g += ((SVF_G[i + 1] - g) * (cut & 255)) >> 8;
    den = 4096 + ((g * (g + fk)) >> 12);
    *a1 = (int16_t)((4096u << 13) / (uint32_t)den);
    *a2 = (int16_t)((*a1 * g) >> 12);
    *a3 = (int16_t)((*a2 * g) >> 12);
}
static void mt_control(mtv_t *s)
{
    s->oa = s->oa_to;
    s->na = s->na_to;
    s->inc = s->inc_to;
    s->blk++;
    if (s->blk <= s->oatk)
        s->oa_to = (int32_t)(32767u * s->blk / s->oatk);
    else
        s->oa_to = (int32_t)(((uint32_t)s->oa * s->ko) >> 16);
    if (s->nenv == ME_CLAP && s->bursts) {            /* the clap: a burst every ngap blocks, then the tail */
        if (s->blk % s->ngap == 0u) {
            s->na = 32767;
            if (!--s->bursts)
                s->natk = 0;
        }
        s->na_to = s->bursts ? (int32_t)(((uint32_t)s->na * 52000u) >> 16) : s->na;
    } else if (s->blk <= s->natk) {
        s->na_to = (int32_t)(32767u * s->blk / s->natk);
    } else if (s->nenv == ME_LIN) {
        s->na_to = s->na > s->nlin ? s->na - s->nlin : 0;
    } else {
        s->na_to = (int32_t)(((uint32_t)s->na * s->kn) >> 16);
    }
    if (s->pe) {
        s->pe = (int32_t)(((uint32_t)s->pe * s->kpe) >> 16);
        if (s->pmode == MP_DECAY)
            s->inc_to = pitch_inc((uint32_t)clamp(s->base16 + ((s->pe * s->pamt16) >> 15), 0, 2047));
    }
}
/* n (<= CTL) samples of voice s into out[]; 0 when it ended */
static int mt_render(mtv_t *s, int32_t *out, uint32_t n)
{
    int32_t o0 = s->oa, ro = s->oa_to - s->oa, n0 = s->na, rn = s->na_to - s->na;
    int32_t di = ((int32_t)s->inc_to - (int32_t)s->inc) >> CTL_LOG2, inc = (int32_t)s->inc;
    for (uint32_t i = 0; i < n; i++) {
        int32_t oa = o0 + ((ro * (int32_t)i) >> CTL_LOG2), na = n0 + ((rn * (int32_t)i) >> CTL_LOG2), x, tone = 0, nz = 0;
        uint32_t step = (uint32_t)inc;
        if (s->pmode == MP_SINE) {                    /* Model:Cycles FM drum: decaying FM index transient into shimmer tail */
            s->lph += s->linc;
            int32_t fmd_now = s->kpe ? (int32_t)(((int64_t)s->fmd * (6144 + ((s->pe * 26623) >> 15))) >> 15) : s->fmd;
            step = s->binc + (uint32_t)(int32_t)(((int64_t)(int32_t)s->binc * sine_i(s->lph) * fmd_now) >> 27);
        } else if (s->pmode == MP_RAND) {
            s->lph += s->linc;
            if (s->lph < s->linc) {                   /* (a new random pitch at the rate) */
                int32_t r = (int32_t)noise32(&s->rnd) >> 16;
                s->binc = pitch_inc((uint32_t)clamp(s->base16 + ((r * s->pamt16) >> 15), 0, 2047));
            }
            step = s->binc;
        }
        if (oa) {
            tone = s->wave == MW_SINE ? sine_i(s->ph) : s->wave == MW_TRI ? osc_tri(s->ph) : osc_saw(s->ph, step);
            tone = mulq15(tone, oa);
        }
        s->ph += step;
        inc += di;
        if (na) {
            if (s->nsrc == MN_WHITE) {
                nz = (int32_t)noise32(&s->rnd) >> 16;
            } else if (s->nsrc == MN_BITS) {
                s->tph += s->tinc;
                nz = ((int32_t)(db_formula(s->form, s->tph >> 16, s->p1, s->p2, s->p3) & 255u) - 128) << 8;
            } else {
                s->cacc += s->cinc;
                if (s->cacc < s->cinc) {
                    uint32_t b = (s->lfsr ^ (s->lfsr >> 1)) & 1u;
                    s->lfsr = (s->lfsr >> 1) | (b << 14);
                }
                nz = (s->lfsr & 1u) ? 24000 : -24000;
            }
            {   /* the filter */
                int32_t v3 = nz - s->f2;
                int32_t v1 = (s->a1 * s->f1 + s->a2 * v3) >> 13;
                int32_t v2 = s->f2 + ((s->a2 * s->f1 + s->a3 * v3) >> 13);
                s->f1 = clamp(2 * v1 - s->f1, -150000, 150000);
                s->f2 = clamp(2 * v2 - s->f2, -150000, 150000);
                nz = s->fmode == MF_LP ? v2 : s->fmode == MF_BP ? v1 : nz - ((s->fk * v1) >> 12) - v2;
            }
            nz = mulq15(clamp(nz, -65536, 65535), na);
        }
        x = mulq15(tone, s->mo) + mulq15(nz, s->mn);
        if (s->drive)
            x = softclip((x * s->drive) >> 4);
        if (s->eg) {                                  /* the EQ band: its band-pass added (k = 1: unity at the peak) */
            int32_t v3 = x - s->e2;
            int32_t v1 = (s->ea1 * s->e1 + s->ea2 * v3) >> 13;
            int32_t v2 = s->e2 + ((s->ea2 * s->e1 + s->ea3 * v3) >> 13);
            s->e1 = clamp(2 * v1 - s->e1, -150000, 150000);
            s->e2 = clamp(2 * v2 - s->e2, -150000, 150000);
            x = clamp(x + ((v1 * s->eg) >> 12), -65536, 65535);
        }
        if (s->cbits) {                               /* (warm lo-fi / 8-bit crush + 1-pole anti-screech smoothing) */
            if (!s->holdn--) {
                s->holdn = s->chold;
                s->held = (x >> s->cbits) << s->cbits;
            }
            s->clp += (s->held - s->clp) >> 1;        /* smooth staircase edges: SP-1200/GameBoy warmth, never harsh */
            x = s->clp;
        }
        {
            int32_t y = x - s->dcx + ((s->dcy * 32604) >> 15);   /* DC blocker (~35 Hz) */
            s->dcx = x; s->dcy = y; x = y;
        }
        out[i] = ((mulq15(x, s->gain) >> 2) * s->lg) >> 8;
    }
    mt_control(s);
    return s->oa > 8 || s->oa_to > 8 || s->na > 8 || s->na_to > 8 || s->bursts || s->blk <= s->oatk || s->blk <= s->natk;
}
