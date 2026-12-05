/* STKJ08: the extra game retains group FD after the main-menu image heap
 * is reused. Expanded font resources make the stale image pointers visible.
 * Keep the three ORIGINAL common-UI planes in already-reserved DOL padding.
 * Original texture selection, geometry, sampler state and TLUT formats stay.
 */
typedef unsigned int u32;
typedef unsigned char u8;
#include "extra_ui_resident_data.h"
static u32 word(const u8 *p,u32 offset){return *(const u32*)(p+offset);}
static void put(u8 *p,u32 offset,u32 value){*(u32*)(p+offset)=value;}
u8 *tvc_extra_ui_lookup(u32 id){
    u8 *p=((u8*(*)(u32))0x8012bf98u)(id);
    u32 index=id&255u,address,palette;
    if(!p || (id&0x800000u) || ((id>>8)&0xfffu)!=253u || index>2 || *(volatile u32*)0x80474014u!=4u)return p;
    if(word(p,0x34)!=tvc_ui_dims[index] || word(p,0x40)!=tvc_ui_formats[index])return p;
    /* Match complete source texture names, including the terminator. */
    const char *name=tvc_ui_names[index];u32 i=0;
    while(name[i] && name[i]==(char)p[0x4d+i])i++;
    if(name[i] || p[0x4d+i])return p;
    address=tvc_ui_pixels[index];palette=tvc_ui_palettes[index];
    if(word(p,0x30)==address)return p;
    /* DCFlushRange is the unchanged original Wii SDK routine. */
    ((void(*)(const void*,u32))0x80242680u)((const void*)TVC_UI_DATA,TVC_UI_BYTES);
    put(p,0x10,(word(p,0x10)&0xff000000u)|((address&0x3fffffffu)>>5));
    put(p,0x30,address);
    if(palette)put(p,0x28,(word(p,0x28)&0xff000000u)|((palette&0x3fffffffu)>>5));
    /* Force the original binding path for this one redirected object. */
    *(volatile u32*)0x8055d190u=0;
    return p;
}
