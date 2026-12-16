/* SPDX-License-Identifier: GPL-3.0-only */
/* (2026-12-16, the owner) HOME 2 on DR: four knobs that mutate. K1 the rhythm of kick and snare, K2 of hat and
 * percussion: a detent a small change (a hit added, taken out, moved, made the other drum of the pair, put on
 * another lane of its drum, louder or softer; now and then a parameter lock of those drums' steps added, changed
 * or taken away), on the next bar, as every rhythm change; spun fast (three detents at once and more) both drums
 * of the knob written anew as a phrase (stattic_dr_phrase.c), K2 with a new echo. K3 the sounds of kick and
 * snare, K4 of hat and percussion: a detent both a little other, at once (not on the bar). To the left each knob
 * goes back through its own history a detent at a time, and right again the same way forward (redo) before it
 * mutates anew. Any other change of DR (a new pattern, new sounds, a pattern slot, undo, a load) starts the
 * histories anew.
 * The rhythm knobs' history: groups framed [0xE0000000|n] ops [0xF0000000|n] (n: the ops' words). An op: a cell
 * (step | lane << 6 | old << 10 | new << 15, a cell: on | level << 1 | ratchet << 3), or three words: 0x00200000 |
 * slot, the lock before, after (plock_t as a word); or 0x00400000 | id, the parameter before, after */
#define ST_MUT_ROPS 192u
#define ST_MUT_SOPS 96u
typedef struct { uint32_t op[ST_MUT_ROPS]; uint16_t n,at; } st_mut_rhythm_t;
typedef struct { uint32_t x[ST_MUT_SOPS]; uint8_t lane[ST_MUT_SOPS]; uint16_t n,at; } st_mut_sound_t;   /* x: old ^ new (back and forward the same);
                                                  * lane: the genome word | first << 7 */
