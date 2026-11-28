/* STKJ08 Wii GX renderer. Horizontal IA4 runs become vertex-coloured quads
 * before GXCopyDisp. No CPU XFB access, texture upload, media modification,
 * allocation or emulator-option dependency. Wii GXData differs from G2VJ08.
 */
#include "gpu_overlay.h"
typedef unsigned short u16;
void *memset(void *where,int value,u32 n){volatile u8 *p=(volatile u8*)where;u32 i;for(i=0;i<n;i++)p[i]=(u8)value;return where;}
#define F8 (*(volatile u8*)0xcc008000u)
#define F16 (*(volatile u16*)0xcc008000u)
#define F32 (*(volatile u32*)0xcc008000u)
volatile u32 tvc_gpu_observed[3]; /* alpha compare, fog parameter3, seen mask */
volatile u32 tvc_gpu_diagnostic[8];
static void bp(u32 v){F8=0x61;F32=v;}
static void cp(u8 r,u32 v){F8=8;F8=r;F32=v;}
static void xf(u32 r,u32 v){F8=0x10;F32=r;F32=v;}
static u32 word(const u8 *p,u32 off){return *(const u32*)(p+off);}
/* Exact binary32 parameters with integer arithmetic. The existing runtime
 * ABI is soft-float; do not add libgcc helpers or change the game's FP state. */
u32 tvc_gpu_half_bits(u32 n){
    u32 k=0,v=n;if(!n)return 0;
    while(v>>1){v>>=1;k++;}
    return ((k+126u)<<23)|((n<<(23u-k))&0x7fffffu);
}
u32 tvc_gpu_ratio_bits(u32 n){
    u32 k=0,v=n,q=0x800000u,rem,bit;
    while(v>>1){v>>=1;k++;}
    if(n==(1u<<k))return (128u-k)<<23;
    rem=(1u<<(k+1u))-n;
    for(bit=0x400000u;bit;bit>>=1){rem<<=1;if(rem>=n){rem-=n;q|=bit;}}
    if((rem<<1)>n || ((rem<<1)==n && (q&1)))q++;
    return ((127u-k)<<23)+(q-0x800000u);
}
static void words(u32 where,const u32 *p,u32 n){u32 i;F8=0x10;F32=((n-1)<<16)|where;for(i=0;i<n;i++)F32=p[i];}
static void vertex(u32 x,u32 y,u32 color){F16=(u16)x;F16=(u16)y;F32=color;}

