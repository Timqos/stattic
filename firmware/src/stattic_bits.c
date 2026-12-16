/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner's video of Fractal Bits) DR's voice: bit formulas of time, as Fractal Bits makes its
 * sounds. A counter t runs at a rate set by the pitch; a formula of t (t*3 & t>>7, t*5 ^ t>>6, t*(t>>9|t>>11)&13,
 * a chirp t*t>>k...) gives 8 bits a sample: combs of harmonics, buzz, and slow bits of t that gate and swell the
 * sound inside itself. Then decimation (sample-and-hold), fewer bits, a one-pole tone, a DC blocker and a gate:
 * a hit, a held block cut hard, a swell. Kicks: a deep sine falling, a little of a formula on top. Loud, 20-450 ms,
 * hard at the end, as in the video. Each voice keeps its state here (drums.synth = 2) */
typedef struct {
    uint32_t tph, tinc, ph, lfsr;
    int32_t pe, kpe, base16, bend;             /* pitch envelope Q15, its factor a block, pitch 1/16 semitones, bend 1/16 */
    int32_t env, env_to, kdec;                 /* level Q15 (now, at the block's end), decay factor a block Q16 */
    uint16_t att, hold, blk, rel;              /* blocks: attack, hold, the block count, the release (gate) */
    int32_t lp, ka, hp, kh, dcx, dcy, held, gain, lg, click;
    uint8_t form, p1, p2, p3, kind, sh, cnt, mask, noise, grit;
} dbits_t;
static dbits_t stattic_bits[NDRUM] __attribute__((section(".pool")));
enum { DB_BYTE, DB_KICK };
static uint32_t db_formula(uint32_t f, uint32_t t, uint32_t p1, uint32_t p2, uint32_t p3)
{
    switch (f & 7u) {
    case 0: return (t * p1) & (t >> p2);
    case 1: return (t * p1) ^ (t >> p2);
    case 2: return t * (((t >> p2) | (t >> p3)) & (p1 | 8u));
    case 3: return ((t * p1) & (t >> p2)) | ((t * 3u) & (t >> p3));
    case 4: return (t * p1) & ((t >> p2) | (t >> p3));
    case 5: return (((t * p1) & 128u) ^ ((t >> p2) & 128u)) ? 255u : 0u;   /* a square, cut by a slow bit */
    case 6: return ((t * t) >> p2) * p1;                                    /* a chirp */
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
static void db_pitch(dbits_t *s)
{
    int32_t p16 = s->base16 + ((s->pe * s->bend) >> 15);
    s->tinc = ds_inc(p16) >> 8;                    /* (t's rate; the kick's sine: tinc << 8 a sample) */
}
static void db_control(dbits_t *s)
{
    s->env = s->env_to;
    s->blk++;
    if (s->blk <= s->att)
        s->env_to = (int32_t)(32767u * s->blk / (s->att ? s->att : 1u));
    else if (s->hold)
        s->hold--, s->env_to = 32767;
    else if (s->rel)
        s->env_to = (int32_t)(((uint32_t)s->env * s->rel) >> 16);   /* (the gate: cut in a few blocks) */
    else
        s->env_to = (int32_t)(((uint32_t)s->env * (uint32_t)s->kdec) >> 16);
    s->pe = (int32_t)(((uint32_t)s->pe * (uint32_t)s->kpe) >> 16);
    s->click = (s->click * 3) >> 3;
    db_pitch(s);
}
/* n (<= CTL) samples of voice s into out[]; 0 when it ended */
static int db_render(dbits_t *s, int32_t *out, uint32_t n)
{
    int32_t e0 = s->env, re = s->env_to - s->env;
    for (uint32_t i = 0; i < n; i++) {
        int32_t x;
        if (s->kind == DB_KICK) {
            s->ph += s->tinc << 8;
            x = sine_i(s->ph);
            if (s->grit) {
                s->tph += s->tinc;
                x += (((int32_t)(db_formula(s->form, s->tph >> 16, s->p1, s->p2, s->p3) & 255u) - 128) * s->grit) >> 2;
            }
        } else {
            if (++s->cnt >= s->sh) {               /* (decimation: a new value every sh samples) */
                s->cnt = 0;
                s->tph += s->tinc * s->sh;
                int32_t v = (int32_t)(db_formula(s->form, s->tph >> 16, s->p1, s->p2, s->p3) & s->mask) - 128;
                if (s->noise) {
                    uint32_t r = s->lfsr;
                    r ^= r << 13; r ^= r >> 17; r ^= r << 5; s->lfsr = r;
                    v = (v * (8 - (int32_t)s->noise) + ((int32_t)(r >> 24) - 128) * (int32_t)s->noise) >> 3;
                }
                s->held = v << 8;
            }
            x = s->held;
            s->lp += mulq15(x - s->lp, s->ka);     /* the tone (one pole) */
            x = s->lp;
            if (s->kh) { s->hp += mulq15(x - s->hp, s->kh); x -= s->hp; }   /* (hats: high-passed) */
        }
        if (s->click) {
            uint32_t r = s->lfsr; r ^= r << 13; r ^= r >> 17; r ^= r << 5; s->lfsr = r;
            x += mulq15((int32_t)(r >> 17) - 16384, s->click);
        }
        int32_t y = x - s->dcx + ((s->dcy * 32604) >> 15);   /* DC blocker (~35 Hz) */
        s->dcx = x; s->dcy = y;
        y = mulq15(y, e0 + ((re * (int32_t)(i + 1u)) >> CTL_LOG2));
        out[i] = ((mulq15(y, s->gain) >> 2) * s->lg) >> 8;
    }
    db_control(s);
    return s->env > 8 || s->env_to > 8 || s->blk <= s->att || s->hold;
}
