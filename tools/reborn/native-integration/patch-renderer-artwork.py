#!/usr/bin/env python3
"""Patch only the pinned build checkout, never the Legacy repository.
Original cache/queue/decoder stay intact. A reserved opaque URL goes directly
to the Android artwork callback instead of DNS, curl or provider resolvers."""
from pathlib import Path
import sys
p = Path(sys.argv[1]) / "src/tex_cache.c"
s = p.read_text()
anchor = 'static char *baixarImagem(const char *url, long *n, TexFetchTrace *trace) {'
assert s.count(anchor) == 1
s = s.replace('#include "rede.h"', '#include "rede.h"\n#ifdef NV_ANDROID\n#include "android.h"\n#endif', 1)
s = s.replace(anchor, anchor + '''
#ifdef NV_ANDROID
  if (!strncmp(url, "https://reborn.invalid/art/", sizeof("https://reborn.invalid/art/")-1)) {
    int status=0,retry=0;
    char error[128];
    Uint32 started=SDL_GetTicks();
    char *body=android_http("GET",url,"",NULL,15000,&status,&retry,n,error,sizeof error);
    if(trace) { trace->netCalls++; trace->netMs+=SDL_GetTicks()-started; }
    if(status!=200 || !body || *n<=0 || *n>8L*1024*1024) {
      free(body); *n=0; return NULL;
    }
    return body;
  }
#endif
''',1)
p.write_text(s)

# The candidate must not run Legacy's independent network/account stack.
p = Path(sys.argv[1]) / "src/rede.c"
s = p.read_text()
anchor = "static int abrirAte(unsigned long ms) {"
assert s.count(anchor) == 1
s = s.replace(anchor, anchor + '\n  if (getenv("REBORN_LIVE_HOME")) return 0;', 1)
p.write_text(s)
# Account mutations remain official-only. In the native candidate expose
# only the original row style editor until official mutation adapters exist.
p = Path(sys.argv[1]) / "src/ctxmenu.c"
s = p.read_text()
anchor = "  if (!ci) return;\n  // A LINHA DO AMIGO"
assert s.count(anchor) == 1
s = s.replace(anchor, '''  if (!ci) return;
  if (getenv("REBORN_LIVE_HOME")) {
    if (filChave[0] && fil_estilos(filChave, NULL, NULL, FIL_TIPO_N)>0)
      juntar("Estilo da fileira", OP_ESTILO);
    foco=0;
    return;
  }
  // A LINHA DO AMIGO''', 1)
p.write_text(s)