int tvc_gpu_overlay(const u8 *ink,u32 width,u32 height,u32 efb_height,u32 top){
    u8 backup[0x600] __attribute__((aligned(32)));
    u8 *shadow=*(u8**)0x80561a98u;
    u32 projection[7],viewport[6],i,x,y,end,runs=0,batch=0,left,gen,shade,color;
    const u32 identity[12]={0x3f800000,0,0,0,0,0x3f800000,0,0,0,0,0x3f800000,0};
    if(!ink || width<608 || width>1024 || height<80 || height>576 ||
       !efb_height || efb_height>528 || top>height-64 ||
       (u32)shadow<0x80000000u || (u32)shadow>0x817ffa00u ||
       (tvc_gpu_observed[2]&3u)!=3u){tvc_gpu_diagnostic[3]++;return 0;}
    for(y=0;y<64;y++)for(x=0;x<608;){
        shade=ink[y*608+x];end=x+1;
        while(end<608 && ink[y*608+end]==shade)end++;
        if(shade>>4)runs++;
        x=end;
    }
    if(!runs)return 0;
    /* Flush original dirty state before backing up the Wii SDK's full cache. */
    ((void(*)(u8,u8,u16))0x8020baf0u)(0x80,0,0);
    for(i=0;i<0x600;i++)backup[i]=shadow[i];
    projection[0]=tvc_gpu_ratio_bits(width);projection[1]=0xbf800000u;
    projection[2]=tvc_gpu_ratio_bits(height)|0x80000000u;projection[3]=0x3f800000u;
    projection[4]=0xbf800000u;projection[5]=0;projection[6]=1;
    viewport[0]=tvc_gpu_half_bits(width);viewport[1]=tvc_gpu_half_bits(efb_height)|0x80000000u;
    viewport[2]=0x4b7fffff;viewport[3]=tvc_gpu_half_bits(684u+width);
    viewport[4]=tvc_gpu_half_bits(684u+efb_height);viewport[5]=0x4b7fffff;
    gen=(word(backup,0x254)&~0x0007fc7fu)|0x10;
    bp(gen);bp(0x40000000u);bp(0x410004a9u);bp(0xf33f0000u);
    bp(tvc_gpu_observed[1]&~0x00e00000u);
    bp(word(backup,0x150)&~0xfffu);bp(0xc008fffau);bp(0xc108ffd0u);
    bp(0x20000000u|(342u<<12)|342u);
    bp(0x21000000u|((342u+width-1u)<<12)|(342u+efb_height-1u));
    words(0x1020,projection,7);words(0x101a,viewport,6);words(60u*4u,identity,12);
    cp(0x30,(word(backup,0x80)&~63u)|60u);
    xf(0x1018,(word(backup,0x80)&~63u)|60u);
    cp(0x50,0x2200);cp(0x60,0);cp(0x77,0x40016016u);
    xf(0x1008,1);xf(0x1009,1);xf(0x103f,0);
    xf(0x100e,0x401);xf(0x1010,0x401);
    left=((width-608u)/2u)&~1u;
    for(y=0;y<64;y++)for(x=0;x<608;){
        shade=ink[y*608+x];end=x+1;
        while(end<608 && ink[y*608+end]==shade)end++;
        if(shade>>4){
            if(!batch){batch=runs>16383u?16383u:runs;F8=0x87;F16=(u16)(batch*4u);}
            color=(shade&15u)*17u;color=(color<<24)|(color<<16)|(color<<8)|((shade>>4)*17u);
            vertex((left+x)*2u,(top+y)*2u,color);
            vertex((left+end)*2u,(top+y)*2u,color);
            vertex((left+end)*2u,(top+y+1u)*2u,color);
            vertex((left+x)*2u,(top+y+1u)*2u,color);
            batch--;runs--;
        }
        x=end;
    }
    /* Restore cached and observed registers. No game texture, PN matrix0..27,
     * vertex array or sampler state was changed. Matrix60 is SDK identity. */
    for(i=0;i<0x600;i++)shadow[i]=backup[i];
    cp(0x77,word(backup,0x38));cp(0x30,word(backup,0x80));xf(0x1018,word(backup,0x80));
    ((void(*)(void))0x8020a1acu)();
    words(0x1020,(const u32*)(backup+0x52c),6);xf(0x1026,word(backup,0x528));
    ((void(*)(void))0x8020f854u)();
    xf(0x1009,(word(backup,0x254)>>4)&7u);xf(0x103f,word(backup,0x254)&15u);
    xf(0x100e,word(backup,0xb8));xf(0x1010,word(backup,0xc0));
    bp(word(backup,0x148));bp(word(backup,0x14c));bp(word(backup,0x150));
    bp(word(backup,0x180));bp(word(backup,0x1c0));
    bp(tvc_gpu_observed[0]);bp(tvc_gpu_observed[1]);
    bp(word(backup,0x228));bp(word(backup,0x220));bp(word(backup,0x254));
    for(i=0;i<0x600;i++)shadow[i]=backup[i];
    *(u16*)(shadow+2)=0;
    for(i=4;i<0x600;i++)if(shadow[i]!=backup[i])tvc_gpu_diagnostic[4]++;
    tvc_gpu_diagnostic[0]++;tvc_gpu_diagnostic[1]=width;tvc_gpu_diagnostic[2]=height;
    return 1;
}
