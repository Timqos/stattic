/* SPDX-License-Identifier: GPL-3.0-only
 * STATTIC PIXEL LAB: retro pixel-art rotary knob dock + dedicated per-knob
 * animated CRT parameter windows for HOME pages 1..3 (GEN, SYNTH, MIX).
 * Pure integer math, tile-safe (cv_oy), zero extra framebuffer, 20 Hz. */

#define SC_PANEL  RGB(12, 16, 22)
#define SC_GRID   RGB(28, 34, 46)
#define SC_DIM    RGB(62, 70, 84)
#define SC_KNOB   RGB(20, 24, 32)
#define SC_RIM    RGB(96, 108, 126)
#define SC_AMBER  RGB(255, 198, 48)
#define SC_MINT   RGB(68, 240, 172)
#define SC_CORAL  RGB(255, 92, 120)
#define SC_CYAN   RGB(64, 224, 255)

/* Exact integer sin/cos for angle 0..255 (full 360 deg), returning -256..+256 */
static inline int32_t sc_sin256(int32_t a) { return sine_i((uint32_t)(a & 255) << 24) >> 7; }
static inline int32_t sc_cos256(int32_t a) { return sine_i((uint32_t)((a + 64) & 255) << 24) >> 7; }

static UI_SMALL void sc_blk2(int32_t x, int32_t y, uint16_t c) { cv_rect(x, y, 2, 2, c); }

static UI_SMALL void sc_line2(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    cv_line(x0, y0, x1, y1, c);
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1;
    int32_t dy = y1 > y0 ? y1 - y0 : y0 - y1;
    if (dx >= dy) cv_line(x0, y0 + 1, x1, y1 + 1, c);
    else cv_line(x0 + 1, y0, x1 + 1, y1, c);
}

static UI_SMALL void sc_dither(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    if (w <= 0 || h <= 0) return;
    int32_t y1 = y + h, x1 = x + w;
    for (int32_t py = y; py < y1; py++) {
        if ((uint32_t)(py + cv_oy) >= cv_h) continue;
        for (int32_t px = x + ((py ^ x) & 1); px < x1; px += 2)
            cv_pset(px, py, c);
    }
}

static UI_SMALL void sc_text_c(int32_t cx, int32_t y, const char *s, uint16_t c, uint32_t max)
{
    uint32_t n = str_len(s);
    if (n > max) n = max;
    int32_t w = n ? (int32_t)(n * 6u - 1u) : 0;
    snow_text(cx - w / 2, y, s, c, max);
}

static UI_SMALL void sc_text_r(int32_t rx, int32_t y, const char *s, uint16_t c, uint32_t max)
{
    uint32_t n = str_len(s);
    if (n > max) n = max;
    int32_t w = n ? (int32_t)(n * 6u - 1u) : 0;
    snow_text(rx - w, y, s, c, max);
}

static UI_SMALL void sc_bevel_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t fill, uint16_t edge, uint16_t corner)
{
    cv_rect(x, y, w, h, fill);
    cv_frame(x, y, w, h, edge);
    /* Crisp 8-bit L-shaped corner brackets */
    cv_rect(x, y, 5, 2, corner); cv_rect(x, y, 2, 5, corner);
    cv_rect(x + w - 5, y, 5, 2, corner); cv_rect(x + w - 2, y, 2, 5, corner);
    cv_rect(x, y + h - 2, 5, 2, corner); cv_rect(x, y + h - 5, 2, 5, corner);
    cv_rect(x + w - 5, y + h - 2, 5, 2, corner); cv_rect(x + w - 2, y + h - 5, 2, 5, corner);
}

