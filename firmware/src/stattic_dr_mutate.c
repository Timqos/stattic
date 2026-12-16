/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner) HOME 2 on DR: four knobs that mutate. K1 the low rhythm (kick, snare), K2 the top one
 * (hats, percussion), K3 the white keys' sounds, K4 the black keys'. A detent to the right: a small mutation (one or
 * two hits added, taken out, moved or onto another key; one or two sounds a step different); spun fast the steps
 * add up, to something new. To the left: back through that knob's own history, a detent at a time, and right again
 * the same way forward (redo) before new mutations. As every change, on the next bar. Each knob keeps its history
 * as the cells it changed (old and new); any other change of DR (a new pattern, new sounds, a pattern slot, undo,
 * a load) starts the histories anew */
#define ST_MUT_ROPS 128u
#define ST_MUT_SOPS 40u
typedef struct { uint32_t op[ST_MUT_ROPS]; uint16_t n,at; } st_mut_rhythm_t;     /* step | lane << 6 | old << 10 | new << 15 | first << 20 */
typedef struct { uint32_t old[ST_MUT_SOPS],nw[ST_MUT_SOPS]; uint8_t lane[ST_MUT_SOPS]; uint16_t n,at; } st_mut_sound_t;   /* lane | first << 7 */
static st_mut_rhythm_t st_mut_r[2] __attribute__((section(".pool")));
static st_mut_sound_t st_mut_s[2] __attribute__((section(".pool")));
static uint8_t stattic_dr_mutating;
static int8_t stattic_dr_turn;                          /* (the detents of the turn being prepared, HOME input) */
static void stattic_dr_hist_clear(void)
{
    st_mut_r[0].n=st_mut_r[0].at=st_mut_r[1].n=st_mut_r[1].at=0;
    st_mut_s[0].n=st_mut_s[0].at=st_mut_s[1].n=st_mut_s[1].at=0;
}
/* a cell: on | level << 1 | ratchet << 3 */
static uint32_t st_cell(const dstep_t *d,uint32_t l)
{
    return dstep_has(d,l)?1u|dstep_lvl(d,l)<<1|dstep_rat(d,l)<<3:0u;
}
static void st_cell_put(dstep_t *d,uint32_t l,uint32_t c)
{
    if(c&1u)dstep_set(d,l,(c>>1)&3u,(c>>3)&3u);else dstep_clr(d,l);
}
/* (the firmware has no memmove: down by k, front to back) */
static void st_mut_drop(void *a,uint32_t k,uint32_t n,uint32_t size)
{
    uint8_t *b=(uint8_t *)a;
    for(uint32_t i=0;i<(n-k)*size;i++)b[i]=b[i+k*size];
}
/* the ring: room for m more ops, the oldest whole groups dropped */
static void st_mut_r_room(st_mut_rhythm_t *h,uint32_t m)
{
    while(h->n+m>ST_MUT_ROPS&&h->n){
        uint32_t k=1;while(k<h->n&&!((h->op[k]>>20)&1u))k++;
        st_mut_drop(h->op,k,h->n,4u);h->n=(uint16_t)(h->n-k);h->at=(uint16_t)(h->at>k?h->at-k:0u);
    }
}
static void st_mut_s_room(st_mut_sound_t *h,uint32_t m)
{
    while(h->n+m>ST_MUT_SOPS&&h->n){
        uint32_t k=1;while(k<h->n&&!(h->lane[k]&0x80u))k++;
        st_mut_drop(h->old,k,h->n,4u);st_mut_drop(h->nw,k,h->n,4u);st_mut_drop(h->lane,k,h->n,1u);
        h->n=(uint16_t)(h->n-k);h->at=(uint16_t)(h->at>k?h->at-k:0u);
    }
}
/* one rhythm op into the group being made (cells changed on p, the ring told) */
static uint32_t st_mut_buf[16],st_mut_nbuf;
static void st_mut_set(stattic_pattern_t *p,uint32_t s,uint32_t l,uint32_t c)
{
    uint32_t o=st_cell(&p->drum[s],l);
    if(o==c||st_mut_nbuf>=16u)return;
    st_cell_put(&p->drum[s],l,c);
    st_mut_buf[st_mut_nbuf++]=s|l<<6|o<<10|c<<15;
}
static uint32_t st_role_count(const stattic_pattern_t *p,uint32_t len,uint32_t cat)
{
    uint32_t n=0;
    for(uint32_t s=0;s<len;s++)for(uint32_t k=0;k<ST_CAT_NL[cat];k++)if(dstep_has(&p->drum[s],ST_CAT_LANES[cat][k]))n++;
    return n;
}
static int st_role_lane_at(const stattic_pattern_t *p,uint32_t s,uint32_t cat)   /* the role's key hit at s, -1 none */
{
    for(uint32_t k=0;k<ST_CAT_NL[cat];k++)if(dstep_has(&p->drum[s],ST_CAT_LANES[cat][k]))return ST_CAT_LANES[cat][k];
    return -1;
}
/* a key for a new hit of the role at s: the key the bar's hits nearby use (the motif), else one of the role's */
static uint32_t st_mut_key(const stattic_pattern_t *p,uint32_t len,uint32_t s,uint32_t cat,uint32_t *r)
{
    if(cat==0u)return 0u;
    if(cat==1u)return snow_prob(r,75)?4u:2u;
    if(snow_prob(r,65))for(uint32_t d=1;d<8u;d++){
        int32_t a=(int32_t)s-(int32_t)d,b=(int32_t)(s+d);int l;
        if(a>=0&&(l=st_role_lane_at(p,(uint32_t)a,cat))>=0)return (uint32_t)l;
        if(b<(int32_t)len&&(l=st_role_lane_at(p,(uint32_t)b,cat))>=0)return (uint32_t)l;
    }
    return ST_CAT_LANES[cat][snow_int(r,0,ST_CAT_NL[cat]-1u)];
}
/* one small mutation of role cat: a hit added, taken out, moved, onto another key, or its level */
static void st_mut_role(stattic_pattern_t *p,uint32_t len,uint32_t cat,uint32_t *r)
{
    static const uint8_t lo[4]={3,2,4,1},hi[4]={12,10,28,14};   /* (hits a two bars: the bounds) */
    uint32_t bars=(len+15u)/16u,n=st_role_count(p,len,cat),min=lo[cat]*bars/2u,max=hi[cat]*bars/2u;
    uint8_t hits[NSTEP];uint32_t nh=0;
    for(uint32_t s=0;s<len;s++)if(st_role_lane_at(p,s,cat)>=0)hits[nh++]=(uint8_t)s;
    uint32_t kind=snow_int(r,0,99);                     /* add 30, remove 25, move 25, key 15, level 5 */
    if(n>=max&&kind<30u)kind=30u+snow_int(r,0,49);      /* (full: no more) */
    if((n<=min||!nh)&&kind>=30u&&kind<55u)kind=snow_int(r,0,29);   /* (sparse: no fewer) */
    if(!nh)kind=0;
    if(kind<30u){                                       /* add */
        for(uint32_t t=0;t<12u;t++){
            uint32_t s=snow_int(r,0,len-1u),i=s%16u;
            if(cat==0u&&(i&1u)&&snow_prob(r,70))continue;   /* (the kick: mostly on the eighths) */
            if(cat==1u&&(i==4u||i==12u))continue;
            if(st_role_lane_at(p,s,cat)>=0)continue;
            uint32_t lv=cat==0u?(snow_prob(r,60)?LV_NORM:LV_SOFT):cat==1u?(snow_prob(r,70)?LV_GHOST:LV_SOFT):
                        snow_prob(r,50)?LV_SOFT:snow_prob(r,50)?LV_NORM:LV_GHOST;
            st_mut_set(p,s,st_mut_key(p,len,s,cat,r),1u|lv<<1);return;
        }
        return;
    }
    uint32_t s=hits[snow_int(r,0,nh-1u)],i=s%16u,l=(uint32_t)st_role_lane_at(p,s,cat),c=st_cell(&p->drum[s],l);
    int keep=(cat==0u&&i==0u)||(cat==1u&&l==2u&&(i==4u||i==12u));   /* (the downbeat's kick, the backbeat) */
    if(kind<55u){if(!keep)st_mut_set(p,s,l,0);return;}  /* remove */
    if(kind<80u){                                       /* move: a step or two, in its bar */
        if(keep)return;
        int32_t d=snow_prob(r,50)?1:2;if(snow_prob(r,50))d=-d;
        int32_t t=(int32_t)s+d;
        if(t<0||t>=(int32_t)len||(uint32_t)t/16u!=s/16u||st_role_lane_at(p,(uint32_t)t,cat)>=0)return;
        if(cat==1u&&((uint32_t)t%16u==4u||(uint32_t)t%16u==12u))return;
        st_mut_set(p,s,l,0);st_mut_set(p,(uint32_t)t,l,cat==0u?c&~(3u<<3):c);return;
    }
    if(kind<95u){                                       /* another key */
        if(ST_CAT_NL[cat]<2u||keep)return;
        uint32_t nl;do nl=ST_CAT_LANES[cat][snow_int(r,0,ST_CAT_NL[cat]-1u)];while(nl==l);
        st_mut_set(p,s,l,0);st_mut_set(p,s,nl,c);return;
    }
    {                                                   /* its level */
        static const uint8_t next[4]={LV_SOFT,LV_SOFT,LV_NORM,LV_NORM};
        uint32_t lv=(c>>1)&3u,nv=snow_prob(r,50)?next[lv]:lv==LV_NORM?LV_SOFT:LV_GHOST;
        st_mut_set(p,s,l,(c&~(3u<<1))|nv<<1);
    }
}
static void st_mut_r_apply(stattic_pattern_t *p,uint32_t op,int fwd)
{
    st_cell_put(&p->drum[op&63u],(op>>6)&15u,fwd?(op>>15)&31u:(op>>10)&31u);
}
/* knob 0 low rhythm, 1 top, 2 white sounds, 3 black; turn: detents (- back); 0: nothing to do */
static uint32_t stattic_dr_mutate(stattic_snapshot_t *x,uint32_t knob,int32_t turn,uint32_t len,uint32_t *r)
{
    uint32_t what=0,steps=(uint32_t)(turn<0?-turn:turn),strong=steps>=3u?1u:0u;
    if(!len)len=1;
    if(knob<2u){
        st_mut_rhythm_t *h=&st_mut_r[knob];
        for(uint32_t k=0;k<steps;k++){
            if(turn<0){                                 /* back: the last group undone */
                if(!h->at)break;
                do{h->at--;st_mut_r_apply(&x->pattern,h->op[h->at],0);}while(h->at&&!((h->op[h->at]>>20)&1u));
                what=ST_CHANGE_PATTERN;continue;
            }
            if(h->at<h->n){                             /* forward again: the next group redone */
                do{st_mut_r_apply(&x->pattern,h->op[h->at],1);h->at++;}while(h->at<h->n&&!((h->op[h->at]>>20)&1u));
                what=ST_CHANGE_PATTERN;continue;
            }
            st_mut_nbuf=0;
            uint32_t ops=snow_int(r,1,2)+strong;
            for(uint32_t j=0;j<24u&&st_mut_nbuf<ops*2u;j++){
                uint32_t before=st_mut_nbuf,cat=knob==0u?(snow_prob(r,45)?0u:1u):(snow_prob(r,55)?2u:3u);
                st_mut_role(&x->pattern,len,cat,r);
                if(st_mut_nbuf>before&&st_mut_nbuf>=ops)break;
            }
            if(!st_mut_nbuf)continue;
            st_mut_r_room(h,st_mut_nbuf);
            for(uint32_t j=0;j<st_mut_nbuf;j++)h->op[h->n++]=st_mut_buf[j]|(j?0u:1u<<20);
            h->at=h->n;what=ST_CHANGE_PATTERN;
        }
        return what;
    }
    st_mut_sound_t *h=&st_mut_s[knob-2u];
    uint32_t set=knob==2u?ST_WHITE_LANES:ST_BLACK_LANES;
    for(uint32_t k=0;k<steps;k++){
        if(turn<0){
            if(!h->at)break;
            do{h->at--;x->dna[h->lane[h->at]&15u]=h->old[h->at];}while(h->at&&!(h->lane[h->at]&0x80u));
            what=ST_CHANGE_SHOTS;continue;
        }
        if(h->at<h->n){
            do{x->dna[h->lane[h->at]&15u]=h->nw[h->at];h->at++;}while(h->at<h->n&&!(h->lane[h->at]&0x80u));
            what=ST_CHANGE_SHOTS;continue;
        }
        uint32_t lanes=snow_prob(r,30)?2u:1u,done=0,used=0;
        st_mut_s_room(h,lanes);
        for(uint32_t j=0;j<lanes;j++){
            uint32_t l;do l=snow_int(r,0,15);while(!((set>>l)&1u)||((used>>l)&1u));used|=1u<<l;
            uint32_t o=x->dna[l],g=o;
            for(uint32_t t=0;t<8u;t++){                 /* (two steps may cancel; never a silent or blaring one) */
                uint32_t m=stattic_dna_mutate(o,2u+strong,r);int32_t lv=m==o?0:stattic_dna_level(l,m);
                if(m!=o&&lv>=-24&&lv<=18){g=m;break;}
            }
            if(g==o)continue;
            x->dna[l]=g;h->old[h->n]=o;h->nw[h->n]=g;h->lane[h->n]=(uint8_t)(l|(done?0u:0x80u));h->n++;done++;
        }
        if(done){h->at=h->n;what=ST_CHANGE_SHOTS;}
    }
    return what;
}
