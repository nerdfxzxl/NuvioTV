#ifndef RH_ART_CACHE_H
#define RH_ART_CACHE_H
#include "gles_backend.h"
#include <stddef.h>
#include <stdint.h>
/* The original single render-thread upload model; worker owns only decoded
 * RGBA. A memory-bounded worker pool uses the existing artwork service.
 * It returns malloc-owned tightly packed RGBA8 (or NULL on failure). */
typedef struct {unsigned char *pixels;int w,h;} RhPixels;
typedef RhPixels (*RhArtDecode)(void *user,const char *key,int limit);
typedef struct RhArtCache RhArtCache;
typedef struct {GLuint tex;int w,h;float focal_x;} RhArtTexture;
RhArtCache *rh_art_create(RhGles *gl,size_t gpu_budget,size_t cpu_budget,RhArtDecode decode,void *user);
void rh_art_destroy(RhArtCache *c);
/* Context loss: join workers and release CPU data without deleting GL names in another context. */
void rh_art_destroy_context(RhArtCache *c,int valid);
void rh_art_begin(RhArtCache *c,uint64_t now_ms);
RhArtTexture rh_art_request(RhArtCache *c,const char *key,int hero,int priority);
/* Bounded render-thread upload, one stripe at most per call. */
int rh_art_pump(RhArtCache *c,size_t upload_bytes);
size_t rh_art_gpu_bytes(RhArtCache *c);
#endif
