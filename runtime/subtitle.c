/* Native PowerPC-compatible subtitle core. No SDK, decoder or media encoder.
 * Integration with STKJ08's actual playback/display call sites is separate.
 */
#include "subtitle.h"
struct Event {u32 kind,resource,trigger,instance,cursor,active,sequence;};
/* Eight simultaneous captioned voices plus one movie and one music stream. */
#define EVENTS 10u
static struct Event events[EVENTS];
static u32 sequence;
static const u8 *bound_pack;
static u32 bound_size;
static u32 be32(const u8 *p){return ((u32)p[0]<<24)|((u32)p[1]<<16)|((u32)p[2]<<8)|p[3];}
static u32 be16(const u8 *p){return ((u32)p[0]<<8)|p[1];}
static int range(u32 off,u32 n,u32 limit){return off<=limit && n<=limit-off;}
/* Expand a v2 shared grammar straight into the final ink, with a bounded
 * 130-byte stack. No uncompressed resident pack or allocation is required.
 * With out==0 the same path validates RLE length and all referenced symbols.
 */
static int grammar_bitmap(const u8 *p,const u8 *r,u32 dictionary,u32 rules,u8 *out){
    unsigned short stack[65];
    u32 at=be32(r+24),n=be32(r+28),i,top,token,node,a,b,count=0,pos=0,j;
    for(i=0;i<n;i+=2){
        top=0;stack[top++]=(unsigned short)be16(p+at+i);
        while(top){
            token=stack[--top];
            if(token>=256u){
                node=token-256u;
                if(node>=rules || top>63u)return 0;
                a=be16(p+dictionary+node*4u);b=be16(p+dictionary+node*4u+2u);
                stack[top++]=(unsigned short)b;stack[top++]=(unsigned short)a;
            }else if(!count){
                if(!token)return 0;
                count=token;
            }else{
                if(count>TVC_PIXELS-pos)return 0;
                if(out)for(j=0;j<count;j++)out[pos+j]=(u8)token;
                pos+=count;count=0;
            }
        }
    }
    return !count && pos==TVC_PIXELS;
}
int tvc_pack_valid(const u8 *p,u32 size){
    u32 count,rows,raw,i,j,pixels,last,version,dictionary=0,rules=0,end;
    if(!p || size<32 || size>16u*1024u*1024u || be32(p)!=0x54564b52u || be32(p+8)!=size || be32(p+24)!=TVC_WIDTH || be32(p+28)!=TVC_HEIGHT)return 0;
    version=be32(p+4);if(version!=1u && version!=2u)return 0;
    count=be32(p+12);rows=be32(p+16);raw=be32(p+20);
    if(rows<32 || rows>size || count>(size-rows)/36 || raw<rows+count*36 || raw>size)return 0;
    if(version==2u){
        end=rows+count*36;
        if(!range(end,8,size) || raw<end+8)return 0;
        rules=be32(p+end);dictionary=end+8;
        if(rules>65280u || be32(p+end+4)>64u || raw-dictionary!=rules*4u)return 0;
        /* Strictly older children make the grammar acyclic. Referenced depth
         * and expansion size are checked again by the bounded decoder. */
        for(i=0;i<rules;i++)if(be16(p+dictionary+i*4)>=i+256u || be16(p+dictionary+i*4+2)>=i+256u)return 0;
    }
    for(i=0;i<count;i++){
        const u8 *r=p+rows+i*36;u32 kind=be32(r),at=be32(r+24),n=be32(r+28);
        if(kind<1 || kind>3 || be32(r+12)>=be32(r+16) || at<raw || !range(at,n,size) || (n&1) || be32(r+32))return 0;
        if(version==2u){if(!grammar_bitmap(p,r,dictionary,rules,0))return 0;continue;}
        pixels=0;last=0;
        for(j=0;j<n;j+=2){if(!p[at+j])return 0;pixels+=p[at+j];if(pixels>TVC_PIXELS)return 0;last++;}
        if(pixels!=TVC_PIXELS || !last)return 0;
    }
    return 1;
}
static int ready(const u8 *p,u32 size){
    /* Packs are immutable after binding; validate compressed data once rather
     * than walking every subtitle image on every video frame. */
    if(bound_pack==p && bound_size==size)return 1;
    if(!tvc_pack_valid(p,size))return 0;
    bound_pack=p;bound_size=size;return 1;
}
int tvc_has_cue(const u8 *p,u32 size,u32 kind,u32 resource,u32 trigger){
    u32 i,n,at;if(!ready(p,size))return 0;n=be32(p+12);at=be32(p+16);
    for(i=0;i<n;i++){
        const u8 *r=p+at+i*36;
        if(be32(r)==kind && be32(r+4)==resource && be32(r+8)==trigger)return 1;
    }
    return 0;
}
u32 tvc_cue_kind(const u8 *p,u32 size,u32 cue){
    if(!ready(p,size) || !cue || cue>be32(p+12))return 0;
    return be32(p+be32(p+16)+(cue-1)*36);
}
void tvc_reset(void){u32 i;for(i=0;i<EVENTS;i++)events[i].active=0;sequence=0;bound_pack=0;bound_size=0;}
void tvc_event(u32 kind,u32 resource,u32 trigger,u32 instance,u32 cursor,u32 active){
    u32 i,slot=EVENTS,oldest=~0u;
    if(kind<1 || kind>3 || !instance)return;
    for(i=0;i<EVENTS;i++)if(events[i].active && events[i].kind==kind && events[i].instance==instance){slot=i;break;}
    if(!active){if(slot<EVENTS)events[slot].active=0;return;}
    if(slot==EVENTS){
        /* A new movie/music replaces the old stream of that kind. Voices can
         * overlap; the priority and most recent instance select the caption.
         */
        if(kind!=2)for(i=0;i<EVENTS;i++)if(events[i].kind==kind)events[i].active=0;
        for(i=0;i<EVENTS;i++)if(!events[i].active){slot=i;break;}
        if(slot==EVENTS)for(i=0;i<EVENTS;i++)if(events[i].sequence<oldest){oldest=events[i].sequence;slot=i;}
        events[slot].sequence=++sequence;
    }
    events[slot].kind=kind;events[slot].resource=resource;events[slot].trigger=trigger;events[slot].instance=instance;events[slot].cursor=cursor;events[slot].active=1;
}
u32 tvc_select(const u8 *p,u32 size){
    u32 i,j,n,at,best=0,priority=0,recent=0;
    if(!ready(p,size))return 0;
    n=be32(p+12);at=be32(p+16);
    for(i=0;i<n;i++){
        const u8 *r=p+at+i*36;u32 pri=be32(r+20);
        for(j=0;j<EVENTS;j++){
            const struct Event *e=events+j;
            if(e->active && e->kind==be32(r) && e->resource==be32(r+4) && e->trigger==be32(r+8) && e->cursor>=be32(r+12) && e->cursor<be32(r+16) && (!best || pri>priority || (pri==priority && e->sequence>recent))){best=i+1;priority=pri;recent=e->sequence;}
        }
    }
    return best;
}
int tvc_render(const u8 *p,u32 size,u32 cue,u8 *out,u32 capacity){
    const u8 *r;u32 i,n,at,pos=0,j;
    if(!out || capacity<TVC_PIXELS || !ready(p,size) || cue>be32(p+12))return 0;
    for(i=0;i<TVC_PIXELS;i++)out[i]=0;
    if(!cue)return 1;
    r=p+be32(p+16)+(cue-1)*36;at=be32(r+24);n=be32(r+28);
    if(be32(p+4)==2u){
        u32 dictionary=be32(p+16)+be32(p+12)*36u;
        return grammar_bitmap(p,r,dictionary+8u,be32(p+dictionary),out);
    }
    for(i=0;i<n;i+=2)for(j=0;j<p[at+i];j++)out[pos++]=p[at+i+1];
    return 1;
}
/* User-selected lower-center 320x64 box in the 608-wide transparent canvas.
 * At 640x480: x160..480, y376..440. Keep bottom ink between EX bars.
 * Reject an invalid image instead of clipping or shrinking its characters. */