static UI_SMALL void sc_arrow(int32_t x, int32_t y, int dir, uint16_t c)
{
    if (dir > 0) {
        cv_rect(x, y - 3, 1, 7, c); cv_rect(x + 1, y - 2, 1, 5, c);
        cv_rect(x + 2, y - 1, 1, 3, c); cv_pset(x + 3, y, c);
    } else {
        cv_rect(x + 3, y - 3, 1, 7, c); cv_rect(x + 2, y - 2, 1, 5, c);
        cv_rect(x + 1, y - 1, 1, 3, c); cv_pset(x, y, c);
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
    if (page == SN_HOME_SYNTH && is_drum(t) && knob == 2u) return 1; /* DR BEND centered at 64 */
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

static UI_SMALL void sc_fmt_knob_val(char *b, uint32_t bsz, const track_t *t, uint32_t page, uint32_t knob)
{
    if (page == SN_HOME_GEN) {
        if (sc.knob_pulse[knob] && sc.knob_delta[knob]) {
            str_cpy(b, sc.knob_delta[knob] > 0 ? "MUT>" : "<BCK", bsz);
            return;
        }
        if (is_drum(t)) {
            static const char *const tag[4] = {"K/S", "H/P", "FM1", "FM2"};
            str_cpy(b, tag[knob & 3u], bsz);
        } else {
            static const char *const tag[4] = {"PTN", "FM", "MOD", "FX"};
            str_cpy(b, (t == &trk[0] && knob == 3u) ? "LCK" : tag[knob & 3u], bsz);
        }
        return;
    }
    uint32_t id = sc_param_id(t, page, knob);
    int32_t v = stattic_base_value(t, id);
    if (id == P_PAN) {
        if (v == 0) { str_cpy(b, "C", bsz); return; }
        b[0] = v < 0 ? 'L' : 'R';
        fmt_int(b + 1, v < 0 ? -v : v);
        return;
    }
    if (id == SN_DJ_FILTER) {
        if (v == 0) { str_cpy(b, "OFF", bsz); return; }
        b[0] = v < 0 ? 'L' : 'H';
        b[1] = 'P';
        fmt_int(b + 2, v < 0 ? -v : v);
        return;
    }
    if (id == SN_WIDTH) {
        if (v == 0) { str_cpy(b, "STD", bsz); return; }
        if (v < -48) { str_cpy(b, "MNO", bsz); return; }
        b[0] = v > 0 ? '+' : '-';
        fmt_int(b + 1, v < 0 ? -v : v);
        return;
    }
    if (page == SN_HOME_SYNTH && is_drum(t) && knob == 2u) {
        int32_t d = v - 64;
        if (d == 0) { str_cpy(b, "0", bsz); return; }
        b[0] = d > 0 ? '+' : '-';
        fmt_int(b + 1, d < 0 ? -d : d);
        return;
    }
    int32_t pct = sc_knob_pct(t, page, knob);
    fmt_int(b, pct);
    uint32_t n = str_len(b);
    if (n + 1u < bsz) { b[n] = '%'; b[n + 1u] = 0; }
}

static UI_SMALL const char *sc_knob_short_name(const track_t *t, uint32_t page, uint32_t knob)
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

static UI_SMALL const char *sc_knob_title(const track_t *t, uint32_t page, uint32_t knob)
{
    knob &= 3u;
    if (page == SN_HOME_GEN) {
        if (is_drum(t)) {
            static const char *const n[4] = {"RHYTHM K/S", "RHYTHM H/P", "DRUM FM K/S", "DRUM FM H/P"};
            return n[knob];
        }
        static const char *const n[4] = {"GEN SEQ", "GEN SOUND", "GEN LFO", "GEN FX"};
        return (t == &trk[0] && knob == 3u) ? "GEN LOCKS" : n[knob];
    }
    if (page == SN_HOME_MIX) {
        static const char *const n[4] = {"VOLUME", "STEREO PAN", "DJ FILTER", "STEREO WDT"};
        return n[knob];
    }
    return track_desc(t, sc_param_id(t, page, knob))->label;
}

/* ============================================================================
 * HERO STAGE: 14+ DEDICATED PER-KNOB RETRO PIXEL ANIMATION PAGES
 * Stage rect: x = 12..227 (w = 216), y = 78..161 (h = 84)
 * ============================================================================ */
#define STG_X  12
#define STG_Y  78
#define STG_W  216
#define STG_H  83

/* --- GEN DR K1: 16-step Kick & Snare Pixel Sequencer + Mutation Ripple --- */
static UI_SMALL void sc_vis_dr_rtm_ks(const track_t *t, uint16_t acc)
{
    uint32_t now = sc_step_now(t), bar = (now >> 4) & 3u, ph = now & 15u;
    int pend = stattic_change[TRK_DRUM].armed && (stattic_change[TRK_DRUM].what & ST_CHANGE_PATTERN);
    const dstep_t *base = pend ? stattic_change[TRK_DRUM].value.pattern.drum : TDRUM->dstep;
    const dstep_t *ds = &base[bar * 16u];
    uint32_t khits = 0, shits = 0;

    snow_text(STG_X + 2, STG_Y + 6, "KD", acc, 2);
    snow_text(STG_X + 2, STG_Y + 34, "SD", SC_AMBER, 2);

    int32_t ripple = sc.knob_pulse[0] ? (sc.knob_dir[0] > 0 ? (int32_t)(16u - sc.knob_pulse[0]) : (int32_t)sc.knob_pulse[0]) : -99;

    for (uint32_t s = 0; s < 16u; s++) {
        int32_t cx = STG_X + 18 + (int32_t)s * 12;
        int play = song.playing && (s == ph);
        int rip = (ripple >= 0 && ((int32_t)s == ripple || (int32_t)s == ripple - 1));

        uint32_t klv = 0, slv = 0, srat = 0;
        for (uint32_t l = 0; l < 16u; l++) {
            if (!dstep_has(&ds[s], l)) continue;
            uint32_t lv = dstep_lvl(&ds[s], l) + 1u;
            if (ST_LANE_CATEGORY[l] == 0u) { if (lv > klv) klv = lv; }
            else if (ST_LANE_CATEGORY[l] == 1u) { if (lv > slv) slv = lv; if (dstep_rat(&ds[s], l)) srat = 1u; }
        }
        if (klv) khits++;
        if (slv) shits++;

        /* Beat column markers */
        if ((s & 3u) == 0u) cv_rect(cx + 4, STG_Y + 1, 2, 2, SC_DIM);

        /* Kick block */
        cv_frame(cx, STG_Y + 5, 10, 22, play ? T_TEXT : (rip ? SC_MINT : SC_DIM));
        if (klv) {
            int32_t bh = 5 + (int32_t)klv * 4;
            if (bh > 18) bh = 18;
            cv_rect(cx + 2, STG_Y + 25 - bh, 6, bh, play ? T_TEXT : acc);
            if (klv >= 3u) cv_rect(cx + 2, STG_Y + 25 - bh, 6, 2, T_TEXT);
        } else if (rip) {
            sc_dither(cx + 2, STG_Y + 7, 6, 18, SC_GRID);
        }

        /* Snare block */
        cv_frame(cx, STG_Y + 32, 10, 22, play ? T_TEXT : (rip ? SC_MINT : SC_DIM));
        if (slv) {
            int32_t bh = 5 + (int32_t)slv * 4;
            if (bh > 18) bh = 18;
            if (srat) {
                cv_rect(cx + 2, STG_Y + 52 - bh, 2, bh, play ? T_TEXT : SC_AMBER);
                cv_rect(cx + 6, STG_Y + 52 - bh, 2, bh, play ? T_TEXT : SC_AMBER);
            } else {
                cv_rect(cx + 2, STG_Y + 52 - bh, 6, bh, play ? T_TEXT : SC_AMBER);
            }
        } else if (rip) {
            sc_dither(cx + 2, STG_Y + 34, 6, 18, SC_GRID);
        }

        if (play) cv_rect(cx + 3, STG_Y + 57, 4, 3, T_TEXT);
    }

    /* Bottom status bar */
    char info[32];
    str_cpy(info, "BAR ", sizeof info);
    fmt_int(info + str_len(info), (int32_t)bar + 1);
    str_cpy(info + str_len(info), "/4  K:", sizeof info - str_len(info));
    fmt_int(info + str_len(info), (int32_t)khits);
    str_cpy(info + str_len(info), " S:", sizeof info - str_len(info));
    fmt_int(info + str_len(info), (int32_t)shits);
    snow_text(STG_X + 4, STG_Y + 67, info, T_MID, 22);
    if (stattic_change[TRK_DRUM].armed && (stattic_change[TRK_DRUM].what & ST_CHANGE_PATTERN))
        sc_text_r(STG_X + STG_W - 4, STG_Y + 67, "NEXT BAR", SC_MINT, 10);
    else
        sc_text_r(STG_X + STG_W - 4, STG_Y + 67, "16TH GRID", SC_DIM, 10);
}

/* --- GEN DR K2: Polyrhythm Radar Circle + Hat/Perc Step Lanes --- */
static UI_SMALL void sc_vis_dr_rtm_hp(const track_t *t, uint16_t acc)
{
    uint32_t now = sc_step_now(t), bar = (now >> 4) & 3u, ph = now & 15u;
    int pend = stattic_change[TRK_DRUM].armed && (stattic_change[TRK_DRUM].what & ST_CHANGE_PATTERN);
    const dstep_t *base = pend ? stattic_change[TRK_DRUM].value.pattern.drum : TDRUM->dstep;
    const dstep_t *ds = &base[bar * 16u];

    /* Left: Retro Euclidean/Polyrhythm Radar (cx = STG_X + 42, cy = STG_Y + 41, r = 32) */
    int32_t cx = STG_X + 44, cy = STG_Y + 41;
    for (int32_t a = 0; a < 256; a += 8) {
        cv_pset(cx + (sc_cos256(a) * 32) / 256, cy + (sc_sin256(a) * 32) / 256, SC_DIM);
        cv_pset(cx + (sc_cos256(a) * 19) / 256, cy + (sc_sin256(a) * 19) / 256, SC_GRID);
    }
    /* Radar clock sweep arm */
    int32_t sa = 192 + (int32_t)ph * 16;
    if (song.playing) cv_line(cx, cy, cx + (sc_cos256(sa) * 30) / 256, cy + (sc_sin256(sa) * 30) / 256, SC_MINT);

    /* Pulse ring on turn */
    if (sc.knob_pulse[1]) {
        int32_t rr = 6 + (int32_t)(16u - sc.knob_pulse[1]) * 2;
        if (rr <= 34) {
            for (int32_t a = 0; a < 256; a += 16)
                cv_pset(cx + (sc_cos256(a) * rr) / 256, cy + (sc_sin256(a) * rr) / 256, SC_MINT);
        }
    }

    uint32_t hhits = 0, phits = 0;
    for (uint32_t s = 0; s < 16u; s++) {
        uint32_t hlv = 0, plv = 0, hrat = 0;
        for (uint32_t l = 0; l < 16u; l++) {
            if (!dstep_has(&ds[s], l)) continue;
            uint32_t lv = dstep_lvl(&ds[s], l) + 1u;
            if (ST_LANE_CATEGORY[l] == 2u) { if (lv > hlv) hlv = lv; if (dstep_rat(&ds[s], l)) hrat = 1u; }
            else if (ST_LANE_CATEGORY[l] == 3u) { if (lv > plv) plv = lv; }
        }
        int32_t a = 192 + (int32_t)s * 16;
        int play = song.playing && (s == ph);
        if (hlv) {
            hhits++;
            int32_t px = cx + (sc_cos256(a) * 32) / 256, py = cy + (sc_sin256(a) * 32) / 256;
            sc_blk2(px - 1, py - 1, play ? T_TEXT : acc);
            if (hlv >= 3u) cv_rect(px - 2, py - 2, 4, 4, play ? T_TEXT : acc);
        }
        if (plv) {
            phits++;
            int32_t px = cx + (sc_cos256(a) * 19) / 256, py = cy + (sc_sin256(a) * 19) / 256;
            sc_blk2(px - 1, py - 1, play ? T_TEXT : SC_AMBER);
        }

        /* Right: compact 16-step HAT & PERC lanes */
        int32_t rx = STG_X + 94 + (int32_t)s * 7;
        cv_rect(rx, STG_Y + 20, 5, 16, SC_GRID);
        if (hlv) {
            int32_t h = 4 + (int32_t)hlv * 3;
            cv_rect(rx, STG_Y + 36 - h, hrat ? 2 : 5, h, play ? T_TEXT : acc);
            if (hrat) cv_rect(rx + 3, STG_Y + 36 - h, 2, h, play ? T_TEXT : SC_MINT);
        }
        cv_rect(rx, STG_Y + 48, 5, 16, SC_GRID);
        if (plv) {
            int32_t h = 4 + (int32_t)plv * 3;
            cv_rect(rx, STG_Y + 64 - h, 5, h, play ? T_TEXT : SC_AMBER);
        }
        if (play) cv_rect(rx + 1, STG_Y + 67, 3, 2, T_TEXT);
    }

    snow_text(STG_X + 94, STG_Y + 8, "HAT POLY", acc, 10);
    snow_text(STG_X + 94, STG_Y + 39, "MICRO PERC", SC_AMBER, 10);
    char b[16];
    str_cpy(b, "H:", sizeof b); fmt_int(b + str_len(b), (int32_t)hhits);
    str_cpy(b + str_len(b), " P:", sizeof b - str_len(b)); fmt_int(b + str_len(b), (int32_t)phits);
    sc_text_r(STG_X + STG_W - 4, STG_Y + 72, b, T_MID, 12);
}

/* --- GEN DR K3: Dual FM Drum Scope (Kick Pitch-Drop + Snare Metallic Noise) --- */
static UI_SMALL void sc_vis_dr_snd_ks(uint16_t acc)
{
    uint32_t kdna = stattic_drum_dna[0], sdna = stattic_drum_dna[3];
    uint32_t k_pitch = 16u + (kdna & 31u);
    uint32_t k_dec = 12u + ((kdna >> 6) & 31u);
    uint32_t s_tone = 12u + (sdna & 31u);
    uint32_t s_noise = 16u + ((sdna >> 8) & 31u);
    int flash = (sc.trig[TRK_DRUM] > 3u || sc.knob_pulse[2] > 6u);

    /* Divider */
    cv_rect(STG_X + 108, STG_Y + 4, 1, STG_H - 8, SC_DIM);
    snow_text(STG_X + 4, STG_Y + 4, "KICK FM", acc, 8);
    snow_text(STG_X + 114, STG_Y + 4, "SNARE FM", SC_AMBER, 8);

    /* Left: Kick pitch-drop sub waveform */
    int32_t midy = STG_Y + 46;
    cv_rect(STG_X + 4, midy, 98, 1, SC_GRID);
    int32_t px = STG_X + 4, py = midy;
    uint32_t ph = sc.frame * 6u;
    for (int32_t i = 0; i < 96; i += 2) {
        int32_t env = 28 - (i * 28) / (int32_t)(28u + k_dec * 2u);
        if (env < 0) env = 0;
        uint32_t freq = 22u + (k_pitch * (uint32_t)(96 - i)) / 96u;
        ph += freq;
        int32_t y = midy - (sc_sin256((int32_t)ph) * env) / 256;
        if (i > 0) sc_line2(px, py, STG_X + 4 + i, y, flash ? T_TEXT : acc);
        px = STG_X + 4 + i; py = y;
    }

    /* Right: Snare metallic burst + dither noise cloud */
    cv_rect(STG_X + 114, midy, 98, 1, SC_GRID);
    px = STG_X + 114; py = midy;
    for (int32_t i = 0; i < 96; i += 2) {
        int32_t env = 26 - (i * 26) / (int32_t)(20u + s_noise * 2u);
        if (env < 0) env = 0;
        uint32_t h = st_mix32(sdna ^ (uint32_t)i * 7919u ^ (sc.frame >> 1) * 313u);
        int32_t nz = (int32_t)(h & 511u) - 256;
        int32_t body = sc_sin256((int32_t)(i * (int32_t)(s_tone / 2u + 8u)));
        int32_t sig = (body + nz) / 2;
        int32_t y = midy - (sig * env) / 256;
        if (i > 0) cv_line(px, py, STG_X + 114 + i, y, flash ? T_TEXT : SC_AMBER);
        px = STG_X + 114 + i; py = y;
    }

    /* Bottom genome bars */
    cv_rect(STG_X + 4, STG_Y + 74, (int32_t)(20u + (kdna & 63u)), 4, acc);
    cv_rect(STG_X + 114, STG_Y + 74, (int32_t)(20u + (sdna & 63u)), 4, SC_AMBER);
}

/* --- GEN DR K4: Metallic FM Hat Comb + Micro-Perc FM Ping --- */
static UI_SMALL void sc_vis_dr_snd_hp(uint16_t acc)
{
    uint32_t hdna = stattic_drum_dna[6], pdna = stattic_drum_dna[9];
    cv_rect(STG_X + 108, STG_Y + 4, 1, STG_H - 8, SC_DIM);
    snow_text(STG_X + 4, STG_Y + 4, "FM HAT SPEC", acc, 12);
    snow_text(STG_X + 114, STG_Y + 4, "MICRO PING", SC_AMBER, 12);

    /* Left: 10 inharmonic metallic FM spectral bars */
    int hflash = sc.hat_flash > 2u || sc.knob_pulse[3] > 6u;
    for (uint32_t b = 0; b < 10u; b++) {
        uint32_t h = st_mix32(hdna ^ (b * 2654435761u) ^ ((sc.frame >> 1) * (hflash ? 97u : 1u)));
        int32_t bh = 10 + (int32_t)(h % 44u);
        if (hflash) bh = clamp(bh + 12, 10, 56);
        int32_t bx = STG_X + 6 + (int32_t)b * 10;
        for (int32_t seg = 0; seg < bh; seg += 4)
            cv_rect(bx, STG_Y + 72 - seg, 7, 3, seg > 40 ? T_TEXT : (hflash ? SC_MINT : acc));
    }

    /* Right: Micro-perc FM impulse + ringing ping */
    int32_t midy = STG_Y + 46;
    cv_rect(STG_X + 114, midy, 98, 1, SC_GRID);
    uint32_t pfreq = 14u + (pdna & 31u);
    uint32_t pdec = 16u + ((pdna >> 5) & 31u);
    int32_t px = STG_X + 114, py = midy;
    for (int32_t i = 0; i < 96; i += 2) {
        int32_t env = 28 - (i * 28) / (int32_t)(18u + pdec * 2u);
        if (env < 0) env = 0;
        int32_t mod = sc_sin256((int32_t)(i * (int32_t)(pfreq + 11u) + (int32_t)sc.frame * 5));
        int32_t car = sc_sin256((int32_t)(i * (int32_t)pfreq + (mod * env) / 96));
        int32_t y = midy - (car * env) / 256;
        if (i > 0) sc_line2(px, py, STG_X + 114 + i, y, sc.knob_pulse[3] > 6u ? T_TEXT : SC_AMBER);
        px = STG_X + 114 + i; py = y;
    }
}

/* --- GEN Melodic K1: Live Retro Pixel Piano-Roll --- */
static UI_SMALL void sc_vis_mel_seq(const track_t *t, uint16_t acc)
{
    uint32_t now = sc_step_now(t), bar = (now >> 4) & 3u, ph = now & 15u;
    uint32_t tk = (uint32_t)(t - trk);
    int pend = tk < NTRK && stattic_change[tk].armed && (stattic_change[tk].what & ST_CHANGE_PATTERN);
    const step_t *base = pend ? stattic_change[tk].value.pattern.step : t->step;
    const step_t *st = &base[bar * 16u];

    /* Find pitch window in this bar */
    int32_t lo = 127, hi = 0, hits = 0;
    for (uint32_t s = 0; s < 16u; s++) {
        if (st[s].time == ST_NOTE && st[s].n) {
            hits++;
            for (uint32_t j = 0; j < st[s].n && j < 4u; j++) {
                if (st[s].note[j] < lo) lo = st[s].note[j];
                if (st[s].note[j] > hi) hi = st[s].note[j];
            }
        }
    }
    if (lo > hi) { lo = 48; hi = 72; }
    if (hi - lo < 12) { lo -= 4; hi += 8; }

    /* Horizontal pitch grid lines */
    for (int32_t row = 0; row < 5; row++)
        cv_rect(STG_X + 4, STG_Y + 8 + row * 14, STG_W - 8, 1, SC_GRID);

    int32_t rip = sc.knob_pulse[0] ? (sc.knob_dir[0] > 0 ? (int32_t)(16u - sc.knob_pulse[0]) : (int32_t)sc.knob_pulse[0]) : -99;
    int32_t last_y = STG_Y + 36;

    for (uint32_t s = 0; s < 16u; s++) {
        int32_t sx = STG_X + 6 + (int32_t)s * 13;
        int play = song.playing && (s == ph);
        if (play) cv_rect(sx + 4, STG_Y + 2, 2, 64, SC_GRID);
        if (rip >= 0 && (int32_t)s == rip) cv_rect(sx, STG_Y + 2, 11, 64, SC_GRID);

        if (st[s].time == ST_NOTE && st[s].n) {
            for (uint32_t j = 0; j < st[s].n && j < 4u; j++) {
                int32_t ny = STG_Y + 58 - ((int32_t)st[s].note[j] - lo) * 48 / (hi - lo);
                ny = clamp(ny, STG_Y + 6, STG_Y + 60);
                uint16_t col = play ? T_TEXT : (j == 0u ? acc : SC_AMBER);
                cv_rect(sx, ny - 2, 10, 5, col);
                cv_rect(sx, ny - 2, 2, 5, T_TEXT);
                if (j == 0u) last_y = ny;
            }
        } else if (st[s].time == ST_TIE) {
            cv_rect(sx, last_y - 1, 11, 3, play ? T_TEXT : SC_DIM);
        }
        if ((s & 3u) == 0u) cv_rect(sx, STG_Y + 67, 3, 2, SC_DIM);
        if (play) cv_rect(sx, STG_Y + 66, 10, 3, T_TEXT);
    }

    char info[28];
    str_cpy(info, "BAR ", sizeof info); fmt_int(info + str_len(info), (int32_t)bar + 1);
    str_cpy(info + str_len(info), "/4  NOTES:", sizeof info - str_len(info)); fmt_int(info + str_len(info), hits);
    snow_text(STG_X + 6, STG_Y + 72, info, T_MID, 20);
    sc_text_r(STG_X + STG_W - 6, STG_Y + 72, N_SCALE[clamp(t->p[P_SCALE], 0, (int32_t)NSCALES - 1)], acc, 10);
}

/* --- GEN Melodic K2: Animated 2-Op/3-Op FM Operator Matrix + Live Wave --- */
static UI_SMALL void sc_vis_mel_snd(const track_t *t, uint16_t acc)
{
    uint32_t ratio = (uint32_t)clamp(t->p[SN_RATIO], 1, 127);
    uint32_t tone = (uint32_t)clamp(t->p[P_E0], 0, 127);
    uint32_t shape = (uint32_t)clamp(t->p[P_E1], 0, 127);
    int trig = sc.trig[song.sel] > 3u || sc.knob_pulse[1] > 6u;

    /* Left: Retro FM Operator Blocks [MOD] ==> [CAR] */
    sc_bevel_box(STG_X + 6, STG_Y + 12, 38, 24, SC_KNOB, SC_AMBER, SC_AMBER);
    sc_text_c(STG_X + 25, STG_Y + 20, "MOD", SC_AMBER, 3);

    /* Animated signal cable with travelling pixel pulses */
    cv_rect(STG_X + 44, STG_Y + 23, 18, 2, SC_DIM);
    int32_t dot = (int32_t)((sc.frame * 2u) % 16u);
    sc_blk2(STG_X + 44 + dot, STG_Y + 22, trig ? T_TEXT : SC_MINT);

    sc_bevel_box(STG_X + 62, STG_Y + 12, 38, 24, SC_KNOB, acc, acc);
    sc_text_c(STG_X + 81, STG_Y + 20, "CAR", acc, 3);

    /* Feedback loop arc when shape > 64 */
    if (shape > 64u) {
        cv_frame(STG_X + 16, STG_Y + 3, 18, 10, SC_CORAL);
        cv_rect(STG_X + 16, STG_Y + 11, 18, 2, SC_PANEL);
        sc_blk2(STG_X + 16 + (int32_t)((sc.frame * 2u) % 16u), STG_Y + 3, T_TEXT);
    }

    char rtxt[20];
    str_cpy(rtxt, "RAT ", sizeof rtxt); fmt_int(rtxt + str_len(rtxt), (int32_t)(ratio >> 4));
    str_cpy(rtxt + str_len(rtxt), ".", sizeof rtxt - str_len(rtxt)); fmt_int(rtxt + str_len(rtxt), (int32_t)((ratio & 15u) * 10u / 16u));
    snow_text(STG_X + 8, STG_Y + 46, rtxt, T_TEXT, 10);
    str_cpy(rtxt, "FM  ", sizeof rtxt); fmt_int(rtxt + str_len(rtxt), (int32_t)(tone * 100u / 127u));
    snow_text(STG_X + 8, STG_Y + 58, rtxt, T_MID, 10);
    str_cpy(rtxt, "FBK ", sizeof rtxt); fmt_int(rtxt + str_len(rtxt), (int32_t)(shape * 100u / 127u));
    snow_text(STG_X + 8, STG_Y + 70, rtxt, SC_DIM, 10);

    /* Right: Live synthesized FM wave preview */
    int32_t wx = STG_X + 108, wy = STG_Y + 42, ww = 104;
    cv_frame(wx - 2, STG_Y + 6, ww + 4, 70, SC_DIM);
    cv_rect(wx, wy, ww, 1, SC_GRID);
    int32_t px = wx, py = wy;
    int32_t rmult = (int32_t)(ratio >> 4);
    if (rmult < 1) rmult = 1;
    if (rmult > 6) rmult = 6;
    int32_t mod_amt = 6 + (int32_t)(tone * 56u / 127u);
    for (int32_t i = 0; i < ww; i += 2) {
        int32_t a = i * 4 + (int32_t)sc.frame * 5;
        int32_t m = sc_sin256(a * rmult);
        int32_t y = wy - (sc_sin256(a + (m * mod_amt) / 256) * 26) / 256;
        if (i > 0) sc_line2(px, py, wx + i, y, trig ? T_TEXT : acc);
        px = wx + i; py = y;
    }
}

/* --- GEN Melodic K3: Live Scrolling Retro LFO Oscilloscope --- */
static UI_SMALL void sc_vis_mel_lfo(const track_t *t, uint16_t acc)
{
    int32_t rate = clamp(t->p[P_LRATE], 0, 127);
    uint32_t wave = (uint32_t)clamp(t->p[P_LWAVE], 0, 5);
    int32_t d1 = t->p[P_LD_FLT], d2 = t->p[P_LD_SHP], d3 = t->p[P_LD_PIT], d4 = t->p[P_LD_AMP];
    int32_t depth = d1; const char *dst = "CUT";
    if ((d2 < 0 ? -d2 : d2) > (depth < 0 ? -depth : depth)) { depth = d2; dst = "SHP"; }
    if ((d3 < 0 ? -d3 : d3) > (depth < 0 ? -depth : depth)) { depth = d3; dst = "PIT"; }
    if ((d4 < 0 ? -d4 : d4) > (depth < 0 ? -depth : depth)) { depth = d4; dst = "AMP"; }
    if (!depth) { depth = t->p[SN_L2_DEPTH]; dst = "LFO2"; }
    int32_t amp = 10 + ((depth < 0 ? -depth : depth) * 22) / 64;
    if (amp > 30) amp = 30;

    int32_t midy = STG_Y + 40;
    cv_rect(STG_X + 6, midy, STG_W - 12, 1, SC_DIM);
    int32_t step = 2 + (rate * 6) / 127;
    int32_t scroll = (int32_t)(sc.frame * (uint32_t)(2 + rate / 24));
    int32_t px = STG_X + 6, py = midy;
    for (int32_t i = 0; i < STG_W - 12; i += 2) {
        int32_t ph = (i * step + scroll) & 255;
        int32_t v;
        if (wave == 0u) v = sc_sin256(ph);
        else if (wave == 1u) v = ph < 128 ? (ph * 4 - 256) : (768 - ph * 4);
        else if (wave == 2u) v = ph * 2 - 256;
        else if (wave == 3u) v = ph < 128 ? 220 : -220;
        else v = (int32_t)(st_mix32((uint32_t)((i * step + scroll) >> 5)) & 511u) - 256;
        int32_t y = midy - (v * amp) / 256;
        if (i > 0) sc_line2(px, py, STG_X + 6 + i, y, sc.knob_pulse[2] > 6u ? T_TEXT : acc);
        px = STG_X + 6 + i; py = y;
    }
    /* Glowing phase marker riding the wave */
    int32_t bx = STG_X + 6 + (int32_t)((sc.frame * 6u) % (uint32_t)(STG_W - 16));
    cv_rect(bx - 2, midy - 2, 5, 5, SC_MINT);

    char b[28];
    str_cpy(b, "RATE ", sizeof b); fmt_int(b + str_len(b), rate);
    str_cpy(b + str_len(b), "  DST:", sizeof b - str_len(b)); str_cpy(b + str_len(b), dst, sizeof b - str_len(b));
    snow_text(STG_X + 6, STG_Y + 72, b, T_MID, 22);
    static const char *const wn[6] = {"SINE", "TRI", "SAW", "SQR", "S&H", "RND"};
    sc_text_r(STG_X + STG_W - 6, STG_Y + 72, wn[wave % 6u], SC_AMBER, 6);
}

/* --- GEN Melodic K4: FX Chain / P-Locks Retro Visualizer --- */
static UI_SMALL void sc_vis_mel_fx(const track_t *t, uint16_t acc)
{
    if (t == &trk[0]) {
        /* BS K4 = G/LCK: show live 16-step p-lock density bars from t->lock[] */
        uint32_t now = sc_step_now(t), bar = (now >> 4) & 3u, ph = now & 15u, total = 0;
        uint8_t cnt[16] = {0};
        for (uint32_t i = 0; i < NLOCK; i++) {
            if (t->lock[i].step != LOCK_FREE) {
                total++;
                if ((t->lock[i].step >> 4) == bar) cnt[t->lock[i].step & 15u]++;
            }
        }
        snow_text(STG_X + 6, STG_Y + 4, "P-LOCK AUTOMATION", acc, 18);
        for (uint32_t s = 0; s < 16u; s++) {
            int32_t sx = STG_X + 6 + (int32_t)s * 13;
            int play = song.playing && (s == ph);
            cv_frame(sx, STG_Y + 18, 10, 44, play ? T_TEXT : SC_DIM);
            if (cnt[s]) {
                int32_t bh = clamp((int32_t)cnt[s] * 14, 12, 40);
                cv_rect(sx + 2, STG_Y + 60 - bh, 6, bh, play ? T_TEXT : SC_AMBER);
            }
        }
        char b[24]; str_cpy(b, "ACTIVE LOCKS: ", sizeof b); fmt_int(b + str_len(b), (int32_t)total);
        snow_text(STG_X + 6, STG_Y + 70, b, T_MID, 20);
        return;
    }

    /* SY / CH K4 = G/FX: 4 animated FX module gauges (DLY, REV, CHR, DST) */
    static const char *const nm[4] = {"DLY", "REV", "CHR", "DST"};
    int32_t vals[4] = {t->p[P_DLY], t->p[P_REV], t->p[P_CHOR], t->p[P_DIST]};
    uint16_t cols[4] = {acc, SC_MINT, SC_CYAN, SC_CORAL};
    for (uint32_t m = 0; m < 4u; m++) {
        int32_t bx = STG_X + 6 + (int32_t)m * 52;
        int32_t pct = clamp(vals[m] * 100 / 127, 0, 100);
        sc_bevel_box(bx, STG_Y + 6, 48, 66, SC_KNOB, pct > 0 ? cols[m] : SC_DIM, pct > 0 ? cols[m] : SC_DIM);
        sc_text_c(bx + 24, STG_Y + 11, nm[m], pct > 0 ? cols[m] : T_MID, 3);
        /* Mini animated pixel bars inside each FX module */
        int32_t barh = (pct * 34) / 100;
        for (int32_t seg = 0; seg < barh; seg += 4) {
            int32_t wig = (m == 1u) ? (int32_t)((sc.frame + (uint32_t)seg) & 3u) : 0;
            cv_rect(bx + 8 + wig, STG_Y + 56 - seg, 32 - wig * 2, 3, cols[m]);
        }
        char p[6]; fmt_int(p, pct); str_cpy(p + str_len(p), "%", sizeof p - str_len(p));
        sc_text_c(bx + 24, STG_Y + 61, p, T_TEXT, 4);
    }
}

/* --- SYNTH Melodic K1: Live FM Carrier+Modulator Tone Scope + Harmonics --- */
static UI_SMALL void sc_vis_syn_tone(const track_t *t, uint16_t acc)
{
    int32_t tone = clamp(t->p[P_E0], 0, 127);
    int32_t ratio = clamp(t->p[SN_RATIO] >> 4, 1, 6);
    int32_t midy = STG_Y + 34;
    cv_rect(STG_X + 4, midy, STG_W - 8, 1, SC_GRID);

    /* Main FM waveform morphing from pure sine -> rich folded FM */
    int32_t px = STG_X + 4, py = midy;
    int32_t mod_depth = (tone * 110) / 127;
    int32_t phase_off = (int32_t)(sc.frame * 4u + (uint32_t)(sc.knob_delta[0] * 3));
    for (int32_t i = 0; i < STG_W - 8; i += 2) {
        int32_t a = i * 3 + phase_off;
        int32_t m = sc_sin256(a * ratio);
        int32_t y = midy - (sc_sin256(a + (m * mod_depth) / 128) * 26) / 256;
        if (i > 0) sc_line2(px, py, STG_X + 4 + i, y, sc.knob_pulse[0] > 8u ? T_TEXT : acc);
        px = STG_X + 4 + i; py = y;
    }

    /* Bottom harmonic overtone bars scaling with TONE */
    for (uint32_t h = 0; h < 12u; h++) {
        int32_t hx = STG_X + 10 + (int32_t)h * 16;
        int32_t energy = (h == 0u) ? 18 : clamp((tone * 20) / (int32_t)(60u + h * 18u), 0, 18);
        if (sc.trig[song.sel] > 3u && energy > 0) energy = clamp(energy + 3, 0, 20);
        cv_rect(hx, STG_Y + 79 - energy, 10, energy, h == 0u ? T_TEXT : (h < 5u ? acc : SC_AMBER));
    }
}

/* --- SYNTH Melodic K2: Retro Pixel Lissajous / Waveshaper --- */
static UI_SMALL void sc_vis_syn_shape(const track_t *t, uint16_t acc)
{
    int32_t shape = clamp(t->p[P_E1], 0, 127);
    int32_t cx = STG_X + 64, cy = STG_Y + 42;
    cv_rect(cx - 42, cy, 84, 1, SC_GRID);
    cv_rect(cx, cy - 34, 1, 68, SC_GRID);

    /* Smooth morph: pure circle (0) -> figure-8 (64) -> serrated FM torus (127) */
    int32_t fb = shape > 64 ? (shape - 64) * 2 : 0;
    int32_t rot = (int32_t)(sc.frame * 3u);
    int32_t lx = 0, ly = 0;
    for (int32_t i = 0; i <= 48; i++) {
        int32_t a = i * 256 / 48;
        int32_t sx = sc_cos256(a + rot);
        int32_t y1 = sc_sin256(a + rot);
        int32_t y2 = sc_sin256(a * 2 + rot + (sx * fb) / 256);
        int32_t sy = (y1 * (127 - shape) + y2 * shape) / 127;
        int32_t px = cx + (sx * 36) / 256;
        int32_t py = cy + (sy * 28) / 256;
        if (i > 0) sc_line2(lx, ly, px, py, sc.knob_pulse[1] > 8u ? T_TEXT : acc);
        lx = px; ly = py;
    }

    /* Right side: Pure Sine <-> FM Feedback Meter */
    int32_t mx = STG_X + 136;
    snow_text(mx, STG_Y + 8, shape < 48 ? "PURE SINE" : (shape < 82 ? "BALANCED" : "FM FDBK"), SC_AMBER, 10);
    cv_frame(mx, STG_Y + 22, 68, 16, SC_DIM);
    int32_t fw = (shape * 64) / 127;
    cv_rect(mx + 2, STG_Y + 24, fw, 12, acc);
    cv_rect(mx + 34, STG_Y + 20, 2, 20, T_TEXT);
    snow_text(mx, STG_Y + 46, "0:SINE", SC_DIM, 8);
    snow_text(mx, STG_Y + 58, "64:MOD", SC_DIM, 8);
    snow_text(mx, STG_Y + 70, "127:FB", SC_DIM, 8);
}

/* --- SYNTH Melodic K3: Hammer / Pitch Sweep Transient Striker --- */
static UI_SMALL void sc_vis_syn_hammer(const track_t *t, uint16_t acc)
{
    int32_t val = clamp(t->p[P_E2], 0, 127);
    int32_t basey = STG_Y + 62;
    cv_rect(STG_X + 6, basey, STG_W - 12, 1, SC_DIM);

    /* Transient impact spike + damped oscillating string */
    int32_t spike = 8 + (val * 44) / 127;
    int32_t hit = sc.trig[song.sel] > 3u ? 8 : 0;
    int32_t px = STG_X + 8, py = basey;
    for (int32_t i = 0; i < STG_W - 16; i += 2) {
        int32_t env = (spike + hit) * (STG_W - 16 - i) / (STG_W - 16);
        int32_t env2 = (env * (STG_W - 16 - i)) / (STG_W - 16);
        int32_t osc = sc_sin256(i * (6 + val / 16) + (int32_t)sc.frame * 7);
        int32_t y = basey - env2 - (osc * env2) / 384;
        y = clamp(y, STG_Y + 6, STG_Y + 74);
        if (i > 0) sc_line2(px, py, STG_X + 8 + i, y, sc.knob_pulse[2] > 8u ? T_TEXT : acc);
        px = STG_X + 8 + i; py = y;
    }

    /* Animated retro pixel impact ring at the strike point */
    int32_t rad = 4 + (int32_t)((sc.env_phase < 16u ? sc.env_phase : (sc.frame & 15u)) * (uint32_t)(1 + val / 48) / 2u);
    if (rad > 22) rad = 22;
    int32_t sx = STG_X + 20, sy = basey - spike;
    if (sy < STG_Y + 16) sy = STG_Y + 16;
    for (int32_t a = 0; a < 256; a += 24)
        cv_pset(sx + (sc_cos256(a) * rad) / 256, sy + (sc_sin256(a) * rad) / 256, SC_AMBER);
    sc_blk2(sx - 1, sy - 1, T_TEXT);
    snow_text(STG_X + 6, STG_Y + 71, t == &trk[0] ? "PITCH SWEEP IMPACT" : "TRANSIENT HAMMER", T_MID, 20);
}

/* --- SYNTH Melodic K4: Retro Pixel ADSR / Decay Curve + Live Playhead --- */
static UI_SMALL void sc_vis_syn_decay(const track_t *t, uint16_t acc)
{
    int32_t dec = clamp(t->p[P_E3], 0, 127);
    int32_t atk = clamp(t->p[P_ATK], 0, 127);
    int32_t x0 = STG_X + 8, y0 = STG_Y + 70, w = STG_W - 16, h = 58;
    cv_rect(x0, y0, w, 1, SC_DIM);
    cv_rect(x0, y0 - h, 1, h, SC_DIM);

    int32_t ax = 4 + (atk * 36) / 127;
    int32_t dx = 22 + (dec * (w - ax - 24)) / 127;
    int32_t peak_x = x0 + ax, peak_y = y0 - h + 4;

    /* Attack ramp */
    sc_line2(x0, y0, peak_x, peak_y, SC_MINT);

    /* Exponential decay curve + retro dither shading */
    int32_t px = peak_x, py = peak_y;
    for (int32_t i = 2; i <= dx; i += 2) {
        int32_t rem = dx - i;
        int32_t cur_h = ((h - 4) * rem * rem) / (dx * dx ? dx * dx : 1);
        int32_t y = y0 - cur_h;
        if ((i & 3) == 0 && cur_h > 2) sc_dither(peak_x + i - 2, y + 2, 2, y0 - y - 2, SC_GRID);
        sc_line2(px, py, peak_x + i, y, sc.knob_pulse[3] > 8u ? T_TEXT : acc);
        px = peak_x + i; py = y;
    }
    if (peak_x + dx < x0 + w) cv_rect(peak_x + dx, y0 - 1, x0 + w - (peak_x + dx), 2, SC_DIM);

    /* Glowing playhead dot sliding down the curve on notes */
    if (sc.env_phase < 32u) {
        int32_t ei = (int32_t)sc.env_phase * dx / 32;
        int32_t rem = dx - ei;
        int32_t cur_h = ((h - 4) * rem * rem) / (dx * dx ? dx * dx : 1);
        cv_rect(peak_x + ei - 2, y0 - cur_h - 2, 5, 5, T_TEXT);
        cv_rect(peak_x + ei - 1, y0 - cur_h - 1, 3, 3, SC_AMBER);
    }

    char ms[16]; fmt_int(ms, 20 + (dec * dec * 18) / 127); str_cpy(ms + str_len(ms), "MS", sizeof ms - str_len(ms));
    sc_text_r(STG_X + STG_W - 6, STG_Y + 6, ms, SC_AMBER, 8);
    snow_text(STG_X + 10, STG_Y + 73, "ENV DECAY", T_MID, 12);
}

/* --- SYNTH DR K1: Master Drum Filter Curve --- */
static UI_SMALL void sc_vis_dr_filter(const track_t *t, uint16_t acc)
{
    int32_t flt = clamp(t->p[P_E1], 0, 127);
    int32_t x0 = STG_X + 8, y0 = STG_Y + 68, w = STG_W - 16, h = 52;
    int32_t cut_x = x0 + 18 + (flt * (w - 30)) / 127;
    cv_rect(x0, y0, w, 1, SC_DIM);

    /* Spectrum activity dots under the passband */
    for (int32_t bx = x0 + 4; bx < x0 + w - 4; bx += 8) {
        int32_t lvl = 6 + (int32_t)(st_mix32((uint32_t)bx ^ (sc.frame >> 1) * 131u) % 24u);
        if (sc.trig[TRK_DRUM] > 3u) lvl += 10;
        if (bx > cut_x) lvl = lvl * 12 / (12 + (bx - cut_x));
        if (lvl > 38) lvl = 38;
        cv_rect(bx, y0 - lvl, 4, lvl, bx <= cut_x ? SC_GRID : SC_KNOB);
    }

    /* Filter response line + shaded cutoff slope */
    int32_t top_y = y0 - h + 8;
    sc_line2(x0, top_y, cut_x - 10, top_y, acc);
    sc_line2(cut_x - 10, top_y, cut_x, top_y - 6, SC_AMBER);
    sc_line2(cut_x, top_y - 6, clamp(cut_x + 26, x0, x0 + w), y0, acc);
    sc_dither(clamp(cut_x + 6, x0, x0 + w), top_y, x0 + w - clamp(cut_x + 6, x0, x0 + w), y0 - top_y, SC_GRID);
    cv_rect(cut_x - 2, top_y - 8, 5, 5, T_TEXT);
    snow_text(STG_X + 8, STG_Y + 72, "LOWPASS BUS", T_MID, 14);
}

/* --- SYNTH DR K2: Soft-Knee Saturation Transfer Curve --- */
static UI_SMALL void sc_vis_dr_drive(const track_t *t, uint16_t acc)
{
    int32_t drv = clamp(t->p[P_E2], 0, 127);
    int32_t cx = STG_X + 54, cy = STG_Y + 42, sz = 32;
    cv_frame(cx - sz, cy - sz, sz * 2, sz * 2, SC_DIM);
    cv_rect(cx - sz, cy, sz * 2, 1, SC_GRID);
    cv_rect(cx, cy - sz, 1, sz * 2, SC_GRID);

    /* Transfer curve x -> soft_knee(x * gain) */
    int32_t px = cx - sz + 2, py = cy;
    int32_t gain = 128 + drv * 3;
    for (int32_t i = -30; i <= 30; i += 2) {
        int32_t v = (i * gain) >> 7;
        int32_t av = v < 0 ? -v : v;
        if (av > 18) {
            int32_t ex = av - 18;
            av = 18 + (ex * 12) / (ex + 16);
            v = v < 0 ? -av : av;
        }
        int32_t x = cx + i, y = cy - clamp(v, -30, 30);
        if (i > -30) sc_line2(px, py, x, y, drv > 80 ? SC_CORAL : (drv > 35 ? SC_AMBER : acc));
        px = x; py = y;
    }

    /* Right: Warmth / Drive meter */
    int32_t mx = STG_X + 124;
    snow_text(mx, STG_Y + 12, drv < 20 ? "CLEAN" : (drv < 75 ? "WARM KNEE" : "HOT SAT"), drv > 75 ? SC_CORAL : SC_AMBER, 10);
    for (int32_t b = 0; b < 10; b++) {
        int32_t on = drv * 10 / 127 > b;
        uint16_t col = b > 7 ? SC_CORAL : (b > 4 ? SC_AMBER : SC_MINT);
        cv_rect(mx + b * 8, STG_Y + 30, 6, 26, on ? col : SC_GRID);
    }
    snow_text(mx, STG_Y + 64, "SOFT KNEE", T_MID, 10);
}

/* --- SYNTH DR K3: Bipolar Pitch Bend Horizon --- */
static UI_SMALL void sc_vis_dr_bend(const track_t *t, uint16_t acc)
{
    int32_t d = clamp(t->p[P_E3], 0, 127) - 64;
    int32_t midy = STG_Y + 42;
    cv_rect(STG_X + 8, midy, STG_W - 16, 1, SC_DIM);

    /* Curving pitch trajectory bending up or down */
    int32_t target_y = midy - (d * 30) / 64;
    int32_t px = STG_X + 14, py = target_y;
    uint16_t col = d > 0 ? SC_MINT : (d < 0 ? SC_CORAL : acc);
    for (int32_t i = 0; i <= 184; i += 4) {
        int32_t rem = 184 - i;
        int32_t q = (rem * rem) / 184;
        int32_t y = midy - (d * 30 * q) / (64 * 184);
        if (i > 0) sc_line2(px, py, STG_X + 14 + i, y, col);
        px = STG_X + 14 + i; py = y;
    }
    cv_rect(STG_X + 12, target_y - 3, 6, 6, T_TEXT);
    snow_text(STG_X + 8, STG_Y + 6, "UP +", SC_MINT, 5);
    snow_text(STG_X + 8, STG_Y + 71, "DN -", SC_CORAL, 5);
    sc_text_r(STG_X + STG_W - 8, STG_Y + 71, d == 0 ? "CENTER" : (d > 0 ? "PITCH UP" : "PITCH DN"), col, 10);
}

/* --- SYNTH DR K4: 4 Stacked Drum Decay Envelopes (K/S/H/P) --- */
static UI_SMALL void sc_vis_dr_len(const track_t *t, uint16_t acc)
{
    int32_t len = clamp(t->p[P_E4], 0, 127);
    static const char *const nm[4] = {"KD", "SD", "HH", "PC"};
    static const uint8_t base_w[4] = {150, 96, 68, 112};
    uint16_t cols[4] = {acc, SC_AMBER, SC_CYAN, SC_MINT};
    for (uint32_t r = 0; r < 4u; r++) {
        int32_t ry = STG_Y + 6 + (int32_t)r * 19;
        snow_text(STG_X + 6, ry + 4, nm[r], cols[r], 2);
        int32_t w = 18 + ((int32_t)base_w[r] * (20 + len)) / 147;
        if (w > 180) w = 180;
        cv_rect(STG_X + 24, ry + 13, 182, 1, SC_GRID);
        sc_line2(STG_X + 24, ry + 2, STG_X + 24 + w, ry + 13, cols[r]);
        sc_dither(STG_X + 24, ry + 6, w / 2, 7, SC_GRID);
        cv_rect(STG_X + 24 + w - 1, ry + 11, 3, 4, T_TEXT);
    }
}

/* --- MIX K1: 4-Track Retro Pixel LED Mixer Console --- */
static UI_SMALL void sc_vis_mix_vol(uint32_t sel, uint16_t acc)
{
    static const char *const roles[4] = {"DR", "BS", "SY", "CH"};
    for (uint32_t col = 0; col < NTRK; col++) {
        uint32_t ch = stattic_role_track(col);
        int is_sel = (ch == sel);
        int32_t bx = STG_X + 10 + (int32_t)col * 50;
        int32_t pct = clamp((int32_t)trk[ch].p[P_LEVEL] * 100 / 127, 0, 100);
        int32_t fh = (pct * 52) / 100;
        int32_t vu = clamp((int32_t)sc.vu[ch] * 52 / 32, 0, 52);

        cv_frame(bx, STG_Y + 6, 42, 60, is_sel ? acc : SC_DIM);
        /* VU meter left column */
        for (int32_t s = 0; s < vu; s += 4) {
            uint16_t vc = s > 40 ? SC_CORAL : (s > 28 ? SC_AMBER : SC_MINT);
            cv_rect(bx + 5, STG_Y + 62 - s, 10, 3, trk[ch].p[P_MUTE] ? SC_DIM : vc);
        }
        /* Fader track + cap right column */
        cv_rect(bx + 26, STG_Y + 10, 3, 52, SC_GRID);
        cv_rect(bx + 26, STG_Y + 62 - fh, 3, fh, is_sel ? acc : T_MID);
        cv_rect(bx + 20, STG_Y + 59 - fh, 15, 6, is_sel ? T_TEXT : T_MID);

        sc_text_c(bx + 21, STG_Y + 70, roles[col], is_sel ? acc : T_MID, 2);
    }
}

/* --- MIX K2: 180-deg Retro Pixel Stereo Radar Dome --- */
static UI_SMALL void sc_vis_mix_pan(const track_t *t, uint16_t acc)
{
    int32_t pan = clamp(t->p[P_PAN], -64, 63);
    int32_t cx = STG_X + STG_W / 2, cy = STG_Y + 68;

    /* Concentric radar semicircles */
    for (int32_t r = 20; r <= 60; r += 20) {
        for (int32_t a = 128; a <= 256; a += 6)
            cv_pset(cx + (sc_cos256(a) * r) / 256, cy + (sc_sin256(a) * r) / 256, r == 60 ? SC_DIM : SC_GRID);
    }
    cv_rect(cx - 64, cy, 128, 1, SC_DIM);
    cv_rect(cx, cy - 60, 1, 60, SC_GRID);

    /* Sound source angle: -64 -> 136 (left), 0 -> 192 (center), +63 -> 248 (right) */
    int32_t ang = 192 + (pan * 56) / 64;
    int32_t ox = cx + (sc_cos256(ang) * 52) / 256;
    int32_t oy = cy + (sc_sin256(ang) * 52) / 256;

    cv_line(cx, cy, ox, oy, acc);
    /* Expanding pixel ripple on notes or turns */
    int32_t rip = 6 + (int32_t)((sc.frame * 2u) % 14u);
    for (int32_t a = 0; a < 256; a += 32)
        cv_pset(ox + (sc_cos256(a) * rip) / 256, oy + (sc_sin256(a) * rip) / 256, SC_AMBER);
    cv_rect(ox - 4, oy - 4, 9, 9, acc);
    cv_rect(ox - 2, oy - 2, 5, 5, T_TEXT);

    snow_text(STG_X + 16, STG_Y + 64, "L", pan < 0 ? acc : SC_DIM, 1);
    sc_text_c(cx, STG_Y + 2, "C", pan == 0 ? T_TEXT : SC_DIM, 1);
    sc_text_r(STG_X + STG_W - 16, STG_Y + 64, "R", pan > 0 ? acc : SC_DIM, 1);
}

/* --- MIX K3: Bipolar DJ Filter (LPF <-> FLAT <-> HPF) --- */
static UI_SMALL void sc_vis_mix_flr(const track_t *t, uint16_t acc)
{
    int32_t f = clamp(t->p[SN_DJ_FILTER], -64, 63);
    int32_t x0 = STG_X + 8, y0 = STG_Y + 66, w = STG_W - 16, top = STG_Y + 22;
    cv_rect(x0, y0, w, 1, SC_DIM);

    if (f == 0) {
        sc_line2(x0, top, x0 + w, top, SC_MINT);
        sc_text_c(STG_X + STG_W / 2, STG_Y + 42, "FLAT / BYPASS", SC_MINT, 14);
    } else if (f < 0) {
        /* Low-pass closing from right */
        int32_t cut = x0 + w - ((-f) * (w - 20)) / 64;
        sc_line2(x0, top, cut - 8, top, acc);
        sc_line2(cut - 8, top, cut, top - 6, SC_AMBER);
        sc_line2(cut, top - 6, clamp(cut + 24, x0, x0 + w), y0, acc);
        sc_dither(cut + 4, top, x0 + w - (cut + 4), y0 - top, SC_GRID);
        cv_rect(cut - 2, top - 8, 5, 5, T_TEXT);
        snow_text(STG_X + 10, STG_Y + 72, "LOWPASS CUT", acc, 12);
    } else {
        /* High-pass opening from left */
        int32_t cut = x0 + (f * (w - 20)) / 64;
        sc_dither(x0, top, cut - x0 - 4, y0 - top, SC_GRID);
        sc_line2(clamp(cut - 24, x0, x0 + w), y0, cut, top - 6, SC_AMBER);
        sc_line2(cut, top - 6, cut + 8, top, SC_CYAN);
        sc_line2(cut + 8, top, x0 + w, top, SC_CYAN);
        cv_rect(cut - 2, top - 8, 5, 5, T_TEXT);
        sc_text_r(STG_X + STG_W - 10, STG_Y + 72, "HIGHPASS CUT", SC_CYAN, 12);
    }
}

/* --- MIX K4: Retro Pixel Stereo Vectorscope / Width Goniometer --- */
static UI_SMALL void sc_vis_mix_wdt(const track_t *t, uint16_t acc)
{
    int32_t wdt = clamp(t->p[SN_WIDTH], -64, 63);
    int32_t cx = STG_X + STG_W / 2, cy = STG_Y + 40;
    int32_t rx = clamp((wdt + 64) * 66 / 127, 2, 68);
    int32_t ry = 30;

    /* Vectorscope crosshairs */
    cv_line(cx - 56, cy - 28, cx + 56, cy + 28, SC_GRID);
    cv_line(cx - 56, cy + 28, cx + 56, cy - 28, SC_GRID);
    cv_rect(cx, cy - 32, 1, 64, SC_DIM);

    /* Animated symmetric stereo vectorscope ellipse + inner harmonic phase ring */
    int32_t rot = (int32_t)(sc.frame * 4u);
    int32_t lx = cx, ly = cy, ix = cx, iy = cy;
    for (int32_t i = 0; i <= 36; i++) {
        int32_t a = i * 256 / 36;
        int32_t px = cx + (sc_cos256(a + rot) * rx) / 256;
        int32_t py = cy + (sc_sin256(a + rot) * ry) / 256;
        int32_t qx = cx + (sc_cos256(a * 3 - rot) * (rx * 2 / 3)) / 256;
        int32_t qy = cy + (sc_sin256(a * 2 + rot) * (ry * 2 / 3)) / 256;
        if (i > 0) {
            sc_line2(lx, ly, px, py, wdt < -40 ? SC_AMBER : acc);
            cv_line(ix, iy, qx, qy, SC_MINT);
        }
        lx = px; ly = py; ix = qx; iy = qy;
    }
    /* Outer stereo width brackets */
    cv_rect(cx - rx - 4, cy - 12, 2, 24, T_TEXT);
    cv_rect(cx + rx + 2, cy - 12, 2, 24, T_TEXT);

    snow_text(STG_X + 8, STG_Y + 71, wdt < -40 ? "MONO BEAM" : (wdt > 24 ? "WIDE FIELD" : "STEREO"), T_MID, 12);
    sc_text_r(STG_X + STG_W - 8, STG_Y + 71, "L / R SCOPE", SC_DIM, 12);
}

/* ============================================================================
 * HERO WINDOW WRAPPER + 4-KNOB RETRO PIXEL ROTARY DOCK
 * ============================================================================ */
static UI_SMALL void sc_draw_hero(uint32_t page, uint32_t k, const track_t *t, uint32_t ak)
{
    uint16_t acc = T_THEME;
    sc_bevel_box(8, 59, 224, 106, SC_PANEL, SC_DIM, acc);

    /* Subtle 12x12 oscilloscope grid dots inside CRT window */
    for (int32_t gy = STG_Y + 4; gy < STG_Y + STG_H; gy += 12) {
        if ((uint32_t)(gy + cv_oy) >= cv_h) continue;
        for (int32_t gx = STG_X + 4; gx < STG_X + STG_W; gx += 12)
            cv_pset(gx, gy, SC_GRID);
    }

    /* Window Title Bar: [K1] PARAMETER_NAME   VALUE  [+DELTA] */
    char ktag[3] = {'K', (char)('1' + (ak & 3u)), 0};
    cv_rect(12, 62, 18, 12, acc);
    snow_text(15, 65, ktag, T_INK, 2);
    snow_text(34, 65, sc_knob_title(t, page, ak), T_TEXT, 14);

    char vbuf[10];
    sc_fmt_knob_val(vbuf, sizeof vbuf, t, page, ak);
    int32_t d = sc.knob_delta[ak & 3u];
    if (d != 0) {
        char dbuf[8];
        if (page == SN_HOME_GEN) {
            str_cpy(dbuf, d > 0 ? ">>>" : "<<<", sizeof dbuf);
        } else {
            dbuf[0] = d > 0 ? '+' : '-';
            fmt_int(dbuf + 1, d < 0 ? -d : d);
        }
        uint16_t dcol = d > 0 ? SC_MINT : SC_CORAL;
        uint32_t dn = str_len(dbuf);
        int32_t dw = (int32_t)(dn * 6u + 5u);
        cv_rect(228 - dw, 62, dw, 12, dcol);
        snow_text(228 - dw + 3, 65, dbuf, T_INK, 6);
        sc_text_r(228 - dw - 4, 65, vbuf, acc, 7);
    } else {
        sc_text_r(226, 65, vbuf, acc, 8);
    }
    cv_rect(12, 75, 216, 1, SC_GRID);

    /* Dispatch to the dedicated animated page of the active knob */
    if (page == SN_HOME_GEN) {
        if (is_drum(t)) {
            if (ak == 0u) sc_vis_dr_rtm_ks(t, acc);
            else if (ak == 1u) sc_vis_dr_rtm_hp(t, acc);
            else if (ak == 2u) sc_vis_dr_snd_ks(acc);
            else sc_vis_dr_snd_hp(acc);
        } else {
            if (ak == 0u) sc_vis_mel_seq(t, acc);
            else if (ak == 1u) sc_vis_mel_snd(t, acc);
            else if (ak == 2u) sc_vis_mel_lfo(t, acc);
            else sc_vis_mel_fx(t, acc);
        }
    } else if (page == SN_HOME_SYNTH) {
        if (is_drum(t)) {
            if (ak == 0u) sc_vis_dr_filter(t, acc);
            else if (ak == 1u) sc_vis_dr_drive(t, acc);
            else if (ak == 2u) sc_vis_dr_bend(t, acc);
            else sc_vis_dr_len(t, acc);
        } else {
            if (ak == 0u) sc_vis_syn_tone(t, acc);
            else if (ak == 1u) sc_vis_syn_shape(t, acc);
            else if (ak == 2u) sc_vis_syn_hammer(t, acc);
            else sc_vis_syn_decay(t, acc);
        }
    } else {
        if (ak == 0u) sc_vis_mix_vol(k, acc);
        else if (ak == 1u) sc_vis_mix_pan(t, acc);
        else if (ak == 2u) sc_vis_mix_flr(t, acc);
        else sc_vis_mix_wdt(t, acc);
    }

    /* Sleek 1px retro CRT scanline sweep when switching knob pages */
    if (sc.wipe) {
        int32_t wy = STG_Y + (int32_t)(3u - sc.wipe) * 26 + 8;
        cv_rect(STG_X, wy, STG_W, 1, T_TEXT);
        sc_dither(STG_X, wy + 1, STG_W, 2, acc);
    }
}

static UI_SMALL void sc_draw_knob_dock(uint32_t page, const track_t *t, uint32_t ak)
{
    uint16_t acc = T_THEME;
    for (uint32_t i = 0; i < 4u; i++) {
        int32_t x = 8 + (int32_t)i * 57, y = 169, w = 53, h = 68;
        int32_t cx = x + 26, cy = y + 34;
        int active = (i == ak);
        int turning = (sc.knob_pulse[i] > 0u);

        /* Knob card frame */
        if (active) {
            sc_bevel_box(x, y, w, h, SC_PANEL, acc, T_TEXT);
            cv_rect(x + 2, y + 1, w - 4, 2, acc);
        } else {
            cv_rect(x, y, w, h, SC_PANEL);
            cv_frame(x, y, w, h, SC_DIM);
        }

        /* Top short label */
        sc_text_c(cx, y + 5, sc_knob_short_name(t, page, i), active ? T_TEXT : T_MID, 4);

        /* Outer pixel arc / 360-deg encoder gear */
        int32_t needle_ang;
        if (page == SN_HOME_GEN) {
            /* Infinite 360-deg mechanical pixel encoder ring */
            int32_t base_a = (int32_t)sc.gen_angle[i] * 4;
            needle_ang = base_a;
            for (int32_t seg = 0; seg < 12; seg++) {
                int32_t a = (base_a + seg * 256 / 12) & 255;
                int32_t px = cx + (sc_cos256(a) * 16) / 256;
                int32_t py = cy + (sc_sin256(a) * 16) / 256;
                uint16_t col = (seg == 0) ? T_TEXT : (turning && seg <= 2 ? acc : (active ? SC_RIM : SC_DIM));
                sc_blk2(px - 1, py - 1, col);
            }
        } else {
            int32_t pct = clamp(sc_knob_pct(t, page, i), 0, 100);
            int bip = sc_is_bipolar(t, page, i);
            needle_ang = 96 + (pct * 192) / 100;
            for (int32_t seg = 0; seg < 15; seg++) {
                int32_t spct = seg * 100 / 14;
                int32_t a = 96 + (seg * 192) / 14;
                int32_t px = cx + (sc_cos256(a) * 16) / 256;
                int32_t py = cy + (sc_sin256(a) * 16) / 256;
                int lit = bip ? ((pct >= 50) ? (spct >= 50 && spct <= pct) : (spct <= 50 && spct >= pct))
                              : (spct <= pct);
                uint16_t col = lit ? (active ? acc : T_MID) : SC_GRID;
                if (bip && seg == 7) col = T_TEXT;
                sc_blk2(px - 1, py - 1, col);
            }
        }

        /* Beveled pixel rotary knob cap (r = 10) */
        for (int32_t dy = -9; dy <= 9; dy++) {
            for (int32_t dx = -9; dx <= 9; dx++) {
                int32_t d2 = dx * dx + dy * dy;
                if (d2 > 90) continue;
                uint16_t col = SC_KNOB;
                if (d2 >= 72) col = (dx + dy < 0) ? (active ? T_TEXT : SC_RIM) : SC_DIM;
                cv_pset(cx + dx, cy + dy, col);
            }
        }

        /* Rotating pixel indicator needle inside the cap */
        int32_t nx = cx + (sc_cos256(needle_ang) * 8) / 256;
        int32_t ny = cy + (sc_sin256(needle_ang) * 8) / 256;
        sc_line2(cx, cy, nx, ny, active ? (turning ? SC_MINT : T_TEXT) : T_MID);
        sc_blk2(cx - 1, cy - 1, active ? acc : SC_DIM);

        /* Spin direction pixel arrows flashing when knob is turned */
        if (turning) {
            uint16_t acol = sc.knob_dir[i] > 0 ? SC_MINT : SC_CORAL;
            sc_arrow(sc.knob_dir[i] > 0 ? x + w - 7 : x + 3, cy, sc.knob_dir[i], acol);
        }

        /* Bottom numeric/status readout */
        char vbuf[8];
        sc_fmt_knob_val(vbuf, sizeof vbuf, t, page, i);
        sc_text_c(cx, y + 57, vbuf, active ? acc : T_MID, 5);
    }
}

static UI_SMALL void stattic_scene_draw(uint32_t page, uint32_t k, const track_t *t, uint32_t ak)
{
    if (!sc.inited) sc_init();
    sc_draw_hero(page, k, t, ak & 3u);
    sc_draw_knob_dock(page, t, ak & 3u);
}
