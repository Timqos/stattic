/* SPDX-License-Identifier: GPL-3.0-only
 * (2026-12-16 13:59, the owner: "the little man and his planet are too small to see: a big picture over the whole
 * area, an astronaut walking across a planet to the right, the ground from edge to edge as in a 2D game, the land
 * changing as he goes: grass, flowers, plants, trees, a house with an antenna passing; stars in the sky, a comet, a
 * UFO, the antenna's signal, planets passing; the knobs 1-4 of the GEN page make something happen, one thing played
 * to its end before the next, slowly, smoothly") HOME 1-3's world, its state (drawn by stattic_scene_draw.c).
 *   the walk      while playing the camera moves two screen pixels a frame (10 frames a second), the astronaut's
 *                 legs in a four-frame step; stopped, he stands and the world waits
 *   the land      five lands (moon dust, grass, a meadow, a forest, an alien garden): the things on the ground are
 *                 made as they come in from the right, by the land there; a new land starts beyond the right edge
 *                 and comes in as he walks (K3, or now and then by itself); a house now and then (K4 asks one)
 *   the sky       stars (sparkling on the hats), the moon; guests: K1 a comet, K2 a UFO (in, its beam, away), K3 a new
 *                 land, K4 a planet drifting across, the house's antenna sending. One guest at a time plays to its
 *                 end; turns meanwhile wait in a queue of two (a guest playing or waiting is not asked again)
 * Main loop only; nothing on the audio path but two bytes the note paths set (stattic_scene_notes, _hats). */
