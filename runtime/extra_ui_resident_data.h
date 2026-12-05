#define TVC_UI_DATA 0x80622000u
#define TVC_UI_BYTES 16768u
static const u32 tvc_ui_pixels[3]={0x806220e0u,0x80623a20u,0x80623ca0u};
static const u32 tvc_ui_palettes[3]={0x80625d60u,0x0u,0x80626060u};
static const u32 tvc_ui_dims[3]={0x4e004eu,0x180018u,0xa80030u};
static const u32 tvc_ui_formats[3]={0x9u,0x2u,0x9u};
static const char *const tvc_ui_names[3]={"window_pause","cursor_pause","bottan_icon"};
