/* STKJ08 actual selected-sample integration. No waveform/media modification.
 * The original bank relocator and six-argument voice initializer still run.
 */
#include "subtitle.h"
#ifndef PACK_BYTES
#error PACK_BYTES required
#endif
#define WORD(a) (*(volatile u32 *)(a))
#define BYTE(a) (*(volatile u8 *)(a))
#define HALF(a) (*(volatile unsigned short *)(a))
#ifndef TVC_PACK_ADDRESS
#define TVC_PACK_ADDRESS 0x90010000u
#endif
#define PACK ((const u8 *)TVC_PACK_ADDRESS)
#define POOL 0x804282a0u
#define BANKS 32u
#define NODES 96u
typedef u32 (*Disable)(void);
typedef void (*Restore)(u32);
typedef void (*BankLoad)(u32,void *);
typedef void (*VoiceInit)(void *,const void *,const void *,const void *,const void *,const void *);
struct Bank {u32 generation,resource,dpk,table,count;};
struct Voice {u32 instance,descriptor,voice,resource,trigger,generation,bank,cursor,active,seen,live;};
struct VoiceState {u32 magic,instance,starts,stops,registered,live,selected,rejected;};
volatile struct VoiceState tvc_voice_state;
static struct Bank banks[BANKS];
static struct Voice voices[NODES];

