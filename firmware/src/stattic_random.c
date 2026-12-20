/* SPDX-License-Identifier: GPL-3.0-only
 * Model:Cycles / epow6oow FM Sound & FX Designers for STATTIC.
 * Pure harmonic FM synthesis across BS, SY, CH with clean gain staging,
 * zero forced bitcrush/clipping, and spacious stereo delay/reverb/chorus.
 * Runs in the main loop; only the bounded commit holds the audio guard. */
static int8_t stattic_k2_style=-1;
static void snow_family_mask(uint32_t family,uint32_t *mask)
{
    memset(mask,0,((P_COUNT+31u)/32u)*sizeof *mask);
    for(uint32_t i=0;i<NPAGES;i++)if(PAGES[i].fam==family)
        for(uint32_t c=0;c<4u;c++){
            uint32_t id=PAGES[i].id[c];if(id<P_COUNT)mask[id/32u]|=1u<<(id%32u);
        }
    if(family==FAM_EDIT){
        for(uint32_t id=SN_ALG;id<=SN_KEYTRACK;id++)mask[id/32u]|=1u<<(id%32u);
        for(uint32_t id=P_ATK;id<=P_REL;id++)mask[id/32u]|=1u<<(id%32u);
        static const uint8_t extra[]={P_GLIDE,P_GLMODE,P_PRIO,P_ALLOC,P_DETUNE,P_SPRD,P_VOICE};
        for(uint32_t i=0;i<NELEM(extra);i++)mask[extra[i]/32u]|=1u<<(extra[i]%32u);
    }
    if(family==FAM_LFO){
        for(uint32_t id=P_LD_PIT;id<=P_LD_AMP;id++)mask[id/32u]|=1u<<(id%32u);
        for(uint32_t id=P_ED_FLT;id<=P_ED_SHP;id++)mask[id/32u]|=1u<<(id%32u);
        for(uint32_t id=P_M1SRC;id<=P_M4AMT;id++)mask[id/32u]|=1u<<(id%32u);
    }
    mask[P_MUTE/32u]&=~(1u<<(P_MUTE%32u));
    mask[P_LEVEL/32u]&=~(1u<<(P_LEVEL%32u));
}
static void snow_edit_mask(uint32_t *mask){snow_family_mask(FAM_EDIT,mask);}
static uint32_t snow_sound_state[7];
static uint32_t ss_rand(uint32_t *s){uint32_t x=*s;x^=x<<13;x^=x>>17;x^=x<<5;return *s=x;}
static int16_t ss_range(uint32_t *s,int32_t lo,int32_t hi){return (int16_t)(lo+(int32_t)(ss_rand(s)%(uint32_t)(hi-lo+1)));}
static int ss_chance(uint32_t *s,uint32_t pct){return ss_rand(s)%100u<pct;}
static int16_t ss_harmonic(uint32_t *s){return (int16_t)(16*ss_range(s,1,4));}

/* Clean, spacious Model:Cycles base FX setup — zero harsh bitcrush, zero clipping */
static void snow_design_fx(uint32_t channel,uint32_t *r,int16_t *p)
{
    int space=channel>=5u;
    p[P_DLY]=ss_range(r,space?18:0,space?48:10);
    p[P_REV]=ss_range(r,space?28:0,space?56:16);
    p[P_CHOR]=ss_range(r,0,space?28:8);
    p[SN_DTIME]=ss_range(r,16,46);
    p[SN_DSYNC]=ss_chance(r,75)?ss_range(r,5,8):0;
    p[SN_DFB]=ss_range(r,20,48);
    p[SN_DCOLOR]=ss_range(r,60,104);
    p[SN_DWIDTH]=ss_range(r,64,116);
    p[SN_RTYPE]=ss_range(r,1,2);
    p[SN_RSIZE]=ss_range(r,56,94);
    p[SN_RDAMP]=ss_range(r,36,76);
    p[SN_RPRE]=ss_range(r,4,22);
    p[SN_CRATE]=ss_range(r,16,46);
    p[SN_CDEPTH]=ss_range(r,14,38);
    p[SN_CFB]=ss_range(r,0,10);
    p[SN_FX_BYPASS]=0;
    p[P_DIST]=0;p[P_DTYPE]=0;p[P_DTONE]=0;
    p[SN_TMIX]=0;p[SN_TDRIVE]=12;p[SN_TTONE]=96;p[SN_TWOW]=4;p[SN_TFLUT]=2;
    p[SN_BMIX]=0;p[SN_BBITS]=16;p[SN_BRATE]=1;p[SN_BTONE]=127;
    p[P_ITYPE]=0;p[P_IMIX]=0;p[P_IA]=32;p[P_IB]=64;p[P_IC]=64;
}

/* SY: 24 rich Cycles / Warp / Vapor / Lo-Fi / 8-Bit / Syndrum / Ambient FM archetypes (ZERO harsh cutting saws!) */
static const char *const ST_SY_NAMES[12]={"CYCLES PLK","GLASS BELL","DARK FM","SHIMMER","WARM EP","LIQUID DRP",
    "SINE LEAD","MICRO TICK","HAZY LEAD","DEEP ORGAN","RUBBER FM","DREAM SWL"};
