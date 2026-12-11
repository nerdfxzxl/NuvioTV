#include "dynamic_policy.h"
#include <string.h>
#include <ctype.h>
/* Extracted from pinned Legacy home.c. Only the row data access is adapted. */
static int contemNome(const char *nome, const char *termo) {
  size_t n = strlen(termo);
  for (; nome && *nome; nome++) {
    size_t i;
    for (i = 0; i < n && nome[i] &&
         tolower((unsigned char)nome[i]) == (unsigned char)termo[i]; i++) {}
    if (i == n) return 1;
  }
  return 0;
}

TipoFileira rh_catalog_profile(const char *nome) {
  static const char *premios[] = {"oscar", "academy", "award", "premia", "cannes", "golden globe"};
  static const char *servicos[] = {"netflix", "disney", "prime video", "amazon", "apple tv", "hbo", "max -", "paramount", "globoplay", "mubi", "crunchyroll"};
  // Top 100 / Top 10 viram a pilha com ranking. Detecta pelo titulo que o
  // catalogo trouxe (ex: "Top 100 · Movies"), nao pelo id — o id e do addon e
  // pode ser qualquer coisa.
  if (contemNome(nome, "top 100") || contemNome(nome, "top100") ||
      contemNome(nome, "top 10") || contemNome(nome, "top10"))
    return FILEIRA_TOP10;
  // SAGA / FILMOGRAFIA / CRONOLOGIA: a ordem e o assunto, e a linha do tempo
  // diz isso sem palavra nenhuma (06/10).
  { static const char *cronologia[] = {"saga", "franquia", "franchise", "filmograf",
                                       "timeline", "cronolog", "linha do tempo"};
    for (size_t i = 0; i < sizeof cronologia / sizeof cronologia[0]; i++)
      if (contemNome(nome, cronologia[i])) return FILEIRA_LINHA_TEMPO; }
  for (size_t i = 0; i < sizeof premios / sizeof premios[0]; i++)
    if (contemNome(nome, premios[i])) return FILEIRA_COLECAO;
  for (size_t i = 0; i < sizeof servicos / sizeof servicos[0]; i++)
    if (contemNome(nome, servicos[i])) return FILEIRA_SERVICO;
  return FILEIRA_NORMAL;
}

static int comecaPalavra(const char *nome, const char *termo) {
  size_t n = strlen(termo);
  for (const char *p = nome; p && *p; p++) {
    size_t i;
    if (p != nome && (isalnum((unsigned char)p[-1]) || (unsigned char)p[-1] >= 0x80)) continue;
    for (i = 0; i < n && p[i] &&
         tolower((unsigned char)p[i]) == (unsigned char)termo[i]; i++) {}
    if (i == n) return 1;
  }
  return 0;
}

static int sinalRanking(const RhAutoRow *f) {
  static const char *palavras[] = { "top", "em alta", "trending", "popular",
                                    "mais vist", "most watched", "ranking",
                                    ("tend\xc3\xaa" "ncia") };
  size_t i;
  for (i = 0; i < sizeof palavras / sizeof palavras[0]; i++)
    if (comecaPalavra(f->title, palavras[i]) || comecaPalavra(f->catalog_id, palavras[i]))
      return 1;
  return 0;
}

void rh_dynamic_auto(RhAutoRow *rows, int total) {
  int ranking = 0, planas = 0, i;
  for (i = 0; i < total; i++) {
    RhAutoRow *f = &rows[i];
    if (f->count < 1 || f->preference != FIL_TIPO_AUTO) continue;
    if (f->type == FILEIRA_TOP10 && f->has_catalog && f->catalog_id && f->catalog_id[0]) {
      // A pilha do Top 10 so tem sentido como ranking; sem a vaga, e uma
      // fileira de cartazes como outra qualquer (a pilha de um card so da
      // Moderna nao e forma da Dinamica).
      if (ranking < 1) { f->type = FILEIRA_TOP10_NUM; ranking++; }
      else { f->type = FILEIRA_NORMAL; planas = 1; }
    } else if (f->type == FILEIRA_NORMAL) {
      if (!strcmp(f->key, "continue_watching") || !strcmp(f->key, "upcoming_section"))
        continue;
      if (f->has_catalog && f->catalog_id && f->catalog_id[0] && ranking < 1 && f->count >= 5 && sinalRanking(f)) {
        f->type = FILEIRA_TOP10_NUM; ranking++;
      } else if (ranking && f->has_catalog && f->catalog_id && f->catalog_id[0] && sinalRanking(f)) {
        // Ranking sem vaga: cartaz em pe, como pedido — e a alternancia segue
        // dele, para a proxima fileira sem sinal virar a faixa deitada.
        planas = 1;
      } else {
        f->type = (planas++ & 1) ? FILEIRA_LARGA : FILEIRA_NORMAL;
      }
    }
  }
}
