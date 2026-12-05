/* Common font planes use one owned allocation in the existing native MEM2
 * root heap, independently of scene file lifetimes. Original heap capacities
 * and arena bounds are unchanged. Release together with the texture group. */
typedef unsigned int u32;
typedef unsigned char u8;
typedef unsigned short u16;
static int valid(u32 p,u32 n){return (p>=0x80000000u&&p<=0x81800000u-n)||(p>=0x90000000u&&p<=0x94000000u-n);}
static u32 word(const u8*p,u32 o){return *(const u32*)(p+o);}
static int equal(const u8*p,const char*s){u32 i=0;while(s[i]&&p[i]==(u8)s[i])i++;return !s[i]&&!p[i];}
static int owned(u32 id,u8*g){
 if(!valid((u32)g,16))return 0;
 u32 n=word(g,12),a=word(g,8),i;
 if(id==255u){
  if(n!=8u||!valid(a,n*208u))return 0;
  for(i=0;i<8;i++){
   u8*t=(u8*)(a+i*208u);
   if(word(t,0x34)!=0x01f801f8u||word(t,0x40)!=(i==3?9u:8u))return 0;
   const char*s="result_font0";u32 j=0;while(s[j]&&t[0x4d+j]==(u8)s[j])j++;
   if(s[j]||t[0x4d+j]!=(u8)('0'+i)||t[0x4e + j])return 0;
  }
 }else if(id==253u){
  if(n!=3u||!valid(a,n*208u))return 0;
  if(!equal((u8*)a+0x4d,"window_pause")||!equal((u8*)a+208+0x4d,"cursor_pause")||!equal((u8*)a+416+0x4d,"bottan_icon"))return 0;
 }else return 0;
 for(i=0;i<2;i++)if(!valid(word(g,i*4),0xa0))return 0;
 return 1;
}
typedef struct {u8*group;u8*allocation;u8*heap;u8*file[2];u8*payload[2];} Slot;
#define SLOTS ((volatile Slot*)0x80597e00u)
static u32 image_bytes(u8*t){
 u32 w=*(u16*)(t+0x34),h=*(u16*)(t+0x36),f=word(t,0x40);
 return ((w+7u)>>3)*((h+(f==8u?7u:3u))>>(f==8u?3u:2u))*32u;
}
static u32 palette_bytes(u8*t){return word(t,0x40)==2u?0u:((*(u16*)(t+0x2c)*2u+31u)&~31u);}
static void copy(u8*d,const u8*s,u32 n){u32 i;for(i=0;i<n;i++)d[i]=s[i];}
u32 tvc_prepare_common_ui(u32 id,u8*g){
 u32 result=0,i,total=0;

 if(id!=255u)return result;
 if(!owned(id,g))return result;
 for(i=0;i<256u;i++)if(!*(u32*)(0x8045863cu+i*8u))break;
 if(i==256u)return result;

 volatile Slot*slot=SLOTS;
 if(slot->group)return result;

 u32 count=word(g,12);u8*array=(u8*)word(g,8);
 for(i=0;i<count;i++){
  u8*t=array+i*208u;u32 n=image_bytes(t),p=palette_bytes(t);
 
  if(!n||n>254016u||p>512u||!valid(word(t,0x30),n))return result;
  if(p&&!valid(((word(t,0x28)&0xffffffu)<<5)|0x80000000u,p))return result;
  total+=n+p;
 }
 if(total>1160000u)return result;

 /* Allocate through the original raw allocator in its existing MEM2 root. */
 u8*heap=*(u8**)0x8045f254u;
 if(!valid((u32)heap,32)||(u32)heap<0x90000000u||word(heap,8)!=((u32)heap&0x7fffffffu)||word(heap,20)<total+63u)return result;
 u32 flags=(*(u16*)(heap+12)&~1u)|4u;
 u8*base=((u8*(*)(u8*,u32,u32))0x8014f5d8u)(heap,flags,total+31u);
 if(!base)return result;

 u8*at=(u8*)(((u32)base+31u)&~31u);u8*start=at;
 for(i=0;i<count;i++){
  u8*t=array+i*208u;u32 n=image_bytes(t),p=palette_bytes(t);
  copy(at,(u8*)word(t,0x30),n);
  *(u32*)(t+0x30)=(u32)at;
  *(u32*)(t+0x10)=(word(t,0x10)&0xff000000u)|(((u32)at&0x3fffffffu)>>5);
  at+=n;
  if(p){
   copy(at,(u8*)(((word(t,0x28)&0xffffffu)<<5)|0x80000000u),p);
   *(u32*)(t+0x28)=(word(t,0x28)&0xff000000u)|(((u32)at&0x3fffffffu)>>5);at+=p;
  }
 }
 ((void(*)(const void*,u32))0x80242680u)(start,total);
 slot->group=g;slot->allocation=base;slot->heap=heap;
 for(i=0;i<2;i++){slot->file[i]=(u8*)word(g,i*4);slot->payload[i]=(u8*)word(slot->file[i],0x5c);}

 *(volatile u32*)0x8055d190u=0;
 return result;
}
void tvc_prepare_common_ui_delete(u32 index){
 u8*g=index<256u?*(u8**)(0x8045863cu+index*8u):0;
 u32 i;for(i=0;i<1;i++)if(g&&SLOTS[i].group==g){
  u8*p=SLOTS[i].allocation;u8*heap=SLOTS[i].heap;SLOTS[i].group=0;SLOTS[i].allocation=0;SLOTS[i].heap=0;
  /* Descriptors may have been recycled by normal scene-file cleanup.
   * Only allow the original destructor to see a still-matching source. */
  for(u32 j=0;j<2;j++){
   u8*f=(u8*)word(g,j*4);
   if(f!=SLOTS[i].file[j]||!valid((u32)f,0x98)||word(f,0x5c)!=(u32)SLOTS[i].payload[j]||!(word(f,0)&(j?512u:8u))) *(u32*)(g+j*4)=0;
   SLOTS[i].file[j]=0;SLOTS[i].payload[j]=0;
  }
  if(p)((void(*)(void*,void*))0x8014f7d0u)(heap,p);
 }
}
extern u8*tvc_extra_ui_lookup(u32 id);
u8*tvc_lazy_ui_lookup(u32 id){
 u8*t=tvc_extra_ui_lookup(id);
 return t;
}
