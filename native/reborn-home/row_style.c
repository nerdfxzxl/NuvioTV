#include "row_style.h"
/* Original pure functions extracted from fileiras.c; no account or file I/O. */
static const char *TIPO_ROT[FIL_TIPO_N] = {
  "Automático", "Cartaz em pé", "Destaque largo", "Coleção", "Serviço", "Ranking empilhado",
  "Destaque 4:3", "Ranking numerado", "Faixa com título",
  "Destaque 4:3 médio", "Destaque 4:3 grande",
  "Linha do tempo", "Cartaz com ficha", "Palco", "Redonda", "Herói",
  "Pôster grande", "Herói dividido",
  "Pôster grande menor", "Pôster grande maior"
};
static const char *TAM_ROT[FIL_TAM_N] = { "Compacto", "Padrão", "Grande" };
// 0,85 e 1,2 e nao 0,5 e 2,0: o card do web mede 212x322 e o passo da fileira
// foi dimensionado para ele. Um fator maior que ~1,2 faz a fileira deitada
// ocupar mais que a metade util da tela e a de baixo sair do recorte.
static const float TAM_ESC[FIL_TAM_N] = { 0.85f, 1.0f, 1.2f };

const char *fil_tipo_rotulo(int t) {
  return (t >= 0 && t < FIL_TIPO_N) ? TIPO_ROT[t] : TIPO_ROT[FIL_TIPO_AUTO];
}
const char *fil_tam_rotulo(int t) {
  return (t >= 0 && t < FIL_TAM_N) ? TAM_ROT[t] : TAM_ROT[FIL_TAM_PADRAO];
}
float fil_tam_escala(int t) {
  return (t >= 0 && t < FIL_TAM_N) ? TAM_ESC[t] : 1.0f;
}
// 1,25 e 1,5 sobre os 540x405 do 4:3: 675x506 e 810x608. O maior MEDIDO na
// foto da Apple TV que o dono mandou (01/10): o card ocupa 42% da largura da
// tela, 595 de 1404 px na foto, que em 1920 sao ~810 — dois cards e um pedaco
// do terceiro por tela. O medio fica no meio do caminho.
#define FATOR_4_3_M 1.25f
#define FATOR_4_3_G 1.5f
// Pôster grande: o M e o de sempre (1); o menor cabe mais cartazes, o maior e
// 25% maior (a Moderna/Padrao limita a ALTURA, home.c alargaPosterG).
#define FATOR_PG_P 0.8f
#define FATOR_PG_G 1.25f
float fil_tipo_fator(int t) {
  if (t == FIL_TIPO_DESTAQUE_QUADRADO_M) return FATOR_4_3_M;
  if (t == FIL_TIPO_DESTAQUE_QUADRADO_G) return FATOR_4_3_G;
  if (t == FIL_TIPO_POSTER_GRANDE_P) return FATOR_PG_P;
  if (t == FIL_TIPO_POSTER_GRANDE_G) return FATOR_PG_G;
  return 1.0f;
}
/* Original Home preference -> renderer type mapping. AUTO remains contextual. */
TipoFileira reborn_tipoDaEscolha(int t) {
  switch (t) {
    case FIL_TIPO_CARTAZ:   return FILEIRA_POSTER;
    case FIL_TIPO_DESTAQUE: return FILEIRA_DESTAQUE;
    // Os tres tamanhos sao a MESMA forma; o fator vem por fil_escala.
    case FIL_TIPO_DESTAQUE_QUADRADO:
    case FIL_TIPO_DESTAQUE_QUADRADO_M:
    case FIL_TIPO_DESTAQUE_QUADRADO_G: return FILEIRA_DESTAQUE_QUADRADO;
    case FIL_TIPO_COLECAO:  return FILEIRA_COLECAO;
    case FIL_TIPO_SERVICO:  return FILEIRA_SERVICO;
    case FIL_TIPO_RANKING:  return FILEIRA_TOP10_NUM;
    case FIL_TIPO_LARGA:    return FILEIRA_LARGA;
    case FIL_TIPO_LINHA_TEMPO: return FILEIRA_LINHA_TEMPO;
    case FIL_TIPO_FICHA:    return FILEIRA_FICHA;
    case FIL_TIPO_PALCO:    return FILEIRA_PALCO;
    case FIL_TIPO_REDONDA:  return FILEIRA_REDONDA;
    case FIL_TIPO_HEROI:    return FILEIRA_HEROI;
    // Os tres tamanhos sao a MESMA forma; o fator vem por fil_escala.
    case FIL_TIPO_POSTER_GRANDE:
    case FIL_TIPO_POSTER_GRANDE_P:
    case FIL_TIPO_POSTER_GRANDE_G: return FILEIRA_POSTER_GRANDE;
    case FIL_TIPO_HEROI_DIVIDIDO: return FILEIRA_HEROI_DIVIDIDO;
    default:                return FILEIRA_TOP10;
  }
}
static const char *EN[FIL_TIPO_N] = {"Automatic", "Portrait poster", "Wide feature", "Collection", "Service", "Stacked ranking", "4:3 spotlight", "Numbered ranking", "Banner with title", "Medium 4:3 spotlight", "Large 4:3 spotlight", "Timeline", "Poster with details", "Stage", "Round", "Hero", "Big poster", "Split hero", "Smaller big poster", "Larger big poster"};
const char *reborn_style_english(int t) { return EN[t >= 0 && t < FIL_TIPO_N ? t : FIL_TIPO_AUTO]; }
