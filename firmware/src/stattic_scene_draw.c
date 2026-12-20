/* SPDX-License-Identifier: GPL-3.0-only
 * STATTIC BIG PIXEL LAB: chunky, ultra-readable retro pixel UI for the 1.3" 240x240 FM-1 display.
 * Every knob (K1..K4) opens its OWN full-screen chunky pixel page with:
 *   - Giant 92x92 animated rotary knob (or full-width chunky sequencer/radar on GEN)
 *   - Huge 2x/3x integer-scaled retro pixel text & giant value/delta readouts
 *   - Chunky 3x3/4x4 live audio-reactive parameter animation
 *   - Bold 4-knob indicator strip along the bottom
 * Zero microscopic 5x7 text on HOME 1..3. Pure integer math, tile-safe (cv_oy), 20 Hz. */

#define SC_PANEL  RGB(12, 16, 22)
#define SC_GRID   RGB(26, 32, 44)
#define SC_DIM    RGB(66, 76, 92)
#define SC_KNOB   RGB(20, 24, 34)
#define SC_RIM    RGB(108, 120, 140)
#define SC_AMBER  RGB(255, 198, 48)
#define SC_MINT   RGB(68, 240, 172)
#define SC_CORAL  RGB(255, 92, 120)
#define SC_CYAN   RGB(64, 224, 255)

/* Exact integer sin/cos for angle 0..255 (full 360 deg), returning -256..+256 */
static inline int32_t sc_sin256(int32_t a) { return sine_i((uint32_t)(a & 255) << 24) >> 7; }
static inline int32_t sc_cos256(int32_t a) { return sine_i((uint32_t)((a + 64) & 255) << 24) >> 7; }

/* Crisp integer-scaled retro pixel font (every dot = sx x sy solid block, zero broken gaps!) */
static UI_SMALL int32_t sc_px_text(int32_t x, int32_t y, const char *s, uint16_t ink, int32_t sx, int32_t sy, uint32_t max)
{
    int32_t adv = 5 * sx + sx;
    for (uint32_t n = 0; *s && n < max; n++, x += adv) {
        uint32_t c = (uint8_t)*s++;
        if (c >= 'a' && c <= 'z') c -= 32u;
        if (c < 32u || c > 95u) c = '?';
        for (int32_t r = 0; r < 7; r++) {
            uint8_t row = SN_FONT[c - 32u][r];
            if (!row) continue;
            for (int32_t b = 0; b < 5; b++)
                if ((row >> (4 - b)) & 1u)
                    cv_rect(x + b * sx, y + r * sy, sx, sy, ink);
        }
    }
    return x;
}

static UI_SMALL void sc_px_text_c(int32_t cx, int32_t y, const char *s, uint16_t ink, int32_t sx, int32_t sy, uint32_t max)
{
    uint32_t n = str_len(s);
    if (n > max) n = max;
    int32_t w = n ? (int32_t)n * (6 * sx) - sx : 0;
    sc_px_text(cx - w / 2, y, s, ink, sx, sy, max);
}

static UI_SMALL void sc_px_text_r(int32_t rx, int32_t y, const char *s, uint16_t ink, int32_t sx, int32_t sy, uint32_t max)
{
    uint32_t n = str_len(s);
    if (n > max) n = max;
    int32_t w = n ? (int32_t)n * (6 * sx) - sx : 0;
    sc_px_text(rx - w, y, s, ink, sx, sy, max);
}

/* Chunky 3px thick retro pixel line */
static UI_SMALL void sc_line3(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    cv_line(x0, y0, x1, y1, c);
    cv_line(x0, y0 + 1, x1, y1 + 1, c);
    cv_line(x0 + 1, y0, x1 + 1, y1, c);
    cv_line(x0 + 1, y0 + 1, x1 + 1, y1 + 1, c);
}

static UI_SMALL void sc_dither2(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (w <= 0 || h <= 0) return;
    int32_t x1 = x + w, y1 = y + h;
    for (int32_t py = y; py < y1; py += 2) {
        if ((uint32_t)(py + cv_oy) >= cv_h && (uint32_t)(py + 1 + cv_oy) >= cv_h) continue;
        for (int32_t px = x + (((py >> 1) & 1) << 1); px < x1; px += 4)
            cv_rect(px, py, 2, 2, c);
    }
}

static UI_SMALL void sc_bevel_big(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fill, uint16_t edge, uint16_t corner)
{
    cv_rect(x, y, w, h, fill);
    cv_frame(x, y, w, h, edge);
    cv_frame(x + 1, y + 1, w - 2, h - 2, edge);
    /* Bold 8-bit corner brackets */
    cv_rect(x, y, 8, 3, corner); cv_rect(x, y, 3, 8, corner);
    cv_rect(x + w - 8, y, 8, 3, corner); cv_rect(x + w - 3, y, 3, 8, corner);
    cv_rect(x, y + h - 3, 8, 3, corner); cv_rect(x, y + h - 8, 3, 8, corner);
    cv_rect(x + w - 8, y + h - 3, 8, 3, corner); cv_rect(x + w - 3, y + h - 8, 3, 8, corner);
}

/* Chunky retro directional spin arrow (10x15 px) */
static UI_SMALL void sc_big_arrow(int32_t x, int32_t y, int dir, uint16_t c)
{
    for (int32_t k = 0; k < 6; k++) {
        int32_t px = dir > 0 ? x + k * 2 : x + (5 - k) * 2;
        int32_t hh = 13 - k * 2;
        cv_rect(px, y - hh / 2, 2, hh, c);
    }
}

static UI_SMALL uint32_t sc_step_now(const track_t *t)
{
    if (!song.playing) return 0u;
    uint32_t len = (uint32_t)clamp(t->p[P_SLEN], 1, NSTEP);
    return (uint32_t)t->seq_idx % len;
}

static UI_SMALL uint32_t sc_param_id(const track_t *t, uint32_t page, uint32_t knob)
{
    if (page == SN_HOME_SYNTH) return (is_drum(t) ? P_E1 : P_E0) + (knob & 3u);
    static const uint8_t mix_ids[4] = {P_LEVEL, P_PAN, SN_DJ_FILTER, SN_WIDTH};
    return mix_ids[knob & 3u];
}

static UI_SMALL int sc_is_bipolar(const track_t *t, uint32_t page, uint32_t knob)
{
    if (page == SN_HOME_MIX) return knob >= 1u;
    if (page == SN_HOME_SYNTH && is_drum(t) && knob == 2u) return 1;
    return 0;
}

