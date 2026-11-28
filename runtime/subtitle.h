#ifndef TVC_SUBTITLE_H
#define TVC_SUBTITLE_H
typedef unsigned char u8;
typedef unsigned int u32;
#define TVC_WIDTH 608u
#define TVC_HEIGHT 64u
#define TVC_PIXELS (TVC_WIDTH*TVC_HEIGHT)
/* kind: 1 THP displayed frame, 2 character audio sample, 3 music sample.
 * resource is the original path CRC32, trigger the original movie/sample ID.
 * instance must change on EVERY playback start, including repeated voices.
 * cursor must come from the decoder/AX playhead; never a PC/wall clock.
 */
int tvc_pack_valid(const u8 *pack,u32 size);
int tvc_has_cue(const u8 *pack,u32 size,u32 kind,u32 resource,u32 trigger);
u32 tvc_cue_kind(const u8 *pack,u32 size,u32 cue);
void tvc_reset(void);
void tvc_event(u32 kind,u32 resource,u32 trigger,u32 instance,u32 cursor,u32 active);
u32 tvc_select(const u8 *pack,u32 size);
int tvc_render(const u8 *pack,u32 size,u32 cue,u8 *ink,u32 capacity);
int tvc_voice_ink_valid(const u8 *ink,u32 capacity);
int tvc_overlay(u8 *xfb,u32 capacity,u32 width,u32 height,u32 stride,const u8 *ink,u32 ink_capacity);
int tvc_overlay_at(u8 *xfb,u32 capacity,u32 width,u32 height,u32 stride,u32 top,const u8 *ink,u32 ink_capacity);
#endif
