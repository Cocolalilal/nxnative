#pragma once
#include <stddef.h>
#include <stdint.h>
#import <Metal/Metal.h>
#include "nvn_deswizzle.h"

int nvn_deswz_gpu_init(id<MTLDevice> dev);
int nvn_deswz_gpu_sparse_supported(void);
// Small RGBA16F arrays: write raw component bits through an integer texture
// view, across all layers in one dispatch per mip (no per-face staging/copies).
int nvn_deswz_gpu_direct_supported(const nvn_texdesc *d);
int nvn_deswz_gpu_direct_m4(id<MTL4ComputeCommandEncoder> enc, id<MTL4ArgumentTable> table,
                            id<MTLBuffer> params, size_t params_off, id<MTLBuffer> src, uint64_t src_off,
                            const nvn_texdesc *d, unsigned level, id<MTLTexture> uint_view);
int nvn_deswz_gpu_encode(id<MTLComputeCommandEncoder> enc, id<MTLBuffer> src, uint64_t src_off,
                         const nvn_texdesc *d, unsigned level, unsigned layer,
                         id<MTLBuffer> dst, uint64_t dst_off, size_t dst_pitch);
int nvn_deswz_gpu_encode_m4(id<MTL4ComputeCommandEncoder> enc, id<MTL4ArgumentTable> table,
                            id<MTLBuffer> params, size_t params_off, id<MTLBuffer> src, uint64_t src_off, int sparse,
                            const nvn_texdesc *d, unsigned level, unsigned layer,
                            id<MTLBuffer> dst, uint64_t dst_off, size_t dst_pitch);

typedef struct {
    uint32_t row_bytes, rows, slices, bpb, gobs_x, gob2, layers;
    uint64_t lvl_off, layer_size;
    unsigned th, td;
} nvn_deswz_level;

int nvn_deswz_gpu_level_geom(const nvn_texdesc *d, unsigned level, nvn_deswz_level *out);
void nvn_deswz_gpu_bind_m4(id<MTL4ComputeCommandEncoder> enc, id<MTL4ArgumentTable> table,
                           id<MTLBuffer> src, id<MTLBuffer> dst, int sparse);
int nvn_deswz_gpu_encode_m4_layer(id<MTL4ComputeCommandEncoder> enc, id<MTL4ArgumentTable> table,
                                  id<MTLBuffer> params, size_t params_off, uint64_t src_off, int sparse,
                                  const nvn_deswz_level *g, unsigned layer,
                                  uint64_t dst_off, size_t dst_pitch);