static void snow_design_sy_cycles(uint32_t *r,int16_t *p)
{
    static const uint8_t bell_r[]={48,64,80,96};
    static const uint8_t harm_r[]={16,16,32,32,48};
    uint32_t fam=(uint32_t)ss_range(r,0,23);
    p[SN_ALG]=0;p[SN_WAVE1]=0;p[SN_WAVE2]=0;p[SN_WAVE3]=0;p[SN_FB_ROUTE]=0;p[SN_FILTER]=0;p[SN_RESO]=0;
    p[SN_SUB]=0;p[SN_MIX]=0;p[SN_PW]=64;p[SN_KEYTRACK]=127;p[SN_FINE]=0;p[P_VOICE]=V_MONO;
    p[SN_RATIO3]=(int16_t)(100u+(fam%12u));
    p[SN_TUNE]=(int16_t)(ss_chance(r,15)?12:0);
    p[SN_PAMT]=0;p[SN_PDEC]=ss_range(r,8,20);
    p[SN_NOISE]=0;p[P_E5]=ss_range(r,0,14);
    p[P_E1]=ss_range(r,54,84);                                       /* in-tune FM contour/feedback */
    p[P_E3]=64;p[P_E4]=ss_range(r,36,78);                            /* expressive velocity -> FM tone */
    p[P_E6]=ss_range(r,78,118);p[P_E7]=ss_range(r,0,14);
    p[SN_MODE]=1;p[P_GLIDE]=0;p[P_DETUNE]=0;p[P_SPRD]=ss_range(r,18,52);
    p[SN_TMIX]=0;p[SN_TDRIVE]=12;p[SN_TTONE]=88;p[SN_TWOW]=6;p[SN_TFLUT]=3;
    p[SN_BMIX]=0;p[SN_BBITS]=16;p[SN_BRATE]=1;p[SN_BTONE]=127;
    switch(fam){
    case 0:                                                          /* CYCLES PLK: crisp glassy FM pluck */
        p[SN_RATIO]=ss_chance(r,55)?16:32;p[P_E0]=ss_range(r,28,58);p[P_E1]=ss_range(r,66,94);
        p[P_E2]=ss_range(r,82,124);p[SN_FMDEC]=ss_range(r,34,60);
        p[P_ATK]=ss_range(r,0,2);p[P_DEC]=ss_range(r,50,74);p[P_SUS]=ss_range(r,0,22);p[P_REL]=ss_range(r,36,64);
        break;
    case 1:                                                          /* GLASS BELL: crystalline shimmering bell */
        p[SN_RATIO]=bell_r[ss_rand(r)%NELEM(bell_r)];p[P_E0]=ss_range(r,22,48);p[P_E1]=ss_range(r,60,82);
        p[P_E2]=ss_range(r,72,116);p[SN_FMDEC]=ss_range(r,52,84);
        p[P_ATK]=ss_range(r,0,2);p[P_DEC]=ss_range(r,72,94);p[P_SUS]=ss_range(r,10,40);p[P_REL]=ss_range(r,60,88);
        p[P_E6]=ss_range(r,96,124);
        break;
    case 2:                                                          /* DARK FM: moody hollow Autechre/Cycles pluck */
        p[SN_RATIO]=48;p[P_E0]=ss_range(r,20,42);p[P_E1]=ss_range(r,44,68);
        p[P_E2]=ss_range(r,90,124);p[SN_FMDEC]=ss_range(r,28,50);
        p[P_ATK]=0;p[P_DEC]=ss_range(r,48,70);p[P_SUS]=ss_range(r,0,18);p[P_REL]=ss_range(r,40,68);
        p[P_E6]=ss_range(r,56,84);p[P_E5]=ss_range(r,2,10);
        break;
    case 3:                                                          /* SHIMMER: delicate Rei Harakami crystalline ping */
        p[SN_RATIO]=ss_chance(r,50)?64:80;p[P_E0]=ss_range(r,16,36);p[P_E1]=ss_range(r,56,78);
        p[P_E2]=ss_range(r,88,124);p[SN_FMDEC]=ss_range(r,38,66);
        p[P_ATK]=0;p[P_DEC]=ss_range(r,60,84);p[P_SUS]=ss_range(r,8,28);p[P_REL]=ss_range(r,54,84);
        p[P_E6]=ss_range(r,86,116);
        break;
    case 4:                                                          /* DX RHODES: warm expressive electric piano */
        p[SN_RATIO]=ss_chance(r,60)?16:32;p[P_E0]=ss_range(r,28,50);p[P_E1]=ss_range(r,54,76);
        p[P_E2]=ss_range(r,64,102);p[SN_FMDEC]=ss_range(r,62,86);
        p[P_ATK]=ss_range(r,0,4);p[P_DEC]=ss_range(r,74,94);p[P_SUS]=ss_range(r,46,80);p[P_REL]=ss_range(r,46,72);
        p[P_E6]=ss_range(r,76,108);
        break;
    case 5:                                                          /* LIQUID DRP: pure sine droplet ("continuum.") */
        p[SN_RATIO]=16;p[P_E0]=ss_range(r,4,18);p[P_E1]=ss_range(r,42,64);
        p[P_E2]=ss_range(r,60,110);p[SN_FMDEC]=ss_range(r,22,42);
        p[SN_PAMT]=(int16_t)(ss_chance(r,60)?ss_range(r,4,12):-ss_range(r,4,10));p[SN_PDEC]=ss_range(r,6,14);
        p[P_ATK]=ss_range(r,0,2);p[P_DEC]=ss_range(r,48,72);p[P_SUS]=ss_range(r,0,16);p[P_REL]=ss_range(r,42,72);
        p[P_E6]=ss_range(r,84,116);
        break;
    case 6:                                                          /* SINE LEAD: smooth singing mono lead */
        p[SN_WAVE1]=ss_chance(r,75)?0:1;p[SN_RATIO]=ss_chance(r,60)?16:32;
        p[P_E0]=ss_range(r,10,28);p[P_E1]=ss_range(r,42,72);p[P_E2]=ss_range(r,24,60);p[SN_FMDEC]=ss_range(r,54,84);
        p[P_ATK]=ss_range(r,4,18);p[P_DEC]=ss_range(r,76,96);p[P_SUS]=ss_range(r,74,104);p[P_REL]=ss_range(r,46,72);
        p[P_GLIDE]=ss_range(r,6,18);p[P_E6]=ss_range(r,74,106);
        break;
    case 7:                                                          /* MICRO BLIP: surgical short IDM FM tick */
        p[SN_RATIO]=ss_chance(r,50)?32:48;p[P_E0]=ss_range(r,20,46);p[P_E1]=ss_range(r,64,92);
        p[P_E2]=ss_range(r,92,127);p[SN_FMDEC]=ss_range(r,16,34);
        p[P_ATK]=0;p[P_DEC]=ss_range(r,26,46);p[P_SUS]=0;p[P_REL]=ss_range(r,18,36);
        p[P_E6]=ss_range(r,84,120);
        break;
    case 8:                                                          /* HAZY LEAD: Boards of Canada warm tape-drift lead */
        p[SN_WAVE1]=ss_chance(r,55)?1:0;p[SN_RATIO]=ss_chance(r,60)?16:32;p[P_E0]=ss_range(r,10,24);p[P_E1]=ss_range(r,38,60);
        p[P_E2]=ss_range(r,14,40);p[SN_FMDEC]=ss_range(r,52,82);
        p[P_ATK]=ss_range(r,16,38);p[P_DEC]=ss_range(r,80,98);p[P_SUS]=ss_range(r,78,106);p[P_REL]=ss_range(r,54,82);
        p[P_GLIDE]=ss_range(r,4,14);p[P_E6]=ss_range(r,64,92);
        p[SN_TMIX]=ss_range(r,26,56);p[SN_TDRIVE]=ss_range(r,10,22);p[SN_TTONE]=ss_range(r,70,94);
        p[SN_TWOW]=ss_range(r,10,24);p[SN_TFLUT]=ss_range(r,4,10);
        break;
    case 9:                                                          /* WARM ORGAN: mellow harmonic FM organ */
        p[SN_WAVE1]=5;p[SN_RATIO]=ss_chance(r,60)?16:32;p[P_E0]=ss_range(r,6,22);p[P_E1]=ss_range(r,50,74);
        p[P_E2]=ss_range(r,10,36);p[SN_FMDEC]=ss_range(r,50,80);
        p[P_ATK]=ss_range(r,2,12);p[P_DEC]=ss_range(r,78,96);p[P_SUS]=ss_range(r,90,116);p[P_REL]=ss_range(r,34,58);
        p[P_E6]=ss_range(r,68,96);
        break;
    case 10:                                                         /* RUBBER FM: iconic bouncy feedback-FM Tone */
        p[SN_RATIO]=harm_r[ss_rand(r)%NELEM(harm_r)];p[P_E0]=ss_range(r,34,62);p[P_E1]=ss_range(r,82,114);
        p[P_E2]=ss_range(r,74,116);p[SN_FMDEC]=ss_range(r,36,60);
        p[P_ATK]=ss_range(r,0,2);p[P_DEC]=ss_range(r,50,74);p[P_SUS]=ss_range(r,18,46);p[P_REL]=ss_range(r,34,58);
        p[P_E6]=ss_range(r,78,112);p[P_E7]=ss_range(r,4,16);
        break;
    case 11:                                                         /* DREAM SWL: shimmering slow-attack lead */
        p[SN_RATIO]=ss_chance(r,50)?32:48;p[P_E0]=ss_range(r,14,32);p[P_E1]=ss_range(r,48,76);
        p[P_E2]=ss_range(r,20,56);p[SN_FMDEC]=ss_range(r,64,92);
        p[P_ATK]=ss_range(r,44,78);p[P_DEC]=ss_range(r,86,104);p[P_SUS]=ss_range(r,76,106);p[P_REL]=ss_range(r,68,94);
        p[P_E6]=ss_range(r,70,100);
        break;
    /* ---- 12..23: 12 NEW Hissy / Lo-Fi / 8-Bit FM / Syndrum / Cycles / Long Drone SY worlds ---- */
    case 12:                                                         /* HISSY VAPOR FM: airy breathy hiss + glassy FM tail */
        p[SN_RATIO]=ss_chance(r,55)?32:48;p[P_E0]=ss_range(r,14,34);p[P_E1]=ss_range(r,48,72);
        p[SN_NOISE]=ss_range(r,28,54);p[P_E5]=ss_range(r,26,56);p[SN_PDEC]=ss_range(r,46,84);
        p[P_ATK]=ss_range(r,8,30);p[P_DEC]=ss_range(r,82,106);p[P_SUS]=ss_range(r,56,92);p[P_REL]=ss_range(r,64,96);
        p[P_E6]=ss_range(r,66,94);
        break;
    case 13:                                                         /* LO-FI CASSETTE WARBLE: warm BoC saturated tape lead */
        p[SN_WAVE1]=ss_chance(r,50)?1:0;p[SN_RATIO]=ss_chance(r,60)?16:32;p[P_E0]=ss_range(r,16,38);
        p[P_ATK]=ss_range(r,6,24);p[P_DEC]=ss_range(r,78,100);p[P_SUS]=ss_range(r,68,100);p[P_REL]=ss_range(r,52,82);
        p[P_E6]=ss_range(r,58,84);p[P_GLIDE]=ss_range(r,4,16);
        p[SN_TMIX]=ss_range(r,52,86);p[SN_TDRIVE]=ss_range(r,16,34);p[SN_TTONE]=ss_range(r,60,86);
        p[SN_TWOW]=ss_range(r,16,36);p[SN_TFLUT]=ss_range(r,6,16);
        break;
    case 14:                                                         /* LO-FI 12-BIT CRUSH BELL: creamy SP-1200/Akai chime */
        p[SN_RATIO]=bell_r[ss_rand(r)%NELEM(bell_r)];p[P_E0]=ss_range(r,20,44);p[P_E2]=ss_range(r,74,116);
        p[SN_FMDEC]=ss_range(r,42,74);p[P_ATK]=0;p[P_DEC]=ss_range(r,62,88);p[P_SUS]=ss_range(r,12,38);
        p[P_REL]=ss_range(r,48,78);p[P_E6]=ss_range(r,66,92);
        p[SN_BMIX]=ss_range(r,34,64);p[SN_BBITS]=ss_range(r,8,11);p[SN_BRATE]=ss_range(r,2,5);p[SN_BTONE]=ss_range(r,54,82);
        break;
    case 15:                                                         /* 8-BIT NES TRI/PULSE: warm filtered chiptune lead */
        p[SN_WAVE1]=ss_chance(r,55)?1:4;p[SN_PW]=ss_range(r,24,52);p[SN_RATIO]=16;p[P_E0]=ss_range(r,6,22);
        p[P_E2]=ss_range(r,48,92);p[SN_FMDEC]=ss_range(r,24,48);p[P_E6]=ss_range(r,62,90);
        p[P_ATK]=0;p[P_DEC]=ss_range(r,54,82);p[P_SUS]=ss_range(r,32,72);p[P_REL]=ss_range(r,30,56);
        break;
    case 16:                                                         /* 8-BIT SEGA FM KEY: punchy Mega Drive / PC-98 FM chime */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,50)?32:ss_chance(r,55)?48:64;p[P_E0]=ss_range(r,34,62);
        p[P_E1]=ss_range(r,74,106);p[P_E2]=ss_range(r,88,124);p[SN_FMDEC]=ss_range(r,28,54);
        p[P_ATK]=0;p[P_DEC]=ss_range(r,52,78);p[P_SUS]=ss_range(r,10,36);p[P_REL]=ss_range(r,34,60);
        p[P_E6]=ss_range(r,72,102);
        break;
    case 17:                                                         /* SYNDRUM MELODIC ZAP: iconic Simmons pitch-swept synth-perc */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,60)?16:32;p[P_E0]=ss_range(r,14,36);p[P_E1]=ss_range(r,56,82);
        p[SN_PAMT]=(int16_t)(ss_chance(r,65)?ss_range(r,12,26):-ss_range(r,10,20));p[SN_PDEC]=ss_range(r,14,32);
        p[P_ATK]=0;p[P_DEC]=ss_range(r,56,86);p[P_SUS]=ss_range(r,0,22);p[P_REL]=ss_range(r,44,76);
        p[P_E6]=ss_range(r,74,106);
        break;
    case 18:                                                         /* CYCLES METALLIC CHIME: Model:Cycles METAL/TONE sparkle */
        p[SN_RATIO]=ss_chance(r,50)?80:96;p[P_E0]=ss_range(r,26,52);p[P_E1]=ss_range(r,78,108);
        p[P_E2]=ss_range(r,86,124);p[SN_FMDEC]=ss_range(r,44,76);p[P_E5]=ss_range(r,14,36);
        p[P_ATK]=0;p[P_DEC]=ss_range(r,68,94);p[P_SUS]=ss_range(r,10,36);p[P_REL]=ss_range(r,58,88);
        p[P_E6]=ss_range(r,76,108);
        break;
    case 19:                                                         /* LONG CONTINUUM DRONE: slow evolving meditative swell */
        p[SN_WAVE1]=ss_chance(r,60)?0:1;p[SN_RATIO]=ss_chance(r,55)?16:32;p[P_E0]=ss_range(r,12,32);
        p[P_E1]=ss_range(r,42,74);p[P_E2]=ss_range(r,12,42);p[SN_FMDEC]=ss_range(r,74,104);
        p[P_ATK]=ss_range(r,52,88);p[P_DEC]=ss_range(r,96,116);p[P_SUS]=ss_range(r,90,118);p[P_REL]=ss_range(r,82,114);
        p[P_GLIDE]=ss_range(r,10,28);p[P_E6]=ss_range(r,60,88);
        break;
    case 20:                                                         /* BREATHY GLASS WIND: pure sine + silky air breath */
        p[SN_WAVE1]=0;p[SN_RATIO]=32;p[P_E0]=ss_range(r,4,18);p[P_E1]=ss_range(r,36,60);
        p[SN_NOISE]=ss_range(r,20,42);p[P_E5]=ss_range(r,28,58);p[SN_PDEC]=ss_range(r,36,72);
        p[P_ATK]=ss_range(r,14,42);p[P_DEC]=ss_range(r,84,104);p[P_SUS]=ss_range(r,72,102);p[P_REL]=ss_range(r,62,92);
        p[P_E6]=ss_range(r,68,94);
        break;
    case 21:                                                         /* LIQUID BUBBLE DROP: bouncy upward/downward FM droplet */
        p[SN_RATIO]=ss_chance(r,55)?16:48;p[P_E0]=ss_range(r,12,30);p[P_E2]=ss_range(r,78,120);
        p[SN_FMDEC]=ss_range(r,20,42);p[SN_PAMT]=(int16_t)(ss_chance(r,50)?ss_range(r,8,18):-ss_range(r,8,16));
        p[SN_PDEC]=ss_range(r,10,24);p[P_ATK]=0;p[P_DEC]=ss_range(r,46,74);p[P_SUS]=0;p[P_REL]=ss_range(r,44,74);
        p[P_E6]=ss_range(r,78,108);
        break;
    case 22:                                                         /* TAPE HARMONIUM DRONE: vintage organ + warm tape drift */
        p[SN_WAVE1]=5;p[SN_RATIO]=ss_chance(r,60)?16:32;p[P_E0]=ss_range(r,8,24);p[P_E1]=ss_range(r,46,72);
        p[P_ATK]=ss_range(r,22,52);p[P_DEC]=ss_range(r,88,108);p[P_SUS]=ss_range(r,88,116);p[P_REL]=ss_range(r,68,98);
        p[P_E6]=ss_range(r,56,82);
        p[SN_TMIX]=ss_range(r,42,76);p[SN_TDRIVE]=ss_range(r,12,26);p[SN_TTONE]=ss_range(r,62,86);
        p[SN_TWOW]=ss_range(r,12,28);p[SN_TFLUT]=ss_range(r,4,12);
        break;
    default:                                                         /* GLITCH MICRO-FM: crisp chirpy retro 8-bit FM blip */
        p[SN_WAVE1]=ss_chance(r,55)?1:0;p[SN_RATIO]=ss_chance(r,50)?48:64;p[P_E0]=ss_range(r,28,54);
        p[P_E1]=ss_range(r,72,104);p[P_E2]=ss_range(r,96,127);p[SN_FMDEC]=ss_range(r,14,32);
        p[P_ATK]=0;p[P_DEC]=ss_range(r,30,54);p[P_SUS]=0;p[P_REL]=ss_range(r,24,48);p[P_E6]=ss_range(r,72,102);
        p[SN_BMIX]=ss_range(r,24,52);p[SN_BBITS]=ss_range(r,8,11);p[SN_BRATE]=ss_range(r,2,4);p[SN_BTONE]=ss_range(r,60,86);
        break;
    }
    p[P_ED_FX]=0;
}