static st_mut_rhythm_t st_mut_r[2] __attribute__((section(".pool")));
static st_mut_sound_t st_mut_s[2];   /* (.bss: the pool keeps its 8 KiB spare) */
static uint32_t st_mut_buf[160] __attribute__((section(".pool")));
static uint32_t st_mut_nbuf;
static void stattic_dr_hist_clear(void)
{
    st_mut_r[0].n=st_mut_r[0].at=st_mut_r[1].n=st_mut_r[1].at=0;
    st_mut_s[0].n=st_mut_s[0].at=st_mut_s[1].n=st_mut_s[1].at=0;
}
static uint32_t st_cell(const dstep_t *d,uint32_t l)
{
    return dstep_has(d,l)?1u|dstep_lvl(d,l)<<1|dstep_rat(d,l)<<3:0u;
}
static void st_cell_put(dstep_t *d,uint32_t l,uint32_t c)
{
    if(c&1u)dstep_set(d,l,(c>>1)&3u,(c>>3)&3u);else dstep_clr(d,l);
}
static uint32_t st_lock_word(plock_t k){return (uint32_t)k.step|(uint32_t)k.param<<8|(uint32_t)(uint16_t)k.val<<16;}
static plock_t st_word_lock(uint32_t w){return (plock_t){(uint8_t)w,(uint8_t)(w>>8),(int16_t)(uint16_t)(w>>16)};}
static uint32_t st_op_words(uint32_t w){return w&0x00600000u?3u:1u;}
/* one op onto x, forward (new) or back (old) */
static void st_op_apply(stattic_snapshot_t *x,const uint32_t *o,int fwd)
{
    if(o[0]&0x00200000u){x->pattern.lock[o[0]&31u]=st_word_lock(fwd?o[2]:o[1]);return;}
    if(o[0]&0x00400000u){x->p[o[0]&0xFFFFu]=(int16_t)(fwd?o[2]:o[1]);return;}
    st_cell_put(&x->pattern.drum[o[0]&63u],(o[0]>>6)&15u,fwd?(o[0]>>15)&31u:(o[0]>>10)&31u);
}
/* the group's ops (words a .. a+n) onto x: forward in order, back in reverse */
static void st_group_apply(stattic_snapshot_t *x,const uint32_t *a,uint32_t n,int fwd)
{
    uint32_t k=0;
    for(uint32_t i=0;i<n;i+=st_op_words(a[i]))k++;
    if(fwd){for(uint32_t i=0;i<n;i+=st_op_words(a[i]))st_op_apply(x,a+i,1);return;}
    while(k){                                                   /* (back: the k-th op from the start, k falling) */
        uint32_t i=0;for(uint32_t j=1;j<k;j++)i+=st_op_words(a[i]);
        st_op_apply(x,a+i,0);k--;
    }
}
/* the ops gathered (st_mut_buf) as a new group at the history's end; the oldest groups make room */
static void st_mut_commit(st_mut_rhythm_t *h)
{
    uint32_t n=st_mut_nbuf;
    if(!n)return;
    if(n+2u>ST_MUT_ROPS){h->n=h->at=0;return;}
    while(h->n+n+2u>ST_MUT_ROPS){
        uint32_t k=(h->op[0]&0xFFFFu)+2u;
        for(uint32_t i=0;i+k<h->n;i++)h->op[i]=h->op[i+k];
        h->n=(uint16_t)(h->n-k);h->at=(uint16_t)(h->at>k?h->at-k:0u);
    }
    h->op[h->n++]=0xE0000000u|n;
    for(uint32_t i=0;i<n;i++)h->op[h->n++]=st_mut_buf[i];
    h->op[h->n++]=0xF0000000u|n;
    h->at=h->n;
}
static void st_mut_cell(stattic_pattern_t *p,uint32_t s,uint32_t l,uint32_t c)
{
    uint32_t o=st_cell(&p->drum[s],l);
    if(o==c||st_mut_nbuf+1u>NELEM(st_mut_buf))return;
    st_cell_put(&p->drum[s],l,c);
    st_mut_buf[st_mut_nbuf++]=s|l<<6|o<<10|c<<15;
}
static void st_mut_lock(stattic_pattern_t *p,uint32_t slot,plock_t nw)
{
    plock_t o=p->lock[slot];
    if(st_lock_word(o)==st_lock_word(nw)||st_mut_nbuf+3u>NELEM(st_mut_buf))return;
    p->lock[slot]=nw;
    st_mut_buf[st_mut_nbuf++]=0x00200000u|slot;st_mut_buf[st_mut_nbuf++]=st_lock_word(o);st_mut_buf[st_mut_nbuf++]=st_lock_word(nw);
}
static void st_mut_param(int16_t *pp,uint32_t id,int16_t v)
{
    if(pp[id]==v||st_mut_nbuf+3u>NELEM(st_mut_buf))return;
    st_mut_buf[st_mut_nbuf++]=0x00400000u|id;st_mut_buf[st_mut_nbuf++]=(uint32_t)(uint16_t)pp[id];st_mut_buf[st_mut_nbuf++]=(uint32_t)(uint16_t)v;
    pp[id]=v;
}
static int st_lane_of(const stattic_pattern_t *p,uint32_t s,uint32_t cat)     /* the drum's lane hit at s, -1 none */
{
    for(uint32_t l=0;l<16u;l++)if(ST_LANE_CATEGORY[l]==cat&&dstep_has(&p->drum[s],l))return (int)l;
    return -1;
}
static uint32_t st_other_lane(uint32_t cat,uint32_t not,uint32_t *r)
{
    uint8_t l[16];uint32_t n=0;
    for(uint32_t i=0;i<16u;i++)if(ST_LANE_CATEGORY[i]==cat&&i!=not)l[n++]=(uint8_t)i;
    return n?l[snow_int(r,0,n-1u)]:not;
}
static uint32_t st_lane_for(const stattic_pattern_t *p,uint32_t len,uint32_t s,uint32_t cat)   /* a lane the drum uses nearby */
{
    for(uint32_t d=1;d<len;d++){
        int l;
        if(s>=d&&(l=st_lane_of(p,s-d,cat))>=0)return (uint32_t)l;
        if(s+d<len&&(l=st_lane_of(p,s+d,cat))>=0)return (uint32_t)l;
    }
    static const uint8_t base[4]={0,2,4,13};
    return base[cat&3u];
}
/* (2026-12-16 14:35, the owner: "from 120 BPM quarter notes mixed into the rhythms, not everything in quarters")
 * one drum, for a stretch (a bar or half of one), played on the quarter notes: a hit on each beat (or every other
 * one), its other hits there out. A quarter is 4 steps at 1/16, 3 at 8T, 2 at 1/8 */
