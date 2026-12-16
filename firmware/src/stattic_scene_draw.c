/* SPDX-License-Identifier: GPL-3.0-only
 * (2026-12-16) HOME 1-3's world, drawn (stattic_scene.c keeps its state; the UI only): a sky darkening upward, stars,
 * the moon, far hills (a third of the walk's speed), the ground of each land, the things on it, the astronaut, the
 * guest. Every scene pixel is 4 x 4 screen pixels; the ground and the things move by screen pixels, so the walk is
 * smooth. Drawn into the HOME canvas tile (cv_oy), clipped to the view (x 16 .. 222) */
static inline void sc_blk(int32_t top,int32_t x,int32_t row,uint16_t sw)   /* x: screen pixels from the view's left */
{
    int32_t y=top+row*SC_S+cv_oy;
    for(int32_t dy=0;dy<SC_S;dy++,y++){
        if((uint32_t)y>=cv_h)continue;
        uint16_t *p=&cv_px[(uint32_t)y*cv_w+16u];
        for(int32_t dx=0;dx<SC_S;dx++){int32_t xx=x+dx;if((uint32_t)xx<(uint32_t)SC_VW)p[xx]=sw;}
    }
}
static inline void sc_dot(int32_t top,int32_t x,int32_t y,uint16_t sw)     /* one screen pixel (stars, tails) */
{
    y+=top+cv_oy;
    if((uint32_t)y<cv_h&&(uint32_t)x<(uint32_t)SC_VW)cv_px[(uint32_t)y*cv_w+16u+(uint32_t)x]=sw;
}
/* (2026-12-16, the owner: the scene looked pale on the FM-1's screen) every scene colour more saturated: pushed away
 * from its own grey (luma) by SC_SAT/16, clipped; greys and whites stay as they are. tools/gen_stattic_world.py does
 * the same to the sprites' palette, so the two agree */
#define SC_SAT 29
#define SC_LUMA(r,g,b) (((r)*77+(g)*150+(b)*29)>>8)
#define SC_VIV1(c,y) ((y)+((c)-(y))*SC_SAT/16)
#define SC_VIV(c,y) (SC_VIV1(c,y)<0?0:SC_VIV1(c,y)>255?255:SC_VIV1(c,y))
#define SC_RAW(r,g,b) ((uint16_t)((((uint32_t)(r)>>3)<<11)|(((uint32_t)(g)>>2)<<5)|((uint32_t)(b)>>3)))
#define SC_RGB(r,g,b) SC_RAW(SC_VIV((int32_t)(r),SC_LUMA((int32_t)(r),(int32_t)(g),(int32_t)(b))),SC_VIV((int32_t)(g),SC_LUMA((int32_t)(r),(int32_t)(g),(int32_t)(b))),SC_VIV((int32_t)(b),SC_LUMA((int32_t)(r),(int32_t)(g),(int32_t)(b))))
/* the remappable colours: petals (six), canopies (five: green, pink, autumn, teal, violet) */
static const uint16_t SC_PETAL[6]={SC_RGB(236,110,170),SC_RGB(250,214,92),SC_RGB(120,200,255),SC_RGB(244,244,250),SC_RGB(244,146,60),SC_RGB(186,120,240)};
static const uint16_t SC_CANOPY[5][3]={{SC_RGB(124,204,96),SC_RGB(70,156,72),SC_RGB(36,98,52)},{SC_RGB(250,150,200),SC_RGB(220,96,160),SC_RGB(150,56,120)},
    {SC_RGB(250,190,80),SC_RGB(222,130,50),SC_RGB(150,76,36)},{SC_RGB(120,230,210),SC_RGB(52,170,160),SC_RGB(28,104,110)},{SC_RGB(196,150,250),SC_RGB(140,96,220),SC_RGB(86,56,150)}};
