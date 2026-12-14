/* Original Legacy gfx.c shader bank, extracted without changing shader strings. */
static const char *VS =
  NV_GLSL_PREFIXO
  "attribute vec2 aPos;\n"
  "uniform vec4 uRect;\n"
  "uniform vec2 uTela;\n"
  // MARGEM DE 1 PX NOS MODOS DE SDF. O quad era o proprio rect, entao tudo que
  // o SDF pintasse com d > 0 caia fora dele e era cortado: a metade de fora da
  // rampa da borda sumia nos lados retos (a borda saia dura, com degrau de
  // pixel quando o rect anda em fracao) e o GFX_ANEL, que era centrado na
  // borda, perdia a metade de fora do traco nos lados retos e a mantinha nos
  // cantos — traco de 1 px no reto e 2 px na curva, o contorno "quebrado".
  // Com a margem a rampa inteira cabe no quad; vUv continua 0..1 NO RECT (a
  // margem sai com vUv um pouco fora disso, e o SDF da cobertura 0 la).
  // uMargem e 0 nos modos sem SDF (texto, icones, rampas) e no retangulo de
  // canto vivo (raio 0), que seguem iguais — ver gfx_rect.
  // Rect vazio ou invertido nao cresce: a divisao abaixo nao pode ver zero.
  "uniform float uMargem;\n"
  "varying highp vec2 vUv;\n"
  // vAmb: a posicao do fragmento NA TELA, em 0..1 (x da esquerda, y de
  // baixo — a orientacao de gl_FragCoord), para ler a luz ambiente assada.
  // E o mesmo numero que gl_FragCoord.xy dividido pelo tamanho do alvo dava,
  // so que interpolado do vertice. MEDIDO na C9 (Mali-G71): a coordenada de
  // textura derivada de gl_FragCoord no fragmento custava ~15 ms por passada
  // de tela cheia (home nas fileiras a 45 fps; 60 so com esta troca);
  // interpolada, nada. Nos centros de pixel os dois numeros sao iguais.
  "varying highp vec2 vAmb;\n"
  // uSub: o PEDACO do rect que o quad cobre (x0, y0, x1, y1 em fracao dele;
  // (0,0,1,1) = o rect inteiro). vUv continua medido no rect inteiro, entao o
  // fragmento de um pedaco e o MESMO do desenho inteiro — e o que deixa
  // gfx_sombra_vazada pular o miolo de uma sombra que um painel opaco cobre.
  // A margem de 1 px so cresce nos lados do pedaco que sao borda do rect.
  "uniform vec4 uSub;\n"
  // uGiro: rotacao de grupo (gfx_girar) — cos, sin e o pivo em pixels. O
  // default de um uniform recem-linkado e 0, e por isso gfx_iniciar manda
  // (1, 0, 0, 0) a todo programa: com cos 0 tudo colapsaria no pivo.
  "uniform vec4 uGiro;\n"
  "void main(){\n"
  "  vec2 a = mix(uSub.xy, uSub.zw, aPos);\n"
  "  vec2 sg = mix(-step(uSub.xy, vec2(0.0)), step(vec2(1.0), uSub.zw), aPos);\n"
  "  vec2 e = sg * uMargem * step(0.5, min(uRect.z, uRect.w));\n"
  "  vUv = a + e / max(uRect.zw, vec2(0.5));\n"
  "  vec2 p = uRect.xy + a * uRect.zw + e;\n"
  "  vec2 dg = p - uGiro.zw;\n"
  "  p = uGiro.zw + vec2(dg.x*uGiro.x - dg.y*uGiro.y, dg.x*uGiro.y + dg.y*uGiro.x);\n"
  "  vAmb = vec2(p.x/uTela.x, 1.0-p.y/uTela.y);\n"
  "  gl_Position = vec4(p.x/uTela.x*2.0-1.0, 1.0-p.y/uTela.y*2.0, 0.0, 1.0);\n"
  "}\n";

// O SDF corrige pela proporcao do rect (uAspect), senao o canto de um card
// landscape sai oval.
// UM PROGRAMA POR MODO. Antes isto era um shader unico com um `uniform int
// uModo` e oito caminhos. Mesmo com o if sendo coerente para o desenho inteiro,
// a GPU reserva registradores pelo PIOR caminho do shader, e menos
// registradores livres significa menos fragmentos em voo ao mesmo tempo — a
// Mali-G71 desta TV entregava ~40fps com apenas duas camadas de tela cheia.
// Com um programa enxuto por modo cada desenho usa so o que precisa.
// Tamanho da copia desfocada (gfx_desfocado); o GFX_SNAP precisa dele no shader.
#define NV_DESF_W 96
#define NV_DESF_H 54
#define NV_STR_(x) #x
#define NV_STR(x) NV_STR_(x)

#include "gfx_sgsr.h"
#include "gfx_upscale.h"

static const char *FS_CABECA =
  NV_GLSL_PREFIXO
  "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
  "varying highp vec2 vUv;\n"
  "varying highp vec2 vAmb;\n"
  "#else\n"
  "varying mediump vec2 vUv;\n"
  "varying mediump vec2 vAmb;\n"
  "#endif\n"
  "uniform sampler2D uTex;\n"
  "uniform float uFoco;\n"
  "uniform float uBorda;\n"
  "uniform float uVarre;\n"
  "uniform vec4  uVeu;     // GFX_CARD: dois veus da base (fracao, alfa)\n"
  "uniform float uDesliza;\n"
  "#if !defined(GL_ES) || defined(GL_FRAGMENT_PRECISION_HIGH)\n"
  "uniform highp vec2 uPar;\n"
  "#else\n"
  "uniform mediump vec2 uPar;\n"
  "#endif\n"
  "uniform float uRaio;\n"
  "uniform vec4  uCor;\n"
  "uniform float uAspect;\n"
  "uniform float uTexAsp;   // w/h da TEXTURA; 0 = nao ajustar\n"
  "uniform float uForceCover;\n"
  "uniform float uVeuTela;   // GFX_CARD: os veus de borda da tela de perfis, no fragmento (gfx.h)\n"
  "uniform vec4  uJan;\n"
  // A COR DO FUNDO DA PAGINA, para as rampas que dissolvem a arte nela
  // (destaque, destaque cheio, detalhe). Era vec3(0.051) cravado em cada uma;
  // com o tema dinamico estilizado o fundo e tingido (layout.h,
  // NV_COR_FUNDO_R), e a rampa cravada deixaria uma emenda onde a arte acaba.
  "uniform vec3  uFundo;\n"
  "uniform vec3  uAcento;\n"
  // Cor viva: paradas do degrade, relogio, luzes de regiao e o "vazar" das
  // rampas (imersiva: a arte se apaga em alfa em vez de se fundir no fundo,
  // e o que aparece por tras e a luz ambiente). Cada programa so declara de
  // fato o que usa — o resto some no link e volta -1.
  "uniform vec3  uGrad0;\n"
  "uniform vec3  uGrad1;\n"
  "uniform vec3  uGrad2;\n"
  "uniform float uTempo;\n"
  "uniform vec3  uReg0;\n"
  "uniform vec3  uReg1;\n"
  "uniform vec3  uReg2;\n"
  "uniform vec3  uReg3;\n"
  "uniform float uVaza;\n"
  "uniform vec4  uDin;\n"
  // A LUZ AMBIENTE ASSADA, LIDA PELO PROPRIO SHADER DA ARTE (30/09/2026).
  //
  // Com o tema imersivo o destaque de tela cheia sai com alfa = 1 - rampa
  // (uVaza) e e MISTURADO sobre a luz ambiente pintada antes dele: duas
  // camadas de tela cheia, uma delas com a leitura da tela que a mistura
  // exige. MEDIDO na C9 (Mali-G71, home parada, imersiva): 44 fps; sem o
  // destaque, 60; sem a luz, 53. Aqui a luz entra como SEGUNDA TEXTURA
  // (uAmb, unidade 1, em coordenadas de tela) e a mistura e feita no
  // fragmento: mix(c, amb, rampa) e exatamente c*a + amb*(1-a) com
  // a = 1 - rampa, o mesmo pixel do blend, so que OPACO e sem a leitura da
  // tela. O quad da luz por baixo deixa de ser pintado (gfx_ambiente
  // "pendente", ver gfx_rect). uAmbOn liga o caminho; a UV da luz e vAmb, a
  // posicao na tela vinda do vertex shader — nao gl_FragCoord (ver o VS).
  "uniform sampler2D uAmb;\n"
  "uniform float uAmbOn;\n"
  // CAMADAS DO DESTAQUE NUMA PASSADA SO (gfx_hero_camadas, GFX_*_CAM). Durante o
  // crossfade a arte que sai e a que entra eram DUAS passadas de tela cheia
  // misturadas sobre a luz pintada antes: tres
  // telas, duas delas lendo a tela. MEDIDO na C9 (Mali-G71): 42 ms por quadro
  // enquanto durava, em toda troca de destaque da navegacao; a mesma passada
  // opaca, ~4 ms. Aqui o fragmento faz a conta que o blend fazia, na ordem:
  // fundo (luz assada ou cor do fundo), depois a camada B
  // (uTexB/uAlfaB, a arte que sai), depois a camada A (uTex/uCor.a). Cada
  // camada passa pelo mesmo nv_dither que passava sozinha, entao o pixel e o
  // do blend a menos do arredondamento do mixer de 8 bits.
  "uniform sampler2D uTexB;\n"
  "uniform float uTexAspB;\n"
  "uniform float uAlfaB;\n"
  // DITHER DOS DEGRADES (25/09/2026, foto do dono: "o gradiente fica duro").
  //
  // MEDIDO na captura do framebuffer da C9 (Mali-G71, R8G8B8A8): a luz do
  // canto da gaveta de Categorias sobe de (18,18,20) a (23,28,33) em 43 faixas
  // de 1/255 de ~10 px cada; a luz do painel de previa, (20,20,22)->(21,21,24)
  // em faixas de ate 171 px. O degrau e SEMPRE 1/255 — nunca 2 dentro de uma
  // rampa —, entao nao e precisao do shader nem superficie de 16 bits: e o
  // 8 bits do framebuffer num degrade escuro e de pouco contraste, que o OLED
  // mostra como contorno. Remedio: ruido de meio degrau antes de quantizar.
  //
  // O ruido entra NA COR, dividido pelo alfa. Com o blend
  // SRC_ALPHA/ONE_MINUS_SRC_ALPHA o resultado e c*a + dst*(1-a): somar n/a em
  // c desloca o pixel final em exatamente n, sem saber o destino. Ruido no
  // alfa nao resolveria o RGB sobre GL — o deslocamento seria n*|c-dst|, diferente por canal e
  // quase nulo num veu sobre fundo escuro. O clamp limita o deslocamento ao
  // fisicamente possivel ([-c*a, (1-c)*a]): num veu preto o ruido so clareia,
  // o que ainda desfaz o contorno. Opaco (a = 1) e o ruido puro.
  //
  // Ruido: interleaved gradient noise (Jimenez) sobre gl_FragCoord, parado no
  // tempo — ruido temporal cintilaria. Precisa de highp (o fract de 52,98*x
  // em fp16 vira padrao); sem highp, Bayer 4x4, exato em fp16. Custo: ~6 ALU.
  "float nv_bayer2(vec2 a){ a = floor(a); return fract(dot(a, vec2(0.5, a.y * 0.75))); }\n"
  "float nv_ruido_bayer(){\n"
  "  vec2 p = mod(gl_FragCoord.xy, 4.0);\n"
  "  return nv_bayer2(p * 0.5) * 0.25 + nv_bayer2(p) + 0.03125;\n"
  "}\n"
  "#if defined(GL_FRAGMENT_PRECISION_HIGH) || !defined(GL_ES)\n"
  "float nv_ruido(){\n"
  "  highp float f = fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)));\n"
  "  return fract(52.9829189 * f);\n"
  "}\n"
  "#else\n"
  "float nv_ruido(){ return nv_ruido_bayer(); }\n"
  "#endif\n"
  // 2x2 BAYER (levels 0, .5, .75, .25 — the classic matrix), ~7 ALU ops. The
  // 4x4 above costs ~23 ops (two mod/floor/dot/fract rounds plus the tail), and
  // on the GPUs that run with light effects every op per pixel is what the
  // frame is made of: MEASURED on the TCL Smart TV Pro (Mali-G52, GPU timer
  // query, 06/10/2026) ~0.25 ms per shader op per full screen, so a dithered
  // full-screen veil paid ~4 ms for the dither alone. With a 1/255 amplitude
  // four levels already break the band into steps the eye does not resolve.
  "float nv_ruido_leve(){\n"
  "  vec2 p = fract(gl_FragCoord.xy * 0.5);\n"
  "  return p.x + 1.5 * p.y - 4.0 * p.x * p.y + 0.125;\n"
  "}\n"
  // uLeve > 0.5 = EFEITOS LEVES (gpunivel.h, nivel 1): o ruido passa a ser o
  // BAYER 4x4 (mediump, exato em fp16, poucas ALU) em vez do highp. Antes a
  // cor saia SEM ruido nenhum, e as faixas de 8 bits voltavam justamente nas
  // TVs mais fracas — MEDIDO na TCL Smart TV Pro (Mali-G52, fica no nivel 1:
  // "[gpu-nivel] decidido: fica no nivel 1", 40 fps), dono 02/10: "o fundo
  // ta com o degrade ruim na TCL". O desvio e uniforme para o desenho
  // inteiro, entao todo fragmento toma o mesmo lado.
  "uniform float uLeve;\n"
  "uniform float uDither;\n"
  "vec4 nv_dither(vec3 c, float a){\n"
  "  if (uDither == 0.0) return vec4(c, a);\n"
  "  float n = ((uLeve > 0.5 ? nv_ruido_leve() : nv_ruido()) - 0.5) * (uDither / 255.0);\n"
  // The TV mixes the video plane using framebuffer alpha. RGB noise alone
  // cannot break its bands. Opaque/transparent endpoints must stay exact;
  // over opaque GL content the separate alpha blend still yields one.
  "  float ad = (a > 0.0 && a < 1.0) ? clamp(a + 2.0*n, 0.0, 1.0) : a;\n"
  "  return vec4(clamp(c + n / max(a, 0.004), 0.0, 1.0), ad);\n"
  "}\n"
  // uAlt = altura do rect em PIXELS DO ALVO. O SDF mede em fracao da altura,
  // entao 1 px la e 1/uAlt; e o que deixa a rampa da borda com 1 px em
  // qualquer tamanho (ver borda() em FS_SDF).
  "uniform float uAlt;\n"
  "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
  "#define NV_HP highp\n"
  "#else\n"
  "#define NV_HP mediump\n"
  "#endif\n"
  // GFX_TEXTO faux bold: line scale and copy offsets. mediump would put a
  // ~1000-texel line up to half a texel off (soft or shimmering glyphs).
  "uniform NV_HP vec3 uPeso;\n"
  // O fundo social (GFX_SOCIAL), como funcao da posicao na tela (y para
  // baixo), para o modo SOCIAL e para servir de fundo em gfx_hero_camadas.
  "vec3 nv_social(vec2 p){\n"
  "  float glow = 1.0-smoothstep(0.0,0.95,length((p-vec2(0.88,0.18))*vec2(1.0,1.25)));\n"
  "  float ribbon = 1.0-smoothstep(0.04,0.40,abs(p.y-0.12-p.x*0.44));\n"
  "  vec3 c = mix(vec3(0.105,0.065,0.095),vec3(0.40,0.14,0.18),glow);\n"
  "  c += vec3(0.065,0.028,0.020)*ribbon*glow;\n"
  "  c = mix(c,vec3(0.047,0.045,0.055),smoothstep(0.44,1.0,p.y));\n"
  "  return c;\n"
  "}\n";

