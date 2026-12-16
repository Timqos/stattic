/* SPDX-License-Identifier: GPL-3.0-only */
/* The site's HOME screenshots (web/stattic/img/), drawn by the firmware's own UI code on the host:
 *   cc -O2 -w -Ibuild/gen -Ifirmware/src -Ifirmware/hal -o build/host/stattic_site_shots tests/stattic_site_shots.c -lm
 *   build/host/stattic_site_shots build/host/shots && python3 tools/site_shots.py build/host/shots web/stattic/img
 * HOME 1-3 while playing, each with a guest a knob called; HOME 4-7 as they stand. */
#define FELUCCA_STATTIC 1
#define UI_PAGES_HARNESS_ONLY
#include "ui_pages_test.c"
#ifndef CF
#define CF 18
#endif

static void boot(void)
{
    memset(&ui,0,sizeof ui);memset(trk,0,sizeof trk);memset(&song,0,sizeof song);
    memset(encs,0,sizeof encs);memset(enc_late,0,sizeof enc_late);
    panel=PANEL_DEFAULT;layers_init();settings.palette=1;palette_set(settings.palette);
    host_tracks_init();
    for(uint32_t i=0;i<NPART;i++){
        track_defaults(&trk[i]);set_engine_of(&trk[i],TRK_DEF[i][0]);apply_preset_to(&trk[i],0);trk[i].engine=trk[i].eng_req;
    }
    track_defaults(TDRUM);TDRUM->p[P_E0]=DRUM_STATTIC;
    TDRUM->p[P_E1]=127;TDRUM->p[P_E2]=0;TDRUM->p[P_E3]=TDRUM->p[P_E4]=64;
    stattic_macro[TRK_DRUM]=0;song.sel=TRK_DRUM;stattic_runtime_init();go_home();ui.force=1;
    fm1_in.notes=fm1_in.buttons=notes_seen=edges_btn=0;frames(2);
}
static void turn(uint32_t en,int32_t d){encs[panel.enc[en]]=d;frame();}
/* a channel, a HOME page, a knob turned (its guest called), then the scene run on until the guest is well in */
static void shot(const char *name,uint8_t sel,uint8_t page,uint32_t en,uint32_t scene_frames)
{
    song.sel=sel;stattic_home_page=page;ui.force=1;frames(30);
    turn(en,1);frames(2);turn(en,1);
    frames(scene_frames*100u/16u);
    ui.force=1;frames(1);ppm(name);
    frames(900);                                         /* the guest gone before the next */
}
int main(int argc,char **argv)
{
    outdir=argc>1?argv[1]:"build/host";boot();
    tap(B_PLAY);frames(240);assert(song.playing);
    shot("home1-ufo",1,0,EN_K2,30);                       /* HOME 1 GEN on SY: K2 a UFO, its beam */
    shot("home2-comet",2,1,EN_K1,CF);                     /* HOME 2 PRM on CH: K1 a comet */
    shot("home3-planet",0,2,EN_K4,60);                    /* HOME 3 MIXER on BS: K4 a planet, a house */
    shot("home1-astro",TRK_DRUM,0,EN_K3,40);                     /* HOME 1 GEN on DR: K3 a new land */
    song.sel=TRK_DRUM;
    for(uint32_t page=3;page<SN_HOME_COUNT;page++){
        static const char *const N[]={"home4-pattern","home5-mixer","home6-projects","home7-key"};
        stattic_home_page=(uint8_t)page;ui.force=1;frames(8);ppm(N[page-3]);
    }
    printf("site shots: %s\n",outdir);
    return 0;
}