static void sc_sprite(int32_t top,uint32_t id,int32_t x,int32_t row,uint32_t var,int bright)
{
    const st_sprite_t *s=&SC_SPRITES[id];const char *px=s->px;
    for(int32_t r=0;r<s->h;r++)for(int32_t c=0;c<s->w;c++){
        char ch=px[r*s->w+c];
        if(ch=='.')continue;
        uint16_t col=ch=='p'?SC_PETAL[var%6u]:ch=='X'?SC_CANOPY[var%5u][0]:ch=='Y'?SC_CANOPY[var%5u][1]:ch=='Z'?SC_CANOPY[var%5u][2]:SC_PAL[(uint8_t)ch&127u];
        if(bright&&ch=='p')col=SC_RGB(255,255,255);
        sc_blk(top,x+c*SC_S,row+r,swap16(col));
    }
}
/* the ground of a land: its surface (two colours), its body, specks */
static const uint16_t SC_GROUND[BI_N][5]={
    {SC_RGB(156,156,182),SC_RGB(132,134,162),SC_RGB(96,98,128),SC_RGB(70,72,100),SC_RGB(122,124,152)},   /* moon dust */
    {SC_RGB(96,180,80),SC_RGB(70,150,64),SC_RGB(120,82,56),SC_RGB(92,62,42),SC_RGB(146,102,68)},         /* grass */
    {SC_RGB(124,204,92),SC_RGB(98,182,80),SC_RGB(128,88,58),SC_RGB(98,66,44),SC_RGB(152,108,70)},          /* meadow */
    {SC_RGB(52,126,62),SC_RGB(40,104,52),SC_RGB(86,62,44),SC_RGB(64,46,34),SC_RGB(108,80,56)},             /* forest */
    {SC_RGB(198,92,182),SC_RGB(160,70,152),SC_RGB(86,56,112),SC_RGB(62,38,86),SC_RGB(104,222,238)},        /* alien garden */
};
static void stattic_scene_draw(int32_t top,int32_t bottom,uint16_t white,uint16_t accent,uint16_t grey)
{
    (void)white;(void)grey;
    int32_t H=(bottom-top)/SC_S,gy=H-8;
    if(!sc.inited)sc_init();
    /* the sky: deep blue night above, a vivid violet at the horizon */
    for(int32_t r=0;r<gy;r++){
        int32_t t=r*r;uint32_t n=(uint32_t)(gy*gy);
        uint16_t c=(uint16_t)((((4u+(uint32_t)(116*t)/n)>>3)<<11)|(((6u+(uint32_t)(30*t)/n)>>2)<<5)|((44u+(uint32_t)(120*t)/n)>>3));
        cv_rect(16,top+r*SC_S,SC_VW,SC_S,c);
    }
    {   /* stars, a slow drift; sparkles on the hats */
        int32_t drift=sc.cam/24;
        for(uint32_t k=0;k<SC_STARS;k++){
            int32_t x=((int32_t)sc.sx[k]-drift)%SC_VW;if(x<0)x+=SC_VW;
            int32_t y=1+(int32_t)sc.sy[k]*((gy-6)*SC_S)/100;
            uint16_t w=swap16(SC_RGB(255,255,255)),d=swap16(SC_RGB(150,150,190));
            if(sc.star[k]==2u){sc_dot(top,x,y,w);sc_dot(top,x-1,y,w);sc_dot(top,x+1,y,w);sc_dot(top,x,y-1,w);sc_dot(top,x,y+1,w);sc_dot(top,x-2,y,d);sc_dot(top,x+2,y,d);sc_dot(top,x,y-2,d);sc_dot(top,x,y+2,d);}
            else if(sc.star[k]==1u){sc_dot(top,x,y,w);sc_dot(top,x-1,y,d);sc_dot(top,x+1,y,d);}
            else sc_dot(top,x,y,(k%3u)?d:w);
        }
    }
    {   /* the moon: a crescent */
        int32_t mx=36,my=6;uint16_t c=swap16(SC_RGB(246,236,190)),s=swap16(SC_RGB(200,190,150));
        for(int32_t r=-4;r<=4;r++)for(int32_t q=-4;q<=4;q++){
            if(r*r+q*q>17)continue;
            int32_t dx=q+2,in=dx*dx+(r+1)*(r+1)<=11;if(in)continue;
            sc_blk(top,mx*SC_S+q*SC_S,my+r,q<-2?s:c);
        }
    }
    uint32_t t=sc.gt,n=SG_LEN[sc.guest];
    if(sc.guest==SG_PLANET){                            /* a ringed planet drifting across */
        static const uint16_t pc[4][3]={{SC_RGB(236,150,90),SC_RGB(196,104,64),SC_RGB(250,200,140)},{SC_RGB(90,190,200),SC_RGB(52,130,160),SC_RGB(170,236,240)},
            {SC_RGB(190,130,230),SC_RGB(130,80,180),SC_RGB(230,190,250)},{SC_RGB(220,200,120),SC_RGB(170,150,80),SC_RGB(250,240,180)}};
        const uint16_t *c=pc[sc.planet_var&3u];
        int32_t cx=SC_VW+30-(int32_t)(t*(uint32_t)(SC_VW+60)/n),cy=5;
        for(int32_t r=-5;r<=5;r++)for(int32_t q=-5;q<=5;q++){
            if(r*r+q*q>27)continue;
            uint16_t col=((r+7)/3)&1u?c[1]:c[0];if(q+r<-5)col=c[2];
            sc_blk(top,cx+q*SC_S,cy+r,swap16(col));
        }
        uint16_t ring=swap16(SC_RGB(240,230,210));
        for(int32_t q=-9;q<=9;q++){int32_t r=q/4;if(q>-5&&q<5&&r>=0)continue;sc_blk(top,cx+q*SC_S,cy+1+r,ring);}
    }
    if(sc.guest==SG_COMET){                             /* down to the left, its tail behind */
        int32_t x=SC_VW+20-(int32_t)(t*(uint32_t)(SC_VW+60)/n),y=(1+(int32_t)(t*9u/n))*SC_S;
        static const uint8_t tc[4][3]={{250,250,210},{250,214,92},{236,132,52},{150,70,90}};
        for(int32_t i=40;i>0;i--){int32_t k=i<6?0:i<14?1:i<26?2:3;if(k==3&&(i&1))continue;
            uint16_t c=swap16(SC_RGB(tc[k][0],tc[k][1],tc[k][2]));int32_t yy=y-i*3/10;
            sc_dot(top,x+i,yy,c);sc_dot(top,x+i,yy+1,c);if(i<14)sc_dot(top,x+i,yy-1,c);}
        sc_blk(top,x-1,y/SC_S,swap16(SC_RGB(255,255,230)));
    }
    {   /* far hills */
        uint16_t hc=swap16(SC_RGB(52,34,86)),he=swap16(SC_RGB(70,46,104));
        int32_t off=sc.cam/3;
        for(int32_t x=-(off%SC_S);x<SC_VW;x+=SC_S){
            int32_t wb=(off+x)/SC_S;uint32_t h=(uint32_t)wb*2654435761u;
            int32_t hh=2+(int32_t)((((uint32_t)wb/7u)*2246822519u>>28)%4u)+(int32_t)((h>>30)&1u);
            for(int32_t r=gy-hh;r<gy;r++)sc_blk(top,x,r,r==gy-hh?he:hc);
        }
    }
    {   /* the ground: by the land of each column; a ragged surface, its body darker down, specks */
        for(int32_t x=-(sc.cam%SC_S);x<SC_VW;x+=SC_S){
            int32_t wx=sc.cam+x,wb=wx/SC_S;uint32_t bi=sc_biome_at(wx),h=(uint32_t)wb*2654435761u;
            const uint16_t *g=SC_GROUND[bi];
            for(int32_t r=gy;r<H;r++){
                uint32_t hr=(h^(uint32_t)r*0x9e3779b9u)*2246822519u;uint16_t c;
                if(r==gy)c=(hr>>29)<3u?g[1]:g[0];
                else if(r==gy+1)c=(hr>>29)<3u?g[0]:g[2];
                else c=((hr>>27)%11u)==0u?g[4]:((hr>>26)%9u)==0u?g[3]:g[2];
                if(r>gy+6&&c==g[2])c=g[3];
                sc_blk(top,x,r,swap16(c));
            }
        }
    }
    int32_t house_x=-1000;
    for(uint32_t i=0;i<sc.nobj;i++){                    /* the things on it */
        const sc_obj_t *o=&sc.obj[i];const st_sprite_t *s=&SC_SPRITES[o->type];
        int32_t x=o->wx-sc.cam;
        if(x>SC_VW||x+s->w*SC_S<0)continue;
        if(o->type==SC_HOUSE)house_x=x;
        sc_sprite(top,o->type,x,gy-s->h+1,o->var,sc.notes&&(o->type==SC_FLOWER_A||o->type==SC_FLOWER_B));
    }
    if(house_x>-1000){                                  /* the antenna sending: arcs up from its dish */
        int32_t ax=house_x+11*SC_S+1,ay=(gy-SC_SPRITES[SC_HOUSE].h+1)*SC_S;
        uint32_t ph=sc.signal?(uint32_t)(18u-sc.signal)/2u:(sc.frame/5u)%6u;
        uint16_t c=swap16(sc.signal?accent:SC_RGB(150,140,200));
        for(uint32_t a=0;a<3u;a++){
            int32_t rad=6+(int32_t)((ph+a*3u)%9u)*4;
            if(!sc.signal&&a)continue;
            for(int32_t q=-rad;q<=rad;q+=2){int32_t yy=rad-(q*q)/(rad?rad:1);sc_dot(top,ax+q,ay-3-yy,c);sc_dot(top,ax+q+1,ay-3-yy,c);}
        }
    }
    if(sc.guest==SG_UFO){                               /* in from the right, its beam to the ground, up and away */
        int32_t x,row=1+(int32_t)((sc.frame>>2)&1u);
        if(t<24u)x=SC_VW+10-(int32_t)(t*(uint32_t)(SC_VW+10-118)/24u);
        else if(t<52u){
            x=118;
            uint16_t b1=swap16(SC_RGB(170,250,200)),b2=swap16(SC_RGB(110,200,170));
            for(int32_t r=row+7;r<gy;r++){int32_t w=2+(r-row-7)/2;
                for(int32_t q=-w;q<=w;q++)if(((q+r+(int32_t)sc.frame)&1)==0){sc_dot(top,x+7*SC_S+q*2,r*SC_S+1,(q+r)&2?b1:b2);sc_dot(top,x+7*SC_S+q*2,r*SC_S+3,(q+r)&2?b2:b1);}}
        }else{x=118-(int32_t)((t-52u)*150u/(n-52u));row-=(int32_t)((t-52u)*7u/(n-52u));}
        sc_sprite(top,SC_UFO,x,row,0,0);
        if((sc.frame&2u))sc_blk(top,x+6*SC_S,row+4,swap16(SC_RGB(255,255,255)));
    }
    {   /* the astronaut: walking (four steps), standing when stopped */
        static const uint8_t cyc[4]={SC_ASTRO_A,SC_ASTRO_B,SC_ASTRO_C,SC_ASTRO_B};
        uint32_t f=song.playing?cyc[(sc.frame>>1)&3u]:SC_ASTRO_B;int32_t bob=song.playing&&((sc.frame>>1)&1u)?-1:0;
        const st_sprite_t *s=&SC_SPRITES[f];
        sc_sprite(top,f,SC_ASTRO_X,gy-s->h+1+bob,0,0);
        if(sc.notes&&song.playing)sc_blk(top,SC_ASTRO_X+9*SC_S,5+bob,swap16(SC_RGB(255,255,255)));   /* (the visor glints on the notes) */
    }
}