// SDF de retangulo arredondado, corrigido pela proporcao — sem a correcao o
// canto de um card landscape sai oval.
//
// p E q EM highp (onde a GPU tem): o parametro era mediump e rebaixava o vUv
// highp para fp16 na entrada. fp16 tem 11 bits de mantissa: num cartao de
// 1500x900 o p.x anda em degraus de 1/2048 da altura, e a posicao da borda
// erra ate 0,4 px (simulado em fp16; 0,3 px numa linha de Ajustes de
// 1200x96, 0,1 px numa pilula) — com rampa de 1 px isso e borda tremida. q =
// |p| - b e pequeno perto da borda, entao dali em diante mediump basta: so
// as duas linhas pagam highp (erro simulado depois: 0,02 px).
//
// borda(d) e a cobertura com rampa de UM PIXEL centrada na borda. Era
// smoothstep(0.006,-0.006,d): 1,2% da ALTURA, que numa pilula de 56 px da
// 0,7 px (serrilha nas pontas) e num painel de 900 px da 11 px (borda
// borrada). Um clamp linear sobre a distancia em pixels e o antialias de SDF
// de livro, e custa menos que o smoothstep.
static const char *FS_SDF =
  "float sdf(NV_HP vec2 uv, float r, float asp){\n"
  "  NV_HP vec2 p = (uv - 0.5) * vec2(asp, 1.0);\n"
  "  NV_HP vec2 qh = abs(p) - (vec2(0.5*asp, 0.5) - r);\n"
  "  vec2 q = qh;\n"
  "  return min(max(q.x,q.y),0.0) + length(max(q,0.0)) - r;\n"
  "}\n"
  "float borda(float d){ return clamp(0.5 - d * uAlt, 0.0, 1.0); }\n"
  // Rect with square corners (uRaio 0, the full-screen passes): the SDF would
  // give 1 in every pixel of the quad (uAlt is 8192 there, the ramp is a step
  // at the rect edge, and the quad IS the rect). ~15 ops per pixel saved on
  // every full-screen veil, destaque and background; a uniform branch costs
  // nothing on Mali. The rounded case is untouched.
  "float bordaR(NV_HP vec2 uv, float r, float asp){ return r > 0.0 ? borda(sdf(uv, r, asp)) : 1.0; }\n";

// "cover": recorta o excedente em vez de deformar a arte.
static const char *FS_COVER =
  "vec2 coverAsp(vec2 uv, float asp){\n"
  "  if (asp <= 0.0) return uv;\n"
  "  float ra = uAspect / asp;\n"
  "  if (ra > 1.0) uv.y = (uv.y - 0.5) / ra + 0.5;\n"
  "  else          uv.x = (uv.x - 0.5) * ra + 0.5;\n"
  "  return uv;\n"
  "}\n"
  "vec2 cover(vec2 uv){ return coverAsp(uv, uTexAsp); }\n"
  "";

