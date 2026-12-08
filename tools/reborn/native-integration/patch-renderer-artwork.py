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