/* CH: 18 rich Cycles / Vapor / Lo-Fi / 8-Bit / Ambient CHORD archetypes */
static const char *const ST_CH_NAMES[12]={"CYCLES EP","GLASS CHRD","WARM PAD","SUNDAE PLK","WURLI KEYS","MUSIC BOX",
    "HOLLOW DUB","SOFT ORGAN","SHIMMER","VELVET SIN","BELL PAD","TAPE KEYS"};
static int snow_design_ch_cycles(uint32_t *r,int16_t *p)
{
    static const int8_t space[18]={1,2,0,2,1,4,2,1,0,1,0,7, 0,7,2,0,7,4};
    uint32_t fam=(uint32_t)ss_range(r,0,17);
    p[SN_ALG]=0;p[SN_PAMT]=0;p[SN_WAVE2]=0;p[SN_WAVE3]=0;p[SN_SUB]=0;p[SN_MIX]=0;p[SN_FB_ROUTE]=0;
    p[SN_FILTER]=0;p[SN_RESO]=0;p[SN_PW]=64;p[SN_KEYTRACK]=127;p[SN_MODE]=1;p[P_VOICE]=V_POLY;
    p[SN_FINE]=(int16_t)ss_range(r,-2,2);p[SN_RATIO3]=(int16_t)(100u+(fam%12u));
    p[SN_TUNE]=0;p[P_GLIDE]=0;p[SN_NOISE]=0;p[P_E5]=ss_range(r,0,10);p[SN_PDEC]=ss_range(r,24,48);
    p[P_E1]=ss_range(r,54,78);p[P_E3]=64;p[P_E4]=ss_range(r,28,64);p[P_E7]=ss_range(r,0,10);
    p[P_DETUNE]=ss_range(r,2,9);p[P_SPRD]=ss_range(r,42,96);
    p[SN_TMIX]=0;p[SN_TDRIVE]=10;p[SN_TTONE]=88;p[SN_TWOW]=4;p[SN_TFLUT]=2;
    p[SN_BMIX]=0;p[SN_BBITS]=16;p[SN_BRATE]=1;p[SN_BTONE]=127;
    switch(fam){
    case 0:                                                          /* CYCLES EP: crisp warm FM electric piano */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,60)?16:32;p[P_E0]=ss_range(r,24,46);p[P_E1]=ss_range(r,58,78);
        p[P_E2]=ss_range(r,70,108);p[SN_FMDEC]=ss_range(r,62,86);
        p[P_ATK]=ss_range(r,0,4);p[P_DEC]=ss_range(r,78,96);p[P_SUS]=ss_range(r,50,84);p[P_E6]=ss_range(r,76,108);
        break;
    case 1:                                                          /* GLASS CHRD: crystalline Model:Cycles stabs */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,50)?32:ss_chance(r,55)?48:64;
        p[P_E0]=ss_range(r,26,50);p[P_E1]=ss_range(r,64,88);p[P_E2]=ss_range(r,84,122);p[SN_FMDEC]=ss_range(r,42,68);
        p[P_ATK]=ss_range(r,0,2);p[P_DEC]=ss_range(r,56,78);p[P_SUS]=ss_range(r,14,42);p[P_E6]=ss_range(r,84,116);
        break;
    case 2:                                                          /* WARM PAD: lush velvety FM pad */
        p[SN_WAVE1]=ss_chance(r,65)?0:1;p[SN_RATIO]=ss_chance(r,65)?16:32;
        p[P_E0]=ss_range(r,10,26);p[P_E1]=ss_range(r,38,64);p[P_E2]=ss_range(r,12,38);p[SN_FMDEC]=ss_range(r,64,92);
        p[P_ATK]=ss_range(r,46,82);p[P_DEC]=ss_range(r,92,108);p[P_SUS]=ss_range(r,88,114);p[P_E6]=ss_range(r,56,84);
        break;
    case 3:                                                          /* SUNDAE PLK: short rhythmic chord plucks */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,50)?16:ss_chance(r,55)?32:48;
        p[P_E0]=ss_range(r,24,46);p[P_E1]=ss_range(r,66,92);p[P_E2]=ss_range(r,90,124);p[SN_FMDEC]=ss_range(r,30,54);
        p[P_ATK]=ss_range(r,0,2);p[P_DEC]=ss_range(r,44,66);p[P_SUS]=ss_range(r,0,20);p[P_E6]=ss_range(r,78,110);
        break;
    case 4:                                                          /* WURLI KEYS: warm vintage FM tines */
        p[SN_WAVE1]=ss_chance(r,60)?0:1;p[SN_RATIO]=16;p[P_E0]=ss_range(r,30,52);p[P_E1]=ss_range(r,70,92);
        p[P_E2]=ss_range(r,58,90);p[SN_FMDEC]=ss_range(r,58,82);
        p[P_ATK]=ss_range(r,0,4);p[P_DEC]=ss_range(r,74,92);p[P_SUS]=ss_range(r,54,84);p[P_E6]=ss_range(r,74,102);
        p[P_E7]=ss_range(r,6,18);
        break;
    case 5:                                                          /* MUSIC BOX: delicate glassy bell chords */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,50)?48:64;p[P_E0]=ss_range(r,20,40);p[P_E1]=ss_range(r,58,76);
        p[P_E2]=ss_range(r,96,127);p[SN_FMDEC]=ss_range(r,42,70);
        p[P_ATK]=0;p[P_DEC]=ss_range(r,68,88);p[P_SUS]=ss_range(r,8,28);p[P_E6]=ss_range(r,92,120);
        break;
    case 6:                                                          /* HOLLOW DUB: woody 3:1 FM dub chords */
        p[SN_WAVE1]=0;p[SN_RATIO]=48;p[P_E0]=ss_range(r,18,38);p[P_E1]=ss_range(r,56,82);
        p[P_E2]=ss_range(r,76,112);p[SN_FMDEC]=ss_range(r,42,66);
        p[P_ATK]=ss_range(r,2,10);p[P_DEC]=ss_range(r,62,84);p[P_SUS]=ss_range(r,26,58);p[P_E6]=ss_range(r,60,88);
        break;
    case 7:                                                          /* SOFT ORGAN: gentle harmonic organ */
        p[SN_WAVE1]=5;p[SN_RATIO]=ss_chance(r,65)?16:32;p[P_E0]=ss_range(r,4,18);p[P_E1]=ss_range(r,44,68);
        p[P_E2]=ss_range(r,8,28);p[SN_FMDEC]=ss_range(r,54,84);
        p[P_ATK]=ss_range(r,6,22);p[P_DEC]=ss_range(r,84,100);p[P_SUS]=ss_range(r,88,114);p[P_E6]=ss_range(r,62,90);
        break;
    case 8:                                                          /* SHIMMER: glassy atmospheric halo pad */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,55)?32:48;p[P_E0]=ss_range(r,14,32);p[P_E1]=ss_range(r,62,84);
        p[P_E2]=ss_range(r,20,52);p[SN_FMDEC]=ss_range(r,68,94);
        p[P_DETUNE]=ss_range(r,6,14);p[P_ATK]=ss_range(r,54,88);p[P_DEC]=ss_range(r,94,108);p[P_SUS]=ss_range(r,84,112);
        p[P_E6]=ss_range(r,68,96);
        break;
    case 9:                                                          /* VELVET SIN: ultra-pure warm sine chords */
        p[SN_WAVE1]=0;p[SN_RATIO]=16;p[P_E0]=ss_range(r,0,12);p[P_E1]=ss_range(r,34,58);
        p[P_E2]=ss_range(r,10,36);p[SN_FMDEC]=ss_range(r,54,80);
        p[P_ATK]=ss_range(r,8,28);p[P_DEC]=ss_range(r,84,102);p[P_SUS]=ss_range(r,72,100);p[P_E6]=ss_range(r,70,98);
        break;
    case 10:                                                         /* BELL PAD: bell hammer settling into pad */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,55)?48:64;p[P_E0]=ss_range(r,22,42);p[P_E1]=ss_range(r,56,78);
        p[P_E2]=ss_range(r,84,118);p[SN_FMDEC]=ss_range(r,44,70);
        p[P_ATK]=ss_range(r,12,34);p[P_DEC]=ss_range(r,88,104);p[P_SUS]=ss_range(r,74,104);p[P_E6]=ss_range(r,74,104);
        break;
    case 11:                                                         /* TAPE KEYS: gentle warm tape shimmer */
        p[SN_WAVE1]=ss_chance(r,65)?0:1;p[SN_RATIO]=ss_chance(r,60)?16:32;
        p[P_E0]=ss_range(r,16,34);p[P_E1]=ss_range(r,50,72);p[P_E2]=ss_range(r,44,82);p[SN_FMDEC]=ss_range(r,56,82);
        p[P_ATK]=ss_range(r,4,20);p[P_DEC]=ss_range(r,80,98);p[P_SUS]=ss_range(r,66,94);p[P_E6]=ss_range(r,58,86);
        p[SN_TMIX]=ss_range(r,26,56);p[SN_TDRIVE]=ss_range(r,10,24);p[SN_TTONE]=ss_range(r,66,92);
        p[SN_TWOW]=ss_range(r,8,22);p[SN_TFLUT]=ss_range(r,4,10);
        break;
    /* ---- 12..17: 6 NEW Vapor / Lo-Fi / 8-Bit / Long Continuum CH worlds ---- */
    case 12:                                                         /* VAPOR HISS PAD: airy breathy atmospheric pad */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,55)?16:32;p[P_E0]=ss_range(r,10,26);p[P_E1]=ss_range(r,38,64);
        p[SN_NOISE]=ss_range(r,22,46);p[P_E5]=ss_range(r,24,52);p[SN_PDEC]=ss_range(r,44,82);
        p[P_ATK]=ss_range(r,38,76);p[P_DEC]=ss_range(r,92,112);p[P_SUS]=ss_range(r,84,112);p[P_E6]=ss_range(r,60,88);
        break;
    case 13:                                                         /* LO-FI SP-1200 EP: warm dusty 12-bit vintage chords */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,60)?16:32;p[P_E0]=ss_range(r,22,44);p[P_E2]=ss_range(r,64,104);
        p[SN_FMDEC]=ss_range(r,52,78);p[P_ATK]=ss_range(r,0,6);p[P_DEC]=ss_range(r,72,94);p[P_SUS]=ss_range(r,44,78);
        p[P_E6]=ss_range(r,58,84);
        p[SN_BMIX]=ss_range(r,28,58);p[SN_BBITS]=ss_range(r,8,11);p[SN_BRATE]=ss_range(r,2,5);p[SN_BTONE]=ss_range(r,52,78);
        break;
    case 14:                                                         /* 8-BIT CHIP CHORDS: smooth filtered retro tri/pulse */
        p[SN_WAVE1]=ss_chance(r,60)?1:4;p[SN_PW]=ss_range(r,26,52);p[SN_RATIO]=16;p[P_E0]=ss_range(r,6,20);
        p[P_ATK]=ss_range(r,0,6);p[P_DEC]=ss_range(r,64,88);p[P_SUS]=ss_range(r,46,84);p[P_E6]=ss_range(r,56,82);
        break;
    case 15:                                                         /* CONTINUUM CATHEDRAL: ultra-long meditative swell */
        p[SN_WAVE1]=ss_chance(r,65)?0:5;p[SN_RATIO]=ss_chance(r,55)?32:48;p[P_E0]=ss_range(r,12,28);
        p[P_DETUNE]=ss_range(r,6,14);p[P_ATK]=ss_range(r,62,96);p[P_DEC]=ss_range(r,98,116);
        p[P_SUS]=ss_range(r,92,118);p[P_E6]=ss_range(r,58,86);
        break;
    case 16:                                                         /* CASSETTE DRIFT: deep warm Boards of Canada tape pad */
        p[SN_WAVE1]=ss_chance(r,55)?1:0;p[SN_RATIO]=16;p[P_E0]=ss_range(r,10,26);p[P_E1]=ss_range(r,42,66);
        p[P_ATK]=ss_range(r,28,64);p[P_DEC]=ss_range(r,88,108);p[P_SUS]=ss_range(r,82,110);p[P_E6]=ss_range(r,54,80);
        p[SN_TMIX]=ss_range(r,48,84);p[SN_TDRIVE]=ss_range(r,14,30);p[SN_TTONE]=ss_range(r,58,84);
        p[SN_TWOW]=ss_range(r,14,32);p[SN_TFLUT]=ss_range(r,6,14);
        break;
    default:                                                         /* CYCLES SHIMMER BELL: crisp sparkling metallic bell chords */
        p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(r,50)?64:80;p[P_E0]=ss_range(r,20,42);p[P_E1]=ss_range(r,68,94);
        p[P_E2]=ss_range(r,88,124);p[SN_FMDEC]=ss_range(r,44,74);p[P_ATK]=ss_range(r,0,8);
        p[P_DEC]=ss_range(r,76,98);p[P_SUS]=ss_range(r,22,52);p[P_E6]=ss_range(r,82,112);
        break;
    }
    p[P_ED_FX]=0;
    return space[fam];
}