int tvc_voice_ink_valid(const u8 *ink,u32 capacity){
    u32 x,y;if(!ink || capacity<TVC_PIXELS)return 0;
    for(y=0;y<TVC_HEIGHT;y++)for(x=0;x<TVC_WIDTH;x++)
        if((ink[y*TVC_WIDTH+x]>>4) && (x<144u || x>=464u || (y>=52u && (x<224u || x>=384u))))return 0;
    return 1;
}
static u8 blend(u32 old,u32 value,u32 alpha){return (u8)((old*(15-alpha)+value*alpha+7)/15);}
int tvc_overlay_at(u8 *xfb,u32 capacity,u32 width,u32 height,u32 stride,u32 top,const u8 *ink,u32 ink_capacity){
    u32 x,y,left;
    if(!xfb || !ink || ink_capacity<TVC_PIXELS || width<TVC_WIDTH || width>1024 || (width&1) || height<80 || height>576 || stride<width*2 || stride>4096 || height>capacity/stride || top>height-TVC_HEIGHT)return 0;
    left=((width-TVC_WIDTH)/2)&~1u;
    for(y=0;y<TVC_HEIGHT;y++)for(x=0;x<TVC_WIDTH;x+=2){
        u32 a=ink[y*TVC_WIDTH+x]>>4,b=ink[y*TVC_WIDTH+x+1]>>4,uv=(a+b+1)/2;
        u8 *d=xfb+(y+top)*stride+(left+x)*2;
        if(a)d[0]=blend(d[0],16+((ink[y*TVC_WIDTH+x]&15)*219+7)/15,a);
        if(b)d[2]=blend(d[2],16+((ink[y*TVC_WIDTH+x+1]&15)*219+7)/15,b);
        if(uv){d[1]=blend(d[1],128,uv);d[3]=blend(d[3],128,uv);}
    }
    return 1;
}
int tvc_overlay(u8 *xfb,u32 capacity,u32 width,u32 height,u32 stride,const u8 *ink,u32 ink_capacity){
    return tvc_overlay_at(xfb,capacity,width,height,stride,height-76u,ink,ink_capacity);
}
