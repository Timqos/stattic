/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16) STATTIC DR loudness: random genomes on every lane, one hit at velocity 110 through the DR mix, the
 * loudest 10 ms RMS; an additive fit (role + body + noise + crush + decay + filter + lane) to the loudness the drums
 * had (kick -12, snare -17.5, hat -21, percussion -17.5 dB), a dB or so up (the sounds are shorter). With FIT=1 writes firmware/src/stattic_dr_trim.h,
 * else prints the spread per role; with MID=1 the middles for stattic_drum_select.c ST_DR_MID:
 *   cc -O2 -w -fwrapv -Ibuild/gen -Ifirmware/src -Ifirmware/hal tests/stattic_dr_level.c -lm -lpthread -o drl
 *   FIT=1 ./drl > firmware/src/stattic_dr_trim.h */
#define STATTIC_RUNTIME_HARNESS_ONLY
#define ST_DR_LEVEL_FREE 1                     /* (every draw: the fit sees them all) */
#include "stattic_runtime_test.c"
#include <math.h>
static float meas(void)
{
    static float buf[FS / 2];
    uint32_t n = 0;
    for (uint32_t b = 0; b < FS / 2 / CTL; b++) {
        int32_t l[CTL] = {0}, r[CTL] = {0}, rv[CTL] = {0};
        drums_render(l, r, rv, rv, CTL);
        for (uint32_t i = 0; i < CTL; i++) buf[n++] = (float)((l[i] + r[i]) / 2) / 32768.f;
    }
    float best = 0;
    uint32_t w = FS / 100;
    double acc = 0;
    for (uint32_t i = 0; i < n; i++) {
        acc += (double)buf[i] * buf[i];
        if (i >= w) acc -= (double)buf[i - w] * buf[i - w];
        if (i + 1 >= w && acc > 0) { float r = (float)sqrt(acc / w); if (r > best) best = r; }
    }
    return 20 * log10f(best + 1e-9f);
}
#define NS 1200
static uint32_t G[16][NS];
static float L[16][NS];
int main(void)
{
    init();
    TDRUM->p[P_LEVEL] = 100;
    TDRUM->p[P_E1] = 127; TDRUM->p[P_E2] = 0; TDRUM->p[P_E3] = 64; TDRUM->p[P_E4] = 64;
    memset(snow_offset, 0, sizeof snow_offset);
    static const float target[4] = {-9.5f, -16.0f, -19.5f, -16.0f};
    uint32_t r = 0x1234567u;
    /* (2026-12-16: four drums) each made on its lane of ST_DR_REP (the trims' lane), played on a little-moved one */
    static const uint8_t meas_lane[4] = {0, 2, 4, 14};
    memset(L, 0, sizeof L);
    for (uint32_t l = 0; l < 16; l++) {
        uint32_t c = 0; while (c < 4u && ST_DR_REP[c] != l) c++;
        if (c == 4u) continue;
        for (uint32_t k = 0; k < NS; k++) {
            G[l][k] = stattic_dna_new(c, &r);
            stattic_drum_dna[c] = G[l][k];
            memset(&drums, 0, sizeof drums);
            drum_on(LANE_NOTE[meas_lane[c]], 110);
            L[l][k] = meas();
        }
    }
    if (getenv("MID")) {
        printf("static const int16_t ST_DR_MID[5]={");
        for (uint32_t k = 0; k < 5u; k++) {
            double sum = 0; uint32_t n = 0;
            for (uint32_t l = 0; l < 16; l++) if (k < 4u && ST_DR_REP[k] == l)
                for (uint32_t i = 0; i < NS; i++) { sum += stattic_dna_level(ST_DR_MEAS[k], G[l][i]) + ST_DR_MID[k]; n++; }
            if (!n) { n = 1; sum = ST_DR_MID[k]; }
            printf("%d%s", (int)lrint(sum / n), k < 4 ? "," : "};\n");
        }
        return 0;
    }
    if (!getenv("FIT")) {
        for (uint32_t role = 0; role < 4; role++) {
            double s = 0, s2 = 0, lo = 99, hi = -99; uint32_t n = 0;
            for (uint32_t l = 0; l < 16; l++) if (ST_DR_REP[role] == l)
                for (uint32_t k = 0; k < NS; k++) { double v = L[l][k]; s += v; s2 += v * v; n++; if (v < lo) lo = v; if (v > hi) hi = v; }
            double m = s / n;
            printf("role %u: mean %.1f dB (target %.1f) sd %.1f  min %.1f max %.1f\n", role, m, target[role], sqrt(s2 / n - m * m), lo, hi);
        }
        return 0;
    }
    /* backfit in dB: residual = target - measured (the current trims included, so they add up) */
    static float fa[4][8], fn[4][8], fc[4][8], fd[4][16], ff[4][8], fl[16];
    static const uint8_t fld[5] = {GF_BODY, GF_NOISE, GF_CRUSH, GF_DECAY, GF_FILTER};
    float *tab[5][4];
    for (uint32_t ro = 0; ro < 4; ro++) { tab[0][ro] = fa[ro]; tab[1][ro] = fn[ro]; tab[2][ro] = fc[ro]; tab[3][ro] = fd[ro]; tab[4][ro] = ff[ro]; }
    for (uint32_t it = 0; it < 30; it++) {
        for (uint32_t f = 0; f <= 5; f++) {
            static double sum[16][16]; static uint32_t cnt[16][16];
            memset(sum, 0, sizeof sum); memset(cnt, 0, sizeof cnt);
            for (uint32_t l = 0; l < 16; l++) for (uint32_t k = 0; k < NS; k++) {
                if (ST_DR_REP[ST_LANE_CATEGORY[l]] != l) break;      /* (the four drums' lanes only) */
                uint32_t ro = ST_LANE_CATEGORY[l], g = G[l][k];
                float pred = fl[l];
                for (uint32_t j = 0; j < 5; j++) pred += tab[j][ro][st_gf(g, fld[j])];
                float res = (target[ro] - L[l][k]) - pred;
                uint32_t row = f == 5 ? l : ro, col = f == 5 ? 0 : st_gf(g, fld[f]);
                sum[row][col] += res; cnt[row][col]++;
            }
            for (uint32_t row = 0; row < 16; row++) for (uint32_t col = 0; col < 16; col++) if (cnt[row][col]) {
                float d = (float)(sum[row][col] / cnt[row][col]);
                if (f == 5) fl[row] += d; else if (row < 4) tab[f][row][col] += d;
            }
        }
    }
    /* the lanes take the mean of each table (one level each) */
    printf("/* SPDX-License-Identifier: GPL-3.0-only */\n/* (2026-12-16) generated by tests/stattic_dr_level.c (FIT=1): DR's loudness by role, body, noise, crush,\n * decay, filter, in 1/4 dB (the drum synth's LEVEL units), to the loudness the drums had */\n");
    printf("static const int8_t ST_DRT_A[4][8]={");
    for (uint32_t ro = 0; ro < 4; ro++) { printf("{"); for (uint32_t i = 0; i < 8; i++) printf("%d%s", (int)lrintf(fa[ro][i] * 4), i < 7 ? "," : ""); printf("}%s", ro < 3 ? "," : ""); }
    printf("};\nstatic const int8_t ST_DRT_N[4][8]={");
    for (uint32_t ro = 0; ro < 4; ro++) { printf("{"); for (uint32_t i = 0; i < 8; i++) printf("%d%s", (int)lrintf(fn[ro][i] * 4), i < 7 ? "," : ""); printf("}%s", ro < 3 ? "," : ""); }
    printf("};\nstatic const int8_t ST_DRT_C[4][8]={");
    for (uint32_t ro = 0; ro < 4; ro++) { printf("{"); for (uint32_t i = 0; i < 8; i++) printf("%d%s", (int)lrintf(fc[ro][i] * 4), i < 7 ? "," : ""); printf("}%s", ro < 3 ? "," : ""); }
    printf("};\nstatic const int8_t ST_DRT_D[4][16]={");
    for (uint32_t ro = 0; ro < 4; ro++) { printf("{"); for (uint32_t i = 0; i < 16; i++) printf("%d%s", (int)lrintf(fd[ro][i] * 4), i < 15 ? "," : ""); printf("}%s", ro < 3 ? "," : ""); }
    printf("};\nstatic const int8_t ST_DRT_F[4][8]={");
    for (uint32_t ro = 0; ro < 4; ro++) { printf("{"); for (uint32_t i = 0; i < 8; i++) printf("%d%s", (int)lrintf(ff[ro][i] * 4), i < 7 ? "," : ""); printf("}%s", ro < 3 ? "," : ""); }
    printf("};\nstatic const int8_t ST_DRT_L[16]={");
    for (uint32_t l = 0; l < 16; l++) printf("%d%s", (int)lrintf(fl[l] * 4), l < 15 ? "," : "");
    printf("};\n");
    printf("static int32_t stattic_dr_trim(uint32_t lane,uint32_t a,uint32_t n,uint32_t c,uint32_t d,uint32_t f)\n{\n"
           "    uint32_t ro=ST_LANE_CATEGORY[lane&15u]&3u;\n"
           "    return ST_DRT_L[lane&15u]+ST_DRT_A[ro][a&7u]+ST_DRT_N[ro][n&7u]+ST_DRT_C[ro][c&7u]+ST_DRT_D[ro][d&15u]+ST_DRT_F[ro][f&7u];\n}\n");
    return 0;
}