/* Perceptual loudness normalization for SY & CH (P_ED_FX, 0.5 dB steps).
 * Calibrated across all 24 SY and 18 CH archetypes + 80% FX scenes so every
 * generated sound sits cleanly inside the mix without limiting timbre variety. */
static int16_t stattic_space_trim(const int16_t *p)
{
    int32_t t=0,wet=p[P_REV]+p[P_DLY]+(p[P_CHOR]>>1);
    if(wet>68)t-=(wet-68)/10;
    if(p[SN_DFB]>52&&p[P_DLY]>36)t-=2;
    if(p[SN_TMIX]>20)t-=(p[SN_TMIX]*(16+p[SN_TDRIVE]))/1200;
    return (int16_t)clamp(t,-14,0);
}
static int16_t stattic_keys_trim(int is_ch,const int16_t *p)
{
    /* Wave relative loudness in 1/8 dB: SINE, TRI, SAW, SQR, PULSE, ORGAN */
    static const int16_t w8[6]={0,-18,-12,-8,-28,6};
    int32_t sus=clamp(p[P_SUS],0,127),dec=clamp(p[P_DEC],0,127),drv=clamp(p[P_E7],0,127);
    int32_t ns=clamp(p[SN_NOISE],0,127),bm=clamp(p[SN_BMIX],0,127);
    /* Nonlinear sustain + decay energy (in 1/8 dB) */
    int32_t est8=(sus*3)/8+((sus*sus)/256)+(dec*7)/16+(drv*3)/4+(ns*3)/10-(bm>>3);
    est8+=w8[(uint32_t)p[SN_WAVE1]%6u];
    if(p[SN_TUNE]>0)est8+=18;                                        /* +2.25 dB octave-up presence */
    if(p[P_ATK]<4&&p[P_E0]>24)est8+=8;                               /* crisp zero-attack transient */
    /* Target in 1/8 dB: SY & CH sit right in the mix pocket (never buried, never jumping out) */
    int32_t tgt8=is_ch?62:86;
    int32_t trim=(tgt8-est8)/4;                                      /* 1/8 dB -> 1/2 dB steps */
    trim+=stattic_space_trim(p);
    return (int16_t)clamp(trim,is_ch?-28:-26,is_ch?3:6);
}

