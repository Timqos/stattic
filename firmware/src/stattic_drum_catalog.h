/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner: a drum channel after Fractal Bits) DR's 16 sounds sit on the first 16 keys, F3 .. G#4,
 * white and black (drums.c lane_of_key; the keys above repeat them an octave down). The white keys play the main
 * sounds: F3 the kick, G3 and A3 the snares, B3 C4 D4 the hats (one instrument: they choke each other), E4 F4 G4
 * percussion; the black keys more percussion, F#3 a low one (now and then the second kick). Each sound is a 32-bit
 * genome (stattic_drum_select.c), drawn, mutated a little by HOME 2 K3 (the white keys) and K4 (the black ones) */
enum { ST_ROLE_KICK, ST_ROLE_SNARE, ST_ROLE_HAT, ST_ROLE_PERC };
static const uint8_t ST_LANE_CATEGORY[16]={0,3,1,3,1,3,2,2,3,2,3,3,3,3,3,3};   /* (the lanes' roles) */
#define ST_WHITE_LANES 0x5AD5u                     /* lanes 0 2 4 6 7 9 11 12 14 */
#define ST_BLACK_LANES 0xA52Au                     /* lanes 1 3 5 8 10 13 15 */
static uint32_t stattic_drum_dna[16]={0x0A0F4321u,0x2B1C5E07u,0x11223344u,0x6A5B3C2Du,0x0F1E2D3Cu,0x7C2A9E15u,
    0x13579BDFu,0x2468ACE0u,0x5D3B1F97u,0x0BADF00Du,0x3C6E9A1Bu,0x48D15A2Fu,0x1F2E3D4Cu,0x6B7A8C9Du,0x2C4D6E8Fu,0x59E3A7C1u};
static uint8_t stattic_user_catalog[4];
