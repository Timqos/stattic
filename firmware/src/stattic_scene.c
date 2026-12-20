/* SPDX-License-Identifier: GPL-3.0-only
 * STATTIC PIXEL LAB: live state for the retro pixel rotary-knob dock and
 * per-knob animated parameter visualizer pages on HOME 1..3 (GEN, SYNTH, MIX).
 * Main loop only; audio thread only sets stattic_scene_notes / stattic_scene_hats
 * and updates trk[ch].peak. */
#define SC_FRAME_MS 50u                                /* 20 Hz crisp retro animation */

static struct {
    uint32_t ms, frame, rnd;
    uint32_t knob_ms[4];
    int16_t  knob_delta[4];                            /* signed gesture delta shown while turning */
    int8_t   knob_dir[4];                              /* -1 CCW, +1 CW */
    uint8_t  knob_pulse[4];                            /* 0..16 impact glow & spin arrow timer */
    uint8_t  gen_angle[4];                             /* 0..63 infinite rotary angle for GEN knobs */
    uint8_t  last_page, last_knob, last_sel;
    uint8_t  wipe;                                     /* 0..4 retro CRT scanline page-switch wipe */
    uint8_t  trig[4];                                  /* per-track note hit flash (0..8) */
    uint8_t  vu[4];                                    /* smoothed pixel VU height (0..32) */
    uint8_t  hat_flash;                                /* hat trigger shimmer (0..6) */
    uint8_t  env_phase;                                /* 0..32 envelope playhead cursor */
    uint8_t  inited;
} sc;

static uint32_t sc_rand(void)
{
    uint32_t x = sc.rnd ? sc.rnd : 0x2545f491u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return sc.rnd = x;
}

static void sc_init(void)
{
    sc.rnd = 0x9e3779b9u;
    sc.last_page = 0xFFu;
    sc.last_knob = 0xFFu;
    sc.last_sel = 0xFFu;
    sc.env_phase = 32u;
    sc.inited = 1u;
}

static void stattic_scene_knob(uint32_t page, uint32_t knob, int32_t detents)
{
    uint32_t k = knob & 3u;
    if (!sc.inited) sc_init();
    if (sc.last_page != (uint8_t)page || sc.last_knob != (uint8_t)k) {
        sc.wipe = 3u;
        sc.knob_delta[k] = 0;
    }
    sc.last_page = (uint8_t)page;
    sc.last_knob = (uint8_t)k;
    sc.last_sel = song.sel;

    if (fm1_ms - sc.knob_ms[k] > 1400u) sc.knob_delta[k] = 0;
    int32_t acc = (int32_t)sc.knob_delta[k] + detents;
    sc.knob_delta[k] = (int16_t)clamp(acc, -99, 99);
    sc.knob_dir[k] = detents >= 0 ? 1 : -1;
    sc.knob_pulse[k] = 16u;
    sc.knob_ms[k] = fm1_ms;

    /* Infinite 360-deg encoder wheel rotation for GEN page (64 steps/rev) */
    int32_t step = detents * 4;
    sc.gen_angle[k] = (uint8_t)((sc.gen_angle[k] + step) & 63);
}

/* Advance 20 Hz animation state; returns 1 when a new frame ticked */
static int stattic_scene_tick(void)
{
    if (fm1_ms - sc.ms < SC_FRAME_MS) return 0;
    sc.ms = fm1_ms;
    sc.frame++;
    if (!sc.inited) sc_init();

    if (sc.last_sel != song.sel) {
        sc.last_sel = song.sel;
        sc.wipe = 3u;
    }
    if (sc.wipe) sc.wipe--;

    uint8_t notes = stattic_scene_notes, hats = stattic_scene_hats;
    stattic_scene_notes = 0;
    stattic_scene_hats = 0;

    if (hats) sc.hat_flash = 6u;
    else if (sc.hat_flash) sc.hat_flash--;

    for (uint32_t ch = 0; ch < NTRK; ch++) {
        if (notes & (1u << ch)) {
            sc.trig[ch] = 8u;
            if (ch == song.sel) sc.env_phase = 0u;
        } else if (sc.trig[ch]) {
            sc.trig[ch]--;
        }
        uint32_t pk = (uint32_t)(trk[ch].peak < 0 ? -trk[ch].peak : trk[ch].peak);
        uint32_t target = pk >> 10;                    /* 0..31 */
        if (target > 32u) target = 32u;
        if (sc.trig[ch] >= 6u && target < 14u) target = 14u;
        if (target >= sc.vu[ch]) sc.vu[ch] = (uint8_t)target;
        else if (sc.vu[ch] >= 2u) sc.vu[ch] = (uint8_t)(sc.vu[ch] - 2u);
        else sc.vu[ch] = 0u;
    }

    if (sc.env_phase < 32u) sc.env_phase++;

    for (uint32_t k = 0; k < 4u; k++) {
        if (sc.knob_pulse[k]) sc.knob_pulse[k]--;
        if (sc.knob_delta[k] && fm1_ms - sc.knob_ms[k] > 1600u) sc.knob_delta[k] = 0;
    }
    return 1;
}
