/* STKJ08 v1.02, Wii U vWii XFB subtitle path. Never mix the CPU and
   GX subtitle paths. Use the existing subtitle decoder and pixel blender. */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define W(a) (*(volatile u32 *)(a))
#define H(a) (*(volatile u16 *)(a))
#define SCREEN 0x80474870u
#define STATE 0x80584740u
#define INK 0x80584780u
#define DIAG 0x8058df8cu
#define DEST W(DIAG)
#define ARMED W(DIAG+4)
#define WIDTH W(DIAG+8)
#define HEIGHT W(DIAG+12)
#define TOP W(DIAG+16)
#define COMPLETED W(DIAG+20)
#define STATUS W(DIAG+24)
typedef void (*CacheOp)(void *,u32);
typedef int (*Blend)(void *,u32,u32,u32,u32,u32,const void *,u32);
static void prepare(void *p,u32 n){
    ((CacheOp)0x80242654u)(p,n);
    __asm__ volatile("sync":::"memory");
}
static void commit(void *p,u32 n){
    ((CacheOp)0x80242680u)(p,n);
}
static int ram(u32 p,u32 bytes){
    return ((p>=0x80004000u && p<0x81800000u && bytes<=0x81800000u-p) ||
            (p>=0x90000000u && p<0x94000000u && bytes<=0x94000000u-p));
}
__attribute__((section(".queue"))) int queue(const u8 *ink,u32 width,u32 height,u32 efb,u32 top){
    (void)efb;
    if((u32)ink!=INK || height<80 || top>height-64 || width<608)return 0;
    WIDTH=width; HEIGHT=height; TOP=top; ARMED=1;
    return 0; /* count only actual post-copy blends */
}
__attribute__((section(".present"))) void finish(void){
    u32 dest=DEST,armed=ARMED,mode=W(SCREEN+0x6cu),cap=W(SCREEN+0x34u);
    u32 w,h,stride,top=TOP,stage=0;
    DEST=0; ARMED=0;
    if(!dest || (dest&31u) || !ram(mode,10) || (mode&1u))goto done;
    if(dest!=W(SCREEN+0x38u) && dest!=W(SCREEN+0x3cu))goto done;
    w=H(mode+4); h=H(mode+8);
    stride=((w+15u)&~15u)*2u;
    if(w<608 || w>720 || (w&1) || h<160 || h>576 || cap!=stride*529u ||
       stride*h>cap || !ram(dest,cap))goto done;
    if(W(0x80584604u)==0x805a0000u && W(0x80584608u)==0x8af70u){
        stage=W(STATE+24)?2:1;
        if(W(STATE+28))stage=3;
    }
    if(stage==3 && armed && WIDTH==w && HEIGHT==h && top<=h-64){
        void *rows=(void *)(dest+stride*top);
        prepare(rows,64u*stride);
        int ok=((Blend)0x80582038u)((void*)dest,cap,w,h,stride,top,(const void*)INK,0x9800u);
        commit(rows,64u*stride);
        if(ok){stage=4; COMPLETED++; W(STATE+32)++;}
    }
    STATUS=stage;
done:
    ((void (*)(void))0x800df79cu)();
}