static UI_SMALL int32_t sc_knob_pct(const track_t *t, uint32_t page, uint32_t knob)
{
    uint32_t id = sc_param_id(t, page, knob);
    int32_t v = stattic_base_value(t, id);
    if (id == P_PAN || id == SN_DJ_FILTER || id == SN_WIDTH)
        return v < 0 ? 50 - ((-v * 50 + 32) / 64) : 50 + (v * 50 + 31) / 63;
    return (int32_t)((stattic_param_position(t, id) + 5u) / 10u);
}

static UI_SMALL void sc_fmt_val(char *b, uint32_t bsz, const track_t *t, uint32_t page, uint32_t knob)
{
    if (page == SN_HOME_GEN) {
        if (sc.knob_pulse[knob] && sc.knob_delta[knob]) {
            str_cpy(b, sc.knob_delta[knob] > 0 ? "NEXT" : "BACK", bsz);
            return;
        }
        str_cpy(b, "TURN", bsz);
        return;
    }
    uint32_t id = sc_param_id(t, page, knob);
    int32_t v = stattic_base_value(t, id);
    if (id == P_PAN) {
        if (v == 0) { str_cpy(b, "CTR", bsz); return; }
        b[0] = v < 0 ? 'L' : 'R'; fmt_int(b + 1, v < 0 ? -v : v); return;
    }
    if (id == SN_DJ_FILTER) {
        if (v == 0) { str_cpy(b, "OFF", bsz); return; }
        b[0] = v < 0 ? 'L' : 'H'; b[1] = 'P'; fmt_int(b + 2, v < 0 ? -v : v); return;
    }
    if (id == SN_WIDTH) {
        if (v == 0) { str_cpy(b, "STD", bsz); return; }
        if (v < -48) { str_cpy(b, "MNO", bsz); return; }
        b[0] = v > 0 ? '+' : '-'; fmt_int(b + 1, v < 0 ? -v : v); return;
    }
    if (page == SN_HOME_SYNTH && is_drum(t) && knob == 2u) {
        int32_t d = v - 64;
        if (d == 0) { str_cpy(b, "0", bsz); return; }
        b[0] = d > 0 ? '+' : '-'; fmt_int(b + 1, d < 0 ? -d : d); return;
    }
    fmt_int(b, sc_knob_pct(t, page, knob));
    uint32_t n = str_len(b);
    if (n + 1u < bsz) { b[n] = '%'; b[n + 1u] = 0; }
}

static UI_SMALL const char *sc_knob_name(const track_t *t, uint32_t page, uint32_t knob)
{
    knob &= 3u;
    if (page == SN_HOME_GEN) {
        if (is_drum(t)) {
            static const char *const n[4] = {"R.KS", "R.HP", "S.KS", "S.HP"};
            return n[knob];
        }
        static const char *const n[4] = {"SEQ", "SND", "LFO", "FX"};
        return (t == &trk[0] && knob == 3u) ? "LCK" : n[knob];
    }
    if (page == SN_HOME_MIX) {
        static const char *const n[4] = {"VOL", "PAN", "FLR", "WDT"};
        return n[knob];
    }
    if (is_drum(t)) {
        static const char *const n[4] = {"FILT", "DRIV", "BEND", "LEN"};
        return n[knob];
    }
    if (t == &trk[0]) {
        static const char *const n[4] = {"TONE", "SHAP", "SWP", "DEC"};
        return n[knob];
    }
    static const char *const n[4] = {"TONE", "SHAP", "HAMR", "DEC"};
    return n[knob];
}

/* ============================================================================
 * GIANT 92x92 CHUNKY RETRO PIXEL ROTARY KNOB (for SYNTH & MIX pages!)
 * Centered at (cx, cy), outer LED ring r = 42, beveled knob cap r = 27
 * ============================================================================ */
static UI_SMALL void sc_draw_giant_knob(int32_t cx, int32_t cy, const track_t *t, uint32_t page, uint32_t ak, uint16_t acc)
{
    int32_t pct = clamp(sc_knob_pct(t, page, ak), 0, 100);
    int bip = sc_is_bipolar(t, page, ak);
    int turning = sc.knob_pulse[ak] > 0u;
    int32_t needle_ang = 96 + (pct * 192) / 100;

    /* 15 BIG 5x5 chunky LED arc blocks around the rotary dial (r = 41) */
    for (int32_t seg = 0; seg < 15; seg++) {
        int32_t spct = seg * 100 / 14;
        int32_t a = 96 + (seg * 192) / 14;
        int32_t px = cx + (sc_cos256(a) * 41) / 256;
        int32_t py = cy + (sc_sin256(a) * 41) / 256;
        int lit = bip ? ((pct >= 50) ? (spct >= 50 && spct <= pct) : (spct <= 50 && spct >= pct))
                      : (spct <= pct);
        uint16_t col = lit ? (turning ? SC_MINT : acc) : SC_GRID;
        if (bip && seg == 7) col = T_TEXT;
        cv_rect(px - 3, py - 3, 6, 6, col);
        if (lit) cv_rect(px - 1, py - 1, 2, 2, T_TEXT);
    }

    /* Giant chunky beveled pixel rotary knob cap (r = 26) */
    for (int32_t dy = -26; dy <= 26; dy += 2) {
        if ((uint32_t)(cy + dy + cv_oy) >= cv_h && (uint32_t)(cy + dy + 1 + cv_oy) >= cv_h) continue;
        for (int32_t dx = -26; dx <= 26; dx += 2) {
            int32_t d2 = dx * dx + dy * dy;
            if (d2 > 680) continue;
            uint16_t col = SC_KNOB;
            if (d2 >= 500) col = (dx + dy < 0) ? (turning ? T_TEXT : SC_RIM) : SC_DIM;
            else if (d2 >= 360 && ((dx ^ dy) & 4)) col = SC_PANEL;
            cv_rect(cx + dx, cy + dy, 2, 2, col);
        }
    }

    /* Thick 4px rotating pixel pointer needle + glowing center axle */
    int32_t nx = cx + (sc_cos256(needle_ang) * 23) / 256;
    int32_t ny = cy + (sc_sin256(needle_ang) * 23) / 256;
    sc_line3(cx - 1, cy - 1, nx - 1, ny - 1, turning ? SC_MINT : T_TEXT);
    cv_rect(cx - 4, cy - 4, 8, 8, acc);
    cv_rect(cx - 2, cy - 2, 4, 4, T_TEXT);

    /* Big flashing spin direction arrow beside the knob */
    if (turning) {
        int dir = sc.knob_dir[ak];
        uint16_t acol = dir > 0 ? SC_MINT : SC_CORAL;
        sc_big_arrow(dir > 0 ? cx + 38 : cx - 49, cy + 32, dir, acol);
    }

    /* HUGE 2x/3x value readout right below the giant knob! */
    char vbuf[8];
    sc_fmt_val(vbuf, sizeof vbuf, t, page, ak);
    uint32_t vn = str_len(vbuf);
    int32_t sx = vn <= 3u ? 3 : 2;
    int32_t sy = vn <= 3u ? 3 : 3;
    sc_px_text_c(cx, cy + 48, vbuf, T_TEXT, sx, sy, 5);
}