static uint32_t st_quarter_steps(int32_t div){return div==2?4u:div==4?3u:div==1?2u:div==3?8u:div==5?6u:1u;}
static void st_mut_quarters(stattic_pattern_t *p,uint32_t len,uint32_t cat,uint32_t q,uint32_t *r)
{
    if(q<2u||len<2u*q)return;
    uint32_t span=snow_prob(r,55)?4u*q:2u*q,n=(len+span-1u)/span,start=snow_int(r,0,n-1u)*span,every=snow_prob(r,70)?1u:2u;
    uint32_t lane=st_lane_for(p,len,start,cat);
    for(uint32_t s=start;s<start+span&&s<len;s++){
        int l=st_lane_of(p,s,cat);
        int beat=((s-start)%q)==0u&&(((s-start)/q)%every)==0u;
        if(beat){if(l<0)st_mut_cell(p,s,lane,1u|(uint32_t)(s==start?LV_NORM:snow_prob(r,70)?LV_NORM:LV_SOFT)<<1);}
        else if(l>=0&&!(cat==0u&&s==0u))st_mut_cell(p,s,(uint32_t)l,0);
    }
}
/* a new beat's quarter notes (from 120 BPM): each drum of which now and then a stretch on the beats */
static void stattic_dr_quarter_mix(stattic_pattern_t *p,uint32_t len,uint32_t which,int32_t div,uint32_t *r)
{
    if(song.g[G_BPM]<120)return;
    for(uint32_t c=0;c<4u;c++)if((which>>c)&1u&&snow_prob(r,30)){
        st_mut_quarters(p,len,c,st_quarter_steps(div),r);
        if(snow_prob(r,25))st_mut_quarters(p,len,c,st_quarter_steps(div),r);
    }
}
/* one small change of the pair c0, c0+1 (kick and snare, or hat and percussion) */
static void st_mut_pair(stattic_snapshot_t *x,const track_t *t,uint32_t len,uint32_t c0,uint32_t *r)
{
    stattic_pattern_t *p=&x->pattern;
    uint32_t cat=c0+(uint32_t)snow_prob(r,50),other=c0+c0+1u-cat,kind=snow_int(r,0,99);
    if(song.g[G_BPM]>=120&&snow_prob(r,12)){st_mut_quarters(p,len,cat,st_quarter_steps(x->p[P_SDIV]),r);return;}   /* (quarter notes mixed in) */
    uint8_t hits[NSTEP];uint32_t nh=0;
    for(uint32_t s=0;s<len;s++)if(st_lane_of(p,s,cat)>=0)hits[nh++]=(uint8_t)s;
    if(kind>=82u){                                              /* a parameter lock of the pair's steps */
        uint32_t which=3u<<c0,slot=NLOCK;
        if(kind<92u){                                           /* (added) */
            for(uint32_t tr=0;tr<12u;tr++){
                uint32_t s=snow_int(r,0,len-1u),c=stattic_dr_cats(&p->drum[s])&which,taken=0;
                if(!c)continue;
                for(uint32_t i=0;i<NLOCK;i++)taken|=p->lock[i].step==s;
                if(taken)continue;
                for(slot=0;slot<NLOCK&&p->lock[slot].step!=LOCK_FREE;slot++);
                if(slot<NLOCK){uint32_t cc=c&(1u<<cat)?cat:other;st_mut_lock(p,slot,stattic_dr_lock_make(t,x->p,s,cc,r));}
                return;
            }
            return;
        }
        uint8_t mine[NLOCK];uint32_t nm=0;
        for(uint32_t i=0;i<NLOCK;i++)if(p->lock[i].step<len&&stattic_dr_cats(&p->drum[p->lock[i].step])&which)mine[nm++]=(uint8_t)i;
        if(!nm)return;
        slot=mine[snow_int(r,0,nm-1u)];
        if(kind<97u){uint32_t cc=stattic_dr_cats(&p->drum[p->lock[slot].step])&(1u<<cat)?cat:other;st_mut_lock(p,slot,stattic_dr_lock_make(t,x->p,p->lock[slot].step,cc,r));}   /* (changed) */
        else{plock_t f=p->lock[slot];f.step=LOCK_FREE;st_mut_lock(p,slot,f);}   /* (taken away) */
        return;
    }
    if(kind<30u||!nh){                                          /* add: mostly where no drum plays */
        for(uint32_t tr=0;tr<16u;tr++){
            uint32_t s=snow_int(r,0,len-1u);
            if(st_lane_of(p,s,cat)>=0)continue;
            if(dstep_mask(&p->drum[s])&&snow_prob(r,80))continue;
            uint32_t lv=snow_prob(r,55)?LV_NORM:snow_prob(r,60)?LV_SOFT:LV_GHOST;
            st_mut_cell(p,s,st_lane_for(p,len,s,cat),1u|lv<<1);return;
        }
        return;
    }
    uint32_t s=hits[snow_int(r,0,nh-1u)],l=(uint32_t)st_lane_of(p,s,cat),c=st_cell(&p->drum[s],l);
    if(kind<50u){if(!(cat==0u&&s==0u))st_mut_cell(p,s,l,0);return;}   /* remove (the first kick stays) */
    if(kind<64u){                                               /* move a step or two */
        if(cat==0u&&s==0u)return;
        int32_t d=snow_prob(r,60)?1:2;if(snow_prob(r,50))d=-d;
        int32_t to=(int32_t)s+d;
        if(to<0||to>=(int32_t)len||st_lane_of(p,(uint32_t)to,cat)>=0)return;
        st_mut_cell(p,s,l,0);st_mut_cell(p,(uint32_t)to,l,c&~(3u<<3));return;
    }
    if(kind<74u){                                               /* the other drum of the pair */
        if(cat==0u&&s==0u)return;
        st_mut_cell(p,s,l,0);st_mut_cell(p,s,st_lane_for(p,len,s,other),c&~(3u<<3));return;
    }
    if(kind<79u){uint32_t nl=st_other_lane(cat,l,r);if(nl!=l){st_mut_cell(p,s,l,0);st_mut_cell(p,s,nl,c);}return;}   /* another lane */
    {                                                           /* its level */
        static const uint8_t up[4]={LV_HARD,LV_SOFT,LV_NORM,LV_NORM};
        uint32_t lv=(c>>1)&3u,nv=snow_prob(r,50)?up[lv]:lv==LV_NORM?LV_SOFT:LV_GHOST;
        st_mut_cell(p,s,l,(c&~(3u<<1))|nv<<1);
    }
}
static uint32_t stattic_dr_hist_pos(uint32_t knob)          /* (the knob's place in its history: the steps behind it) */
{
    uint32_t n=0;
    if(knob<2u){const st_mut_rhythm_t *h=&st_mut_r[knob];for(uint32_t i=0;i<h->at;n++)i+=(h->op[i]&0xFFFFu)+2u;}
    else{const st_mut_sound_t *h=&st_mut_s[(knob-2u)&1u];for(uint32_t i=0;i<h->at;i++)n+=(h->lane[i]>>7)&1u;}
    return n;
}
/* K1, K2: turn detents (- back); returns ST_CHANGE_PATTERN | ST_CHANGE_SOUND when x changed */
static uint32_t stattic_dr_mutate(stattic_snapshot_t *x,const track_t *t,uint32_t knob,int32_t turn,uint32_t len,uint32_t *r)
{
    st_mut_rhythm_t *h=&st_mut_r[knob&1u];
    uint32_t what=0,steps=(uint32_t)(turn<0?-turn:turn),c0=knob?2u:0u;
    if(!len)len=1;
    if(turn>=3&&h->at==h->n){                                   /* spun fast: both drums written anew */
        static struct { dstep_t drum[NSTEP];plock_t lock[NLOCK]; } before __attribute__((section(".pool")));   /* (what a regen touches) */
        memcpy(before.drum,x->pattern.drum,sizeof before.drum);memcpy(before.lock,x->pattern.lock,sizeof before.lock);
        int16_t sub=x->p[SN_SUB],mix=x->p[SN_MIX];
        stattic_dr_phrase(&x->pattern,len,3u<<c0,(uint32_t)clamp(x->p[SN_G_DENS],0,100),(uint32_t)clamp(x->p[SN_G_COMPLEX],0,100),r);
        stattic_dr_quarter_mix(&x->pattern,len,3u<<c0,x->p[P_SDIV],r);
        stattic_dr_locks(t,&x->pattern,x->p,3u<<c0,len,r);
        if(knob)stattic_dr_echo(x->p,r);
        st_mut_nbuf=0;
        int full=0;
        for(uint32_t s=0;s<NSTEP&&!full;s++)for(uint32_t l=0;l<16u;l++){
            uint32_t o=st_cell(&before.drum[s],l),c=st_cell(&x->pattern.drum[s],l);
            if(o==c)continue;
            if(st_mut_nbuf+1u>NELEM(st_mut_buf)){full=1;break;}
            st_mut_buf[st_mut_nbuf++]=s|l<<6|o<<10|c<<15;
        }
        for(uint32_t i=0;i<NLOCK&&!full;i++)if(st_lock_word(before.lock[i])!=st_lock_word(x->pattern.lock[i])){
            if(st_mut_nbuf+3u>NELEM(st_mut_buf)){full=1;break;}
            st_mut_buf[st_mut_nbuf++]=0x00200000u|i;st_mut_buf[st_mut_nbuf++]=st_lock_word(before.lock[i]);st_mut_buf[st_mut_nbuf++]=st_lock_word(x->pattern.lock[i]);
        }
        if(knob&&!full){int16_t ns=x->p[SN_SUB],nm=x->p[SN_MIX];x->p[SN_SUB]=sub;x->p[SN_MIX]=mix;st_mut_param(x->p,SN_SUB,ns);st_mut_param(x->p,SN_MIX,nm);}
        if(full){st_mut_nbuf=0;h->n=h->at=0;}                  /* (too much to keep: the history anew from here) */
        else st_mut_commit(h);
        return ST_CHANGE_PATTERN|ST_CHANGE_SOUND;
    }
    for(uint32_t k=0;k<steps;k++){
        if(turn<0){                                             /* back: the last group undone */
            if(!h->at)break;
            uint32_t n=h->op[h->at-1u]&0xFFFFu;
            st_group_apply(x,h->op+h->at-1u-n,n,0);h->at=(uint16_t)(h->at-n-2u);
            what=ST_CHANGE_PATTERN|ST_CHANGE_SOUND;continue;
        }
        if(h->at<h->n){                                         /* forward again: the next group redone */
            uint32_t n=h->op[h->at]&0xFFFFu;
            st_group_apply(x,h->op+h->at+1u,n,1);h->at=(uint16_t)(h->at+n+2u);
            what=ST_CHANGE_PATTERN|ST_CHANGE_SOUND;continue;
        }
        st_mut_nbuf=0;
        uint32_t ops=snow_int(r,1,2);
        for(uint32_t j=0;j<24u&&st_mut_nbuf<ops;j++)st_mut_pair(x,t,len,c0,r);
        if(!st_mut_nbuf)continue;
        st_mut_commit(h);what=ST_CHANGE_PATTERN|ST_CHANGE_SOUND;
    }
    return what;
}
/* K3, K4: the sounds of the pair (kick and snare, hat and percussion), on dna (the live one: at once). The history
 * keeps the genome words changed (word index | first of its group << 7) */
