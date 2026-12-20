/* SPDX-License-Identifier: GPL-3.0-only */
/* The site's HOME screenshots (web/stattic/img/), drawn by the firmware's own UI code on the host:
 *   cc -O2 -w -fwrapv -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o build/host/stattic_site_shots tests/stattic_site_shots.c -lm
 *   build/host/stattic_site_shots build/host/shots
 * HOME 1..3 show the big retro pixel rotary-knob & per-knob CRT visualizer pages; HOME 4..7 as they stand. */
#define FELUCCA_STATTIC 1
#define UI_PAGES_HARNESS_ONLY
#include "ui_pages_test.c"

static void boot(void)
{
    memset(&ui,0,sizeof ui);memset(trk,0,sizeof trk);memset(&song,0,sizeof song);
    memset(encs,0,sizeof encs);memset(enc_late,0,sizeof enc_late);
    panel=PANEL_DEFAULT;layers_init();settings.palette=0;palette_set(settings.palette);
    host_tracks_init();
    for(uint32_t i=0;i<NPART;i++){
        track_defaults(&trk[i]);set_engine_of(&trk[i],TRK_DEF[i][0]);apply_preset_to(&trk[i],0);trk[i].engine=trk[i].eng_req;
    }
    track_defaults(TDRUM);TDRUM->p[P_E0]=DRUM_STATTIC;
    TDRUM->p[P_E1]=104;TDRUM->p[P_E2]=28;TDRUM->p[P_E3]=72;TDRUM->p[P_E4]=68;
    stattic_macro[TRK_DRUM]=0;song.sel=TRK_DRUM;stattic_runtime_init();
    /* Populate real musical patterns on all 4 channels so screenshots show live grooves */
    for(uint32_t k=0;k<NTRK;k++){
        (void)stattic_prepare(k,0);
        if(k==TRK_DRUM)memcpy(TDRUM->dstep,stattic_change[k].value.pattern.drum,sizeof TDRUM->dstep);
        else memcpy(trk[k].step,stattic_change[k].value.pattern.step,sizeof trk[k].step);
        memcpy(trk[k].lock,stattic_change[k].value.pattern.lock,sizeof trk[k].lock);
        stattic_change[k].armed=0;
    }
    go_home();ui.force=1;
    fm1_in.notes=fm1_in.buttons=notes_seen=edges_btn=0;frames(2);
}

static void shoot(const char *name,uint8_t sel,uint8_t page,uint32_t knob,int32_t detents)
{
    song.sel=sel;stattic_home_page=page;ui.force=1;frames(4);
    encs[panel.enc[EN_K1+knob]]=detents;frame();
    stattic_scene_notes=(uint8_t)(1u<<sel);stattic_scene_hats=2;
    frames(12);ui.force=1;frame();ppm(name);
}

int main(int argc,char **argv)
{
    outdir=argc>1?argv[1]:"build/host";boot();
    tap(B_PLAY);frames(24);assert(song.playing);
    trk[TRK_DRUM].seq_idx=5;trk[0].seq_idx=5;trk[1].seq_idx=5;trk[2].seq_idx=5;
    trk[0].peak=19000;trk[1].peak=23000;trk[2].peak=16000;trk[TRK_DRUM].peak=25000;
    /* HOME 1..3: Big Pixel Knob Lab screenshots */
    shoot("home1-gen-dr",TRK_DRUM,SN_HOME_GEN,1,2);      /* HOME 1 GEN on DR: K2 Polyrhythm Radar */
    shoot("home1-gen-sy",1,SN_HOME_GEN,1,1);             /* HOME 1 GEN on SY: K2 FM Engine Scope */
    shoot("home1-bs-plocks",0,SN_HOME_GEN,3,1);          /* HOME 1 GEN on BS: K4 16-step BS P-LOCKS */
    shoot("home1-sy-lfo",1,SN_HOME_GEN,2,1);             /* HOME 1 GEN on SY: K3 Bold MOD LFO */
    shoot("home1-sy-fx",1,SN_HOME_GEN,3,1);              /* HOME 1 GEN on SY: K4 80% FX RACK */
    trk[1].p[P_E0]=76;trk[1].p[P_E1]=92;trk[1].p[P_E2]=84;trk[1].p[P_E3]=68;
    shoot("home2-syn-knob",1,SN_HOME_SYNTH,1,8);         /* HOME 2 SYN on SY: K2 Giant Knob + Lissajous SHAPE */
    trk[1].p[P_LEVEL]=96;trk[1].p[P_PAN]=28;trk[1].p[SN_DJ_FILTER]=-24;trk[1].p[SN_WIDTH]=36;
    shoot("home3-mix-knob",1,SN_HOME_MIX,2,-10);         /* HOME 3 MIX on SY: K3 Giant Knob + DJ Filter */
    /* HOME 4..7 */
    song.sel=TRK_DRUM;
    for(uint32_t page=3;page<SN_HOME_COUNT;page++){
        static const char *const N[]={"home4-pattern","home5-mixer","home6-projects","home7-key"};
        stattic_home_page=(uint8_t)page;ui.force=1;frames(8);ppm(N[page-3]);
    }
    printf("site shots: %s\n",outdir);
    return 0;
}