/* ============================================================================
 * RIGHT-SIDE CHUNKY LIVE VISUALIZER FOR SYNTH & MIX (x = 120..228, y = 72..208)
 * ============================================================================ */
#define VX 120
#define VY 74
#define VW 108
#define VH 134

static UI_SMALL void sc_big_delta_badge(int32_t rx, int32_t y, uint32_t page, uint32_t ak)
{
    int32_t d = sc.knob_delta[ak & 3u];
    if (!d) return;
    char dbuf[8];
    if (page == SN_HOME_GEN) str_cpy(dbuf, d > 0 ? ">>" : "<<", sizeof dbuf);
    else { dbuf[0] = d > 0 ? '+' : '-'; fmt_int(dbuf + 1, d < 0 ? -d : d); }
    uint16_t col = d > 0 ? SC_MINT : SC_CORAL;
    uint32_t n = str_len(dbuf);
    int32_t w = (int32_t)n * 12 + 8;
    cv_rect(rx - w, y, w, 20, col);
    sc_px_text(rx - w + 5, y + 3, dbuf, T_INK, 2, 2, 4);
}

static UI_SMALL void sc_vis_right_synth(const track_t *t, uint32_t ak, uint16_t acc)
{
    int32_t midy = VY + 62;
    if (is_drum(t)) {
        if (ak == 0u) { /* DR FILTER: chunky LP curve */
            int32_t flt = clamp(t->p[P_E1], 0, 127);
            int32_t cut = VX + 16 + (flt * (VW - 28)) / 127;
            int32_t y0 = VY + 104, top = VY + 34;
            cv_rect(VX + 4, y0, VW - 8, 3, SC_DIM);
            sc_dither2(cut, top, VX + VW - 4 - cut, y0 - top, SC_GRID);
            sc_line3(VX + 4, top, cut - 8, top, acc);
            sc_line3(cut - 8, top, cut, top - 10, SC_AMBER);
            sc_line3(cut, top - 10, clamp(cut + 24, VX + 4, VX + VW - 4), y0, acc);
            cv_rect(cut - 4, top - 14, 9, 9, T_TEXT);
            sc_px_text_c(VX + VW / 2, VY + 114, "LOWPASS", acc, 2, 2, 7);
        } else if (ak == 1u) { /* DR DRIVE: chunky S-curve + saturation bars */
            int32_t drv = clamp(t->p[P_E2], 0, 127);
            int32_t cx = VX + VW / 2, cy = VY + 56, sz = 36;
            cv_frame(cx - sz, cy - sz, sz * 2, sz * 2, SC_DIM);
            cv_rect(cx - sz, cy, sz * 2, 2, SC_GRID);
            cv_rect(cx, cy - sz, 2, sz * 2, SC_GRID);
            int32_t gain = 128 + drv * 3, px = cx - sz + 4, py = cy;
            for (int32_t i = -32; i <= 32; i += 4) {
                int32_t v = (i * gain) >> 7, av = v < 0 ? -v : v;
                if (av > 18) { int32_t ex = av - 18; av = 18 + (ex * 14) / (ex + 16); v = v < 0 ? -av : av; }
                int32_t x = cx + i, y = cy - clamp(v, -32, 32);
                if (i > -32) sc_line3(px, py, x, y, drv > 80 ? SC_CORAL : SC_AMBER);
                px = x; py = y;
            }
            for (int32_t b = 0; b < 7; b++) {
                int on = (drv * 7 / 127) > b;
                cv_rect(VX + 6 + b * 14, VY + 104, 11, 20, on ? (b > 4 ? SC_CORAL : SC_MINT) : SC_GRID);
            }
        } else if (ak == 2u) { /* DR BEND: giant pitch arrow */
            int32_t d = clamp(t->p[P_E3], 0, 127) - 64;
            int32_t ty = midy - (d * 40) / 64;
            uint16_t col = d > 0 ? SC_MINT : (d < 0 ? SC_CORAL : acc);
            cv_rect(VX + 4, midy, VW - 8, 3, SC_DIM);
            int32_t px = VX + 10, py = ty;
            for (int32_t i = 0; i <= 88; i += 8) {
                int32_t rem = 88 - i, q = (rem * rem) / 88;
                int32_t y = midy - (d * 40 * q) / (64 * 88);
                if (i > 0) sc_line3(px, py, VX + 10 + i, y, col);
                px = VX + 10 + i; py = y;
            }
            cv_rect(VX + 6, ty - 5, 10, 10, T_TEXT);
            sc_px_text_c(VX + VW / 2, VY + 114, d == 0 ? "FLAT" : (d > 0 ? "UP" : "DOWN"), col, 2, 2, 5);
        } else { /* DR LENGTH: 4 chunky horizontal tails */
            int32_t len = clamp(t->p[P_E4], 0, 127);
            static const char *const nm[4] = {"K", "S", "H", "P"};
            static const uint8_t bw[4] = {74, 52, 42, 62};
            uint16_t cols[4] = {acc, SC_AMBER, SC_CYAN, SC_MINT};
            for (uint32_t r = 0; r < 4u; r++) {
                int32_t ry = VY + 10 + (int32_t)r * 30;
                sc_px_text(VX + 4, ry + 4, nm[r], cols[r], 2, 2, 1);
                int32_t w = 14 + ((int32_t)bw[r] * (20 + len)) / 147;
                if (w > 82) w = 82;
                cv_rect(VX + 20, ry + 4, w, 14, cols[r]);
                cv_rect(VX + 20 + w - 4, ry + 4, 4, 14, T_TEXT);
            }
        }
        return;
    }

    /* Melodic BS / SY / CH right-side chunky visualizers */
    if (ak == 0u) { /* TONE: giant chunky FM wave + 6 thick harmonic pillars */
        int32_t tone = clamp(t->p[P_E0], 0, 127);
        int32_t ratio = clamp(t->p[SN_RATIO] >> 4, 1, 5);
        int32_t wy = VY + 46, px = VX + 4, py = wy;
        int32_t mod = (tone * 110) / 127;
        for (int32_t i = 0; i <= 96; i += 4) {
            int32_t a = i * 5 + (int32_t)sc.frame * 5;
            int32_t m = sc_sin256(a * ratio);
            int32_t y = wy - (sc_sin256(a + (m * mod) / 128) * 32) / 256;
            if (i > 0) sc_line3(px, py, VX + 4 + i, y, sc.knob_pulse[0] > 8u ? T_TEXT : acc);
            px = VX + 4 + i; py = y;
        }
        for (uint32_t h = 0; h < 6u; h++) {
            int32_t eh = h == 0u ? 32 : clamp((tone * 34) / (int32_t)(54u + h * 26u), 4, 34);
            cv_rect(VX + 6 + (int32_t)h * 16, VY + 126 - eh, 12, eh, h == 0u ? T_TEXT : (h < 3u ? acc : SC_AMBER));
        }
    } else if (ak == 1u) { /* SHAPE: giant chunky Lissajous morph */
        int32_t sh = clamp(t->p[P_E1], 0, 127);
        int32_t cx = VX + VW / 2, cy = VY + 54;
        cv_rect(cx - 44, cy, 88, 2, SC_GRID);
        cv_rect(cx, cy - 42, 2, 84, SC_GRID);
        int32_t fb = sh > 64 ? (sh - 64) * 2 : 0, rot = (int32_t)(sc.frame * 3u);
        int32_t lx = cx, ly = cy;
        for (int32_t i = 0; i <= 36; i++) {
            int32_t a = i * 256 / 36;
            int32_t sx = sc_cos256(a + rot);
            int32_t y1 = sc_sin256(a + rot), y2 = sc_sin256(a * 2 + rot + (sx * fb) / 256);
            int32_t sy = (y1 * (127 - sh) + y2 * sh) / 127;
            int32_t px = cx + (sx * 40) / 256, py = cy + (sy * 36) / 256;
            if (i > 0) sc_line3(lx, ly, px, py, sc.knob_pulse[1] > 8u ? T_TEXT : acc);
            lx = px; ly = py;
        }
        sc_px_text_c(cx, VY + 112, sh < 48 ? "SINE" : (sh < 84 ? "FM MOD" : "FDBK"), SC_AMBER, 2, 2, 6);
    } else if (ak == 2u) { /* HAMMER / SWEEP: chunky transient spire + impact ring */
        int32_t val = clamp(t->p[P_E2], 0, 127);
        int32_t y0 = VY + 102, spk = 16 + (val * 64) / 127;
        cv_rect(VX + 4, y0, VW - 8, 3, SC_DIM);
        int32_t px = VX + 8, py = y0;
        for (int32_t i = 0; i <= 92; i += 4) {
            int32_t rem = 92 - i, env = (spk * rem * rem) / (92 * 92);
            int32_t osc = sc_sin256(i * 10 + (int32_t)sc.frame * 8);
            int32_t y = clamp(y0 - env - (osc * env) / 384, VY + 12, y0);
            if (i > 0) sc_line3(px, py, VX + 8 + i, y, acc);
            px = VX + 8 + i; py = y;
        }
        int32_t sy = clamp(y0 - spk, VY + 20, y0 - 12);
        cv_rect(VX + 10, sy - 4, 9, 9, SC_AMBER);
        sc_px_text_c(VX + VW / 2, VY + 114, t == &trk[0] ? "SWEEP" : "IMPACT", SC_AMBER, 2, 2, 6);
    } else { /* DECAY: giant chunky ADSR curve + big sliding playhead + MS */
        int32_t dec = clamp(t->p[P_E3], 0, 127), atk = clamp(t->p[P_ATK], 0, 127);
        int32_t x0 = VX + 6, y0 = VY + 104, w = VW - 12, h = 76;
        cv_rect(x0, y0, w, 3, SC_DIM);
        int32_t ax = 4 + (atk * 24) / 127, dx = 18 + (dec * (w - ax - 18)) / 127;
        sc_line3(x0, y0, x0 + ax, y0 - h, SC_MINT);
        int32_t px = x0 + ax, py = y0 - h;
        for (int32_t i = 4; i <= dx; i += 4) {
            int32_t rem = dx - i, ch = (h * rem * rem) / (dx * dx ? dx * dx : 1);
            int32_t y = y0 - ch;
            sc_dither2(x0 + ax + i - 4, y + 4, 4, y0 - y - 4, SC_GRID);
            sc_line3(px, py, x0 + ax + i, y, acc);
            px = x0 + ax + i; py = y;
        }
        if (sc.env_phase < 32u) {
            int32_t ei = (int32_t)sc.env_phase * dx / 32, rem = dx - ei;
            int32_t ch = (h * rem * rem) / (dx * dx ? dx * dx : 1);
            cv_rect(x0 + ax + ei - 4, y0 - ch - 4, 9, 9, T_TEXT);
            cv_rect(x0 + ax + ei - 2, y0 - ch - 2, 5, 5, SC_AMBER);
        }
        char ms[10]; fmt_int(ms, 20 + (dec * dec * 18) / 127); str_cpy(ms + str_len(ms), "MS", sizeof ms - str_len(ms));
        sc_px_text_c(VX + VW / 2, VY + 114, ms, SC_AMBER, 2, 2, 6);
    }
}

