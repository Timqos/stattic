/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner) DR: four instruments, kick, snare, hat, percussion, on the white keys as before: each
 * lane is one of them (F3 kick, G3 kick 2, A3 snare, B3 clap, C4 hat, D4 open hat, E4 pedal hat, F4 rim, G4 snare 2,
 * the toms, crash, ride, shaker, conga, cowbell the percussion). Each instrument's sound is a genome of three words
 * (stattic_drum_dna[c], [4 + c], [8 + c], stattic_drum_select.c); its lanes play it moved in pitch and length */
enum { ST_ROLE_KICK, ST_ROLE_SNARE, ST_ROLE_HAT, ST_ROLE_PERC };
static const uint8_t ST_LANE_CATEGORY[16]={0,0,1,1,2,2,2,3,1,3,3,3,3,3,3,3};
static uint32_t stattic_drum_dna[16]={0x5CFD4986u,0xCC302883u,0x12F2AB34u,0xA50A5B08u,0x57929609u,0x4A5EE027u,0xA23358BAu,0xC808FF7Au,
    0x47876E05u,0xE211F643u,0x548A5D6Fu,0x93FDFE91u,0x3B91EECDu,0xA2894000u,0x15605180u,0x9AF2AFF5u};   /* (as drawn at boot) */
static uint8_t stattic_user_catalog[4];
