#ifndef REBORN_ROW_STYLE_H
#define REBORN_ROW_STYLE_H
/* Extracted from Legacy fileiras.h and home.h; IDs must not be renumbered. */
typedef enum {
  FIL_TIPO_AUTO = 0,   // como a home decide hoje (nome do catalogo + prefs)
  FIL_TIPO_CARTAZ,     // FILEIRA_NORMAL   — cartaz em pe 2:3
  FIL_TIPO_DESTAQUE,   // FILEIRA_DESTAQUE — arte deitada grande
  FIL_TIPO_COLECAO,    // FILEIRA_COLECAO  — deitada intermediaria
  FIL_TIPO_SERVICO,    // FILEIRA_SERVICO  — deitada compacta
  FIL_TIPO_TOP10,      // FILEIRA_TOP10    — ranking
  // Fica no fim para nao alterar os numeros ja gravados para os tipos acima.
  FIL_TIPO_DESTAQUE_QUADRADO, // FILEIRA_DESTAQUE_QUADRADO — 4:3 maior
  // Issue #201: o ranking de numeral grande que a Dinamica so dava ao primeiro
  // catalogo "Top"/"Em alta" em Automatico, agora escolhivel em qualquer
  // fileira de catalogo e em qualquer layout. No fim pelo mesmo motivo.
  FIL_TIPO_RANKING,           // FILEIRA_TOP10_NUM — numeral grande ao lado do cartaz
  // A faixa deitada com o titulo dentro que a Dinamica alterna com o cartaz em
  // Automatico. Desenhada em qualquer layout (home.c nao a prende a Dinamica);
  // so nao tinha numero para ser escolhida. No fim pelo mesmo motivo.
  FIL_TIPO_LARGA,             // FILEIRA_LARGA — 16:9 com o nome dentro do cartao
  // Os dois tamanhos MAIORES do Destaque 4:3 (dono, 01/10: "o maior do tamanho
  // dos cards da Apple TV"). A mesma forma (FILEIRA_DESTAQUE_QUADRADO), so mais
  // larga e mais alta: o fator mora em fil_tipo_fator. No fim pelo mesmo
  // motivo dos outros — o 6 gravado continua sendo o 4:3 de sempre.
  FIL_TIPO_DESTAQUE_QUADRADO_M, // 4:3 x1,25 — dois cards e meio por tela
  FIL_TIPO_DESTAQUE_QUADRADO_G, // 4:3 x1,5  — dois cards e um pedaco
  // As tres fileiras de 06/10 (dono: "3 fileiras novas bonitonas"). No fim
  // pelo mesmo motivo: o numero gravado dos tipos acima nao muda.
  FIL_TIPO_LINHA_TEMPO,  // FILEIRA_LINHA_TEMPO — cartazes por ano sobre a linha animada
  FIL_TIPO_FICHA,        // FILEIRA_FICHA — cartaz com a ficha (ano, nota, sinopse) ao lado
  FIL_TIPO_PALCO,        // FILEIRA_PALCO — o foco grande no centro, vizinhos menores
  FIL_TIPO_REDONDA,      // FILEIRA_REDONDA — avatar circular com o nome embaixo (fileiras de pessoas)
  // "Herói" (#205): FILEIRA_HEROI — um cartão só do tamanho da fileira, com
  // fundo, selo, título e duas linhas. No fim pelo mesmo motivo dos outros.
  FIL_TIPO_HEROI,        // fonte: a própria fileira; curadoria do Nuvio Legacy; sorteio
  // 14/10 (dono): "o pôster só que do tamanho do grande tipo o 3:4 grande",
  // com mais informação na base e o véu na cor predominante. No fim, pelo
  // mesmo motivo: o número gravado dos tipos acima não muda.
  FIL_TIPO_POSTER_GRANDE, // FILEIRA_POSTER_GRANDE — pôster 3:4 grande com ficha na base
  // 16/10 (dono): "Hero dividido" — o painel do foco a esquerda, a fila a
  // direita. No fim pelo mesmo motivo.
  FIL_TIPO_HEROI_DIVIDIDO, // FILEIRA_HEROI_DIVIDIDO — painel deitado com a ficha + cartazes
  // dono: "esse estilo de fileira pode ter 3 tamanhos tb". O Pôster grande de
  // sempre (FIL_TIPO_POSTER_GRANDE, 16) fica sendo o MEDIO; os outros dois entram
  // no fim, como os 4:3 maiores, para o numero gravado nao mudar.
  FIL_TIPO_POSTER_GRANDE_P, // FILEIRA_POSTER_GRANDE x0,8  — menor, uma linha de sinopse
  FIL_TIPO_POSTER_GRANDE_G, // FILEIRA_POSTER_GRANDE x1,25 — maior, tres linhas de sinopse
  FIL_TIPO_N
} FilTipo;
typedef enum {
  FIL_TAM_COMPACTO = 0, FIL_TAM_PADRAO, FIL_TAM_GRANDE, FIL_TAM_N
} FilTam;
typedef enum {
  FILEIRA_CONTINUE,   // card 16:9 com barra de progresso
  FILEIRA_NORMAL,      // poster retrato 2:3
  FILEIRA_DESTAQUE,    // seleção editorial: arte landscape panorâmica 16:9
  FILEIRA_DESTAQUE_QUADRADO, // seleção editorial: arte maior em 4:3
  FILEIRA_TOP10,       // ranking usa poster retrato no legacy
  FILEIRA_COLECAO,     // premiações / coleções: landscape intermediário
  FILEIRA_SERVICO,     // catálogo por serviço: landscape compacto
  FILEIRA_SOCIAL,      // atividade dos amigos: editorial largo com autoria
  FILEIRA_RETORNO,     // sessão recém-interrompida: faixa compacta de retomar
  FILEIRA_CATALOGOS,   // atalhos para catálogos existentes, não títulos
  // SO NO LAYOUT DINAMICA (ajustes_home_layout): formas que a Apple TV usa e a
  // home Moderna nao tem. Nascem em dinAtribuirTipos, nunca do catalogo.
  FILEIRA_TOP10_NUM,   // ranking: numeral grande ao lado de cada cartaz
  FILEIRA_LARGA,       // cartao deitado 16:9 maior que o da Moderna
  // Escolhiveis em qualquer layout (06/10):
  FILEIRA_LINHA_TEMPO, // cartazes por ano sobre a linha animada dos anos
  FILEIRA_FICHA,       // cartaz com a ficha do titulo ao lado
  FILEIRA_PALCO,       // o foco grande no centro, vizinhos diminuindo
  FILEIRA_REDONDA,     // avatar circular com o nome embaixo (pessoas)
  // "Herói" (#205): UM cartão do tamanho da fileira, com fundo, selo,
  // título e duas linhas — o banner entre fileiras do Apple TV.
  FILEIRA_HEROI,
  // 14/10: o pôster 3:4 grande da Apple TV, com logo, gênero, classificação
  // e sinopse na base, sobre o véu da COR PREDOMINANTE do cartaz.
  FILEIRA_POSTER_GRANDE,
  // 16/10: o painel deitado do foco a esquerda (arte, logo e ficha) e a fila
  // de cartazes a direita; o painel segue o foco da fileira.
  FILEIRA_HEROI_DIVIDIDO,
  FILEIRA_POSTER       // Explicit portrait row style, independent of global landscape.
} TipoFileira;
const char *fil_tipo_rotulo(int t);
const char *fil_tam_rotulo(int t);
float fil_tam_escala(int t);
float fil_tipo_fator(int t);
const char *reborn_style_english(int t);
TipoFileira reborn_tipoDaEscolha(int t);
#endif