static UI_SMALL void sc_vis_right_mix(uint32_t k, const track_t *t, uint32_t ak, uint16_t acc)
{
    if (ak == 0u) { /* VOL: 4 chunky VU bars (DR BS SY CH) */
        static const char *const rl[4] = {"D", "B", "S", "C"};
        for (uint32_t c = 0; c < NTRK; c++) {
            uint32_t ch = stattic_role_track(c);
            int sel = (ch == k);
            int32_t bx = VX + 4 + (int32_t)c * 26;
            int32_t h = clamp((int32_t)trk[ch].p[P_LEVEL] * 78 / 127, 4, 78);
            int32_t vu = clamp((int32_t)sc.vu[ch] * 78 / 32, 0, 78);
            cv_frame(bx, VY + 22, 22, 82, sel ? acc : SC_DIM);
            cv_rect(bx + 3, VY + 101 - h, 16, h, sel ? acc : SC_DIM);
            for (int32_t s = 0; s < vu; s += 8)
                cv_rect(bx + 4, VY + 99 - s, 14, 5, s > 58 ? SC_CORAL : SC_MINT);
            sc_px_text_c(bx + 11, VY + 112, rl[c], sel ? T_TEXT : T_MID, 2, 2, 1);
        }
    } else if (ak == 1u) { /* PAN: giant chunky 180-deg radar dome */
        int32_t pan = clamp(t->p[P_PAN], -64, 63);
        int32_t cx = VX + VW / 2, cy = VY + 98;
        for (int32_t a = 128; a <= 256; a += 12)
            cv_rect(cx + (sc_cos256(a) * 46) / 256 - 1, cy + (sc_sin256(a) * 46) / 256 - 1, 3, 3, SC_DIM);
        cv_rect(cx - 48, cy, 96, 3, SC_DIM);
        int32_t ang = 192 + (pan * 56) / 64;
        int32_t ox = cx + (sc_cos256(ang) * 42) / 256, oy = cy + (sc_sin256(ang) * 42) / 256;
        sc_line3(cx, cy, ox, oy, acc);
        cv_rect(ox - 6, oy - 6, 13, 13, acc);
        cv_rect(ox - 3, oy - 3, 7, 7, T_TEXT);
        sc_px_text(VX + 4, VY + 112, "L", pan < 0 ? acc : SC_DIM, 2, 2, 1);
        sc_px_text_r(VX + VW - 4, VY + 112, "R", pan > 0 ? acc : SC_DIM, 2, 2, 1);
    } else if (ak == 2u) { /* DJ FILTER: giant chunky LPF / FLAT / HPF */
        int32_t f = clamp(t->p[SN_DJ_FILTER], -64, 63);
        int32_t x0 = VX + 4, y0 = VY + 100, w = VW - 8, top = VY + 34;
        cv_rect(x0, y0, w, 3, SC_DIM);
        if (f == 0) {
            sc_line3(x0, top, x0 + w, top, SC_MINT);
            sc_px_text_c(VX + VW / 2, VY + 114, "FLAT", SC_MINT, 2, 2, 4);
        } else if (f < 0) {
            int32_t cut = x0 + w - ((-f) * (w - 16)) / 64;
            sc_dither2(cut, top, x0 + w - cut, y0 - top, SC_GRID);
            sc_line3(x0, top, cut, top, acc);
            sc_line3(cut, top, clamp(cut + 22, x0, x0 + w), y0, acc);
            cv_rect(cut - 4, top - 4, 9, 9, T_TEXT);
            sc_px_text_c(VX + VW / 2, VY + 114, "LOWPASS", acc, 2, 2, 7);
        } else {
            int32_t cut = x0 + (f * (w - 16)) / 64;
            sc_dither2(x0, top, cut - x0, y0 - top, SC_GRID);
            sc_line3(clamp(cut - 22, x0, x0 + w), y0, cut, top, SC_CYAN);
            sc_line3(cut, top, x0 + w, top, SC_CYAN);
            cv_rect(cut - 4, top - 4, 9, 9, T_TEXT);
            sc_px_text_c(VX + VW / 2, VY + 114, "HIPASS", SC_CYAN, 2, 2, 6);
        }
    } else { /* WIDTH: giant chunky stereo field vectorscope */
        int32_t wdt = clamp(t->p[SN_WIDTH], -64, 63);
        int32_t cx = VX + VW / 2, cy = VY + 56;
        int32_t rx = clamp((wdt + 64) * 44 / 127, 4, 46), ry = 38;
        int32_t rot = (int32_t)(sc.frame * 4u), lx = cx, ly = cy;
        for (int32_t i = 0; i <= 28; i++) {
            int32_t a = i * 256 / 28;
            int32_t px = cx + (sc_cos256(a + rot) * rx) / 256;
            int32_t py = cy + (sc_sin256(a + rot) * ry) / 256;
            if (i > 0) sc_line3(lx, ly, px, py, wdt < -40 ? SC_AMBER : acc);
            lx = px; ly = py;
        }
        cv_rect(cx - rx - 4, cy - 16, 4, 32, T_TEXT);
        cv_rect(cx + rx + 1, cy - 16, 4, 32, T_TEXT);
        sc_px_text_c(cx, VY + 114, wdt < -40 ? "MONO" : (wdt > 24 ? "WIDE" : "STEREO"), T_TEXT, 2, 2, 6);
    }
}