static int memory(u32 a,u32 n){
    return (a>=0x80000000u && a<0x81800000u && n<=0x81800000u-a) ||
        (a>=0x90000000u && a<0x94000000u && n<=0x94000000u-a);
}
static void init(void){
    u32 i;
    if(tvc_voice_state.magic==0x54564331u)return;
    for(i=0;i<BANKS;i++)banks[i].generation=0;
    for(i=0;i<NODES;i++){voices[i].instance=0;voices[i].active=0;}
    tvc_voice_state.instance=0;tvc_voice_state.starts=0;tvc_voice_state.stops=0;
    tvc_voice_state.registered=0;tvc_voice_state.live=0;tvc_voice_state.selected=0;tvc_voice_state.rejected=0;
    tvc_voice_state.magic=0x54564331u;
}
static void unpublish(struct Voice *v){
    if(v->active)tvc_event(2,v->resource,v->trigger,v->instance,0,0);
    v->active=0;v->live=0;
}
static void clear(struct Voice *v){if(v->active)tvc_voice_state.stops++;unpublish(v);}
static u32 path_crc(const char *p){
    u32 c=~0u,i,j;
    if(!memory((u32)p,128))return 0;
    if(p[0]=='.' && p[1]=='/')p+=2;
    for(i=0;i<126;i++){
        u8 ch=(u8)p[i];if(!ch)return ~c;
        c^=ch;for(j=0;j<8;j++)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));
    }
    return 0;
}
void tvc_voice_bank(u32 bank,void *whd,const char *path){
    u32 i,p=(u32)whd,dpk,table,count,resource;
    ((BankLoad)0x8011e030u)(bank,whd);init();
    if(bank>=BANKS)return;
    for(i=0;i<NODES;i++)if(voices[i].instance && voices[i].bank==bank){clear(voices+i);voices[i].instance=0;}
    banks[bank].generation++;if(!banks[bank].generation)banks[bank].generation=1;
    banks[bank].resource=0;
    if(!memory(p,16))return;
    dpk=p+WORD(p+12);if(dpk<p || !memory(dpk,16) || WORD(dpk)!=0x44504b00u)return;
    table=dpk+WORD(dpk+8);count=WORD(dpk+4);
    if(table<dpk || !count || count>4096 || !memory(table,count*4))return;
    resource=path_crc(path);if(!resource)return;
    banks[bank].dpk=dpk;banks[bank].table=table;banks[bank].count=count;banks[bank].resource=resource;
}
void tvc_voice_start(void *payload,const void *prog,const void *split,const void *smpl,const void *command,const void *context){
    u32 p=(u32)payload,n=p-0x1cu,index,bank,id,d,ax,i;
    struct Voice *v;struct Bank *b;
    ((VoiceInit)0x8011c5b4u)(payload,prog,split,smpl,command,context);init();
    if(n<POOL || n>=POOL+NODES*0x800u || ((n-POOL)&0x7ffu))return;
    index=(n-POOL)>>11;v=voices+index;clear(v);v->instance=0;
    if(BYTE(n+0x19)!=1 || !memory((u32)smpl,16))return;
    bank=BYTE(n+0x1a);if(bank>=BANKS)return;b=banks+bank;id=HALF((u32)smpl);
    d=WORD(p+0x40);ax=WORD(p+0x44);
    if(!b->generation || !b->resource || id>=b->count || WORD(b->table+id*4)!=d ||
       !memory(d,70) || WORD(d)>1 || !memory(ax,0xa6) || !tvc_has_cue(PACK,PACK_BYTES,2,b->resource,id)){
        tvc_voice_state.rejected++;return;
    }
    tvc_voice_state.instance++;
    if(!tvc_voice_state.instance){
        for(i=0;i<NODES;i++){clear(voices+i);voices[i].instance=0;}
        tvc_voice_state.instance=1;
    }
    v->instance=tvc_voice_state.instance;v->descriptor=d;v->voice=ax;v->resource=b->resource;
    v->trigger=id;v->generation=b->generation;v->bank=bank;v->cursor=0;v->seen=0;
    tvc_voice_state.starts++;
}
void tvc_voice_update(void){
    u32 irq,i,j,k,n,p,d,flags,ax,pos,start,end,delta,tail,count=0,selected[8],slot,was_active;
    struct Voice *v;struct Bank *b;
    init();irq=((Disable)0x80247288u)();
    tvc_voice_state.registered=0;tvc_voice_state.live=0;
    for(i=0;i<NODES;i++){
        v=voices+i;was_active=v->active;unpublish(v);if(!v->instance)continue;
        n=POOL+i*0x800u;p=n+0x1cu;d=v->descriptor;ax=v->voice;b=banks+v->bank;
        flags=WORD(n+12);
        /* Check original live bank pointers before touching its descriptors;
         * original bank unload clears these even before RAM is reused. */
        if(!(flags&1) || (flags&0x400) || BYTE(n+0x19)!=1 || BYTE(n+0x1a)!=v->bank ||
           b->generation!=v->generation || !b->resource ||
           WORD(0x804249a8u+v->bank*0x48u+0x18u)!=b->dpk ||
           WORD(0x804249a8u+v->bank*0x48u+0x1cu)!=b->table ||
           WORD(p+0x40)!=d || WORD(p+0x44)!=ax){if(was_active)tvc_voice_state.stops++;v->instance=0;continue;}
        tvc_voice_state.registered++;
        if(HALF(ax+0x38)==1)v->seen=1;
        if(!v->seen || !(flags&0x100) || (HALF(ax+0x38)!=1 && !(flags&0x200))){if(was_active)tvc_voice_state.stops++;continue;}
        pos=((u32)HALF(ax+0xa2)<<16)|HALF(ax+0xa4);start=WORD(d+20);
        /* Original 8012319c selects the non-loop or loop endpoint and writes
         * it to AX+9e/a0. Use that actual endpoint for both ADPCM formats.
         * A looping voice's asset cursor returns to the original loop start;
         * the playback instance remains the same, like a looping THP frame. */
        end=((u32)HALF(ax+0x9e)<<16)|HALF(ax+0xa0);
        if(pos<start || pos>end || end<start){if(was_active)tvc_voice_state.stops++;continue;}
        delta=pos-(start&~15u);tail=delta&15u;
        v->cursor=(delta>>4)*14u+(tail>2?tail-2:0);v->live=1;tvc_voice_state.live++;
        /* Keep the newest eight actual playback instances, in start order.
         * Uncaptioned effects never consume event slots. */
        slot=count;
        for(j=0;j<count;j++)if(voices[selected[j]].instance>v->instance){slot=j;break;}
        if(count<8){for(k=count;k>slot;k--)selected[k]=selected[k-1];selected[slot]=i;count++;}
        else if(slot){for(k=0;k<slot-1;k++)selected[k]=selected[k+1];selected[slot-1]=i;}
    }
    for(i=0;i<count;i++){
        v=voices+selected[i];tvc_event(2,v->resource,v->trigger,v->instance,v->cursor,1);v->active=1;
    }
    tvc_voice_state.selected=count;((Restore)0x802472b0u)(irq);
}