static const char *FS_CORPO[GFX_NMODOS] = {
  // GFX_CARD — arte inteira com cantos e especular no foco (sem zoom nem corte)
  "uniform float uReflexo;\n"
  "#ifdef HERO_CARD\n"
  "uniform vec4 uHeroiVeu;\n"
  "#endif\n"
  "void main(){\n"
  // Modern episode images keep square lower corners above the text panel.
  "  float d = sdf(vUv, uVeu.x < -1.5 && vUv.y > 0.5 ? 0.0 : uRaio, uAspect);\n"
  "  float m = borda(d);\n"
  "  if (m <= 0.001) discard;\n"
  // COVER VIRA CONTAIN quando a arte foge muito da moldura (issue #89):
  // catalogo como o Xperience declara fileira deitada mas serve o poster
  // retrato de sempre — cover num card 16:9 cortava ~60% da altura. Aqui
  // a amostragem abre no eixo oposto e a faixa recebe a cor do esqueleto,
  // a mesma do card vazio. Dentro de +/-25% de proporcao segue cover.
  "#ifdef HERO_CARD\n"
  "  vec3 cor = texture2D(uTex, clamp(cover(vUv), 0.0, 1.0)).rgb;\n"
  "#else\n"
  "  float ra = uAspect / max(uTexAsp, 0.01);\n"
  "  float contem = (uForceCover < 0.5 && uTexAsp > 0.05 && (ra < 0.80 || ra > 1.25)) ? 1.0 : 0.0;\n"
  "  vec2 uv0 = cover(vUv);\n"
  // A native portrait card can use a restrained focal shift from the existing
  // decoded image palette. uPar.y is otherwise unused by GFX_CARD.
  "  if (uForceCover > 0.5 && uAspect < 1.0 && uTexAsp > uAspect) {\n"
  "    float visible = uAspect / uTexAsp;\n"
  "    uv0.x += uPar.y * (1.0 - visible);\n"
  "  }\n"
  "  if (contem > 0.5) {\n"
  "    uv0 = vUv;\n"
  "    if (ra > 1.0) uv0.x = (uv0.x - 0.5) * ra + 0.5;\n"
  "    else          uv0.y = (uv0.y - 0.5) / ra + 0.5;\n"
  "  }\n"
  // SEM OVER-SCAN E SEM ZOOM NO FOCO (issue #176). Havia aqui uma amostragem a
  // 0.94 em repouso e 0.89 com foco (3% e ate 5,5% cortados de cada borda,
  // "reserva de parallax" do Top Shelf da Apple) mais o deslocamento uPar. So
  // que a arte que chega e o cartaz inteiro, e provedores como o TopPosters
  // gravam a nota na BASE da imagem: o foco a cortava justo onde ela mora. Quem
  // cresce no foco e o cartao inteiro (moldura + arte, home.c), nunca a arte
  // por dentro. uPar segue so na luz, que nao corta nada.
  "  vec2 uv = uv0;\n"
  "  vec3 cor = (contem > 0.5 && (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0))\n"
  "    ? vec3(0.173)\n"
  "    : texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;\n"
  "#endif\n"
  "  if (uFoco > 0.004) {\n"
  // uVarre = a LUZ ENTRANDO (revela.h): a faixa nasce fora do canto
  // inferior esquerdo e desliza ate o repouso; em 0 e o especular de sempre.
  // Um pouco mais forte enquanto anda, para o olho seguir a passagem.
  "    float e = (dot(vUv-0.5, vec2(0.5029,-0.8644)) + uPar.x*3.0 + uVarre) * 3.0;\n"
  "    cor += exp(-e*e) * (0.16 + 0.10*min(abs(uVarre),1.0)) * uFoco * uReflexo;\n"
  "    cor *= (0.80 + 0.20*uFoco);\n"
  // O REBORDO E OPCIONAL (Ajustes > Borda no cartaz em foco). O resto do
  // bloco de foco fica: o cartaz em foco continua mais claro e com o
  // especular, entao desligar a borda nao deixa o foco invisivel.
  "    cor += smoothstep(0.010,0.0,abs(d)) * uFoco * 0.35 * uBorda;\n"
  "  } else cor *= 0.80;\n"
  // THE EDGE VEILS OF THE PROFILE PICKER, IN THE CARD (gfx_card_veu_tela_atual).
  // Over a black background a black veil of alpha v is cor *= (1 - v), so the
  // poster wall can carry the two veils itself: the same ramps as GFX_VEU_TOPO
  // (0..330 px, 0.92) and GFX_VEU_BAIXO (780..1080 px, 0.95), measured on the
  // screen (vAmb.y counts from the bottom). Same pixel, two full-width passes
  // less per frame (0.59 screens). MEASURED on the TCL Smart TV Pro
  // (Mali-G52): the picker frame is fill-bound at ~7-8 ms per screen.
  "#ifndef HERO_CARD\n"
  "  if (uVeuTela > 0.5) {\n"
  "    float sy = 1.0 - vAmb.y;\n"
  "    float vt = smoothstep(1.0, 0.15, sy / 0.3055556) * 0.92;\n"
  "    float tb = clamp((sy - 0.7222222) / 0.2777778, 0.0, 1.0);\n"
  "    float gb = tb * tb * (3.0 - 2.0 * tb); gb = gb * gb * 0.95;\n"
  "    cor *= (1.0 - vt) * (1.0 - gb);\n"
  "  }\n"
  "#endif\n"
  // O VEU DA BASE NO MESMO FRAGMENTO DA ARTE (gfx_veu_card_atual). Desenhado
  // como passada separada, ele e a arte dividiam a MESMA cobertura de borda:
  // no pixel da borda a arte entra com m e o veu escurece so m dela, entao
  // ali sobra arte quase sem veu — um fio claro na base e na curva de baixo
  // do card (fotos do dono, 01/10/2026). Aqui o veu escurece a arte inteira
  // e so depois a borda recorta. Mesma rampa do GFX_BRILHO_TOPO com
  // uPar = (1, 0.42) sobre um retangulo de `fracao` da altura.
  // Compile the tint only for Hero artwork; ordinary cards keep their shader.
  "#ifdef HERO_CARD\n"
  "  float a = (1.0-smoothstep(0.30,0.66,vUv.x))*uHeroiVeu.a;\n"
  "  cor = mix(cor, uHeroiVeu.rgb, a);\n"
  "#endif\n"
  // Opaque episode art carries its black veil and watched tint in one pass.
  "  if (uVeu.x < 0.0) {\n"
  "    float t = clamp(vUv.y, 0.0, 1.0);\n"
  "    float g = mix(0.06, 0.18, smoothstep(0.00, 0.22, t));\n"
  "    g = mix(g, 0.62, smoothstep(0.22, 0.52, t));\n"
  "    g = mix(g, 0.86, smoothstep(0.52, 0.82, t));\n"
  "    g = mix(g, 0.95, smoothstep(0.82, 1.00, t));\n"
  "    if (uVeu.x < -1.5) g = smoothstep(0.55, 1.0, t) * 0.65;\n"
  "    cor = mix(vec3(0.133), cor, uVeu.y) * (1.0 - g) * (1.0 - uVeu.z);\n"
  "  } else if (uVeu.y > 0.0 || uVeu.w > 0.0) {\n"
  "    float yb = 1.0 - vUv.y;\n"
  "    float t1 = 1.0 - smoothstep(0.42, 1.0, yb / max(uVeu.x, 0.001));\n"
  "    float t2 = 1.0 - smoothstep(0.42, 1.0, yb / max(uVeu.z, 0.001));\n"
  "    float v = 1.0 - (1.0 - uVeu.y * t1 * t1) * (1.0 - uVeu.w * t2 * t2);\n"
  "    cor = mix(cor, vec3(0.02, 0.02, 0.03), v);\n"
  "  }\n"
  "  gl_FragColor = uVeu.x < 0.0 ? nv_dither(cor, m * uCor.a) : vec4(cor, m * uCor.a);\n"
  "}\n",

  // GFX_SOMBRA — mancha difusa atras do item em foco
  "void main(){\n"
  "  float d = sdf(vUv, uRaio, uAspect);\n"
  // MANCHA COM QUEDA RADIAL: 1 no centro, 0 na borda do retangulo, com a
  // curva ao quadrado para a luz morrer devagar. Era smoothstep(0.22,-0.03,d)
  // — um disco solido com 20% de penumbra, que na tela de perfis saia como
  // uma laje colorida. A cor vem de uCor (preto = sombra; a cor de um perfil
  // = luz ambiente em perfilsel.c). Nao havia chamador em src/ antes disso.
  // uPar.x > 0: a queda e de uPar.x PIXELS a partir da borda (o box-shadow
  // do CSS), e nao da metade da altura. Numa peca ALTA e estreita (a rail do
  // menu, 88 x 700) a distancia em fracao da altura nunca passava de ~0,06 e
  // a mancha nao aparecia. uAlt e a altura em px do alvo.
  "  float t = uPar.x > 0.0 ? clamp(-d * uAlt / uPar.x, 0.0, 1.0)\n"
  "                         : clamp(-d * 2.0, 0.0, 1.0);\n"
  "  gl_FragColor = nv_dither(uCor.rgb, t * t * uFoco * uCor.a);\n"
  "}\n",

  // GFX_COR — retangulo/pilula de cor solida
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  gl_FragColor = vec4(uCor.rgb, uCor.a*m);\n"
  "}\n",

  // GFX_HERO — arte da faixa superior, dissolvendo no fundo.
  //
  // As duas rampas sao as do app web, MEDIDAS nos pseudo-elementos de
  // .home-modern-hero-media (getComputedStyle, nao leitura de folha):
  //
  //   ::before  horizontal, cobrindo os 639px ESQUERDOS de 1421 (= 45% da UV):
  //             #0d0d0d -> 0.86 em 22% -> 0.56 em 46% -> 0.16 em 76% -> 0
  //   ::after   vertical, altura toda:
  //             0 ate 82% -> 0.25 em 89.2% -> 0.65 em 95.5% -> solido no fim
  //
  // Sao rampas LINEARES POR PARTES, entao a conta usa clamp e nao smoothstep:
  // um smoothstep unico nao passa pelos pontos intermediarios (em 89.2% dava
  // 0.35 no lugar de 0.25) e e justamente o miolo da rampa que se enxerga.
  //
  // O que estava aqui antes vinha do app da Apple: o fade vertical comecava em
  // 45% da altura, quase o dobro de cedo, e o horizontal MULTIPLICAVA a cor
  // (c*0.35) em vez de fundir no fundo — o que deixava a borda dura visivel em
  // vez de dissolver.
  "void main(){\n"
  "  float xd = vUv.x - uDesliza;\n"
  "  float dentro = step(0.0, xd) * step(xd, 1.0);\n"
  "  vec3 c = texture2D(uTex, clamp(cover(vec2(xd, vUv.y)), 0.0, 1.0)).rgb;\n"
  "  if (uFoco < -0.5) { gl_FragColor = nv_dither(c, uCor.a*dentro); return; }\n"
  "  vec3 bg = uFundo;\n"   // #0d0d0d fora do estilizado
  "  float y = vUv.y;\n"
  "  float av = clamp((y-0.820)/0.072,0.0,1.0)*0.25\n"
  "           + clamp((y-0.892)/0.063,0.0,1.0)*0.40\n"
  "           + clamp((y-0.955)/0.045,0.0,1.0)*0.35;\n"
  "  float t = vUv.x/0.45;\n"
  "  float ah = 1.0 - clamp(t/0.22,0.0,1.0)*0.14\n"
  "                 - clamp((t-0.22)/0.24,0.0,1.0)*0.30\n"
  "                 - clamp((t-0.46)/0.30,0.0,1.0)*0.40\n"
  "                 - clamp((t-0.76)/0.24,0.0,1.0)*0.16;\n"
  "  ah *= step(vUv.x, 0.45);\n"
  // uPar.x > 0.5 = SO AS RAMPAS, como veu com alpha: por cima do trailer que
  // toca atras do canvas no lugar da arte (trailer.h). Mesma regra do
  // GFX_DETALHE.
  "  if (uPar.x > 0.5) { vec3 vb = (uAmbOn > 0.5) ? texture2D(uAmb, vAmb).rgb : bg;\n"
  "    gl_FragColor = nv_dither(vb, clamp(ah + av - ah*av, 0.0, 1.0) * uCor.a); return; }\n"
  "  if (uAmbOn > 0.5) { vec3 amb = texture2D(uAmb, vAmb).rgb;\n"
  "    gl_FragColor = nv_dither(mix(c, amb, clamp(ah + av - ah*av, 0.0, 1.0)), 1.0); return; }\n"
  "  if (uVaza > 0.5) { gl_FragColor = nv_dither(c, uCor.a * dentro * (1.0 - clamp(ah + av - ah*av, 0.0, 1.0))); return; }\n"
  "  c = mix(c, bg, clamp(ah + av - ah*av, 0.0, 1.0));\n"
  "  gl_FragColor = nv_dither(c, uCor.a * dentro);\n"
  "}\n",

  // GFX_VEU — escurece a base E a esquerda, onde fica o texto sobreposto
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  float gb = smoothstep(0.34, 1.0, vUv.y);\n"
  "  float ge = smoothstep(0.62, 0.0, vUv.x) * 0.78;\n"
  // Hero A uses a tinted horizontal veil; other callers keep the original ramp.
  "  float a = uPar.x > 0.5 ? 1.0-smoothstep(0.30,0.66,vUv.x) : clamp(gb+ge-gb*ge,0.0,1.0);\n"
  "  gl_FragColor = nv_dither(uPar.x > 0.5 ? uCor.rgb : vec3(0.0), a*uCor.a*m);\n"
  "}\n",

  // GFX_TEXTO — a forma da letra vem do ALPHA da textura, nunca do RGB
  "void main(){\n"
  // uFoco = 1 - gfx_hdr_ui (UI em HDR, esmaecer.h); 0 fora do HDR.
  "  vec4 g = texture2D(uTex, vUv);\n"
  // Negative uPar.x composes snapped faux-bold copies of the cached glyphs.
  "  if (uPar.x < 0.0) {\n"
  "    NV_HP vec2 uv = vec2(vUv.x / uPeso.x, vUv.y);\n"
  "    g = texture2D(uTex, uv);\n"
  "    g.a *= step(uv.x, 1.0) * uCor.a;\n"
  "    vec3 rgb = g.rgb * g.a;\n"
  "    if (uPeso.y >= 0.0) {\n"
  "      NV_HP vec2 p = uv - vec2(uPeso.y, 0.0);\n"
  "      vec4 h = texture2D(uTex, p);\n"
  "      float a = h.a * uCor.a * step(0.0, p.x) * step(p.x, 1.0);\n"
  "      rgb = h.rgb * a + rgb * (1.0-a); g.a = a + g.a * (1.0-a);\n"
  "    }\n"
  "    if (uPeso.z >= 0.0) {\n"
  "      NV_HP vec2 p = uv - vec2(uPeso.z, 0.0);\n"
  "      vec4 h = texture2D(uTex, p);\n"
  "      float a = h.a * uCor.a * step(0.0, p.x) * step(p.x, 1.0);\n"
  "      rgb = h.rgb * a + rgb * (1.0-a); g.a = a + g.a * (1.0-a);\n"
  "    }\n"
  "    gl_FragColor = vec4(rgb / max(g.a, 0.00001) * (1.0-uFoco), g.a); return;\n"
  "  }\n"
  // uPar.x liga o tint RGB do texto em cache; logos mantem a cor original.
  "  vec3 tint = uPar.x > 0.5 ? uCor.rgb : vec3(1.0);\n"
  // For imported badge artwork only, uRaio adds the official 6dp image clip.
  // Other text/image calls pass uRaio=0 and remain pixel-identical.
  "  if (uRaio > 0.001) g.a *= borda(sdf(vUv, uRaio, uAspect));\n"
  "  gl_FragColor = vec4(g.rgb * tint * (1.0 - uFoco), g.a * uCor.a);\n"
  "}\n",

  // GFX_FUNDO — arte desfocada por mipmap (uFoco carrega o bias), com o
  // gradiente medido no aparelho: claro no topo, quase preto na base, vinheta
  "void main(){\n"
  "  // A textura ja chega desfocada pelo gaussiano de duas passadas.\n"
  "  vec3 cb = texture2D(uTex, vec2(vUv.x, 1.0 - vUv.y)).rgb;\n"
  // Curva conferida contra uma captura do app da Apple na mesma TV: a base
  // dele fica bem mais escura que a minha estava (L~39 contra L~84 a 5/6 da
  // altura) e a vinheta lateral e bem mais funda (L~55 na borda contra L~139 no
  // centro, no topo). Sem escurecer a base o texto branco das secoes de baixo
  // perde contraste; sem a vinheta a pagina nao tem centro.
  // A queda comeca tarde: no original o fundo se mantem claro ate perto da
  // metade e so entao escurece. Perseguir o brilho ABSOLUTO da referencia seria
  // erro — ele depende da arte do titulo, que e outra — entao o que se copia
  // aqui e a forma da curva.
  // Comeca a cair mais cedo e de mais baixo: com o pico em 1.12 a faixa do
  // meio ficava clara demais e o texto cinza dos cards sem foco sumia dentro
  // dela. O fundo existe para dar cor a pagina, nao para competir com o texto.
  "  float ky = mix(0.92, 0.05, smoothstep(0.16, 0.98, vUv.y));\n"
  "  float vg = 1.0 - 0.66 * smoothstep(0.46, 0.0, min(vUv.x, 1.0 - vUv.x));\n"
  "  gl_FragColor = nv_dither(cb * ky * vg, uCor.a);\n"
  "}\n",

  // GFX_VEU_TOPO — degrade de cima para baixo, sob o cabecalho fixo
  "void main(){\n"
  "  gl_FragColor = nv_dither(vec3(0.0), smoothstep(1.0,0.15,vUv.y)*uCor.a);\n"
  "}\n",

  // GFX_SNAP — imagem ja pronta: sem SDF, sem efeito, so o quad.
  // uPar.y > 0.5 diz que a fonte e um FBO: como o alvo de render tem a origem
  // no canto INFERIOR e o resto do app trabalha com y crescendo para baixo, a
  // imagem sai de cabeca para baixo se lida direto.
  // uFoco > 0: um veu de cor uCor.rgb com essa forca na MESMA passada (o veu
  // de 28% da "Arte borrada", gfx_luz_canal_desenhar); mix com 0 devolve a
  // textura exata. uPar.x > 0.5: a cor sai pelo nv_dither (o Frost). Os outros
  // chamadores passam 0 nos dois.
  // uPar.x > 1.5: a fonte e a copia desfocada de NV_DESF_W x NV_DESF_H
  // esticada na tela inteira (o fundo do Cinema). O bilinear puro, ~20x
  // ampliado, deixa as emendas dos texels a vista em losangos que o dither nao
  // apaga; o B-spline cubico por 4 leituras bilineares (GPU Gems 2, cap. 20)
  // tem derivada continua e a rampa sai lisa.
  "vec3 nv_bspline(vec2 uv){\n"
  "  vec2 ts = vec2(" NV_STR(NV_DESF_W) ".0, " NV_STR(NV_DESF_H) ".0);\n"
  "  vec2 p = uv * ts - 0.5, f = fract(p), c = p - f + 0.5;\n"
  "  vec2 f2 = f * f, f3 = f2 * f, e = 1.0 - f;\n"
  "  vec2 w0 = e * e * e / 6.0, w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0;\n"
  "  vec2 w3 = f3 / 6.0, w2 = 1.0 - w0 - w1 - w3;\n"
  "  vec2 g0 = w0 + w1, g1 = w2 + w3;\n"
  "  vec2 a = (c - 1.0 + w1 / g0) / ts, b = (c + 1.0 + w3 / g1) / ts;\n"
  "  return g0.y * (g0.x * texture2D(uTex, a).rgb + g1.x * texture2D(uTex, vec2(b.x, a.y)).rgb)\n"
  "       + g1.y * (g0.x * texture2D(uTex, vec2(a.x, b.y)).rgb + g1.x * texture2D(uTex, b).rgb);\n"
  "}\n"
  "void main(){\n"
  "  vec2 uv = (uPar.y > 0.5) ? vec2(vUv.x, 1.0 - vUv.y) : vUv;\n"
  "  vec3 t = uPar.x > 1.5 ? nv_bspline(uv) : texture2D(uTex, uv).rgb;\n"
  "  vec3 c = mix(t, uCor.rgb, uFoco);\n"
  "  gl_FragColor = uPar.x > 0.5 ? nv_dither(c, uCor.a) : vec4(c, uCor.a);\n"
  "}\n",

  // GFX_PLAY — triangulo apontando para a direita. Existe como primitiva
  // porque depender do glifo U+25B6 da fonte e loteria: se a familia embarcada
  // nao tiver o caractere, o simbolo simplesmente nao aparece, e desenhar um
  // retangulo no lugar (o que eu tinha feito) fica pior que nao ter nada.
  "void main(){\n"
  "  float dy = abs(vUv.y - 0.5) * 2.0;\n"
  "  float m = smoothstep(0.02, -0.02, vUv.x - (1.0 - dy));\n"
  "  if (m <= 0.001) discard;\n"
  "  gl_FragColor = vec4(uCor.rgb, uCor.a * m);\n"
  "}\n",

  // GFX_BLUR — uma passada de desfoque gaussiano de 9 amostras. uPar da a
  // direcao e o passo (horizontal numa passada, vertical na outra). Separar em
  // duas passadas custa 18 leituras em vez das 81 de um kernel 9x9.
  "void main(){\n"
  "  vec3 c = texture2D(uTex, vUv).rgb * 0.1633;\n"
  "  c += (texture2D(uTex, vUv + uPar).rgb        + texture2D(uTex, vUv - uPar).rgb)        * 0.1531;\n"
  "  c += (texture2D(uTex, vUv + uPar*2.0).rgb    + texture2D(uTex, vUv - uPar*2.0).rgb)    * 0.1224;\n"
  "  c += (texture2D(uTex, vUv + uPar*3.0).rgb    + texture2D(uTex, vUv - uPar*3.0).rgb)    * 0.0836;\n"
  "  c += (texture2D(uTex, vUv + uPar*4.0).rgb    + texture2D(uTex, vUv - uPar*4.0).rgb)    * 0.0477;\n"
  "  gl_FragColor = vec4(c, 1.0);\n"
  "}\n",

  // GFX_DETALHE — backdrop da tela de titulo, ja com a vinheta.
  //
  // MEDIDO no app web (getComputedStyle em .series-detail-vignette, nao leitura
  // de folha): um linear-gradient(90deg) de #0d0d0d indo a transparente, com
  // NOVE paradas — 0%:1.00  7.8%:0.95  17.16%:0.84  28.08%:0.70  40.56%:0.52
  // 51.48%:0.34  60.84%:0.18  70.2%:0.07  78%:0. Depois de 78% a arte aparece
  // limpa. Como no hero da home, sao rampas LINEARES POR PARTES: um smoothstep
  // unico erra o miolo, que e justamente onde o texto branco se apoia.
  //
  // A arte entra em "cover" com ancoragem CENTRAL, que e o que o web faz na
  // pratica: a regra e `background-position:100% 0`, mas o backdrop e 16:9 num
  // quadro 16:9 e nao sobra nada para deslocar.
  "void main(){\n"
  "  vec3 c = texture2D(uTex, clamp(cover(vUv), 0.0, 1.0)).rgb;\n"
  "  vec3 bg = uFundo;\n"   // #0d0d0d fora do estilizado
  "  float x = vUv.x;\n"
  // CURVA LISA NO LUGAR DAS RAMPAS (dono, 29/09/2026: "o gradiente do
  // detalhe ainda esta duro"). As oito rampas lineares por partes do web tem
  // quinas de inclinacao em cada parada; na TV, com 8 bits por canal, cada
  // quina vira uma faixa visivel, e a ultima (78%) termina com inclinacao
  // nao-nula — a arte "comeca" numa linha. 1 - smoothstep(0, 0.82, x) passa
  // pelas mesmas paradas com erro <= 0,05 (0.975/0.887/0.507/0.166/0.055 contra
  // 0.95/0.84/0.52/0.18/0.07) e chega a zero com inclinacao zero.
  //
  // E a BASE: a arte terminava seca na borda de baixo, onde a pagina continua
  // no fundo liso. Uma rampa vertical nos ultimos 30% leva a arte ao fundo sem
  // borda; as duas se combinam como camadas (1-(1-a)(1-b)).
  "  float a = 1.0 - smoothstep(0.0, 0.82, x);\n"
  "  float ab = smoothstep(0.70, 1.0, vUv.y) * 0.92;\n"
  "  a = 1.0 - (1.0 - a) * (1.0 - ab);\n"
  // uFoco = FORCA da vinheta: 1 no topo, 0 com a pagina rolada. No web a
  // vinheta e uma CAMADA IRMA do backdrop e tem opacidade propria — ao rolar,
  // `.detail-scrolled` leva a arte a 0.15 E a vinheta a 0 (components.css:17348).
  // Aqui os dois estao fundidos num modo so, por fill rate (ver gfx.h:21-25),
  // entao a opacidade da vinheta precisa entrar como uniforme. Sem isto ela
  // ficava em forca TOTAL sobre uma arte ja a 15%, e os 78% da esquerda — que e
  // exatamente onde o texto se apoia — viravam preto solido.
  // uPar.x > 0.5 = SO A VINHETA, como veu com alpha, sem textura. E o que a
  // pagina desenha por cima do trailer (trailer.h): o video e um plano ATRAS
  // do canvas, visto por um furo, e o texto do titulo precisa do mesmo
  // escuro a esquerda que teria sobre a arte. Mesmo perfil, mesma uFoco.
  "  if (uPar.x > 0.5) { gl_FragColor = nv_dither(bg, clamp(a,0.0,1.0) * uFoco * uCor.a); return; }\n"
  "  if (uAmbOn > 0.5) { vec3 amb = texture2D(uAmb, vAmb).rgb;\n"
  "    gl_FragColor = nv_dither(mix(c, amb, clamp(a,0.0,1.0) * uFoco), 1.0); return; }\n"
  "  if (uVaza > 0.5) { gl_FragColor = nv_dither(c, uCor.a * (1.0 - clamp(a,0.0,1.0) * uFoco)); return; }\n"
  "  c = mix(c, bg, clamp(a,0.0,1.0) * uFoco);\n"
  "  gl_FragColor = nv_dither(c, uCor.a);\n"
  "}\n",

  // GFX_HERO_CHEIO — hero ocupando a tela inteira.
  //
  // MEDIDO nos pseudo-elementos de .home-modern-hero-media com
  // `modernHeroFullScreenBackdropEnabled` ligado (1920x1062 em 0,0):
  //
  //   ::before  horizontal, cobrindo os 1248px ESQUERDOS de 1920 (= 65%):
  //             #0d0d0d -> 0.90 em 22% -> 0.80 em 46% -> 0.42 em 76% -> 0
  //   ::after   vertical, altura toda:
  //             0 ate 64% -> 0.35 em 74.8% -> 0.75 em 85.6% -> solido no fim
  //
  // As paradas percentuais sao as MESMAS do hero em faixa; o que muda e a
  // cobertura (65% da largura em vez de 45%) e a profundidade. Faz sentido: com
  // a arte ocupando a tela toda, o texto precisa de mais fundo escuro sob ele.
  "void main(){\n"
  "  float xd = vUv.x - uDesliza;\n"
  "  float dentro = step(0.0, xd) * step(xd, 1.0);\n"
  "  vec3 c = texture2D(uTex, clamp(cover(vec2(xd, vUv.y)), 0.0, 1.0)).rgb;\n"
  "  if (uFoco < -0.5) { gl_FragColor = nv_dither(c, uCor.a*dentro); return; }\n"
  "  vec3 bg = uFundo;\n"
  "  float y = vUv.y;\n"
  "  float av = clamp((y-0.640)/0.108,0.0,1.0)*0.35\n"
  "           + clamp((y-0.748)/0.108,0.0,1.0)*0.40\n"
  "           + clamp((y-0.856)/0.144,0.0,1.0)*0.25;\n"
  "  float t = vUv.x/0.65;\n"
  "  float ah = 1.0 - clamp(t/0.22,0.0,1.0)*0.10\n"
  "                 - clamp((t-0.22)/0.24,0.0,1.0)*0.10\n"
  "                 - clamp((t-0.46)/0.30,0.0,1.0)*0.38\n"
  "                 - clamp((t-0.76)/0.24,0.0,1.0)*0.42;\n"
  "  ah *= step(vUv.x, 0.65);\n"
  "  if (uPar.x > 0.5) { vec3 vb = (uAmbOn > 0.5) ? texture2D(uAmb, vAmb).rgb : bg;\n"
  "    gl_FragColor = nv_dither(vb, clamp(ah + av - ah*av, 0.0, 1.0) * uCor.a); return; }\n"
  "  if (uAmbOn > 0.5) { vec3 amb = texture2D(uAmb, vAmb).rgb;\n"
  "    gl_FragColor = nv_dither(mix(c, amb, clamp(ah + av - ah*av, 0.0, 1.0)), 1.0); return; }\n"
  "  if (uVaza > 0.5) { gl_FragColor = nv_dither(c, uCor.a * dentro * (1.0 - clamp(ah + av - ah*av, 0.0, 1.0))); return; }\n"
  "  c = mix(c, bg, clamp(ah + av - ah*av, 0.0, 1.0));\n"
  "  gl_FragColor = nv_dither(c, uCor.a * dentro);\n"
  "}\n",

  // GFX_ANEL — contorno, cheio ou tracejado, sem miolo.
  //
  // Existe porque o selo de "episodio nao assistido" da pagina de titulo e um
  // ANEL, e com GFX_COR saia um disco cinza. Pintar o miolo da cor do fundo nao
  // resolve: ali o veu esta em 0.06 e o fundo aparece atraves dele, entao o
  // "tampao" ficaria visivel como uma mancha mais clara.
  //
  // O SDF ja existente da a distancia com sinal ate a borda; um anel e
  // simplesmente `abs(d) < espessura`. Por isso este modo custa o mesmo que
  // GFX_COR e serve para retangulo arredondado tanto quanto para circulo (raio
  // 0.5 no menor lado = circulo).
  //
  // Parametros, reaproveitando uPar para nao criar uniform novo:
  //   uPar.x = espessura do traco, na mesma escala normalizada de uRaio
  //            (fracao da ALTURA do rect: 2 px = 2.0/r.h — gfx_anel faz a conta)
  //   uPar.y = numero de tracos do pontilhado; 0 (ou <0.5) = anel continuo
  //
  // O TRACO FICA POR DENTRO DO RECT, de d = -esp ate d = 0, com rampa de 1 px
  // nas duas bordas. Era `smoothstep(esp, esp*0.55, abs(d))`: um traco CENTRADO
  // na borda, com a metade de fora caindo fora do quad. Nos lados retos essa
  // metade era cortada (sobrava o lado de dentro, com a borda de fora dura) e
  // nos cantos ela aparecia. Medido: na pilula "Depois" (56 px, traco de
  // 1,5 px) uma linha de pixel no reto e duas na diagonal da curva; no anel
  // de 3 px do Reproduzir, 2,3 px no reto e 4,4 px a 45 graus. E o mesmo
  // "squircle" que agendaui.c e salvospainel.c descrevem num circulo: reto
  // nos quatro lados (o corte do quad) e cheio nas diagonais. E a rampa era
  // 45% da espessura: abaixo de ~2 px ela tinha menos de 1 px e serrilhava.
  // Agora a espessura e a mesma em todo o contorno e igual a pedida, e a borda
  // de fora do anel coincide com a do rect: anel e miolo desenhados no mesmo
  // rect dao UMA borda so. Anel por fora de outra peca: gfx_anel_fora.
  "void main(){\n"
  "  float d = sdf(vUv, uRaio, uAspect);\n"
  "  float esp = max(uPar.x, 0.0015);\n"
  "  float m = borda(d) * clamp(0.5 + (d + esp) * uAlt, 0.0, 1.0);\n"
  "  if (m <= 0.002) discard;\n"
  "  if (uPar.y > 0.5) {\n"
  "    vec2 p = (vUv - 0.5) * vec2(uAspect, 1.0);\n"
  "    float t = fract((atan(p.y, p.x) / 6.2831853 + 0.5) * uPar.y);\n"
  // Ciclo de 50%: metade traco, metade vao, com as pontas suavizadas para o
  // pontilhado nao cintilar quando o circulo e pequeno.
  "    m *= smoothstep(0.56, 0.44, t);\n"
  "    if (m <= 0.002) discard;\n"
  "  }\n"
  // ARCO (gfx_arco): uPar.y < 0 = comprimento em voltas, a partir de uDesliza
  // (fracao de volta, 0 = topo), no sentido horario.
  "  if (uPar.y < 0.0) {\n"
  "    vec2 q = (vUv - 0.5) * vec2(uAspect, 1.0);\n"
  "    float ta = fract(atan(q.x, -q.y) / 6.2831853 - uDesliza);\n"
  "    m *= smoothstep(0.0, 0.01, ta) * smoothstep(-uPar.y, -uPar.y - 0.01, ta);\n"
  "    if (m <= 0.002) discard;\n"
  "  }\n"
  "  if (uFoco < 0.0) {\n"
  "    float middle = 0.33 + 0.67 * uBorda;\n"
  "    m *= vUv.y < 0.5 ? mix(1.0,middle,vUv.y*2.0) : mix(middle,uBorda,(vUv.y-0.5)*2.0);\n"
  "  }\n"
  "  gl_FragColor = vec4(uCor.rgb, uCor.a * m);\n"
  "}\n",

  // GFX_OLHO — o olho de "marcar assistido".
  //
  // A lente e a INTERSECCAO de dois discos de raio grande deslocados para cima
  // e para baixo; e a construcao classica da forma de amendoa, e sai mais
  // barata (duas distancias) que tentar dois arcos de Bezier. O contorno e
  // `abs(d) < esp`, como no GFX_ANEL, e a iris e um disco cheio no centro.
  //
  // uPar.x > 0.5 acrescenta o risco na diagonal (estado "nao assistido"): uma
  // faixa em torno da reta y = x, com a borda apagada dos dois lados para o
  // traco nao serrilhar.
  "void main(){\n"
  "  vec2 p = (vUv - 0.5) * vec2(uAspect, 1.0);\n"
  // Centros a +-0.62 e raio 0.78: a amendoa resultante tem cerca de 1.0 de
  // largura por 0.32 de altura, que e a proporcao do glifo do web.
  "  float d = max(length(p - vec2(0.0, 0.62)) - 0.78,\n"
  "                length(p + vec2(0.0, 0.62)) - 0.78);\n"
  // Traco de 0.055 e nao 0.038: ao lado de um "+" de 5px o contorno fino fazia
  // o olho parecer de outra familia de icone. A iris tambem cresceu.
  "  float esp = 0.055;\n"
  "  float m = smoothstep(esp, esp*0.45, abs(d));\n"
  "  m = max(m, smoothstep(0.185, 0.160, length(p)));\n"
  // O risco: apaga um sulco no olho e desenha a barra dentro dele, para que o
  // traco se leia por cima da lente como no SVG (que usa dois caminhos).
  // O risco atravessa o olho inteiro, com um sulco de fundo para ele se
  // destacar por cima da lente — e o que o SVG faz com dois caminhos.
  "  if (uPar.x > 0.5) {\n"
  "    float r = (p.x - p.y) * 0.7071;\n"
  "    m *= smoothstep(0.045, 0.075, abs(r));\n"
  "    float lim = step(max(abs(p.x), abs(p.y) * 1.6), 0.60);\n"
  "    m = max(m, smoothstep(0.045, 0.026, abs(r)) * lim);\n"
  "  }\n"
  "  if (m <= 0.002) discard;\n"
  "  gl_FragColor = vec4(uCor.rgb, uCor.a * m);\n"
  "}\n",

  // GFX_FONTES — tres barras empilhadas, a de baixo mais curta: e o simbolo de
  // "lista de fontes". Substituiu o glifo do YouTube no terceiro botao redondo:
  // o app nao toca trailer do YouTube, e um botao que promete o que nao faz e
  // pior que um botao com outra funcao.
  "void main(){\n"
  "  vec2 p = (vUv - 0.5) * vec2(uAspect, 1.0);\n"
  // Tres barras de 0.12 de altura, centradas em -0.28, 0 e +0.28. A de baixo
  // tem metade da largura, que e o que faz o simbolo ler como lista e nao como
  // grade.
  "  float m = 0.0;\n"
  "  for (int i = 0; i < 3; i++) {\n"
  "    float cy = (float(i) - 1.0) * 0.28;\n"
  "    float larg = (i == 2) ? 0.24 : 0.46;\n"
  "    vec2 q = abs(p - vec2(0.0, cy)) - vec2(larg, 0.06) + 0.06;\n"
  "    float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - 0.06;\n"
  "    m = max(m, smoothstep(0.012, -0.012, d));\n"
  "  }\n"
  "  if (m <= 0.002) discard;\n"
  "  gl_FragColor = vec4(uCor.rgb, uCor.a * m);\n"
  "}\n",

  // GFX_MARCA — a forma vem do ALPHA, a cor de uCor. Ver a nota em gfx.h.
  "void main(){\n"
  "  float m = texture2D(uTex, vUv).a;\n"
  "  gl_FragColor = vec4(uCor.rgb, uCor.a * m);\n"
  "}\n",

  // GFX_VEU_BAIXO — vertical puro, transparente em cima. Ver a nota em gfx.h.
  //
  // A COR VEM DE uCor.rgb e nao e mais preto cravado. Preto cravado obriga quem
  // usa o veu para APAGAR uma arte contra o fundo da pagina a deixar uma
  // emenda: o veu converge para (0,0,0), o fundo e #0D0D0D, e onde a arte
  // termina fica um degrau reto de ponta a ponta da tela. Foi o que a captura
  // da escolha de perfil mostrou. Os tres chamadores anteriores ja passavam
  // 0,0,0, entao para eles nada muda.
  "void main(){\n"
  "  float t = clamp(vUv.y, 0.0, 1.0);\n"
  "  float g = t * t * (3.0 - 2.0 * t);\n"
  "  g = g * g;\n"
  "  gl_FragColor = nv_dither(uCor.rgb, g * uCor.a);\n"
  "}\n",
  // GFX_SOCIAL: broad off-centre light, quiet left side for copy.
  "void main(){\n"
  "  gl_FragColor = nv_dither(nv_social(vUv),uCor.a);\n"
  "}\n",

  // GFX_AVATAR: mascara radial exata. O GFX_CARD usa o SDF de retangulo
  // arredondado e over-scan de parallax; num circulo pequeno isso deixava a
  // aresta irregular e deslocava a fotografia dentro do disco.
  "void main(){\n"
  "  vec2 p=(vUv-0.5)*vec2(uAspect,1.0);\n"
  "  float d=length(p);\n"
  // Rampa de 1 px POR DENTRO do disco (o quad deste modo nao tem margem).
  // Era smoothstep(0.500,0.486): 1,4% da altura, 0,4 px num disco de 27.
  "  float m=clamp((0.5-d)*uAlt,0.0,1.0);\n"
  "  if(m<=0.001) discard;\n"
  // uPar.y sobe a janela do cover (fracao da textura): rosto no alto do retrato.
  "  vec2 uvc=cover(vUv); uvc.y-=uPar.y;\n"
  "  vec3 c=texture2D(uTex,clamp(uvc,0.0,1.0)).rgb;\n"
  "  gl_FragColor=vec4(c,m*uCor.a);\n"
  "}\n",

  // GFX_RETRATO: preserva o enquadramento vertical do profile still e o
  // ancora a direita. Fora da fotografia o shader fica transparente, deixando
  // o hero de base aparecer sem a emenda de um segundo painel.
  "void main(){\n"
  // O pipeline pode entregar JPEG/RGB ou PNG com alpha real. Nao tentamos
  // adivinhar o fundo por luminancia: cabelo e roupa escuros tambem sao pixels
  // validos e um chroma-key heuristico os apagaria. Sem matte, o fallback e a
  // foto inteira com uma dissolucao de borda segura; com alpha, a silhueta
  // fornecida pela origem permanece intacta.
  // Zoom editorial: a referencia nao mostra o retrato inteiro; mostra a
  // cabeca ocupando o hero e saindo pela borda direita. O recorte vertical
  // amplia o rosto sem esticar a textura.
  "  float cropY=0.05;\n"
  "  float cropH=0.78;\n"
  "  float dispW=clamp((uTexAsp/uAspect)/cropH,0.46,0.90);\n"
  "  float x0=1.0-dispW;\n"
  "  float localX=clamp((vUv.x-x0)/dispW,0.0,1.0);\n"
  "  vec2 uv=vec2(localX,cropY+vUv.y*cropH);\n"
  "  float inside=step(x0,vUv.x)*step(vUv.x,1.0);\n"
  "  vec4 pix=texture2D(uTex,clamp(uv,0.0,1.0));\n"
  "  vec3 c=pix.rgb;\n"
  // Dissolve amplo nas quatro bordas: o retrato se mistura com o banner em
  // vez de denunciar um retangulo cinza. O centro continua inteiro para o
  // rosto manter detalhe e contraste.
  "  float left=smoothstep(0.0,0.28,localX);\n"
  "  float right=1.0-smoothstep(0.82,1.0,localX);\n"
  "  float top=smoothstep(0.0,0.12,vUv.y);\n"
  "  float bottom=1.0-smoothstep(0.68,0.99,vUv.y);\n"
  "  float mask=inside*left*right*top*bottom*pix.a;\n"
  "  if(mask<=0.001) discard;\n"
  "  gl_FragColor=vec4(c,uCor.a*mask);\n"
  "}\n",

  // GFX_DISCO: preenchimento circular com antialias. Ao ficar atras do avatar
  // produz um aro perfeito sem esconder pixels da imagem nem criar rebarbas.
  "void main(){\n"
  "  vec2 p=(vUv-0.5)*vec2(uAspect,1.0);\n"
  "  float m=clamp((0.5-length(p))*uAlt,0.0,1.0);\n"
  "  if(m<=0.001) discard;\n"
  "  gl_FragColor=vec4(uCor.rgb,uCor.a*m);\n"
  "}\n",

  // Production illustration: do not crop, recolor, flatten or add fake detail.
  // The caller fits the source aspect within the header, anchored right.
  "void main(){\n"
  "  vec4 c=texture2D(uTex,vUv);\n"
  "  float edge=smoothstep(0.0,0.32,vUv.x);\n"
  "  edge*=smoothstep(0.0,0.045,vUv.y);\n"
  "  edge*=1.0-smoothstep(0.84,1.0,vUv.y);\n"
  "  gl_FragColor=vec4(c.rgb,c.a*uCor.a*edge);\n"
  "}\n",

  // GFX_VEU_CARD — a rampa de cinco paradas do card de episodio, por pixel.
  //
  // Escrita como tres mix() encadeados em vez de um laco: GLSL ES 1.00 nao
  // garante laco com limite variavel, e tres mix compilam para o mesmo punhado
  // de instrucoes que o laco geraria.
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
  "  highp float t = clamp(vUv.y, 0.0, 1.0);\n"
  "  highp float g = mix(0.06, 0.18, smoothstep(0.00, 0.22, t));\n"
  "  g = mix(g, 0.62, smoothstep(0.22, 0.52, t));\n"
  "  g = mix(g, 0.86, smoothstep(0.52, 0.82, t));\n"
  "  g = mix(g, 0.95, smoothstep(0.82, 1.00, t));\n"
  "#else\n"
  "  mediump float t = clamp(vUv.y, 0.0, 1.0);\n"
  "  float g = mix(0.06, 0.18, smoothstep(0.00, 0.22, t));\n"
  "  g = mix(g,   0.62, smoothstep(0.22, 0.52, t));\n"
  "  g = mix(g,   0.86, smoothstep(0.52, 0.82, t));\n"
  "  g = mix(g,   0.95, smoothstep(0.82, 1.00, t));\n"
  "#endif\n"
  "  gl_FragColor = nv_dither(uCor.rgb, uCor.a * g * m);\n"
  "}\n",

  // GFX_BRILHO_TOPO — realce claro no alto, rampa por pixel, cantos do card.
  //
  // A rampa e o smoothstep AO QUADRADO, pelo mesmo motivo escrito em
  // GFX_VEU_BAIXO: com a rampa linear o olho enxerga a segunda derivada e
  // aparece uma emenda onde ela comeca — que e exatamente o "risco" que um
  // retangulo chapado ja fazia, so que mais fraco.
  "void main(){\n"
  "  float d = sdf(vUv, uRaio, uAspect);\n"
  "  float m = borda(d);\n"
  "  if (m <= 0.001) discard;\n"
  // uPar.y > 0 VIRA A RAMPA DE BAIXO PARA CIMA (veu escuro sob a legenda do
  // cartao deitado): cheia da base ate uPar.y e zero em uPar.x, medidos da
  // base. Com uPar.y = 0 a conta e a de sempre, o realce do topo.
  "  float yy = uPar.y > 0.0 ? 1.0 - vUv.y : vUv.y;\n"
  "  float t = 1.0 - smoothstep(uPar.y, max(uPar.x, uPar.y + 0.001), yy);\n"
  "  float strength = uFoco < 0.0 ? max(0.0,1.0-vUv.y/max(uPar.x,0.001)) : t*t;\n"
  "  gl_FragColor = nv_dither(uCor.rgb, uCor.a * strength * m);\n"
  "}\n",

  // GFX_ARTE — a textura intacta, recortada pelos cantos. Ver a nota em gfx.h.
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  vec4 t = texture2D(uTex, vUv);\n"
  // uFoco > 0 = ARTE DE TELA CHEIA COM O VEU DOS AJUSTES NA MESMA PASSADA (so
  // com arte opaca e alfa 1, ver gfx_arte_veu): preto de alfa V(x), V = uFoco
  // no meio, subindo ate uFoco + (1-uFoco)*uPar.x na borda esquerda e
  // uFoco + (1-uFoco)*uPar.y na direita — o mesmo degrade das duas metades de
  // GFX_VEU_CSS, com o mesmo ruido (so clareia, como o do veu preto).
  "  if (uFoco > 0.0) {\n"
  "    float v = uFoco + (1.0 - uFoco) * (vUv.x < 0.5 ? uPar.x * (1.0 - 2.0 * vUv.x) : uPar.y * (2.0 * vUv.x - 1.0));\n"
  "    gl_FragColor = vec4(t.rgb * (1.0 - v) + nv_dither(vec3(0.0), 1.0).rgb, 1.0);\n"
  "    return;\n"
  "  }\n"
  "  gl_FragColor = vec4(t.rgb, t.a * uCor.a * m);\n"
  "}\n",

  // GFX_LUZ — a queda radial do GFX_SOMBRA, presa aos cantos do painel. A
  // distancia e medida em fracao da ALTURA nos dois eixos (o x multiplica por
  // uAspect), senao a luz sai oval num painel deitado.
  "#ifdef GL_FRAGMENT_PRECISION_HIGH\n"
  "#define GFX_LUZ_PREC highp\n"
  "#else\n"
  "#define GFX_LUZ_PREC mediump\n"
  "#endif\n"
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  GFX_LUZ_PREC vec2 p = (vUv - uPar) * vec2(uAspect, 1.0);\n"
  // O falloff linear ao quadrado ainda mostrava um limite circular em TVs com
  // pouca precisao de fragmento. Usar highp quando a GPU oferece evita que
  // mediump arredonde as faixas de alfa; o easing cubico abre a penumbra e
  // deixa o falloff no mesmo formato nas TVs GLES2 sem highp.
  "  GFX_LUZ_PREC float t = clamp(1.0 - length(p) / max(uFoco, 0.001), 0.0, 1.0);\n"
  "  GFX_LUZ_PREC float suave = t * t * (3.0 - 2.0 * t);\n"
  "  gl_FragColor = nv_dither(uCor.rgb, suave * suave * uCor.a * m);\n"
  "}\n",

  // GFX_SINO — contorno de sino pequeno e resolvido no fragmento. E usado
  // pelo toast porque uma textura nova poderia ainda estar no fio de decode
  // quando o aviso entra; um glifo nativo precisa estar presente no primeiro
  // frame e continua limpo quando a TV reduz a escala.
  "void main(){\n"
  "  vec2 p = (vUv - 0.5) * vec2(uAspect, 1.0);\n"
  "  float dome = length((p - vec2(0.0, 0.035)) / vec2(0.275, 0.285)) - 1.0;\n"
  "  float shell = 1.0 - smoothstep(0.008, 0.045, abs(dome));\n"
  "  shell *= 1.0 - step(0.225, p.y);\n"
  "  vec2 qb = abs(p - vec2(0.0, 0.225)) - vec2(0.31, 0.035);\n"
  "  float bd = length(max(qb, 0.0)) + min(max(qb.x, qb.y), 0.0) - 0.035;\n"
  "  float base = 1.0 - smoothstep(0.008, 0.026, bd);\n"
  "  float top = 1.0 - smoothstep(0.010, 0.028, length((p - vec2(0.0, -0.285)) / vec2(0.045, 0.045)) - 1.0);\n"
  "  float clapper = 1.0 - smoothstep(0.010, 0.028, length((p - vec2(0.0, 0.300)) / vec2(0.055, 0.040)) - 1.0);\n"
  "  float m = max(max(shell, base), max(top, clapper));\n"
  "  if (m <= 0.002) discard;\n"
  "  gl_FragColor = vec4(uCor.rgb, uCor.a * m);\n"
  "}\n",

  // GFX_ESQUELETO — o card CARREGANDO: a superficie #2C2C2C com uma faixa
  // clara que atravessa a TELA (nao cada card por si). uPar.x = onde a onda
  // esta, em fracao da largura da tela; uPar.y = x do card, na mesma fracao;
  // uFoco = largura do card, idem. Assim os cards de uma fileira acendem em
  // sequencia, como uma so luz passando, e a conta e a mesma do GFX_COR mais
  // um exp — nenhum desenho a mais.
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  float x = uPar.y + vUv.x * uFoco + (1.0 - vUv.y) * 0.05 - uPar.x;\n"
  "  float b = exp(-x*x*70.0);\n"
  "  gl_FragColor = vec4(uCor.rgb + b * 0.05, uCor.a * m);\n"
  "}\n",

  // GFX_LINHA — distancia ao segmento; nucleo liso e halo quadratico. Tudo em
  // unidades da altura do retangulo, que e a unica escala que o shader tem.
  "void main(){\n"
  "  vec2 p = vUv * vec2(uAspect, 1.0);\n"
  "  float g = uRaio;\n"
  "  vec2 a = vec2(g, uPar.x > 0.5 ? 1.0 - g : g);\n"
  "  vec2 b = vec2(uAspect - g, uPar.x > 0.5 ? g : 1.0 - g);\n"
  "  vec2 ab = b - a;\n"
  "  float t = clamp(dot(p - a, ab) / max(dot(ab, ab), 0.000001), 0.0, 1.0);\n"
  "  float d = length(p - a - ab * t);\n"
  "  float nucleo = 1.0 - smoothstep(uFoco * 0.5, uFoco * 1.6, d);\n"
  "  float h = clamp(1.0 - d / max(g, 0.0001), 0.0, 1.0);\n"
  "  float m = max(nucleo, h * h * 0.32);\n"
  "  if (m <= 0.003) discard;\n"
  "  gl_FragColor = vec4(uCor.rgb, uCor.a * m);\n"
  "}\n",

  // GFX_CEU — hash de celula sem seno (o seno de numero grande em mediump vira
  // listra na Mali); highp so onde existe.
  "\n#ifdef GL_ES\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#endif\n#endif\n"
  "float h12(vec2 c){\n"
  "  vec3 p3 = fract(vec3(c.xyx) * 0.1031);\n"
  "  p3 += dot(p3, p3.yzx + 33.33);\n"
  "  return fract((p3.x + p3.y) * p3.z);\n"
  "}\n"
  "void main(){\n"
  "  vec2 q = vUv * vec2(uAspect, 1.0);\n"
  "  vec2 gr = q * 58.0 + uPar;\n"
  "  vec2 c = floor(gr);\n"
  "  vec2 f = fract(gr) - 0.5;\n"
  "  float h = h12(c);\n"
  "  float h2 = fract(h * 17.13);\n"
  "  vec2 o = (vec2(h2, fract(h * 31.7)) - 0.5) * 0.55;\n"
  "  float d = length(f - o);\n"
  "  float tw = 0.62 + 0.38 * sin(uFoco * (0.6 + 1.8 * h2) + h * 40.0);\n"
  "  float s = step(0.972, h) * (1.0 - smoothstep(0.02, 0.07 + 0.10 * h2 * h2, d)) * tw * (0.35 + 0.65 * h2);\n"
  "  float s2 = step(0.996, h) * (1.0 - smoothstep(0.0, 0.40, d)) * 0.20;\n"
  // A coluna de leitura (direita) fica com metade das estrelas.
  "  s *= 1.0 - 0.55 * smoothstep(0.68, 0.72, vUv.x);\n"
  "  float n1 = 1.0 - smoothstep(0.0, 0.95, length((q - vec2(uAspect * 0.36, 0.50)) * vec2(0.62, 1.0)));\n"
  "  float n2 = 1.0 - smoothstep(0.0, 0.70, length((q - vec2(uAspect * 0.80, 0.18)) * vec2(0.80, 1.0)));\n"
  "  vec3 base = vec3(0.018, 0.019, 0.030) + uCor.rgb * (0.20 * n1 * n1) + vec3(0.20, 0.24, 0.42) * (0.07 * n2 * n2);\n"
  "  gl_FragColor = nv_dither(base + vec3(0.82, 0.86, 1.0) * (s + s2), 1.0);\n"
  "}\n",

  // GFX_COR_GRAD — o GFX_COR com as tres paradas do degrade no lugar da cor.
  // A direcao e quase horizontal (78/22): num botao deitado o degrade inteiro
  // cabe no que o olho ve, e a sombra fica no canto de baixo a direita, onde a
  // luz de uma superficie iluminada de cima-esquerda cairia. O deslocamento
  // lento (uTempo) e a luz passeando pelo material, ~9 s por volta; o brilho
  // de 6% no topo e o que faz a superficie ler como material e nao como tinta.
  "vec3 grad3(float t){\n"
  "  t = clamp(t, 0.0, 1.0);\n"
  "  return t < 0.5 ? mix(uGrad0, uGrad1, t * 2.0) : mix(uGrad1, uGrad2, t * 2.0 - 1.0);\n"
  "}\n"
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  float t = vUv.x * 0.78 + vUv.y * 0.22 + 0.10 * sin(uTempo * 0.7);\n"
  "  vec3 c = grad3(t) + (1.0 - vUv.y) * 0.06;\n"
  "  gl_FragColor = nv_dither(c, uCor.a * m);\n"
  "}\n",

  // GFX_ANEL_GRAD — o anel do GFX_ANEL com o degrade GIRANDO em volta dele:
  // a parada clara anda pelo contorno (uma volta a cada ~7 s). E o anel de
  // foco "vivo"; parado com animacoes reduzidas.
  "vec3 grad3(float t){\n"
  "  t = clamp(t, 0.0, 1.0);\n"
  "  return t < 0.5 ? mix(uGrad0, uGrad1, t * 2.0) : mix(uGrad1, uGrad2, t * 2.0 - 1.0);\n"
  "}\n"
  "void main(){\n"
  "  float d = sdf(vUv, uRaio, uAspect);\n"
  "  float esp = max(uPar.x, 0.0015);\n"
  "  float m = borda(d) * clamp(0.5 + (d + esp) * uAlt, 0.0, 1.0);\n"
  "  if (m <= 0.002) discard;\n"
  "  vec2 p = (vUv - 0.5) * vec2(uAspect, 1.0);\n"
  "  if (uPar.y > 0.5) {\n"
  "    float tt = fract((atan(p.y, p.x) / 6.2831853 + 0.5) * uPar.y);\n"
  "    m *= smoothstep(0.56, 0.44, tt);\n"
  "    if (m <= 0.002) discard;\n"
  "  }\n"
  "  if (uPar.y < 0.0) {\n"   // o arco do GFX_ANEL
  "    float ta = fract(atan(p.x, -p.y) / 6.2831853 - uDesliza);\n"
  "    m *= smoothstep(0.0, 0.01, ta) * smoothstep(-uPar.y, -uPar.y - 0.01, ta);\n"
  "    if (m <= 0.002) discard;\n"
  "  }\n"
  "  float g = 0.5 + 0.5 * cos(atan(p.y, p.x) - uTempo * 0.9);\n"
  "  gl_FragColor = vec4(grad3(g), uCor.a * m);\n"
  "}\n",

  // GFX_AMBIENTE — quatro luzes de regiao, grandes e macias, respirando.
  //
  // Os centros ficam FORA da tela (a luz entra pelas bordas, como a de uma
  // parede atras da TV) e oscilam alguns por cento em periodos diferentes, e a
  // intensidade de cada uma tambem: nunca duas batem juntas, entao a tela nao
  // "pulsa", ela respira. A cor e a media PONDERADA das luzes e o alfa a soma
  // delas, no maximo 0,72 (era 0,5 e a luz quase nao
  // aparecia) — tinge forte, mas o texto branco por cima ainda le.
  //
  // DITHER: o nv_dither do cabecalho. O daqui somava n/255 na cor E no alfa
  // sem dividir pelo alfa, e com o alfa em no maximo 0,5 o pixel final andava
  // um quarto de degrau — pouco para desfazer a faixa que a C9 mostrava.
  // highp onde existe: a soma das quatro luzes e larga e lenta.
  "\n#ifdef GL_ES\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#endif\n#endif\n"
  "float luz(vec2 q, vec2 c, float r){\n"
  "  float k = 1.0 - smoothstep(0.0, r, length(q - c));\n"
  "  return k * k;\n"
  "}\n"
  "void main(){\n"
  "  float A = uAspect;\n"
  "  vec2 q = vUv * vec2(A, 1.0);\n"
  "  float b = uTempo * 0.35;\n"
  "  float wE = luz(q, vec2(-0.12*A + 0.03*sin(b),         0.55 + 0.06*sin(b*0.7)), 1.30) * (0.85 + 0.15*sin(b*0.9));\n"
  "  float wD = luz(q, vec2( 1.12*A + 0.03*sin(b+2.0),     0.45 + 0.06*cos(b*0.8)), 1.30) * (0.85 + 0.15*sin(b*1.1+1.7));\n"
  "  float wT = luz(q, vec2( 0.55*A + 0.08*sin(b*0.5+1.0), -0.28), 1.15) * (0.85 + 0.15*sin(b*0.7+3.1));\n"
  "  float wB = luz(q, vec2( 0.45*A + 0.08*cos(b*0.6),     1.28), 1.15) * (0.85 + 0.15*sin(b*1.3+4.4));\n"
  "  float w = wE + wD + wT + wB;\n"
  "  vec3 c = (uReg0*wE + uReg1*wD + uReg2*wT + uReg3*wB) / max(w, 0.001);\n"
  "  gl_FragColor = nv_dither(c, min(w, 1.0) * 0.72 * uCor.a);\n"
  "}\n",

  // GFX_VITRINE — ver gfx.h. O veu escurece PARA PRETO (o fundo da pagina e
  // #0D0D0D, indistinguivel dele), sem depender de uFundo. As duas rampas sao
  // as do GFX_VEU (base e esquerda), com a esquerda mais larga: no Dinamica o
  // texto ocupa 40% da largura e no banner do Padrao, 45%.
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  vec2 uv = vec2(vUv.x - uDesliza, vUv.y);\n"
  "  float dentro = step(0.0, uv.x) * step(uv.x, 1.0);\n"
  "  float ra = uAspect / max(uTexAsp, 0.01);\n"
  "  if (uTexAsp > 0.0) {\n"
  "    if (ra > 1.0) uv.y = uv.y / ra + uPar.x * (1.0 - 1.0 / ra);\n"
  "    else          uv.x = (uv.x - 0.5) * ra + 0.5;\n"
  "  }\n"
  "  vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;\n"
  "  if (uFoco < -0.5) { gl_FragColor = nv_dither(c, uCor.a*m*dentro); return; }\n"
  "  float ge = smoothstep(0.62, 0.0, vUv.x) * 0.80 * uFoco;\n"
  "  float gb = smoothstep(uCor.r > 0.0 ? uCor.r : 0.38, 1.0, vUv.y) * 0.72 * uFoco;\n"
  "  c *= 1.0 - clamp(ge + gb - ge * gb, 0.0, 1.0);\n"
  "  float d = smoothstep(0.66, 1.0, vUv.y);\n"
  "  float a = uCor.a * m * dentro * (1.0 - uPar.y * d * d);\n"
  "  gl_FragColor = (uLeve > 0.5 && a > 0.5) ? vec4(c, a) : nv_dither(c, a);\n"   // see GFX_VITRINE_DIN
  "}\n",

  // GFX_FUNDO_DIN — ver gfx.h. SO COR: um degrade vertical de uma cor so. O
  // topo e uCor.rgb, a base e essa cor vezes uFoco (a "queda"), com curva suave,
  // e o dither de sempre para a rampa escura nao virar degrau na C9. Sem
  // textura, sem laco, sem SDF: uma multiplicacao por pixel. uPar.x > 0 e o
  // esvanecer de ALFA da base da faixa (o degrad da marca na pagina de
  // colecao): sem ele a borda inferior do rect e um degrau duro.
  "void main(){\n"
  "  vec3 c = uCor.rgb * mix(1.0, uFoco, smoothstep(0.0, 1.0, vUv.y));\n"
  "  float a = uCor.a;\n"
  "  if (uPar.x > 0.0) a *= 1.0 - smoothstep(uPar.x, uPar.y > uPar.x ? uPar.y : 1.0, vUv.y);\n"
  "  gl_FragColor = nv_dither(c, a);\n"
  "}\n",

  // GFX_COPIA — ampliacao do alvo interno (gpunivel.c). RGB E ALPHA da
  // textura, que e o que diferencia do GFX_SNAP (la o alpha vem de uCor): o
  // furo de alpha 0 por onde o plano de video aparece tem de sobreviver.
  NV_SGSR_SHADER,

  // GFX_HERO_CAM / GFX_HERO_CHEIO_CAM — AS CAMADAS DO DESTAQUE NUMA PASSADA
  // (gfx_hero_camadas). Programas PROPRIOS, e nao um ramo nos shaders do
  // destaque: a GPU reserva registradores pelo pior caminho do programa, e
  // com o ramo dentro deles a passada comum do destaque tambem ficou mais
  // lenta (MEDIDO na C9: fileira parada 60 -> 49 fps; a social, 30).
  //
  // O fragmento faz a conta que o blend fazia, na ordem: fundo (luz assada
  // em uAmb ou a cor do fundo), a camada B (uTexB/uAlfaB, a
  // arte que sai) e a camada A (uTex/uCor.a). Cada camada passa pelo mesmo
  // nv_dither e pela mesma rampa que passava sozinha, entao o pixel e o do
  // blend a menos do arredondamento do mixer de 8 bits. As rampas sao as do
  // GFX_HERO e do GFX_HERO_CHEIO, copiadas.
  "void main(){\n"
  "  float xd = vUv.x - uDesliza;\n"
  "  float dentro = step(0.0, xd) * step(xd, 1.0);\n"
  "  vec3 c = texture2D(uTex, clamp(cover(vec2(xd, vUv.y)), 0.0, 1.0)).rgb;\n"
  "  vec3 bg = uFundo;\n"
  "  float y = vUv.y;\n"
  "  float av = clamp((y-0.820)/0.072,0.0,1.0)*0.25\n"
  "           + clamp((y-0.892)/0.063,0.0,1.0)*0.40\n"
  "           + clamp((y-0.955)/0.045,0.0,1.0)*0.35;\n"
  "  float t = vUv.x/0.45;\n"
  "  float ah = 1.0 - clamp(t/0.22,0.0,1.0)*0.14\n"
  "                 - clamp((t-0.22)/0.24,0.0,1.0)*0.30\n"
  "                 - clamp((t-0.46)/0.30,0.0,1.0)*0.40\n"
  "                 - clamp((t-0.76)/0.24,0.0,1.0)*0.16;\n"
  "  ah *= step(vUv.x, 0.45);\n"
  "  float rampa = uFoco < -0.5 ? 0.0 : clamp(ah + av - ah*av, 0.0, 1.0);\n"
  "  vec3 dst = (uAmbOn > 0.5) ? texture2D(uAmb, vAmb).rgb : bg;\n"
  "  vec3 cB = texture2D(uTexB, clamp(coverAsp(vec2(xd, vUv.y), uTexAspB), 0.0, 1.0)).rgb;\n"
  "  vec4 dB = (uVaza > 0.5) ? nv_dither(cB, uAlfaB * dentro * (1.0 - rampa)) : nv_dither(mix(cB, bg, rampa), uAlfaB * dentro);\n"
  "  vec4 dA = (uVaza > 0.5) ? nv_dither(c, uCor.a * dentro * (1.0 - rampa)) : nv_dither(mix(c, bg, rampa), uCor.a * dentro);\n"
  "  dst = mix(dst, dB.rgb, dB.a);\n"
  "  dst = mix(dst, dA.rgb, dA.a);\n"
  "  gl_FragColor = vec4(dst, 1.0);\n"
  "}\n",

  "void main(){\n"
  "  float xd = vUv.x - uDesliza;\n"
  "  float dentro = step(0.0, xd) * step(xd, 1.0);\n"
  "  vec3 c = texture2D(uTex, clamp(cover(vec2(xd, vUv.y)), 0.0, 1.0)).rgb;\n"
  "  vec3 bg = uFundo;\n"
  "  float y = vUv.y;\n"
  "  float av = clamp((y-0.640)/0.108,0.0,1.0)*0.35\n"
  "           + clamp((y-0.748)/0.108,0.0,1.0)*0.40\n"
  "           + clamp((y-0.856)/0.144,0.0,1.0)*0.25;\n"
  "  float t = vUv.x/0.65;\n"
  "  float ah = 1.0 - clamp(t/0.22,0.0,1.0)*0.10\n"
  "                 - clamp((t-0.22)/0.24,0.0,1.0)*0.10\n"
  "                 - clamp((t-0.46)/0.30,0.0,1.0)*0.38\n"
  "                 - clamp((t-0.76)/0.24,0.0,1.0)*0.42;\n"
  "  ah *= step(vUv.x, 0.65);\n"
  "  float rampa = uFoco < -0.5 ? 0.0 : clamp(ah + av - ah*av, 0.0, 1.0);\n"
  "  vec3 dst = (uAmbOn > 0.5) ? texture2D(uAmb, vAmb).rgb : bg;\n"
  "  vec3 cB = texture2D(uTexB, clamp(coverAsp(vec2(xd, vUv.y), uTexAspB), 0.0, 1.0)).rgb;\n"
  "  vec4 dB = (uVaza > 0.5) ? nv_dither(cB, uAlfaB * dentro * (1.0 - rampa)) : nv_dither(mix(cB, bg, rampa), uAlfaB * dentro);\n"
  "  vec4 dA = (uVaza > 0.5) ? nv_dither(c, uCor.a * dentro * (1.0 - rampa)) : nv_dither(mix(c, bg, rampa), uCor.a * dentro);\n"
  "  dst = mix(dst, dB.rgb, dB.a);\n"
  "  dst = mix(dst, dA.rgb, dA.a);\n"
  "  gl_FragColor = vec4(dst, 1.0);\n"
  "}\n",
  // GFX_JANELA — o cartao do carrossel. Ver a nota em gfx.h.
  // uFoco = forca do veu, uPar.x = apagar da pagina rolada, uPar.y = qual veu.
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  vec2 u = uJan.xy + vUv * uJan.zw;\n"
  // No estado de CARTAO o veu e so o canto de baixo a esquerda, sob o texto
  // (uPar.y = 0); na pagina cheia, a vinheta do GFX_DETALHE (uPar.y = 1).
  // SO O VEU DO ESTADO EM CENA E CALCULADO: assentado (uPar.y 0 ou 1) o outro
  // conjunto de rampas era computado e jogado fora, ~18 ops por pixel num
  // cartao de 0,8 tela. MEDIDO na TCL Smart TV Pro (Mali-G52, GPU timer): o
  // cartao do titulo custava 15,5 ms, ~90 ops por pixel. Ramo uniforme.
  "  float a;\n"
  "  if (uPar.y < 0.001) {\n"
  "    float ac = (1.0 - smoothstep(0.18, 0.72, u.x)) * smoothstep(0.18, 0.68, u.y);\n"
  "    float base = smoothstep(0.56, 1.0, u.y) * 0.60;\n"
  "    a = 1.0 - (1.0 - ac) * (1.0 - base);\n"
  "  } else if (uPar.y > 0.999) {\n"
  "    a = 1.0 - smoothstep(0.0, 0.82, u.x);\n"
  "    float ab = smoothstep(0.70, 1.0, u.y) * 0.92;\n"
  "    a = 1.0 - (1.0 - a) * (1.0 - ab);\n"
  "  } else {\n"
  "    float ap = 1.0 - smoothstep(0.0, 0.82, u.x);\n"
  "    float ab = smoothstep(0.70, 1.0, u.y) * 0.92;\n"
  "    ap = 1.0 - (1.0 - ap) * (1.0 - ab);\n"
  "    float ac = (1.0 - smoothstep(0.18, 0.72, u.x)) * smoothstep(0.18, 0.68, u.y);\n"
  "    float base = smoothstep(0.56, 1.0, u.y) * 0.60;\n"
  "    ac = 1.0 - (1.0 - ac) * (1.0 - base);\n"
  "    a = mix(ac, ap, uPar.y);\n"
  "  }\n"
  // SO O VEU (uCor.r < 0.5): o trailer toca no cartao, atras do canvas, pelo
  // furo; o veu fica por cima com alpha, para o texto seguir no mesmo escuro.
  "  if (uCor.r < 0.5) { float va = clamp(a, 0.0, 1.0) * uFoco;\n"
  "    va = 1.0 - (1.0 - va) * (1.0 - uPar.x * (1.0 - uPar.y));\n"
  "    gl_FragColor = nv_dither(uFundo, va * uCor.a * m * (1.0 - uPar.x * uPar.y)); return; }\n"
  "  vec2 uv = u;\n"
  "  if (uTexAsp > 0.0) { float ra = 1.7777778 / uTexAsp;\n"
  "    if (ra > 1.0) uv.y = (uv.y - 0.5) / ra + 0.5; else uv.x = (uv.x - 0.5) * ra + 0.5; }\n"
  "  vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;\n"
  // A janela converge para a mesma composicao do GFX_DETALHE: a vinheta
  // revela a base ambiente/Frost, e a rolagem apaga a arte por alfa. No
  // cartao fechado (uPar.y=0) preserva o veu opaco anterior.
  "  float v = clamp(a, 0.0, 1.0) * uFoco;\n"
  "  float e = clamp(uPar.y, 0.0, 1.0);\n"
  "  float vaz = uVaza > 0.5 ? e : 0.0;\n"
  "  c = mix(c, uFundo, v * (1.0 - vaz));\n"
  "  c = mix(c, uFundo, uPar.x * (1.0 - e));\n"
  // Efeitos leves: sem dither onde a arte domina (v < 0.5), como no destaque.
  "  float aj = uCor.a * m * (1.0 - v * vaz) * (1.0 - uPar.x * e);\n"
  "  gl_FragColor = (uLeve > 0.5 && v < 0.5) ? vec4(c, aj) : nv_dither(c, aj);\n"
  "}\n",

  // GFX_VEU_CSS — degrade de uma borda a outra (ver gfx.h). Sem SDF: o veu e
  // sempre um retangulo de borda de tela.
  "void main(){\n"
  "  float d = uPar.x < 0.5 ? 1.0 - vUv.y : uPar.x < 1.5 ? vUv.y : uPar.x < 2.5 ? vUv.x : 1.0 - vUv.x;\n"
  "  d = clamp(d / max(uPar.y, 0.001), 0.0, 1.0);\n"
  "  float g = uFoco > 0.0 ? pow(1.0 - d, uFoco) : 1.0 - smoothstep(0.0, 1.0, d);\n"
  // uRaio (que este modo nao usa para canto) = um chapado da MESMA cor por
  // baixo do degrade, ja composto: 1-(1-base)(1-veu). 0 = so o degrade.
  "  gl_FragColor = nv_dither(uCor.rgb, uRaio + (1.0 - uRaio) * uCor.a * g);\n"
  "}\n",

  // GFX_MINI — o alvo de uma miniatura (gfx_mini_*): a textura e um FBO
  // (origem embaixo), recortada pelos cantos.
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  vec4 t = texture2D(uTex, vec2(vUv.x, 1.0 - vUv.y));\n"
  "  gl_FragColor = vec4(t.rgb / max(t.a, 0.004), t.a * uCor.a * m);\n"
  "}\n",

  // GFX_TEXTURA — a pilula/barra feita do MATERIAL do titulo (cor de destaque
  // "Textura", acentos-mockup.html quadros 8-10). uJan = recorte da textura em
  // UV (origem xy, tamanho zw) ja em "cover" para este rect; uCor.rgb = a cor
  // lisa por baixo (o transparente do logo mostra ela) e uCor.a o alfa; uFoco
  // = forca da textura (1 Textura, 0,35 sutil); uPar.x = alfa do veu atras do
  // rotulo (elipse 62% x 78% em 56%/50%, como o radial-gradient do mockup) e
  // uPar.y = 1 veu branco (tinta escura), 0 preto. Cantos pelo SDF, grao pelo
  // nv_dither.
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  if (m <= 0.001) discard;\n"
  "  vec4 t = texture2D(uTex, uJan.xy + vUv * uJan.zw);\n"
  "  vec3 c = mix(uCor.rgb, t.rgb, t.a * uFoco);\n"
  "  vec2 q = (vUv - vec2(0.56, 0.5)) / vec2(0.62, 0.78);\n"
  "  c = mix(c, vec3(uPar.y), uPar.x * clamp(1.0 - length(q), 0.0, 1.0));\n"
  "  gl_FragColor = nv_dither(c, uCor.a * m);\n"
  "}\n",

  // GFX_VIDRO — port do fs_glass.frag do PlxNative (GPL-3.0-or-later,
  // (c) 2026 Gleb Linnik and contributors; ver gfx_vidro). uTex = o backdrop
  // DESFOCADO (meia resolucao, lido em coordenada de tela pelo vAmb); sem ele
  // (uV1.w = 0: aninhado, video, "Vidro fosco" desligado) a superficie sai
  // chapada: o scrim translucido sobre a tela, com o mesmo aro. Tudo em pixels
  // do alvo: uV0 = meia largura, meia altura, raio, bevel; uV1 = lente, quanto
  // do scrim o chanfro solta, largura do aro, fonte. Saida nao premultiplicada,
  // cobertura so no alfa (como o deles).
  "uniform vec4 uV0;\n"
  "uniform vec4 uV1;\n"
  "uniform NV_HP vec2 uUvPx;\n"
  "uniform vec4 uScrT;\n"
  "uniform vec4 uScrB;\n"
  "uniform vec4 uAro;\n"
  "uniform vec4 uAroLuz;\n"
  "uniform vec4 uLuzBorda;\n"
  "uniform vec3 uLuzDir;\n"
  "uniform vec4 uEspec;\n"
  // Densidade resolvida pelo fundo (o "density solve" deles): x = luminancia
  // maxima atras do texto, y/z = teto do scrim em cima/embaixo, w = liga.
  // uAmostra = centro do painel e meio passo das 4 amostras, em UV da tela.
  "uniform vec4 uDens;\n"
  "uniform NV_HP vec4 uAmostra;\n"
  // O dither deles (dither.glsl): tile TPDF 256x256 na unidade 3, GL_REPEAT +
  // GL_NEAREST, +-1 LSB. uRuidoEsc = tamanho do alvo / 256.
  "uniform sampler2D uRuido;\n"
  "uniform NV_HP vec2 uRuidoEsc;\n"
  "vec3 vd_dither(vec3 c){ return c + (texture2D(uRuido, vAmb * uRuidoEsc).r - 0.5) * (2.0 / 255.0); }\n"
  "NV_HP float vd_box(NV_HP vec2 p, NV_HP vec2 b, NV_HP float r){\n"
  "  NV_HP vec2 q = abs(p) - b + vec2(r);\n"
  "  return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;\n"
  "}\n"
  "NV_HP vec2 vd_normal(NV_HP vec2 p, NV_HP vec2 b, NV_HP float r){\n"
  "  NV_HP vec2 s = sign(p);\n"
  "  NV_HP vec2 q = abs(p) - b + vec2(r);\n"
  "  NV_HP vec2 m = max(q, 0.0);\n"
  "  if (m.x > 0.0 || m.y > 0.0) return s * normalize(m + vec2(1e-5));\n"
  "  return s * (q.x > q.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0));\n"
  "}\n"
  "float vd_lum(vec3 c){ return dot(c * c, vec3(0.2126, 0.7152, 0.0722)); }\n"
  "vec4 vd_scrim(float fy, float need){\n"
  "  vec4 s = mix(uScrT, uScrB, fy);\n"
  "  s.a = max(s.a, min(need + (uScrB.a - uScrT.a) * fy, mix(uDens.y, uDens.z, fy)));\n"
  "  return s;\n"
  "}\n"
  "void main(){\n"
  "  NV_HP vec2 p = (vUv - 0.5) * 2.0 * uV0.xy;\n"
  "  NV_HP float d = vd_box(p, uV0.xy, uV0.z);\n"
  "  float cov = 1.0 - smoothstep(-1.0, 1.0, d);\n"
  "  float rimShape = smoothstep(-uV1.z - 0.75, -uV1.z + 0.75, d) * (1.0 - smoothstep(-0.5, 0.5, d));\n"
  "  if (cov <= 0.0 && rimShape <= 0.0) discard;\n"
  "  float fy = clamp(p.y / uV0.y * 0.5 + 0.5, 0.0, 1.0);\n"
  "  float need = 0.0;\n"
  "  vec4 sc = vec4(0.0);\n"
  "  if (uV1.w >= 0.5) {\n"
  "    if (uDens.w > 0.5) {\n"
  "      float lg = vd_lum(texture2D(uTex, uAmostra.xy).rgb);\n"
  "      lg = max(lg, vd_lum(texture2D(uTex, uAmostra.xy + uAmostra.zw).rgb));\n"
  "      lg = max(lg, vd_lum(texture2D(uTex, uAmostra.xy - uAmostra.zw).rgb));\n"
  "      lg = max(lg, vd_lum(texture2D(uTex, uAmostra.xy + vec2(uAmostra.z, -uAmostra.w)).rgb));\n"
  "      lg = max(lg, vd_lum(texture2D(uTex, uAmostra.xy - vec2(uAmostra.z, -uAmostra.w)).rgb));\n"
  "      need = lg > uDens.x ? 1.0 - sqrt(uDens.x / lg) : 0.0;\n"
  "    }\n"
  "    sc = vd_scrim(fy, need);\n"
  // Miolo, depois do bevel: sem lente, sem luz de borda, so o scrim. Antes
  // da normal e do aro, que ele nao usa: e quase todo o painel.
  "    if (d < -uV0.w) {\n"
  "      vec3 f = mix(texture2D(uTex, vAmb).rgb, sc.rgb, sc.a);\n"
  "      gl_FragColor = vec4(vd_dither(f), uCor.a);\n"
  "      return;\n"
  "    }\n"
  "  }\n"
  "  NV_HP vec2 nrm = vd_normal(p, uV0.xy, uV0.z);\n"
  "  float rimw = clamp(rimShape * uAro.a, 0.0, 1.0);\n"
  "  float litw = clamp(rimShape * uAroLuz.a * max(-nrm.y, 0.0), 0.0, 1.0);\n"
  "  if (uV1.w < 0.5) {\n"
  // CHAPADO: o scrim e a camada translucida; o aro e a luz dele por cima,
  // compostos aqui ("B sobre A": alfa = aA + aB - aA*aB).
  "    vec4 s = mix(uScrT, uScrB, fy);\n"
  "    float a0 = s.a * cov;\n"
  "    vec3 c = s.rgb;\n"
  "    float w = max(rimw, litw);\n"
  "    vec3 rc = mix(uAro.rgb, uAroLuz.rgb, litw / max(w, 0.001));\n"
  "    float al = a0 + w - a0 * w;\n"
  "    c = (rc * w + c * a0 * (1.0 - w)) / max(al, 0.001);\n"
  "    gl_FragColor = vec4(vd_dither(c), al * uCor.a);\n"
  "    return;\n"
  "  }\n"
  "  float t = clamp(1.0 + d / uV0.w, 0.0, 1.0);\n"
  "  NV_HP vec2 push = nrm * (t * t * uV1.x);\n"
  "  vec3 rgb = texture2D(uTex, vAmb + push * uUvPx).rgb;\n"
  "  float band = smoothstep(0.55, 1.0, t) * (1.0 - smoothstep(0.94, 1.0, t));\n"
  "  float ndl = dot(nrm, uLuzDir.xy);\n"
  "  rgb += uLuzBorda.rgb * (band * max(ndl, 0.0) * uLuzBorda.a);\n"
  "  rgb *= 1.0 + band * min(ndl, 0.0) * uLuzDir.z;\n"
  "  if (uEspec.w > 0.0) {\n"
  "    float hair = smoothstep(-2.2, -0.9, d) * (1.0 - smoothstep(-0.6, 0.4, d));\n"
  "    float lobe = pow(abs(dot(nrm, uEspec.xy)), uEspec.z);\n"
  "    rgb += uLuzBorda.rgb * (hair * uEspec.w * (0.45 + 0.55 * lobe));\n"
  "  }\n"
  "  rgb = mix(rgb, sc.rgb, sc.a * (1.0 - t * uV1.y));\n"
  "  rgb = mix(rgb, uAro.rgb, rimw);\n"
  "  rgb = mix(rgb, uAroLuz.rgb, litw);\n"
  "  gl_FragColor = vec4(vd_dither(rgb), max(cov, max(rimw, litw)) * uCor.a);\n"
  "}\n",

  // GFX_VITRINE_DIN — o corpo do GFX_VITRINE (copiado: um ramo no programa
  // dele reservaria registradores pelo pior caminho, ver GFX_HERO_CAM) e, por
  // baixo, o degrade do GFX_FUNDO_DIN na altura de TELA do fragmento (vAmb.y
  // conta de baixo). A arte e misturada no fundo aqui, e o pixel sai opaco:
  // mix(fundo, arte, alfa) e o que a mistura do GFX_VITRINE fazia sobre o
  // fundo ja pintado.
  "void main(){\n"
  "  float m = bordaR(vUv, uRaio, uAspect);\n"
  "  vec2 uv = vec2(vUv.x - uDesliza, vUv.y);\n"
  "  float dentro = step(0.0, uv.x) * step(uv.x, 1.0);\n"
  "  float ra = uAspect / max(uTexAsp, 0.01);\n"
  "  if (uTexAsp > 0.0) {\n"
  "    if (ra > 1.0) uv.y = uv.y / ra + uPar.x * (1.0 - 1.0 / ra);\n"
  "    else          uv.x = (uv.x - 0.5) * ra + 0.5;\n"
  "  }\n"
  "  vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;\n"
  "  if (uFoco < -0.5) { gl_FragColor = vec4(c, 1.0); return; }\n"
  "  float ge = smoothstep(0.62, 0.0, vUv.x) * 0.80 * uFoco;\n"
  "  float gb = smoothstep(uCor.r > 0.0 ? uCor.r : 0.38, 1.0, vUv.y) * 0.72 * uFoco;\n"
  "  c *= 1.0 - clamp(ge + gb - ge * gb, 0.0, 1.0);\n"
  "  float d = smoothstep(0.66, 1.0, vUv.y);\n"
  "  float a = clamp(uCor.a * m * dentro * (1.0 - uPar.y * d * d), 0.0, 1.0);\n"
  "  vec3 bg = uDin.rgb * mix(1.0, uDin.a, smoothstep(0.0, 1.0, 1.0 - vAmb.y));\n"
  // Light effects: no dither where the art dominates (a > 0.5). Photo content
  // has its own noise; the band the dither fights lives in the background
  // gradient and the dissolve, which keep it. The regions are large and
  // contiguous, so the branch only diverges along one line.
  "  vec3 o = mix(bg, c, a);\n"
  "  gl_FragColor = (uLeve > 0.5 && a > 0.5) ? vec4(o, 1.0) : nv_dither(o, 1.0);\n"
  "}\n",

  // GFX_HOLOFOTE — see gfx.h. Distances in units of the height (x * uAspect).
  "void main(){\n"
  "  vec2 p = (vUv - uPar) * vec2(uAspect, 1.0);\n"
  "  vec2 q = p / vec2(max(uRaio, 0.001), max(uFoco, 0.001));\n"
  "  float luz = 1.0 - smoothstep(0.5184, 1.6384, dot(q, q));\n"
  // tan(12 degrees), with a soft edge and a source above the viewport.
  "  float meia = (vUv.y + 0.24) * 0.21256;\n"
  "  float dx = abs(vUv.x - uCor.g) * uAspect;\n"
  "  float feixe = (1.0 - smoothstep(meia * 0.65, meia, dx))\n"
  "              * (1.0 - smoothstep(0.0, max(uCor.r, 0.001), vUv.y));\n"
  "  vec2 pool = vec2(dx / max(uCor.b * 1.7, 0.001), (vUv.y - uCor.r - 0.018) / 0.035);\n"
  "  float luzChao = 1.0 - smoothstep(0.0, 1.0, dot(pool, pool));\n"
  "  float l = (uLeve > 0.5 ? 0.0 : 1.0) * uCor.a * max(0.25 * feixe, 0.42 * luzChao);\n"
  // One horizontal neighbour ramp, fused into the existing fullscreen quad.
  "  float posterH = uFoco * 1.25;\n"
  "  float edge = uCor.g - uCor.b / uAspect / 1.1;\n"
  "  float band = step(uCor.r - posterH * 0.83, vUv.y) * step(vUv.y, uCor.r - posterH * 0.17);\n"
  "  float ramp = band * step(vUv.x, edge) * mix(0.80, 0.18, clamp(vUv.x / max(edge, 0.001), 0.0, 1.0));\n"
  "  float d = uCor.a * (1.0 - luz);\n"
  "  d = 1.0 - (1.0 - d) * (1.0 - ramp * uCor.a);\n"
  "  float a = d + l * (1.0 - d);\n"
  "  vec3 c = uAcento * l * (1.0 - d) / max(a, 0.001)\n"
  "         + vec3(0.012, 0.014, 0.022) * d / max(a, 0.001);\n"
  "  gl_FragColor = nv_dither(c, a);\n"
  "}\n",

  "", // GFX_CARD_HERO reuses GFX_CARD in the shader compiler.
  // GFX_PALCO_CHAO: only the floor pool; scissored to its narrow band.
  "void main(){\n"
  "  float dx = abs(vUv.x - uCor.g) * uAspect;\n"
  "  vec2 p = vec2(dx / max(uCor.b * 1.7, 0.001), (vUv.y - uCor.r - 0.018) / 0.035);\n"
  "  float l = (uLeve > 0.5 ? 0.0 : 1.0) * uCor.a * 0.42 * (1.0 - smoothstep(0.0, 1.0, dot(p, p)));\n"
  "  gl_FragColor = nv_dither(uAcento, l);\n"
  "}\n",
  // GFX_PALCO_ARTE — see gfx.h. Cover anchored 30% from the top, like the
  // approved CSS (object-position: center 30%).
  "void main(){\n"
  "  float v = uPar.x, a = uCor.a;\n"
  "  vec2 uv = vUv;\n"
  "  float ra = uAspect / max(uTexAsp, 0.01);\n"
  "  if (ra > 1.0) uv.y = uv.y / ra + 0.3 * (1.0 - 1.0 / ra);\n"
  "  else          uv.x = uv.x * ra + uPar.y * (1.0 - ra);\n"
  "  vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;\n"
  "  float l = dot(c, vec3(0.299, 0.587, 0.114));\n"
  "  if (v < 0.5) a *= smoothstep(0.0, 0.3, vUv.x) * (1.0 - smoothstep(0.55, 1.0, vUv.y));\n"
  "  else if (v < 1.5) {\n"
  "    c = clamp(mix(vec3(l), c, 1.5), 0.0, 1.0);\n"
  "    a *= 0.75 * (1.0 - smoothstep(0.2, 0.75, length((vUv - vec2(0.5, 0.15)) / vec2(1.2, 0.9))));\n"
  "  } else if (v < 3.5) {\n"
  "    float q = (vUv.x - uFoco * (1.0 - vUv.y)) / (1.0 - uFoco);\n"
  "    a *= smoothstep(0.0, 0.004, q) * (1.0 - smoothstep(0.996, 1.0, q)) * (1.0 - smoothstep(0.5, 1.0, vUv.y));\n"
  "    if (v > 2.5) c = mix(c, vec3(l), 0.6) * 0.55;\n"
  "  } else {\n"
  "    l = clamp((l - 0.5) * 1.15 + 0.5, 0.0, 1.0);\n"
  "    c = mix(vec3(0.05, 0.02, 0.04), uAcento, l) * 0.75;\n"
  "    a *= 1.0 - smoothstep(0.2, 0.58, vUv.y);\n"
  "  }\n"
  "  gl_FragColor = nv_dither(c, a);\n"
  "}\n",
  NV_SHARP_BILINEAR_SHADER,
  // Explicit slots keep independently merged output passes aligned with GfxModo.
  // Decode sRGB, convert primaries for PQ, and anchor SDR white at 203 nits.
  [GFX_HDR_OUTPUT] = "void main(){\n"
  "  vec4 t=texture2D(uTex,vec2(vUv.x,1.0-vUv.y));\n"
  "  vec3 s=clamp(t.rgb/max(t.a,0.00001),0.0,1.0);\n"
  "  vec3 c=mix(s/12.92,pow((s+0.055)/1.055,vec3(2.4)),step(vec3(0.04045),s));\n"
  "  if(abs(uFoco-2.0)>0.1)\n"
  "    c=mat3(0.627404,0.069097,0.016392,0.329283,0.919540,0.088013,0.043313,0.011362,0.895595)*c;\n"
  "  if(uFoco<1.5||uFoco>4.5){\n"
  "    vec3 p=pow(c*0.0203,vec3(0.1593017578125));\n"
  "    c=pow((0.8359375+18.8515625*p)/(1.0+18.6875*p),vec3(78.84375));\n"
  "    if(uFoco>4.5)c=(vec3(64.0)+c*876.0)/1023.0;\n"
  "  }else if(abs(uFoco-3.0)<0.1){\n"
  "    float y=max(dot(c,vec3(0.2627,0.6780,0.0593)),0.000001);\n"
  "    vec3 e=c*pow(0.203,1.0/1.2)*pow(y,1.0/1.2-1.0);\n"
  "    c=mix(sqrt(3.0*e),0.17883277*log(max(12.0*e-0.28466892,vec3(0.000001)))+0.55991073,step(vec3(1.0/12.0),e));\n"
  "  }else c*=203.0/80.0;\n"
  "  gl_FragColor=vec4(c*t.a,t.a);\n"
  "}\n",
  [GFX_COPIA_EASU] = NV_EASU_SHADER,
  [GFX_COPIA_LANCZOS] = NV_LANCZOS_SHADER,
  [GFX_RCAS] = NV_RCAS_SHADER,
  // P2: Compose ContentScale.Crop with Alignment.TopEnd. No pan/zoom animation.
  [GFX_CINE_ARTE] = "void main(){\n"
  "  vec2 uv=vUv;\n"
  "  float ra=uAspect/max(uTexAsp,0.01);\n"
  "  if(ra>1.0) uv.y=uv.y/ra; else uv.x=uv.x*ra+(1.0-ra);\n"
  "  vec3 rgb=texture2D(uTex,clamp(uv,0.0,1.0)).rgb;\n"
  "  gl_FragColor=vec4(rgb,uCor.a);\n"
  "}\n",
  // P2: 0x4D/0x99/0xCC/0xE6 black at y=0/.35/.7/1 (official dev).
  [GFX_CINE_GRAD] = "void main(){\n"
  "  float t=clamp(vUv.y,0.0,1.0);\n"
  "  float alpha=t<0.35?mix(0.3019608,0.6,t/0.35):\n"
  "              t<0.7?mix(0.6,0.8,(t-0.35)/0.35):\n"
  "                     mix(0.8,0.9019608,(t-0.7)/0.3);\n"
  "  gl_FragColor=nv_dither(vec3(0.0),alpha*uCor.a);\n"
  "}\n",
};

