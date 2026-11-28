/* STKJ08 original stream clock. No audio/media data is replaced.
 * Original payload initialization is called with the same four arguments.
 * Source-bound menu music candidates retain the original stereo streams.
 */
#include "subtitle.h"
#define WORD(a) (*(volatile u32 *)(a))
#define BYTE(a) (*(volatile u8 *)(a))
#define HALF(a) (*(volatile unsigned short *)(a))
typedef void (*StreamInit)(void *,const u8 *,const u8 *,u32);
typedef u32 (*Disable)(void);
typedef void (*Restore)(u32);
struct MusicState {
    u32 magic,instance,payload,descriptor,resource,trigger,cursor,active,seen,starts,stops;
    u32 mode,channel_bytes,loop_byte,period_bytes,ring_bytes,buffer,end_nibble,loop_nibble,format;
    u32 last_counter,wrap_phase,looped,loop_end_nibble;
};
volatile struct MusicState tvc_music_state;

static int memory(u32 a,u32 n){
    return (a>=0x80000000u && a<0x81800000u && n<=0x81800000u-a) ||
        (a>=0x90000000u && a<0x94000000u && n<=0x94000000u-a);
}
static int payload(u32 p){
    u32 n=p-0x1cu;
    return n>=0x804282a0u && n<0x804582a0u && !((n-0x804282a0u)&0x7ffu);
}
static void init(void){
    if(tvc_music_state.magic!=0x544d5532u){
        tvc_music_state.instance=0;tvc_music_state.payload=0;tvc_music_state.active=0;
        tvc_music_state.seen=0;tvc_music_state.cursor=0;tvc_music_state.starts=0;tvc_music_state.stops=0;
        tvc_music_state.magic=0x544d5532u;
    }
}
static void stop(void){
    if(tvc_music_state.active){
        tvc_event(3,tvc_music_state.resource,tvc_music_state.trigger,tvc_music_state.instance,0,0);
        tvc_music_state.stops++;
    }
    tvc_music_state.active=0;
}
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
void tvc_music_start(void *stream,const u8 *command,const u8 *ssd,u32 bank){
    u32 p=(u32)stream,descriptor,table,file,id,resource,looping,half,ring,segment,buffer,start,end,period;
    ((StreamInit)0x8011f7d4u)(stream,command,ssd,bank);
    init();
    if(tvc_music_state.payload==p){stop();tvc_music_state.payload=0;}
    if(bank || !payload(p) || !memory((u32)command,48) || !memory((u32)ssd,16))return;
    file=command[5];id=((u32)ssd[0]<<8)|ssd[1];
    if(!((file==19 && id==1) || (file==45 && id==27) ||
         (file>=36 && file<=41 && id==file-18) || (file==46 && id==28)))return;
    looping=file!=19 && file!=45;
    descriptor=WORD(p);
    if(!memory(descriptor,144) || WORD(descriptor)!=0 || WORD(descriptor+4)!=looping ||
       WORD(descriptor+8)!=44100 || (WORD(descriptor+20)!=0)!=looping || WORD(descriptor+28)!=2)return;
    half=WORD(p+0x40)>>1;ring=WORD(0x8055d164u);segment=WORD(0x8055d168u);buffer=WORD(p+0x90);
    if(!half || half>0x08000000u || (half&31u) || WORD(p+0x40)!=half*2u ||
       segment<32 || segment>0x00555555u || (segment&31u) || ring!=segment*3u || ring>0x01000000u ||
       (buffer&31u) || !memory(buffer,ring*2u))return;
    start=(WORD(descriptor+16)>>1)&~7u;end=WORD(descriptor+24);
    if(end<2 || end>=half*2u || start>=half || (looping && WORD(p+0xcc)!=half))return;
    period=(half-start+31u)&~31u;
    table=WORD(0x80427040u);
    if(WORD(0x80427044u)<=file || !memory(table,65*4))return;
    resource=path_crc((const char *)WORD(table+file*4));if(!resource)return;
    stop();tvc_music_state.instance++;if(!tvc_music_state.instance)tvc_music_state.instance=1;
    tvc_music_state.payload=p;tvc_music_state.descriptor=descriptor;
    tvc_music_state.resource=resource;tvc_music_state.trigger=id;tvc_music_state.cursor=0;
    tvc_music_state.seen=0;tvc_music_state.starts++;
    tvc_music_state.mode=looping?(half<=ring?2:1):0;
    tvc_music_state.channel_bytes=half;tvc_music_state.loop_byte=start;tvc_music_state.period_bytes=period;
    tvc_music_state.ring_bytes=ring;tvc_music_state.buffer=buffer;tvc_music_state.end_nibble=end;
    tvc_music_state.loop_nibble=WORD(descriptor+16);tvc_music_state.format=looping;
    tvc_music_state.loop_end_nibble=WORD(descriptor+20);
    tvc_music_state.last_counter=0;tvc_music_state.wrap_phase=0;tvc_music_state.looped=0;
}
void tvc_music_update(void){
    u32 irq,p,n,flags,voice,bytes,tail,cursor,live,d,pos,base,nibble,phase,period;
    init();irq=((Disable)0x80247288u)();p=tvc_music_state.payload;
    if(!payload(p))goto done;
    n=p-0x1cu;flags=WORD(n+12);voice=WORD(p+4);
    if(BYTE(n+0x19)!=2 || BYTE(n+0x1a)!=0 || !(flags&1) || (flags&0x400) ||
       WORD(p)!=tvc_music_state.descriptor || !memory(voice,0xa6))goto invalid;
    d=tvc_music_state.descriptor;
    if(WORD(p+0x90)!=tvc_music_state.buffer || WORD(p+0x40)!=tvc_music_state.channel_bytes*2u ||
       WORD(0x8055d164u)!=tvc_music_state.ring_bytes || WORD(0x8055d168u)!=tvc_music_state.ring_bytes/3u ||
       WORD(d)!=0 || WORD(d+4)!=tvc_music_state.format || WORD(d+8)!=44100 ||
       WORD(d+16)!=tvc_music_state.loop_nibble || WORD(d+20)!=tvc_music_state.loop_end_nibble ||
       WORD(d+24)!=tvc_music_state.end_nibble || (tvc_music_state.format && WORD(p+0xcc)!=tvc_music_state.channel_bytes))goto invalid;
    if(HALF(voice+0x38)==1)tvc_music_state.seen=1;
    /* Native stream state4 is steady playback in the actual credits. The
     * original 801205f4 gate updates its AX clock for every nonzero state.
     * Pending/closing nodes and a stopped AX voice are rejected separately. */
    live=tvc_music_state.seen && (flags&0x100) && BYTE(p+0x82)!=0 &&
        (HALF(voice+0x38)==1 || (flags&0x200));
    if(!live){stop();goto done;}
    if(flags&0x200u)goto done; /* Retain the last published paused cursor. */
    pos=((u32)HALF(voice+0xa2)<<16)|HALF(voice+0xa4);
    base=(tvc_music_state.buffer-0x80000000u)*2u;
    if(pos<base || pos-base>=tvc_music_state.ring_bytes*2u)goto invalid;
    if(tvc_music_state.mode==2){
        /* A resident stream loops in a shorter AX range. Original c8 adds
         * the global ring size at this wrap, so it is not its asset clock. */
        if(pos-base>=tvc_music_state.channel_bytes*2u || HALF(voice+0x96)!=1 || (((u32)HALF(voice+0x9a)<<16)|HALF(voice+0x9c))!=base+2u ||
           (((u32)HALF(voice+0x9e)<<16)|HALF(voice+0xa0))!=base+tvc_music_state.channel_bytes*2u-1u)goto invalid;
        nibble=pos-base;
    }else{
        bytes=WORD(p+0xc8);phase=bytes;
        if(tvc_music_state.mode==1){
            /* Original callbacks refill from the aligned source frame and
             * round tail reads to32 bytes. Preserve that transport period,
             * including its uncaptained alignment tail, on every loop. */
            period=tvc_music_state.period_bytes;
            if(bytes<tvc_music_state.last_counter){
                if(tvc_music_state.last_counter<0xf0000000u || bytes>0x10000000u)goto invalid;
                tvc_music_state.wrap_phase=(tvc_music_state.wrap_phase+(0xffffffffu%period)+1u)%period;
                tvc_music_state.looped=1;
            }
            if(bytes>=tvc_music_state.channel_bytes)tvc_music_state.looped=1;
            tvc_music_state.last_counter=bytes;
            if(tvc_music_state.looped){
                phase=(bytes%period+tvc_music_state.wrap_phase)%period;
                phase=tvc_music_state.loop_byte+(phase+period-tvc_music_state.channel_bytes%period)%period;
            }
        }
        if(phase>=tvc_music_state.channel_bytes){stop();goto done;}
        /* c0 and c8 are written by the original AX clock together. Only use
         * the low nibble when its current address belongs to that snapshot. */
        nibble=phase*2u+((pos>>1)==WORD(p+0xc0)?pos&1u:0u);
    }
    if(nibble>tvc_music_state.end_nibble){stop();goto done;}
    tail=nibble&15u;cursor=(nibble>>4)*14u+(tail>2?tail-2:0);
    tvc_music_state.cursor=cursor;
    tvc_event(3,tvc_music_state.resource,tvc_music_state.trigger,tvc_music_state.instance,cursor,1);
    tvc_music_state.active=1;
    goto done;
invalid:
    stop();tvc_music_state.payload=0;
done:
    ((Restore)0x802472b0u)(irq);
}