static int stattic_dr_sounds(uint32_t *dna,uint32_t knob,int32_t turn,uint32_t *r)
{
    st_mut_sound_t *h=&st_mut_s[knob&1u];
    uint32_t steps=(uint32_t)(turn<0?-turn:turn),c0=knob?2u:0u,strong=steps>=3u?1u:0u;int did=0;
    for(uint32_t k=0;k<steps;k++){
        if(turn<0){
            if(!h->at)break;
            do{h->at--;dna[h->lane[h->at]&15u]^=h->x[h->at];}while(h->at&&!(h->lane[h->at]&0x80u));
            did=1;continue;
        }
        if(h->at<h->n){
            do{dna[h->lane[h->at]&15u]^=h->x[h->at];h->at++;}while(h->at<h->n&&!(h->lane[h->at]&0x80u));
            did=1;continue;
        }
        while(h->n+6u>ST_MUT_SOPS&&h->n){                         /* (room: the oldest groups out) */
            uint32_t m=1;while(m<h->n&&!(h->lane[m]&0x80u))m++;
            for(uint32_t i=0;i+m<h->n;i++){h->x[i]=h->x[i+m];h->lane[i]=h->lane[i+m];}
            h->n=(uint16_t)(h->n-m);h->at=(uint16_t)(h->at>m?h->at-m:0u);
        }
        h->n=h->at;
        uint32_t done=0;
        for(uint32_t c=c0;c<c0+2u;c++){
            st_gene_t o=st_gene_get(dna,c),g=o;
            if(strong&&st_x32(r)%3u==0u)g=stattic_dna_new(c,r);   /* (15:14, the owner: variety: spun fast, now and then
                                                                     * a drum anew, of any of its kinds) */
            else if(!stattic_dna_mutate(c,&g,2u+strong,r))continue;
            for(uint32_t w=0;w<3u;w++)if(g.w[w]!=o.w[w]){
                uint32_t i=c+4u*w;
                dna[i]=g.w[w];h->x[h->n]=o.w[w]^g.w[w];h->lane[h->n]=(uint8_t)(i|(done?0u:0x80u));h->n++;done++;
            }
        }
        if(done){h->at=h->n;did=1;}
    }
    return did;
}