/* ============================================================================
 * FULL-WIDTH CHUNKY GEN PAGES (x = 12..228, y = 70..210)
 * ============================================================================ */
static UI_SMALL void sc_vis_gen_full(const track_t *t, uint32_t ak, uint16_t acc)
{
    int32_t X = 12, Y = 70, W = 216, H = 140;
    int turning = sc.knob_pulse[ak] > 0u;

    /* Compact spinning 360-deg gear icon + big direction indicator in top-right of GEN box */
    if (turning) {
        sc_big_delta_badge(X + W - 4, Y + 4, SN_HOME_GEN, ak);
    }

    if (is_drum(t)) {
        uint32_t now = sc_step_now(t), bar = (now >> 4) & 3u, ph = now & 15u;
        int pend = stattic_change[TRK_DRUM].armed && (stattic_change[TRK_DRUM].what & ST_CHANGE_PATTERN);
        const dstep_t *ds = &(pend ? stattic_change[TRK_DRUM].value.pattern.drum : TDRUM->dstep)[bar * 16u];

        if (ak == 0u) { /* GEN DR K1: HUGE 16-step Kick & Snare Sequencer */
            sc_px_text(X + 4, Y + 4, "KICK / SNARE", acc, 2, 2, 12);
            int32_t rip = turning ? (sc.knob_dir[0] > 0 ? (int32_t)(16u - sc.knob_pulse[0]) : (int32_t)sc.knob_pulse[0]) : -99;
            uint32_t kh = 0, sh = 0;
            for (uint32_t s = 0; s < 16u; s++) {
                int32_t sx = X + 6 + (int32_t)s * 13;
                int play = song.playing && s == ph, rp = (int32_t)s == rip;
                uint32_t kl = 0, sl = 0;
                for (uint32_t l = 0; l < 16u; l++) {
                    if (!dstep_has(&ds[s], l)) continue;
                    uint32_t lv = dstep_lvl(&ds[s], l) + 1u;
                    if (ST_LANE_CATEGORY[l] == 0u && lv > kl) kl = lv;
                    if (ST_LANE_CATEGORY[l] == 1u && lv > sl) sl = lv;
                }
                if (kl) kh++; if (sl) sh++;
                cv_frame(sx, Y + 28, 11, 38, play ? T_TEXT : (rp ? SC_MINT : SC_DIM));
                if (kl) { int32_t bh = 10 + (int32_t)kl * 6; cv_rect(sx + 2, Y + 64 - bh, 7, bh, play ? T_TEXT : acc); }
                cv_frame(sx, Y + 72, 11, 38, play ? T_TEXT : (rp ? SC_MINT : SC_DIM));
                if (sl) { int32_t bh = 10 + (int32_t)sl * 6; cv_rect(sx + 2, Y + 108 - bh, 7, bh, play ? T_TEXT : SC_AMBER); }
                if (play) cv_rect(sx + 2, Y + 113, 7, 4, T_TEXT);
            }
            char b[20]; str_cpy(b, "B", sizeof b); fmt_int(b + 1, (int32_t)bar + 1);
            str_cpy(b + str_len(b), " K:", sizeof b - str_len(b)); fmt_int(b + str_len(b), (int32_t)kh);
            str_cpy(b + str_len(b), " S:", sizeof b - str_len(b)); fmt_int(b + str_len(b), (int32_t)sh);
            sc_px_text(X + 4, Y + 122, b, T_TEXT, 2, 2, 14);
        } else if (ak == 1u) { /* GEN DR K2: GIANT Polyrhythm Radar + Big Count */
            int32_t cx = X + 64, cy = Y + 72;
            for (int32_t a = 0; a < 256; a += 12) {
                cv_rect(cx + (sc_cos256(a) * 52) / 256 - 1, cy + (sc_sin256(a) * 52) / 256 - 1, 2, 2, SC_DIM);
                cv_rect(cx + (sc_cos256(a) * 30) / 256 - 1, cy + (sc_sin256(a) * 30) / 256 - 1, 2, 2, SC_GRID);
            }
            int32_t sa = 192 + (int32_t)ph * 16;
            if (song.playing) sc_line3(cx, cy, cx + (sc_cos256(sa) * 48) / 256, cy + (sc_sin256(sa) * 48) / 256, SC_MINT);
            uint32_t hh = 0, pp = 0;
            for (uint32_t s = 0; s < 16u; s++) {
                uint32_t hl = 0, pl = 0;
                for (uint32_t l = 0; l < 16u; l++) {
                    if (!dstep_has(&ds[s], l)) continue;
                    if (ST_LANE_CATEGORY[l] == 2u) hl = 1;
                    if (ST_LANE_CATEGORY[l] == 3u) pl = 1;
                }
                int32_t a = 192 + (int32_t)s * 16;
                int play = song.playing && s == ph;
                if (hl) { hh++; cv_rect(cx + (sc_cos256(a) * 52) / 256 - 4, cy + (sc_sin256(a) * 52) / 256 - 4, 8, 8, play ? T_TEXT : acc); }
                if (pl) { pp++; cv_rect(cx + (sc_cos256(a) * 30) / 256 - 3, cy + (sc_sin256(a) * 30) / 256 - 3, 7, 7, play ? T_TEXT : SC_AMBER); }
            }
            sc_px_text(X + 132, Y + 28, "HAT", acc, 2, 2, 4);
            char n[8]; fmt_int(n, (int32_t)hh); sc_px_text(X + 132, Y + 48, n, T_TEXT, 3, 3, 2);
            sc_px_text(X + 132, Y + 82, "PRC", SC_AMBER, 2, 2, 4);
            fmt_int(n, (int32_t)pp); sc_px_text(X + 132, Y + 102, n, T_TEXT, 3, 3, 2);
        } else if (ak == 2u) { /* GEN DR K3: GIANT Chunky Kick & Snare FM Scope */
            uint32_t kd = stattic_drum_dna[0], sd = stattic_drum_dna[3];
            sc_px_text(X + 4, Y + 4, "KICK / SNARE", acc, 2, 2, 12);
            cv_rect(X + W / 2, Y + 26, 2, 108, SC_DIM);
            int32_t my = Y + 80, px = X + 4, py = my;
            uint32_t ph0 = sc.frame * 6u;
            for (int32_t i = 0; i <= 96; i += 4) {
                int32_t env = 42 - (i * 42) / 96;
                ph0 += 20u + (kd & 31u) * (uint32_t)(96 - i) / 96u;
                int32_t y = my - (sc_sin256((int32_t)ph0) * env) / 256;
                if (i > 0) sc_line3(px, py, X + 4 + i, y, acc);
                px = X + 4 + i; py = y;
            }
            px = X + W / 2 + 6; py = my;
            for (int32_t i = 0; i <= 96; i += 4) {
                int32_t env = 40 - (i * 40) / 96;
                int32_t nz = (int32_t)(st_mix32(sd ^ (uint32_t)i * 7919u ^ (sc.frame >> 1) * 313u) & 511u) - 256;
                int32_t y = my - (nz * env) / 256;
                if (i > 0) sc_line3(px, py, X + W / 2 + 6 + i, y, SC_AMBER);
                px = X + W / 2 + 6 + i; py = y;
            }
        } else { /* GEN DR K4: GIANT Chunky Hat Spectrum + Perc Ping */
            uint32_t hd = stattic_drum_dna[6], pd = stattic_drum_dna[9];
            sc_px_text(X + 4, Y + 4, "HAT / PERC", acc, 2, 2, 12);
            for (uint32_t b = 0; b < 6u; b++) {
                int32_t bh = 18 + (int32_t)(st_mix32(hd ^ (b * 2654435761u) ^ (sc.hat_flash ? sc.frame * 97u : 0u)) % 78u);
                cv_rect(X + 6 + (int32_t)b * 16, Y + 128 - bh, 12, bh, bh > 72 ? T_TEXT : acc);
            }
            int32_t my = Y + 80, px = X + 112, py = my;
            for (int32_t i = 0; i <= 96; i += 4) {
                int32_t env = 42 - (i * 42) / 96;
                int32_t m = sc_sin256(i * (int32_t)(16u + (pd & 15u)) + (int32_t)sc.frame * 6);
                int32_t y = my - (sc_sin256(i * 12 + (m * env) / 64) * env) / 256;
                if (i > 0) sc_line3(px, py, X + 112 + i, y, SC_AMBER);
                px = X + 112 + i; py = y;
            }
        }
        return;
    }

    /* Melodic BS / SY / CH full-width chunky GEN pages */
    if (ak == 0u) { /* GEN SEQ: HUGE Chunky Piano-Roll */
        uint32_t now = sc_step_now(t), bar = (now >> 4) & 3u, ph = now & 15u;
        uint32_t tk = (uint32_t)(t - trk);
        int pend = tk < NTRK && stattic_change[tk].armed && (stattic_change[tk].what & ST_CHANGE_PATTERN);
        const step_t *st = &(pend ? stattic_change[tk].value.pattern.step : t->step)[bar * 16u];
        int32_t lo = 127, hi = 0, hits = 0;
        for (uint32_t s = 0; s < 16u; s++) if (st[s].time == ST_NOTE && st[s].n) {
            hits++;
            for (uint32_t j = 0; j < st[s].n && j < 4u; j++) { if (st[s].note[j] < lo) lo = st[s].note[j]; if (st[s].note[j] > hi) hi = st[s].note[j]; }
        }
        if (lo > hi) { lo = 48; hi = 72; } if (hi - lo < 12) { lo -= 4; hi += 8; }
        sc_px_text(X + 4, Y + 4, "PIANO ROLL", acc, 2, 2, 10);
        for (uint32_t s = 0; s < 16u; s++) {
            int32_t sx = X + 4 + (int32_t)s * 13;
            int play = song.playing && s == ph;
            if (play) cv_rect(sx + 4, Y + 24, 3, 90, SC_GRID);
            if (st[s].time == ST_NOTE && st[s].n) {
                for (uint32_t j = 0; j < st[s].n && j < 4u; j++) {
                    int32_t ny = clamp(Y + 102 - ((int32_t)st[s].note[j] - lo) * 72 / (hi - lo), Y + 28, Y + 104);
                    cv_rect(sx, ny - 4, 11, 9, play ? T_TEXT : (j == 0u ? acc : SC_AMBER));
                    cv_rect(sx, ny - 4, 3, 9, T_TEXT);
                }
            }
            if (play) cv_rect(sx + 1, Y + 114, 9, 4, T_TEXT);
        }
        char b[16]; str_cpy(b, "BAR ", sizeof b); fmt_int(b + 4, (int32_t)bar + 1);
        str_cpy(b + str_len(b), " N:", sizeof b - str_len(b)); fmt_int(b + str_len(b), hits);
        sc_px_text(X + 4, Y + 122, b, T_TEXT, 2, 2, 12);
    } else if (ak == 1u) { /* GEN SND: GIANT FM Waveform + Big Ratio */
        int32_t ratio = clamp(t->p[SN_RATIO] >> 4, 1, 6), tone = clamp(t->p[P_E0], 0, 127);
        sc_px_text(X + 4, Y + 4, "FM ENGINE", acc, 2, 2, 10);
        int32_t my = Y + 72, px = X + 6, py = my, mod = 16 + (tone * 96) / 127;
        cv_rect(X + 6, my, W - 12, 2, SC_GRID);
        for (int32_t i = 0; i <= 204; i += 4) {
            int32_t a = i * 3 + (int32_t)sc.frame * 5;
            int32_t y = my - (sc_sin256(a + (sc_sin256(a * ratio) * mod) / 128) * 42) / 256;
            if (i > 0) sc_line3(px, py, X + 6 + i, y, turning ? T_TEXT : acc);
            px = X + 6 + i; py = y;
        }
        char b[16]; str_cpy(b, "RAT ", sizeof b); fmt_int(b + 4, ratio); str_cpy(b + str_len(b), "X  FM:", sizeof b - str_len(b)); fmt_int(b + str_len(b), tone * 100 / 127);
        sc_px_text(X + 4, Y + 122, b, SC_AMBER, 2, 2, 14);
    } else if (ak == 2u) { /* GEN LFO: GIANT Scrolling LFO Wave (instant armed preview!) */
        uint32_t tk = (uint32_t)(t - trk);
        int pend = tk < NTRK && stattic_change[tk].armed && (stattic_change[tk].what & ST_CHANGE_SOUND);
        const int16_t *pp = pend ? stattic_change[tk].value.p : t->p;
        int32_t rate = clamp(pp[P_LRATE], 0, 127);
        uint32_t wave = (uint32_t)clamp(pp[P_LWAVE], 0, 5);
        int32_t d1 = pp[P_LD_FLT], d2 = pp[P_LD_SHP], d3 = pp[P_LD_AMP], d4 = pp[SN_L2_DEPTH];
        int32_t dep = d1 < 0 ? -d1 : d1;
        if ((d2 < 0 ? -d2 : d2) > dep) dep = d2 < 0 ? -d2 : d2;
        if (d3 > dep) dep = d3;
        if ((d4 < 0 ? -d4 : d4) > dep) dep = d4 < 0 ? -d4 : d4;
        int32_t amp = clamp(12 + (dep * 30) / 64, 12, 42);
        static const char *const wn[6] = {"SINE", "TRI", "SAW", "SQR", "S&H", "RND"};
        sc_px_text(X + 4, Y + 4, "MOD LFO", acc, 2, 2, 8);
        int32_t my = Y + 72, px = X + 6, py = my, step = 2 + (rate * 5) / 127, scrl = (int32_t)(sc.frame * (uint32_t)(2 + rate / 22));
        cv_rect(X + 6, my, W - 12, 2, SC_GRID);
        for (int32_t i = 0; i <= 204; i += 4) {
            int32_t ph = (i * step + scrl) & 255;
            int32_t v = wave == 0u ? sc_sin256(ph) : wave == 1u ? (ph < 128 ? ph * 4 - 256 : 768 - ph * 4) : wave == 2u ? ph * 2 - 256 : wave == 3u ? (ph < 128 ? 220 : -220) : ((int32_t)(st_mix32((uint32_t)((i * step + scrl) >> 5)) & 511u) - 256);
            int32_t y = my - (v * amp) / 256;
            if (i > 0) sc_line3(px, py, X + 6 + i, y, turning ? SC_MINT : acc);
            px = X + 6 + i; py = y;
        }
        sc_px_text(X + 4, Y + 122, wn[wave % 6u], SC_AMBER, 2, 2, 5);
        char rb[12]; str_cpy(rb, "DP:", sizeof rb); fmt_int(rb + 3, clamp(dep * 100 / 64, 0, 100));
        sc_px_text_r(X + W - 4, Y + 122, rb, T_TEXT, 2, 2, 7);
    } else if (t == &trk[0]) { /* BS K4 = G/LCK: GIANT 16-step Chunky P-Lock Automation Screen! */
        uint32_t now = sc_step_now(t), bar = (now >> 4) & 3u, ph = now & 15u, total = 0;
        int pend = stattic_change[0].armed && (stattic_change[0].what & ST_CHANGE_PATTERN);
        const plock_t *lks = pend ? stattic_change[0].value.pattern.lock : t->lock;
        uint8_t cnt[16] = {0}, val[16] = {0}, ptype[16] = {0};
        for (uint32_t i = 0; i < NLOCK; i++) {
            if (lks[i].step >= NSTEP) continue;
            total++;
            if ((lks[i].step >> 4) == bar) {
                uint32_t s = lks[i].step & 15u;
                cnt[s]++;
                val[s] = (uint8_t)clamp(lks[i].val < 0 ? -lks[i].val * 2 : lks[i].val, 24, 127);
                uint32_t pm = lks[i].param;
                ptype[s] = (pm == P_REV || pm == P_GLIDE) ? 2u : (pm == P_DIST || pm == P_E2) ? 3u : (pm == P_E3 || pm == SN_RATIO) ? 1u : 0u;
            }
        }
        static const uint16_t pcols[4] = {SC_CYAN, SC_AMBER, SC_MINT, SC_CORAL};
        sc_px_text(X + 4, Y + 4, "BS P-LOCKS", acc, 2, 2, 10);
        for (uint32_t s = 0; s < 16u; s++) {
            int32_t sx = X + 4 + (int32_t)s * 13;
            int play = song.playing && s == ph;
            cv_frame(sx, Y + 28, 11, 82, play ? T_TEXT : SC_DIM);
            if (cnt[s]) {
                int32_t bh = clamp((int32_t)val[s] * 74 / 127, 16, 74);
                uint16_t col = play ? T_TEXT : pcols[ptype[s] & 3u];
                cv_rect(sx + 2, Y + 108 - bh, 7, bh, col);
                if (cnt[s] > 1u) cv_rect(sx + 2, Y + 108 - bh, 7, 4, T_TEXT);
            }
            if (play) cv_rect(sx + 2, Y + 113, 7, 4, T_TEXT);
        }
        char b[16]; str_cpy(b, "B", sizeof b); fmt_int(b + 1, (int32_t)bar + 1);
        str_cpy(b + str_len(b), " LKS:", sizeof b - str_len(b)); fmt_int(b + str_len(b), (int32_t)total);
        sc_px_text(X + 4, Y + 122, b, T_TEXT, 2, 2, 12);
    } else { /* SY / CH K4 = G/FX: 4 GIANT Chunky FX Towers (DL / RV / CH / TP, up to 80%, instant preview!) */
        uint32_t tk = (uint32_t)(t - trk);
        int pend = tk < NTRK && stattic_change[tk].armed && (stattic_change[tk].what & ST_CHANGE_SOUND);
        const int16_t *pp = pend ? stattic_change[tk].value.p : t->p;
        static const char *const nm[4] = {"DL", "RV", "CH", "TP"};
        int32_t vals[4] = {pp[P_DLY], pp[P_REV], pp[P_CHOR], pp[SN_TMIX]};
        uint16_t cols[4] = {acc, SC_MINT, SC_CYAN, SC_AMBER};
        sc_px_text(X + 4, Y + 4, "FX RACK", acc, 2, 2, 8);
        for (uint32_t m = 0; m < 4u; m++) {
            int32_t bx = X + 6 + (int32_t)m * 52;
            int32_t pct = clamp(vals[m] * 100 / 127, 0, 100);
            int32_t h = clamp(pct * 76 / 100, 4, 76);
            cv_frame(bx, Y + 28, 46, 82, pct > 0 ? cols[m] : SC_DIM);
            for (int32_t s = 0; s < h; s += 8) cv_rect(bx + 6, Y + 106 - s, 34, 5, cols[m]);
            char pb[6]; fmt_int(pb, pct);
            sc_px_text_c(bx + 23, Y + 32, pb, T_TEXT, 2, 2, 3);
            sc_px_text_c(bx + 23, Y + 116, nm[m], cols[m], 2, 2, 2);
        }
    }
}