#include "stattic_scene.h"
#define SC_FRAME_MS 100u
#define SC_S 4                                         /* a scene pixel: 4 x 4 on the screen (a close view) */
#define SC_VW 207                                      /* the view, in screen pixels (x 16 .. 222) */
#define SC_ASTRO_X 34                                  /* where he walks, screen pixels from the view's left */
#define SC_NOBJ 16u
#define SC_STARS 30u
enum { SG_NONE, SG_COMET, SG_UFO, SG_LAND, SG_PLANET, SG_N };
static const uint8_t SG_LEN[SG_N]={0,32,76,64,130};    /* frames each guest plays (3.2 s, 7.6 s, 6.4 s, 13 s) */
enum { BI_MOON, BI_GRASS, BI_MEADOW, BI_FOREST, BI_ALIEN, BI_N };
typedef struct { int32_t wx; uint8_t type, var; } sc_obj_t;
static struct {
    uint32_t ms,frame,rnd,walked;
    uint8_t guest,queue[2],nq,pause,gt,inited,signal,house_due,notes,planet_var;
    int32_t cam,next,edge,since_house;                 /* world x: screen pixels walked */
    uint8_t biome,nbiome;                              /* the land, and from world x edge on, the next */
    sc_obj_t obj[SC_NOBJ];uint8_t nobj;
    uint8_t sx[SC_STARS],sy[SC_STARS],star[SC_STARS],stimer[SC_STARS];
} sc;
static uint32_t sc_rand(void){uint32_t x=sc.rnd?sc.rnd:0x2545f491u;x^=x<<13;x^=x>>17;x^=x<<5;return sc.rnd=x;}
static uint32_t sc_int(uint32_t lo,uint32_t hi){return lo+sc_rand()%(hi-lo+1u);}
static uint32_t sc_biome_at(int32_t wx){return wx>=sc.edge?sc.nbiome:sc.biome;}
static void stattic_scene_knob(uint32_t knob)
{
    static const uint8_t G[4]={SG_COMET,SG_UFO,SG_LAND,SG_PLANET};
    uint8_t g=G[knob&3u];
    sc.signal=18;                                       /* (every turn: the antenna sends, if a house is there) */
    if(g==SG_PLANET)sc.house_due=1;                     /* (K4: a house comes, its antenna sending) */
    if(sc.guest==g)return;
    for(uint32_t i=0;i<sc.nq;i++)if(sc.queue[i]==g)return;
    if(sc.nq<2u)sc.queue[sc.nq++]=g;else sc.queue[1]=g;
}
/* one thing of the land at world x: its kind by the land there */
static void sc_spawn(void)
{
    uint32_t bi=sc_biome_at(sc.next),r=sc_int(0,99),type,var=sc_int(0,5),gap;
    if(sc.nobj>=SC_NOBJ)return;
    if((sc.house_due||(sc.since_house>900&&bi!=BI_MOON&&r<6u))&&sc.next>sc.cam+SC_VW){
        type=SC_HOUSE;sc.house_due=0;sc.since_house=0;gap=sc_int(80,110);
    }else switch(bi){
    case BI_MOON:  type=r<45u?SC_ROCK_A:r<85u?SC_ROCK_B:SC_CRYSTAL;gap=sc_int(18,46);break;
    case BI_GRASS: type=r<50u?SC_GRASS_A:r<75u?SC_GRASS_B:r<88u?SC_BUSH:r<95u?SC_FLOWER_B:SC_ROCK_A;gap=sc_int(10,30);break;
    case BI_MEADOW:type=r<45u?SC_FLOWER_A:r<70u?SC_FLOWER_B:r<88u?SC_GRASS_B:SC_BUSH;gap=sc_int(8,22);break;
    case BI_FOREST:type=r<38u?SC_TREE_ROUND:r<68u?SC_TREE_TALL:r<85u?SC_BUSH:SC_GRASS_A;
        gap=type==SC_TREE_ROUND||type==SC_TREE_TALL?sc_int(26,52):sc_int(10,24);
        if(var>=4u)var=0;break;                         /* (green mostly, autumn, a pink one) */
    default:       type=r<35u?SC_MUSHROOM_TREE:r<60u?SC_PLANT_BULB:r<80u?SC_CRYSTAL:SC_FLOWER_A;
        gap=type==SC_MUSHROOM_TREE?sc_int(30,56):sc_int(12,28);var=(uint8_t)(1u+var%5u);break;
    }
    sc.obj[sc.nobj++]=(sc_obj_t){sc.next,(uint8_t)type,(uint8_t)var};
    sc.next+=(int32_t)(SC_SPRITES[type].w*SC_S+gap);
}
static void sc_world(void)                              /* things gone left out, new ones in from the right */
{
    uint32_t k=0;
    for(uint32_t i=0;i<sc.nobj;i++)if(sc.obj[i].wx+SC_SPRITES[sc.obj[i].type].w*SC_S>=sc.cam)sc.obj[k++]=sc.obj[i];
    sc.nobj=(uint8_t)k;
    while(sc.next<sc.cam+SC_VW+40&&sc.nobj<SC_NOBJ)sc_spawn();
    if(sc.biome!=sc.nbiome&&sc.edge<sc.cam){sc.biome=sc.nbiome;sc.walked=0;}
}
static void sc_new_land(void)
{
    uint32_t b;do b=sc_int(0,BI_N-1u);while(b==sc.nbiome);
    sc.nbiome=(uint8_t)b;sc.edge=sc.next>sc.cam+SC_VW?sc.next:sc.cam+SC_VW+4;sc.next=sc.edge;
}
static void sc_init(void)
{
    sc.rnd=0x9e3779b9u;
    for(uint32_t k=0;k<SC_STARS;k++){sc.sx[k]=(uint8_t)sc_int(0,SC_VW-1);sc.sy[k]=(uint8_t)sc_int(0,99);}
    sc.biome=sc.nbiome=BI_MEADOW;sc.edge=0x7fffffff;sc.cam=0;sc.next=-40;sc.since_house=600;
    sc_world();sc.inited=1;
}
/* one frame when it is due; 1 when the scene changed */
static int stattic_scene_tick(void)
{
    if(fm1_ms-sc.ms<SC_FRAME_MS)return 0;
    sc.ms=fm1_ms;sc.frame++;
    if(!sc.inited)sc_init();
    uint8_t notes=stattic_scene_notes,hats=stattic_scene_hats;
    stattic_scene_notes=0;stattic_scene_hats=0;
    sc.notes=notes?3u:sc.notes?(uint8_t)(sc.notes-1u):0u;
    for(uint32_t k=0;k<SC_STARS;k++)if(sc.stimer[k]&&!--sc.stimer[k])sc.star[k]=0;
    if(sc.signal)sc.signal--;
    for(uint32_t i=0;i<hats&&i<2u;i++){uint32_t k=sc_rand()%SC_STARS;sc.star[k]=2;sc.stimer[k]=3;}
    if(!(sc.frame&3u)){uint32_t k=sc_rand()%SC_STARS;if(!sc.star[k]){sc.star[k]=1;sc.stimer[k]=5;}}
    if(song.playing){
        sc.cam+=2;sc.since_house+=2;sc.walked++;
        if(sc.walked>480u&&sc.biome==sc.nbiome&&!sc.guest&&!sc.nq)stattic_scene_knob(2);   /* (a new land by itself, ~48 s) */
    }
    sc_world();
    if(sc.guest){if(++sc.gt>=SG_LEN[sc.guest]){sc.guest=SG_NONE;sc.gt=0;sc.pause=6;}}
    else if(sc.pause)sc.pause--;
    else if(sc.nq){
        sc.guest=sc.queue[0];sc.queue[0]=sc.queue[1];sc.nq--;sc.gt=0;
        if(sc.guest==SG_LAND)sc_new_land();
        if(sc.guest==SG_PLANET)sc.planet_var=(uint8_t)sc_int(0,3);
    }
    else if(song.playing&&sc_rand()%700u==0u)stattic_scene_knob(0);   /* (now and then a comet of its own) */
    return 1;
}
