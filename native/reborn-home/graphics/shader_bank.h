#ifndef RH_SHADER_BANK_H
#define RH_SHADER_BANK_H
#include "shader_modes.h"
#include <stddef.h>
const char *rh_vertex_source(void);
int rh_shader_sdf(GfxModo mode);
/* Return length excluding NUL; zero for invalid mode, NULL or insufficient capacity. */
size_t rh_fragment_source(GfxModo mode,char *out,size_t cap);
#endif