/* ============================================================================
 * MAIN ENTRY: FULL-SCREEN BIG KNOB STAGE + BOLD 4-TAB KNOB BAR
 * ============================================================================ */
static UI_SMALL void stattic_scene_draw(uint32_t page, uint32_t k, const track_t *t, uint32_t ak)
{
    if (!sc.inited) sc_init();
    ak &= 3u;
    uint16_t acc = T_THEME;

    /* Main Framed Retro CRT Stage: x = 6..234, y = 64..216 (228 x 152 px!) */
    sc_bevel_big(6, 64, 228, 152, SC_PANEL, SC_DIM, acc);

    /* Subtle 16x16 retro pixel grid */
    for (int32_t gy = 76; gy < 210; gy += 16) {
        if ((uint32_t)(gy + cv_oy) >= cv_h) continue;
        for (int32_t gx = 16; gx < 226; gx += 16) cv_rect(gx, gy, 2, 2, SC_GRID);
    }

    if (page == SN_HOME_GEN) {
        sc_vis_gen_full(t, ak, acc);
    } else {
        /* Left: GIANT 92x92 animated rotary knob + HUGE value! */
        sc_draw_giant_knob(62, 126, t, page, ak, acc);
        /* Vertical divider */
        cv_rect(114, 72, 2, 136, SC_GRID);
        /* Right: BIG chunky parameter visualizer + big delta badge! */
        if (page == SN_HOME_SYNTH) sc_vis_right_synth(t, ak, acc);
        else sc_vis_right_mix(k, t, ak, acc);
        sc_big_delta_badge(228, 70, page, ak);
    }

    /* Sleek 2px CRT scanline sweep on knob page switch */
    if (sc.wipe) {
        int32_t wy = 72 + (int32_t)(3u - sc.wipe) * 44;
        cv_rect(10, wy, 220, 2, T_TEXT);
    }

    /* Bottom Bold 4-Knob Tab Strip (y = 219..239, 4 big 54x20 tabs — 2x font!) */
    for (uint32_t i = 0; i < 4u; i++) {
        int32_t tx = 6 + (int32_t)i * 58;
        int active = (i == ak);
        cv_rect(tx, 219, 54, 20, active ? acc : SC_PANEL);
        cv_frame(tx, 219, 54, 20, active ? T_TEXT : SC_DIM);
        sc_px_text_c(tx + 27, 222, sc_knob_name(t, page, i), active ? T_INK : T_MID, 2, 2, 4);
    }
}