static void snow_design_sound_from(const track_t *t,uint32_t channel,uint32_t seed,const uint32_t *mask,int16_t *p)
{
    uint32_t r=seed?seed:0x6d2b79f5u;int melodic=channel>=4u;
    for(uint32_t id=0;id<P_COUNT;id++)if((mask[id/32u]>>(id%32u))&1u){
        const param_desc_t *d=id>=P_IA&&id<=P_IC?ins_desc(p[P_ITYPE],id-P_IA):track_desc(t,id);
        p[id]=ss_range(&r,d->min,d->max);
    }
    p[P_E1]=64;                                                      /* exact harmonic ratios on BS/drums */
    p[SN_RATIO]=ss_harmonic(&r);p[SN_RATIO3]=ss_harmonic(&r);
    p[SN_FINE]=0;p[SN_PW]=ss_range(&r,40,86);
    p[SN_MIX]=ss_range(&r,0,16);p[P_E4]=ss_range(&r,0,8);
    p[SN_FB_ROUTE]=0;p[SN_SUB]=ss_range(&r,0,20);
    p[P_E5]=ss_range(&r,0,12);p[P_E7]=ss_range(&r,0,14);
    p[P_E2]=64;p[P_E3]=64;
    p[SN_WAVE3]=0;p[P_GLIDE]=0;
    p[P_GLMODE]=0;p[P_PRIO]=0;p[P_ALLOC]=0;
    p[P_DETUNE]=ss_range(&r,0,melodic?8:4);p[P_SPRD]=ss_range(&r,16,72);
    p[SN_MODE]=melodic?1:0;p[SN_KEYTRACK]=channel>=3u?127:0;
    p[P_VOICE]=channel==5u?V_POLY:V_MONO;
    p[P_ATK]=ss_range(&r,0,4);p[P_SUS]=0;p[P_REL]=ss_range(&r,24,52);
    int keys_style=-1;
    stattic_k2_style=-1;

    int16_t bs_dist=0,bs_dtype=0,bs_dtone=-12,bs_rev=-1,bs_edflt=-1;
    if(channel==6u){                                                 /* SY: 12 Model:Cycles melodic FM voices */
        snow_design_sy_cycles(&r,p);
        keys_style=ss_range(&r,1,4);                                 /* airy delay/reverb space below */
    }else if(channel==5u){                                           /* CH: 12 Model:Cycles chord/keys/pad voices */
        keys_style=snow_design_ch_cycles(&r,p);
    }else if(channel==4u){                                           /* BS: 20 rich Cycles / 8-Bit / Lo-Fi / Syndrum / Dub bass archetypes */
        uint32_t bfam=(uint32_t)ss_range(&r,0,19);
        p[SN_ALG]=0;p[SN_WAVE1]=0;p[SN_WAVE2]=0;p[SN_WAVE3]=0;p[SN_FB_ROUTE]=0;
        p[SN_RATIO]=ss_chance(&r,65)?16:32;p[SN_RATIO3]=8;
        p[SN_TUNE]=(int16_t)(ss_chance(&r,55)?-12:0);                /* bass phrases already sit in low octave */
        p[SN_NOISE]=0;p[SN_SUB]=ss_range(&r,12,36);p[SN_MIX]=0;
        p[SN_PAMT]=ss_range(&r,0,3);p[SN_PDEC]=ss_range(&r,4,10);
        p[SN_FMDEC]=ss_range(&r,36,68);
        p[SN_FILTER]=1;p[SN_RESO]=ss_range(&r,0,12);
        p[P_E0]=ss_range(&r,10,36);p[P_E1]=64;p[P_E2]=64;p[P_E3]=64;p[P_E4]=0;p[P_E5]=ss_range(&r,0,10);
        p[P_E6]=ss_range(&r,66,94);p[P_E7]=ss_range(&r,0,14);
        p[P_ATK]=ss_range(&r,0,3);p[P_DEC]=ss_range(&r,56,82);p[P_SUS]=ss_range(&r,46,96);p[P_REL]=ss_range(&r,24,48);
        p[P_GLIDE]=ss_chance(&r,35)?ss_range(&r,4,14):0;
        p[P_DETUNE]=0;p[P_SPRD]=0;p[P_ED_FX]=0;
        switch(bfam){
        /* ---- 0..7: Existing clean Model:Cycles Bass voices (kept intact!) ---- */
        case 0:                                                      /* SUB SINE: deep warm round sub */
            p[P_E0]=ss_range(&r,0,16);p[SN_SUB]=ss_range(&r,20,44);p[P_E6]=ss_range(&r,62,88);
            p[P_DEC]=ss_range(&r,76,96);p[P_SUS]=ss_range(&r,82,112);p[P_ATK]=ss_range(&r,0,2);
            break;
        case 1:                                                      /* RUBBER FM: iconic bouncy Model:Cycles bass */
            p[SN_RATIO]=ss_chance(&r,55)?16:32;p[P_E0]=ss_range(&r,28,52);p[SN_FMDEC]=ss_range(&r,32,54);
            p[P_E5]=ss_range(&r,8,24);p[P_E6]=ss_range(&r,74,102);p[P_DEC]=ss_range(&r,54,74);p[P_SUS]=ss_range(&r,34,68);
            p[P_ATK]=0;
            break;
        case 2:                                                      /* WARM PLUCK: tight percussive bass pluck */
            p[SN_RATIO]=32;p[P_E0]=ss_range(&r,30,54);p[SN_FMDEC]=ss_range(&r,26,48);
            p[P_DEC]=ss_range(&r,44,64);p[P_SUS]=ss_range(&r,14,38);p[P_REL]=ss_range(&r,20,38);
            p[P_E6]=ss_range(&r,76,104);p[P_ATK]=0;
            break;
        case 3:                                                      /* HOLLOW 3X: woody hollow FM bass */
            p[SN_RATIO]=48;p[P_E0]=ss_range(&r,18,38);p[SN_FMDEC]=ss_range(&r,38,64);
            p[P_E6]=ss_range(&r,66,92);p[P_DEC]=ss_range(&r,64,86);p[P_SUS]=ss_range(&r,52,88);
            break;
        case 4:                                                      /* DEEP ACID FM: resonant filtered FM bass */
            p[SN_WAVE1]=ss_chance(&r,60)?1:0;p[SN_RATIO]=16;p[P_E0]=ss_range(&r,22,42);
            p[SN_RESO]=ss_range(&r,16,32);p[P_E6]=ss_range(&r,50,76);p[P_DEC]=ss_range(&r,56,78);p[P_SUS]=ss_range(&r,38,72);
            break;
        case 5:                                                      /* GLASSY SUB: deep sub + subtle upper chime */
            p[SN_RATIO]=64;p[P_E0]=ss_range(&r,14,30);p[SN_FMDEC]=ss_range(&r,24,46);
            p[SN_SUB]=ss_range(&r,24,48);p[P_E6]=ss_range(&r,82,108);p[P_SUS]=ss_range(&r,64,96);
            break;
        case 6:                                                      /* SMOOTH GLIDE: warm legato continuum bass */
            p[SN_WAVE1]=ss_chance(&r,70)?0:1;p[P_E0]=ss_range(&r,6,22);p[P_ATK]=ss_range(&r,8,22);
            p[P_GLIDE]=ss_range(&r,12,28);p[P_DEC]=ss_range(&r,82,100);p[P_SUS]=ss_range(&r,88,114);p[P_REL]=ss_range(&r,42,68);
            p[P_E6]=ss_range(&r,58,84);
            break;
        case 7:                                                      /* WARM DRIVE: rounded organ/sine warmth */
            p[SN_WAVE1]=ss_chance(&r,55)?0:5;p[P_E0]=ss_range(&r,16,34);p[P_E7]=ss_range(&r,14,28);
            p[P_E6]=ss_range(&r,60,86);p[P_DEC]=ss_range(&r,62,84);p[P_SUS]=ss_range(&r,58,92);
            break;
        /* ---- 8..19: 12 NEW 8-Bit / Lo-Fi / Syndrum / Cycles / Atmospheric Bass worlds ---- */
        case 8:                                                      /* 8-BIT NES TRI/PULSE: warm filtered chiptune bass */
            p[SN_WAVE1]=ss_chance(&r,60)?1:4;p[SN_PW]=ss_range(&r,28,52);p[P_E0]=ss_range(&r,4,18);
            p[SN_SUB]=ss_range(&r,24,46);p[P_E6]=ss_range(&r,52,78);p[SN_RESO]=ss_range(&r,6,18);
            p[P_ATK]=0;p[P_DEC]=ss_range(&r,50,74);p[P_SUS]=ss_range(&r,36,78);
            break;
        case 9:                                                      /* FM 8-BIT SEGA PLUCK: punchy retro 2:1 / 4:1 FM chip bass */
            p[SN_WAVE1]=0;p[SN_WAVE2]=ss_chance(&r,55)?1:3;p[SN_RATIO]=ss_chance(&r,55)?32:64;
            p[P_E0]=ss_range(&r,26,52);p[SN_FMDEC]=ss_range(&r,20,42);p[P_E5]=ss_range(&r,10,26);
            p[P_E6]=ss_range(&r,58,86);p[P_ATK]=0;p[P_DEC]=ss_range(&r,46,68);p[P_SUS]=ss_range(&r,16,44);
            break;
        case 10:                                                     /* LO-FI TAPE SUB: warm analog soft-clip saturation (BoC) */
            p[SN_WAVE1]=ss_chance(&r,65)?0:1;p[P_E0]=ss_range(&r,8,24);p[SN_SUB]=ss_range(&r,28,52);
            p[P_E6]=ss_range(&r,54,80);p[P_DEC]=ss_range(&r,72,94);p[P_SUS]=ss_range(&r,70,104);
            bs_dist=ss_range(&r,22,46);bs_dtype=0;bs_dtone=ss_range(&r,-28,-8);bs_rev=ss_range(&r,12,28);
            p[P_ED_FX]=-2;
            break;
        case 11:                                                     /* LO-FI 12-BIT CRUNCH: creamy low-passed SP-1200 sampler bass */
            p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(&r,60)?16:32;p[P_E0]=ss_range(&r,14,34);
            p[SN_SUB]=ss_range(&r,20,44);p[P_E6]=ss_range(&r,56,82);p[P_DEC]=ss_range(&r,58,82);p[P_SUS]=ss_range(&r,44,82);
            bs_dist=ss_range(&r,20,44);bs_dtype=3;bs_dtone=ss_range(&r,-42,-18);   /* DT_CRUSH + warm LP tone: zero screech! */
            p[P_ED_FX]=-2;
            break;
        case 12:                                                     /* SYNDRUM SUB ZAP: rubbery pitch-swept drum-synth bass */
            p[SN_WAVE1]=0;p[SN_RATIO]=16;p[P_E0]=ss_range(&r,16,38);
            p[SN_PAMT]=ss_range(&r,12,26);p[SN_PDEC]=ss_range(&r,10,26);p[SN_FMDEC]=ss_range(&r,28,52);
            p[P_E6]=ss_range(&r,64,92);p[P_ATK]=0;p[P_DEC]=ss_range(&r,52,76);p[P_SUS]=ss_range(&r,24,58);
            break;
        case 13:                                                     /* BREATHY HISS SUB: deep sub + silky filtered noise air */
            p[SN_WAVE1]=0;p[P_E0]=ss_range(&r,4,18);p[SN_SUB]=ss_range(&r,30,52);
            p[SN_NOISE]=ss_range(&r,8,20);p[P_E6]=ss_range(&r,56,80);p[SN_RESO]=ss_range(&r,8,20);
            p[P_ATK]=ss_range(&r,2,10);p[P_DEC]=ss_range(&r,70,92);p[P_SUS]=ss_range(&r,64,98);
            bs_rev=ss_range(&r,16,34);
            break;
        case 14:                                                     /* LONG EVOLVING DRONE: slow swell continuum sub-pad */
            p[SN_WAVE1]=ss_chance(&r,60)?0:1;p[SN_RATIO]=ss_chance(&r,55)?16:32;p[P_E0]=ss_range(&r,10,28);
            p[SN_SUB]=ss_range(&r,28,52);p[P_ATK]=ss_range(&r,24,54);p[P_DEC]=ss_range(&r,90,108);
            p[P_SUS]=ss_range(&r,94,118);p[P_REL]=ss_range(&r,56,88);p[P_GLIDE]=ss_range(&r,10,24);
            p[P_E6]=ss_range(&r,54,82);bs_rev=ss_range(&r,18,36);
            p[P_ED_FX]=-2;
            break;
        case 15:                                                     /* CYCLES RING-MOD SUB: dark Autechre metallic undertone */
            p[SN_ALG]=3;p[SN_WAVE1]=0;p[SN_WAVE2]=0;p[SN_RATIO]=ss_chance(&r,50)?24:32;
            p[SN_SUB]=ss_range(&r,48,74);p[P_E0]=ss_range(&r,18,38);p[SN_FMDEC]=ss_range(&r,30,56);
            p[P_E6]=ss_range(&r,52,78);p[P_DEC]=ss_range(&r,58,82);p[P_SUS]=ss_range(&r,40,76);
            break;
        case 16:                                                     /* HOLLOW BAMBOO FM: crisp woody 3x/5x knock + sub */
            p[SN_WAVE1]=0;p[SN_RATIO]=ss_chance(&r,55)?48:80;p[P_E0]=ss_range(&r,24,46);
            p[SN_FMDEC]=ss_range(&r,14,32);p[SN_SUB]=ss_range(&r,24,46);
            p[P_E6]=ss_range(&r,68,96);p[P_ATK]=0;p[P_DEC]=ss_range(&r,48,70);p[P_SUS]=ss_range(&r,22,52);
            bs_rev=ss_range(&r,12,26);
            break;
        case 17:                                                     /* SHIMMER FIFTH DUB: 3-op chain with warm 1.5x fifth overtone */
            p[SN_ALG]=1;p[SN_WAVE1]=0;p[SN_WAVE2]=0;p[SN_WAVE3]=0;p[SN_RATIO]=16;p[SN_RATIO3]=24;
            p[P_E0]=ss_range(&r,14,32);p[SN_SUB]=ss_range(&r,20,42);p[SN_FMDEC]=ss_range(&r,44,74);
            p[P_E6]=ss_range(&r,58,84);p[P_DEC]=ss_range(&r,68,90);p[P_SUS]=ss_range(&r,58,92);
            bs_rev=ss_range(&r,20,38);
            break;
        case 18:                                                     /* LIQUID RESONANT BUBBLE: warm braindance rubber acid */
            p[SN_WAVE1]=ss_chance(&r,55)?1:0;p[SN_RATIO]=16;p[P_E0]=ss_range(&r,18,38);
            p[SN_PAMT]=ss_range(&r,6,16);p[SN_PDEC]=ss_range(&r,8,18);
            p[SN_RESO]=ss_range(&r,22,40);p[P_E6]=ss_range(&r,44,68);bs_edflt=ss_range(&r,24,42);
            p[P_ATK]=0;p[P_DEC]=ss_range(&r,48,72);p[P_SUS]=ss_range(&r,28,64);
            break;
        default:                                                     /* WEST-COAST WAVEFOLD: Buchla warm low-end fold */
            p[SN_ALG]=5;p[SN_WAVE1]=0;p[SN_SUB]=ss_range(&r,30,54);p[P_E0]=ss_range(&r,16,36);
            p[P_E6]=ss_range(&r,48,74);p[P_DEC]=ss_range(&r,60,84);p[P_SUS]=ss_range(&r,48,86);
            bs_dist=ss_range(&r,16,36);bs_dtype=2;bs_dtone=ss_range(&r,-36,-12);   /* DT_FOLD + warm LP */
            p[P_ED_FX]=-2;
            break;
        }
    }else if(channel==0u){
        p[SN_TUNE]=ss_range(&r,-32,-22);p[SN_WAVE1]=0;p[SN_WAVE2]=0;p[SN_ALG]=0;
        p[P_E0]=ss_range(&r,0,34);p[SN_NOISE]=ss_range(&r,0,4);p[SN_SUB]=ss_range(&r,0,22);
        p[SN_PAMT]=ss_range(&r,20,36);p[SN_PDEC]=ss_range(&r,6,14);p[SN_FMDEC]=ss_range(&r,18,44);
        p[SN_FILTER]=1;p[SN_RESO]=ss_range(&r,0,10);p[P_E6]=ss_range(&r,84,114);p[P_DEC]=ss_range(&r,52,82);
    }else if(channel==1u){
        p[SN_TUNE]=ss_range(&r,-12,4);p[SN_WAVE1]=ss_range(&r,0,1);p[SN_ALG]=0;
        p[P_E0]=ss_range(&r,10,48);p[SN_NOISE]=ss_range(&r,84,116);p[SN_PAMT]=ss_range(&r,4,12);
        p[SN_PDEC]=ss_range(&r,8,18);p[SN_FMDEC]=ss_range(&r,22,48);p[SN_FILTER]=1;p[P_E6]=ss_range(&r,90,118);
        p[P_DEC]=ss_range(&r,48,74);
    }else if(channel==2u){
        static const uint8_t ratios[]={31,37,47,53,61,79};
        p[SN_ALG]=3;p[SN_WAVE1]=3;p[SN_WAVE2]=3;p[SN_TUNE]=ss_range(&r,22,34);p[SN_NOISE]=ss_range(&r,108,124);
        p[SN_RATIO]=ratios[ss_rand(&r)%NELEM(ratios)];p[P_E0]=ss_range(&r,0,24);p[SN_FILTER]=2;
        p[P_E6]=ss_range(&r,88,112);p[P_DEC]=ss_range(&r,32,68);
    }else{
        p[SN_TUNE]=(int16_t)(12*ss_range(&r,-1,1));p[SN_WAVE1]=0;p[SN_ALG]=0;
        p[SN_RATIO]=ss_range(&r,16,64);p[P_E0]=ss_range(&r,18,64);p[SN_NOISE]=ss_range(&r,0,12);
        p[SN_PAMT]=ss_range(&r,0,12);p[SN_PDEC]=ss_range(&r,8,20);p[SN_FMDEC]=ss_range(&r,28,64);
        p[SN_FILTER]=1;p[P_E6]=ss_range(&r,76,116);p[P_DEC]=ss_range(&r,36,72);
    }

    /* Subtle, scale-safe timbral movement (never detuning pitch!) */
    p[P_ED_PIT]=0;p[P_ED_SHP]=ss_range(&r,-2,4);p[P_ED_FLT]=ss_range(&r,0,channel==4u?20:10);
    p[P_LD_PIT]=0;p[P_LD_SHP]=ss_range(&r,-3,3);p[P_LD_FLT]=ss_range(&r,-4,4);p[P_LD_AMP]=ss_range(&r,0,4);
    p[P_LRATE]=ss_range(&r,16,74);p[P_LWAVE]=ss_range(&r,0,1);p[P_LPHASE]=ss_range(&r,0,127);
    p[P_LFADE]=ss_range(&r,0,48);p[P_LSYNC]=ss_chance(&r,50)?ss_range(&r,2,7):0;p[P_LTRIG]=1;
    static const uint8_t bs_dest[]={1,7},keys_dest[]={1,2,4,7};
    p[SN_L2_DEST]=channel>=5u?keys_dest[ss_rand(&r)%NELEM(keys_dest)]:bs_dest[ss_rand(&r)%NELEM(bs_dest)];
    p[SN_L2_DEPTH]=ss_range(&r,-6,6);
    p[SN_L2_RATE]=ss_range(&r,14,68);p[SN_L2_WAVE]=ss_range(&r,0,1);p[SN_L2_SYNC]=ss_chance(&r,50)?ss_range(&r,2,7):0;
    p[SN_L2_PHASE]=ss_range(&r,0,127);p[SN_L2_FADE]=ss_range(&r,0,50);p[SN_L2_TRIG]=1;
    p[P_EG2_ATK]=ss_range(&r,0,28);p[P_EG2_DEC]=ss_range(&r,40,86);p[P_EG2_SUS]=ss_range(&r,0,70);p[P_EG2_REL]=ss_range(&r,30,68);

    int16_t k_tmix=p[SN_TMIX],k_tdrv=p[SN_TDRIVE],k_tton=p[SN_TTONE],k_twow=p[SN_TWOW],k_tflt=p[SN_TFLUT];
    int16_t k_bmix=p[SN_BMIX],k_bbit=p[SN_BBITS],k_brat=p[SN_BRATE],k_bton=p[SN_BTONE];
    snow_design_fx(channel,&r,p);
    if(channel>=5u){
        if(k_tmix>0){p[SN_TMIX]=k_tmix;p[SN_TDRIVE]=k_tdrv;p[SN_TTONE]=k_tton;p[SN_TWOW]=k_twow;p[SN_TFLUT]=k_tflt;}
        if(k_bmix>0){p[SN_BMIX]=k_bmix;p[SN_BBITS]=k_bbit;p[SN_BRATE]=k_brat;p[SN_BTONE]=k_bton;}
    }
    if(channel==4u){
        p[P_DIST]=bs_dist;p[P_DTYPE]=bs_dtype;p[P_DTONE]=bs_dtone;
        if(bs_rev>=0)p[P_REV]=bs_rev;
        if(bs_edflt>=0)p[P_ED_FLT]=bs_edflt;
    }

    /* Model:Cycles signature spacious stereo Delay + lush Reverb on SY and CH (clean headroom!) */
    if(channel>=5u){
        static const uint8_t rv_lo[8]={44,28,24,30,38,22,28,42},rv_hi[8]={74,56,48,58,68,46,56,70};
        static const uint8_t dl_lo[8]={14,16,32,24,34,36,18,12},dl_hi[8]={40,44,62,54,66,64,46,38};
        uint32_t st=keys_style<0?1u:(uint32_t)keys_style;
        p[P_REV]=ss_range(&r,rv_lo[st],rv_hi[st]);
        p[P_DLY]=ss_range(&r,dl_lo[st],dl_hi[st]);
        p[SN_RSIZE]=ss_range(&r,st==0u||st==4u||st==7u?82:64,110);
        p[SN_RDAMP]=ss_range(&r,28,68);
        p[SN_RPRE]=ss_range(&r,4,28);
        p[SN_RTYPE]=ss_chance(&r,75)?ss_range(&r,1,2):0;
        p[SN_DSYNC]=ss_chance(&r,80)?ss_range(&r,5,8):0;
        p[SN_DTIME]=ss_range(&r,20,60);
        p[SN_DFB]=ss_range(&r,28,58);
        p[SN_DCOLOR]=ss_range(&r,56,102);
        p[SN_DWIDTH]=ss_range(&r,72,124);
        p[P_CHOR]=ss_range(&r,st==0u||st==7u?14:0,st==0u||st==7u?40:26);
        stattic_k2_style=(int8_t)st;
    }
    if(channel==6u)p[P_ED_FX]=stattic_keys_trim(0,p);
    if(channel==5u){p[P_REL]=stattic_base_value(t,P_REL);p[P_ED_FX]=stattic_keys_trim(1,p);}
    for(uint32_t id=0;id<P_COUNT;id++)if((mask[id/32u]>>(id%32u))&1u){
        const param_desc_t *d=id>=P_IA&&id<=P_IC?ins_desc(p[P_ITYPE],id-P_IA):track_desc(t,id);
        p[id]=(int16_t)clamp(p[id],d->min,d->max);
    }
}

