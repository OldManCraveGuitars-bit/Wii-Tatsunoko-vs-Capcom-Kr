#ifndef TVC_GPU_OVERLAY_H
#define TVC_GPU_OVERLAY_H
#include "subtitle.h"
int tvc_gpu_overlay(const u8 *ink,u32 width,u32 xfb_height,u32 efb_height,u32 top);
extern volatile u32 tvc_gpu_observed[3];
extern volatile u32 tvc_gpu_diagnostic[8];
#endif