// Cada corpo declara o que usa; montar so o necessario mantem o shader enxuto.
static const struct { int sdf, cover; } PRECISA[GFX_NMODOS] = {
  {1,1}, {1,0}, {1,0}, {0,1}, {1,0}, {1,0}, {0,0}, {0,0}, {0,0}, {0,0}, {0,0},
  {0,1}, {0,1},
  {1,0},   /* GFX_ANEL */
  {0,0},   /* GFX_OLHO    — SDF proprio, nao o do retangulo */
  {0,0},   /* GFX_FONTES  — idem */
  {0,0},   /* GFX_MARCA   — so o alpha da textura: sem SDF, sem cover */
  {0,0},   /* GFX_VEU_BAIXO — degrade vertical puro */
  {0,0},   /* GFX_SOCIAL */
  {0,1},   /* GFX_AVATAR */
  {0,0},   /* GFX_RETRATO */
  {0,0},   /* GFX_DISCO */
  {0,0},   /* GFX_EDITORIAL */
  {1,0},   /* GFX_VEU_CARD — precisa do SDF: o veu segue os cantos do card */
  {1,0},   /* GFX_BRILHO_TOPO — idem, e pelo mesmo motivo */
  {1,0},   /* GFX_ARTE — SDF para os cantos; sem cover, a arte nao e recortada */
  {1,0},   /* GFX_LUZ — SDF para os cantos do painel */
  {0,0},   /* GFX_SINO — glifo vetorial, sem textura nem SDF de retangulo */
  {1,0}    /* GFX_ESQUELETO — SDF para os cantos do card */,
  {0,0},   /* GFX_LINHA — distancia ao segmento, sem SDF de retangulo */
  {0,0},   /* GFX_CEU — procedural, sem textura */
  {1,0},   /* GFX_COR_GRAD — SDF do GFX_COR */
  {1,0},   /* GFX_ANEL_GRAD — SDF do GFX_ANEL */
  {0,0},   /* GFX_AMBIENTE — procedural, tela cheia */
  {1,0},   /* GFX_VITRINE — SDF para os cantos; o cover e proprio (ancoragem) */
  {0,0},   /* GFX_FUNDO_DIN — procedural, so cor, tela cheia */
  {0,0},   /* GFX_COPIA — so a leitura da textura */
  {0,1},   /* GFX_HERO_CAM */
  {0,1},   /* GFX_HERO_CHEIO_CAM */
  {1,0},   /* GFX_JANELA — SDF da abertura; o cover e o do quadro da tela */
  {0,0},   /* GFX_VEU_CSS — degrade puro, sem SDF */
  {1,0},   /* GFX_MINI — SDF dos cantos; a textura e um FBO */
  {1,0},   /* GFX_TEXTURA — SDF dos cantos; o recorte vem pronto em uJan */
  {1,0},   /* GFX_VIDRO — SDF proprio em pixels; o {1,..} so liga a margem de 1 px do quad */
  {1,0},   /* GFX_VITRINE_DIN — o do GFX_VITRINE */
  {0,0},   /* GFX_HOLOFOTE — procedural, tela cheia */
  {1,1},   /* GFX_CARD_HERO — same artwork, compiled with the reading tint */
  {0,0},   /* GFX_PALCO_CHAO — procedural floor pool */
  {0,0},   /* GFX_PALCO_ARTE — own anchored cover */
  {0,0},   /* GFX_COPIA_NITIDA */
  {0,0}, {0,0}, {0,0},   /* GFX_COPIA_EASU, GFX_COPIA_LANCZOS, GFX_RCAS */
  {0,0},   /* GFX_HDR_OUTPUT */
  {0,0},   /* GFX_CINE_ARTE */
  {0,0}    /* GFX_CINE_GRAD */
};