/* Bold, expressive, immediately audible LFO modulation scenes (K3) — 8 distinct Cycles/IDM scenes!
 * Always keeps melodies in scale (P_LD_PIT = 0), drives real movement across filter, FM tone, amp, pan, delay! */
static void snow_design_lfo(uint32_t channel,uint32_t *r,int16_t *p)
{
    uint32_t sc=(uint32_t)ss_range(r,0,7);
    p[P_LRATE]=ss_range(r,20,86);p[P_LWAVE]=ss_range(r,0,4);p[P_LPHASE]=ss_range(r,0,127);
    p[P_LFADE]=ss_range(r,0,28);p[P_LSYNC]=ss_chance(r,80)?ss_range(r,2,8):0;
    p[P_LTRIG]=ss_range(r,0,1);p[P_LPOL]=0;p[P_ESYNC]=0;
    p[P_LD_PIT]=0;p[P_LD_FLT]=0;p[P_LD_SHP]=0;p[P_LD_AMP]=0;
    p[P_ED_PIT]=0;p[P_ED_FLT]=ss_range(r,-10,22);p[P_ED_SHP]=ss_range(r,-8,14);
    p[SN_L2_RATE]=ss_range(r,18,82);p[SN_L2_WAVE]=ss_range(r,0,4);
    p[SN_L2_PHASE]=ss_range(r,0,127);p[SN_L2_FADE]=ss_range(r,0,28);
    p[SN_L2_SYNC]=ss_chance(r,80)?ss_range(r,2,8):0;p[SN_L2_TRIG]=ss_range(r,0,1);
    p[SN_L2_DEST]=1;p[SN_L2_DEPTH]=0;
    for(uint32_t i=0;i<4u;i++){p[P_M1SRC+i*3u]=MS_LFO;p[P_M1DST+i*3u]=MD_CUT;p[P_M1AMT+i*3u]=0;}

    int32_t sgn=ss_chance(r,50)?1:-1;
    switch(sc){
    case 0:                                                          /* FILTER WOBBLE: strong rhythmic cutoff sweep */
        p[P_LWAVE]=ss_chance(r,60)?0:1;p[P_LSYNC]=ss_range(r,3,7);
        p[P_LD_FLT]=(int16_t)(sgn*ss_range(r,38,58));p[P_LD_SHP]=(int16_t)(-sgn*ss_range(r,18,34));
        p[SN_L2_DEST]=7;p[SN_L2_DEPTH]=(int16_t)(sgn*ss_range(r,30,52));
        p[P_M1DST]=MD_CUT;p[P_M1AMT]=(int16_t)(sgn*ss_range(r,24,44));
        break;
    case 1:                                                          /* FM TONE SWEEP: dramatic FM index morph */
        p[P_LWAVE]=ss_chance(r,50)?0:2;p[P_LSYNC]=ss_range(r,2,6);
        p[P_LD_SHP]=(int16_t)(sgn*ss_range(r,40,60));p[P_LD_FLT]=(int16_t)(sgn*ss_range(r,18,36));
        p[SN_L2_DEST]=1;p[SN_L2_DEPTH]=(int16_t)(sgn*ss_range(r,34,54));
        p[P_M1DST]=MD_E1;p[P_M1AMT]=(int16_t)(sgn*ss_range(r,28,48));
        break;
    case 2:                                                          /* TREMOLO / PULSE GATE: hypnotic rhythmic chop */
        p[P_LWAVE]=ss_chance(r,50)?3:ss_chance(r,50)?2:0;p[P_LSYNC]=ss_range(r,5,8);
        p[P_LD_AMP]=ss_range(r,36,58);p[P_LD_FLT]=(int16_t)(sgn*ss_range(r,20,38));
        p[SN_L2_DEST]=10;p[SN_L2_DEPTH]=ss_range(r,32,52);
        p[P_M1DST]=MD_PAN;p[P_M1AMT]=(int16_t)(sgn*ss_range(r,22,42));
        break;
    case 3:                                                          /* STEREO AUTO-PAN + SHIMMER */
        p[P_LWAVE]=ss_chance(r,65)?0:1;p[P_LSYNC]=ss_range(r,3,7);
        p[P_LD_SHP]=(int16_t)(sgn*ss_range(r,28,46));p[P_LD_FLT]=(int16_t)(-sgn*ss_range(r,26,44));
        p[SN_L2_DEST]=channel==4u?7:2;p[SN_L2_DEPTH]=(int16_t)(sgn*ss_range(r,28,48));
        p[P_M1DST]=MD_PAN;p[P_M1AMT]=(int16_t)(sgn*ss_range(r,42,60));
        p[P_M2DST]=MD_CUT;p[P_M2AMT]=(int16_t)(-sgn*ss_range(r,20,38));
        break;
    case 4:                                                          /* S&H STEPPED GLITCH: Autechre/Cycles stepped mod */
        p[P_LWAVE]=4;p[P_LSYNC]=ss_range(r,5,8);
        p[P_LD_FLT]=(int16_t)(sgn*ss_range(r,38,58));p[P_LD_SHP]=(int16_t)(-sgn*ss_range(r,34,54));
        p[SN_L2_WAVE]=4;p[SN_L2_DEST]=1;p[SN_L2_DEPTH]=(int16_t)(sgn*ss_range(r,32,52));
        p[P_M1SRC]=MS_SH;p[P_M1DST]=MD_PAN;p[P_M1AMT]=(int16_t)(sgn*ss_range(r,36,56));
        p[P_M2SRC]=MS_SH;p[P_M2DST]=MD_E1;p[P_M2AMT]=(int16_t)(-sgn*ss_range(r,26,46));
        break;
    case 5:                                                          /* SLOW CONTINUUM DRIFT: deep multi-bar bloom */
        p[P_LWAVE]=0;p[P_LSYNC]=ss_range(r,1,3);p[P_LFADE]=ss_range(r,12,36);
        p[P_LD_FLT]=(int16_t)(sgn*ss_range(r,36,54));p[P_LD_SHP]=(int16_t)(-sgn*ss_range(r,36,54));
        p[SN_L2_SYNC]=ss_range(r,1,4);p[SN_L2_DEST]=4;p[SN_L2_DEPTH]=(int16_t)(sgn*ss_range(r,30,50));
        p[P_M1SRC]=MS_SLEW;p[P_M1DST]=MD_PAN;p[P_M1AMT]=(int16_t)(sgn*ss_range(r,28,48));
        break;
    case 6:                                                          /* DUB FX THROW LFO: rhythmic delay/reverb swells */
        p[P_LWAVE]=ss_chance(r,55)?1:2;p[P_LSYNC]=ss_range(r,3,6);
        p[P_LD_FLT]=(int16_t)(sgn*ss_range(r,32,52));p[P_LD_AMP]=ss_range(r,18,34);
        p[SN_L2_DEST]=7;p[SN_L2_DEPTH]=(int16_t)(-sgn*ss_range(r,28,48));
        p[P_M1DST]=channel==4u?MD_REV:MD_DLY;p[P_M1AMT]=ss_range(r,34,56);
        p[P_M2DST]=MD_E1;p[P_M2AMT]=(int16_t)(sgn*ss_range(r,26,44));
        break;
    default:                                                         /* LIQUID CHOP & WARBLE: fast expressive motion */
        p[P_LWAVE]=ss_chance(r,50)?1:2;p[P_LSYNC]=ss_range(r,6,9);
        p[P_LD_FLT]=(int16_t)(sgn*ss_range(r,34,54));p[P_LD_AMP]=ss_range(r,28,48);
        p[P_LD_SHP]=(int16_t)(-sgn*ss_range(r,28,46));
        p[SN_L2_DEST]=channel==4u?1:2;p[SN_L2_DEPTH]=(int16_t)(sgn*ss_range(r,30,50));
        p[P_M1DST]=MD_CUT;p[P_M1AMT]=(int16_t)(sgn*ss_range(r,26,44));
        break;
    }
}

