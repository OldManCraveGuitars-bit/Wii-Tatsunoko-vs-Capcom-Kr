/* STKJ08 movie integration and shared presentation. THP/audio stay untouched.
 * Caption geometry runs BEFORE original GXCopyDisp; frame bookkeeping stays
 * after original GXDrawDone. No CPU read/write of the XFB is required.
 * Code/ink and the immutable caption pack are reserved before heap init.
 * The current build places both in MEM1, preserving original MEM2 capacity.
 */
#include "subtitle.h"
#include "gpu_overlay.h"
#ifdef TVC_MUSIC_HOOKS
void tvc_music_update(void);
#endif
#ifdef TVC_VOICE_HOOKS
void tvc_voice_update(void);
#endif
#ifndef PACK_BYTES
#error PACK_BYTES required
#endif
#define WORD(a) (*(volatile u32 *)(a))
#define BYTE(a) (*(volatile u8 *)(a))
#define MOVIE_SLOT 0x8055d1acu
#define PLAYER 0x8045c580u
#define SCREEN 0x80474870u
#ifndef TVC_PACK_ADDRESS
#define TVC_PACK_ADDRESS 0x90010000u
#endif
#define PACK ((const u8 *)TVC_PACK_ADDRESS)
typedef int (*Play)(void);
typedef int (*Draw)(void *,int,int,int,int);
typedef void (*Marker)(void);
typedef void (*CopyDisp)(void *,int);
struct MovieState {u32 magic,instance,resource,id,frame,seen,active,cue,overlays;};
volatile struct MovieState tvc_movie_state;
static u8 ink[TVC_PIXELS] __attribute__((aligned(32)));

static void init(void){
    if(tvc_movie_state.magic!=0x544d5631u){
        tvc_reset();tvc_movie_state.instance=0;tvc_movie_state.seen=0;
        tvc_movie_state.active=0;tvc_movie_state.cue=0;tvc_movie_state.overlays=0;
        tvc_movie_state.magic=0x544d5631u;
    }
}
static u32 path_crc(const char *p){
    u32 c=~0u,i,j;
    if(!p)return 0;
    for(i=0;i<128;i++){
        u8 ch=(u8)p[i];if(!ch)return ~c;
        c^=ch;for(j=0;j<8;j++)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));
    }
    return 0;
}
int tvc_movie_start(void){
    u32 object;int result=((Play)0x80132c4cu)();
    init();
    if(result){
        if(tvc_movie_state.active)tvc_event(1,tvc_movie_state.resource,tvc_movie_state.id,tvc_movie_state.instance,0,0);
        tvc_movie_state.instance++;if(!tvc_movie_state.instance)tvc_movie_state.instance=1;
        object=WORD(MOVIE_SLOT);tvc_movie_state.seen=0;tvc_movie_state.active=0;
        tvc_movie_state.resource=object?path_crc((const char *)WORD(object+0x50)):0;
        tvc_movie_state.id=object?WORD(object+8):~0u;
    }
    return result;
}
int tvc_movie_draw(void *mode,int x,int y,int width,int height){
    int frame=((Draw)0x801331b0u)(mode,x,y,width,height);
    init();
    if(frame>=0 && tvc_movie_state.instance){tvc_movie_state.frame=(u32)frame;tvc_movie_state.seen=1;}
    else tvc_movie_state.seen=0;
    return frame;
}
static void caption(void){
    u32 object,mode,width,height,efb_height,cue,live,top,kind;
    init();
#ifdef TVC_MUSIC_HOOKS
    tvc_music_update();
#endif
#ifdef TVC_VOICE_HOOKS
    tvc_voice_update();
#endif
    object=WORD(MOVIE_SLOT);
    live=object && tvc_movie_state.seen && tvc_movie_state.instance &&
        WORD(object+0x58) && WORD(object+8)==tvc_movie_state.id &&
        (BYTE(PLAYER+0xa4)==2 || BYTE(PLAYER+0xa4)==4);
    if(live){
        tvc_event(1,tvc_movie_state.resource,tvc_movie_state.id,tvc_movie_state.instance,tvc_movie_state.frame,1);
        tvc_movie_state.active=1;
    }else{
        if(tvc_movie_state.active)tvc_event(1,tvc_movie_state.resource,tvc_movie_state.id,tvc_movie_state.instance,0,0);
        tvc_movie_state.active=0;tvc_movie_state.seen=0;tvc_movie_state.cue=0;
    }
    cue=tvc_select(PACK,PACK_BYTES);tvc_movie_state.cue=cue;
    if(!cue)return;
    mode=WORD(SCREEN+0x6c);
    if(!mode)return;
    width=*(volatile unsigned short *)(mode+4);
    efb_height=*(volatile unsigned short *)(mode+6);
    height=*(volatile unsigned short *)(mode+8);
    if(width<608 || width>1024 || (width&1) || height<80 || height>576)return;
    kind=tvc_cue_kind(PACK,PACK_BYTES,cue);
    top=height-76u;
    if(kind==2){
        /* User's marked lower-center gap. The pack keeps transparent sides;
         * validate actual glyph/outline ink before touching the framebuffer. */
        if(width<640 || height<480)return;
        top=(height*47u)/60u;
    }
    if(!tvc_render(PACK,PACK_BYTES,cue,ink,sizeof(ink)))return;
    if(kind==2 && !tvc_voice_ink_valid(ink,sizeof(ink)))return;
    if(tvc_gpu_overlay(ink,width,height,efb_height,top))tvc_movie_state.overlays++;
}
void tvc_gpu_copy(void *buffer,int clear){
    caption();
    ((CopyDisp)0x8020c5ecu)(buffer,clear);
}
void tvc_movie_present(void){
    ((Marker)0x800df79cu)();
}