static void snow_design_sound(const track_t *t,uint32_t channel,uint32_t seed,const uint32_t *mask,int16_t *p)
{
    for(uint32_t id=0;id<P_COUNT;id++)p[id]=stattic_base_value(t,id);
    snow_design_sound_from(t,channel,seed,mask,p);
}

static void snow_design_section(track_t *t,uint32_t channel,uint32_t family,uint32_t *mask,int16_t *next)
{
    snow_family_mask(family,mask);
    if(!snow_sound_state[(uint32_t)(t-trk)%NTRK])snow_sound_state[(uint32_t)(t-trk)%NTRK]=rng()^fm1_ms^(channel+1u)*0x9e3779b9u;
    snow_sound_state[(uint32_t)(t-trk)%NTRK]+=0x9e3779b9u;
    if(family==FAM_EDIT)snow_design_sound_from(t,channel,snow_sound_state[(uint32_t)(t-trk)%NTRK],mask,next);
    else{
        uint32_t r=snow_sound_state[(uint32_t)(t-trk)%NTRK];
        if(family==FAM_LFO)snow_design_lfo(channel,&r,next);
        else{
            snow_design_fx(channel,&r,next);
            /* Deep, lush Model:Cycles / Boards of Canada spatial FX scenes on SY & CH (K4): up to 80% wet! */
            if(t==&trk[1]||t==&trk[2]){
                uint32_t sc=(uint32_t)ss_range(&r,0,7);
                next[SN_BMIX]=0;next[P_DIST]=0;next[P_IMIX]=0;next[P_SLCR]=0;next[P_DKSRC]=0;
                next[SN_TMIX]=0;next[SN_TDRIVE]=16;next[SN_TTONE]=86;next[SN_TWOW]=8;next[SN_TFLUT]=4;
                next[SN_DSYNC]=ss_range(&r,5,8);next[SN_DCOLOR]=ss_range(&r,54,104);next[SN_DWIDTH]=ss_range(&r,82,127);
                next[SN_RTYPE]=ss_chance(&r,75)?ss_range(&r,1,2):0;next[SN_RDAMP]=ss_range(&r,24,62);
                switch(sc){
                case 0:                                              /* DEEP CATHEDRAL HALL (up to 80% REV) */
                    next[P_REV]=ss_range(&r,72,102);next[SN_RSIZE]=ss_range(&r,96,122);next[SN_RPRE]=ss_range(&r,14,34);
                    next[P_DLY]=ss_range(&r,30,64);next[SN_DFB]=ss_range(&r,38,66);next[P_CHOR]=ss_range(&r,24,58);
                    break;
                case 1:                                              /* PING-PONG DUB ECHO (up to 80% DLY) */
                    next[P_DLY]=ss_range(&r,70,102);next[SN_DSYNC]=ss_chance(&r,50)?6:7;next[SN_DFB]=ss_range(&r,58,86);
                    next[SN_DWIDTH]=ss_range(&r,112,127);next[P_REV]=ss_range(&r,38,76);next[SN_RSIZE]=ss_range(&r,74,104);
                    next[P_CHOR]=ss_range(&r,12,44);
                    break;
                case 2:                                              /* DOTTED CYCLES ECHO (up to 80% DLY+REV) */
                    next[P_DLY]=ss_range(&r,72,102);next[SN_DSYNC]=ss_chance(&r,50)?7:8;next[SN_DFB]=ss_range(&r,60,84);
                    next[SN_DCOLOR]=ss_range(&r,46,82);next[P_REV]=ss_range(&r,52,88);next[SN_RSIZE]=ss_range(&r,82,110);
                    next[P_CHOR]=ss_range(&r,18,52);
                    break;
                case 3:                                              /* SHIMMERING PLATE (up to 80% REV+CHOR) */
                    next[P_REV]=ss_range(&r,70,102);next[SN_RTYPE]=2;next[SN_RSIZE]=ss_range(&r,92,120);
                    next[SN_RDAMP]=ss_range(&r,18,46);next[P_DLY]=ss_range(&r,36,74);next[SN_DFB]=ss_range(&r,44,72);
                    next[P_CHOR]=ss_range(&r,38,80);
                    break;
                case 4:                                              /* LUSH CHORUS CLOUD (up to 80% CHOR+REV) */
                    next[P_CHOR]=ss_range(&r,68,102);next[SN_CRATE]=ss_range(&r,12,38);next[SN_CDEPTH]=ss_range(&r,54,96);
                    next[SN_CFB]=ss_range(&r,10,36);next[P_REV]=ss_range(&r,54,92);next[P_DLY]=ss_range(&r,28,64);
                    break;
                case 5:                                              /* WARM TAPE DUB (up to 78% TAPE+DLY) */
                    next[SN_TMIX]=ss_range(&r,54,98);next[SN_TDRIVE]=ss_range(&r,14,34);next[SN_TTONE]=ss_range(&r,66,96);
                    next[SN_TWOW]=ss_range(&r,10,28);next[SN_TFLUT]=ss_range(&r,4,14);
                    next[P_DLY]=ss_range(&r,62,96);next[SN_DFB]=ss_range(&r,56,82);next[P_REV]=ss_range(&r,46,84);
                    break;
                case 6:                                              /* CONTINUUM BLOOM (deep 80% ambient wash) */
                    next[P_REV]=ss_range(&r,78,102);next[SN_RSIZE]=ss_range(&r,104,124);next[SN_RDAMP]=ss_range(&r,18,42);
                    next[P_DLY]=ss_range(&r,54,92);next[SN_DFB]=ss_range(&r,56,80);next[P_CHOR]=ss_range(&r,42,84);
                    next[SN_TMIX]=ss_range(&r,24,62);
                    break;
                default:                                             /* TIGHT DUB ROOM + TAPE (up to 65%) */
                    next[P_REV]=ss_range(&r,34,68);next[SN_RTYPE]=0;next[SN_RSIZE]=ss_range(&r,54,84);
                    next[P_DLY]=ss_range(&r,44,82);next[SN_DFB]=ss_range(&r,42,70);next[P_CHOR]=ss_range(&r,18,56);
                    next[SN_TMIX]=ss_range(&r,30,72);
                    break;
                }
            }else if(t==TDRUM){                                      /* DR shared space: tight clean room + subtle air */
                next[P_REV]=ss_range(&r,10,32);next[SN_RTYPE]=0;next[SN_RSIZE]=ss_range(&r,38,68);
                next[P_DLY]=0;next[P_CHOR]=ss_range(&r,0,16);next[SN_TMIX]=0;next[SN_BMIX]=0;next[P_DIST]=0;
            }else if(channel==4u){                                   /* BS: clean warmth, light room send, smooth ducking */
                next[P_REV]=ss_chance(&r,65)?ss_range(&r,0,10):ss_range(&r,10,26);
                next[P_DIST]=ss_chance(&r,45)?ss_range(&r,4,18):0;next[P_DTYPE]=0;   /* soft saturation only */
                next[P_DTONE]=ss_range(&r,-12,12);
                next[P_IMIX]=0;next[P_SLCR]=0;
                next[P_DKSRC]=ss_chance(&r,40)?(int16_t)(TRK_DRUM+1u):0;next[P_DKAMT]=ss_range(&r,16,44);
                next[P_DKREL]=ss_range(&r,44,76);
            }
        }
        for(uint32_t id=0;id<P_COUNT;id++)if((mask[id/32u]>>(id%32u))&1u){
            const param_desc_t *d=id>=P_IA&&id<=P_IC?ins_desc(next[P_ITYPE],id-P_IA):track_desc(t,id);
            next[id]=(int16_t)clamp(next[id],d->min,d->max);
        }
    }
}
