#include "text_styles.h"
#include "layout.h"
/* Original style/weight table from Legacy text.c. */
enum { PESO_REGULAR, PESO_MEDIUM, PESO_BOLD,
       // A MONO DO REGISTRO (JetBrains Mono, OFL, fonts/JetBrainsMonoNL-*.ttf, a variante SEM ligaduras: o "->" do log tem de sair como dois caracteres).
       // Nao e uma familia escolhivel: e a mesma em toda familia, porque so as
       // linhas do log a usam e uma coluna de log so alinha em monoespacada.
       // Sem o arquivo, o estilo cai no Regular/Bold da familia (ver
       // carregarFamilia) — o texto continua legivel, so desalinha.
       PESO_MONO_R, PESO_MONO_B,
       // Numeral fino do relogio da tela de descanso (descanso.c). Sem o
       // arquivo cai no Regular da familia.
       PESO_FINO };
static const struct { int corpo, peso; } ESTILOS[TXT_NFONTES] = {
  { NV_FT_TITULO1,  PESO_BOLD   },   // titulo do filme na tela de detalhe
  // ERA PESO_REGULAR, pelo cabecalho espacado da pagina de titulo do app da
  // Apple. Esse cabecalho NAO EXISTE MAIS: a tela de detalhe do web e um
  // documento rolavel sem cabecalho fixo, e o do app da Apple saiu do port.
  // Hoje TXT_TITULO2 e usado so por "Biblioteca" (.library-page-title 56/600) e
  // pelos titulos de estado vazio da busca e da biblioteca — os TRES em peso
  // 600 no web. Regular errava 200 para baixo em todos.
  { NV_FT_TITULO2,  PESO_BOLD    },  // .library-page-title e estados vazios
  { NV_FT_TITULO3,  PESO_BOLD   },   // nome dentro do card destaque
  { NV_FT_HEADLINE, PESO_MEDIUM },   // cabecalho de fileira
  { NV_FT_BODY,     PESO_MEDIUM },   // rotulo de botao, titulo de episodio
  { NV_FT_CALLOUT,  PESO_MEDIUM },   // linha de genero
  { NV_FT_CAPTION,  PESO_REGULAR },  // sinopse, texto corrido
  { NV_FT_CAPTION2, PESO_REGULAR },  // creditos, datas, rotulos
  // Abaixo do minimo de 23px que o tvOS estabelece para TEXTO — mas isto nao e
  // texto para ler, e um selo de classificacao indicativa, que no aparelho tem
  // mesmo o tamanho de um icone.
  { NV_FT_MINI,     PESO_BOLD    },  // badge de classificacao
  // Player, do app web: titulo em 700 e o corpo em 400 (.player-title tem
  // font-weight 700; .player-subtitle e .player-time-label nao declaram peso e
  // herdam o normal).
  { NV_FT_PLR_TITULO, PESO_BOLD    },
  { NV_FT_PLR_CORPO,  PESO_REGULAR },
  { NV_FT_ROW_TITULO, PESO_BOLD    },  // .home-row-title (600)
  // Linha secundaria do hero em tela cheia. 600 sobre fundo escuro: Bold,
  // pela mesma regra optica ja escrita acima.
  { NV_FT_HERO_SEC,   PESO_BOLD    },
  // Tela de detalhe, medidos no app web. O peso 600 do rotulo do botao nao
  // existe no pacote da Inter embarcada (so Regular, Medium e Bold): fica em
  // MEDIUM, que erra 100 para baixo, e nao em Bold, que erraria 100 para cima e
  // engorda visivelmente numa pilula clara de 96px de altura.
  { NV_FT_DET_BOTAO, PESO_MEDIUM  },
  { NV_FT_DET_META,  PESO_REGULAR },
  { NV_FT_DET_SIN,   PESO_REGULAR },
  { NV_FT_DET_META2, PESO_REGULAR },
  { NV_FT_HERO_META, PESO_MEDIUM  },   // .home-modern-hero-meta-line (21/500)
  { NV_FT_HERO_SIN,  PESO_REGULAR },   // .home-hero-description (22/400)
  { NV_FT_PG_RELOGIO, PESO_MEDIUM  },  // .player-clock (26/600)
  { NV_FT_PG_FIM,     PESO_REGULAR },  // .player-ends-at (20/400)
  { NV_FT_PG_ROTULO,  PESO_MEDIUM  },  // .player-parental-label (22/600)
  { NV_FT_PG_GRAV,    PESO_REGULAR },  // .player-parental-severity (22/400)
  // ESCALA DOS PAINEIS (30/09, revisao de proporcao): titulo 34, item 26,
  // apoio 22 (NV_FT_PG_FIM). Eram 36 Regular / 24 Bold / 20: o item em Bold
  // pesava mais que o titulo, e o apoio ficava abaixo do piso de leitura.
  { NV_FT_SHEET_TITLE, PESO_MEDIUM }, // headers
  { NV_FT_SHEET_BODY, PESO_MEDIUM },  // episode/source/track rows
  { 28, PESO_MEDIUM },              // titulo no card Continuar assistindo
  { 23, PESO_REGULAR },             // temporada e nome do episodio
  { 20, PESO_MEDIUM },              // tempo restante no badge do card
  { 110, PESO_BOLD },               // posição real no ranking
  { 20, PESO_REGULAR }, { 24, PESO_REGULAR }, { 28, PESO_REGULAR },
  { 32, PESO_REGULAR }, { 36, PESO_REGULAR }, { 40, PESO_REGULAR },
  { 44, PESO_REGULAR }, { 48, PESO_REGULAR }, { 52, PESO_REGULAR },
  { 56, PESO_REGULAR }, { 60, PESO_REGULAR }, { 64, PESO_REGULAR },
  { 68, PESO_REGULAR }, { 72, PESO_REGULAR }, { 76, PESO_REGULAR },
  { 80, PESO_REGULAR },
  { 84, PESO_REGULAR }, { 88, PESO_REGULAR }, { 92, PESO_REGULAR },
  { 96, PESO_REGULAR }, { 100, PESO_REGULAR },   // 210..250% (#335)
  { 104, PESO_REGULAR }, { 108, PESO_REGULAR }, { 112, PESO_REGULAR },
  { 116, PESO_REGULAR }, { 120, PESO_REGULAR },  // 260..300% (#439)
  { NV_TOP10_NUM_CORPO, PESO_BOLD },   // numeral do Top 10 da Dinamica
  // Escala das ilhas (text.h). 600 e 800 claros sobre o vidro escuro vao para
  // Bold pela regra optica escrita acima; 400 fica Regular.
  { NV_FT_SHEET_BODY * 20 / 13, PESO_BOLD }, // TXT_ILHA_TITULO
  { 22, PESO_BOLD    },   // TXT_ILHA_SECAO
  { 24, PESO_BOLD    },   // TXT_ILHA_NOME
  { 24, PESO_REGULAR },   // TXT_ILHA_CORPO
  { 19, PESO_BOLD    },   // TXT_ILHA_SEG
  { 19, PESO_REGULAR },   // TXT_ILHA_SUB
  { 16, PESO_REGULAR },   // TXT_ILHA_NUM
  { 15, PESO_REGULAR },   // TXT_ILHA_HORA
  { 20, PESO_BOLD    },   // TXT_ILHA_INICIAL
  { 22, PESO_BOLD    },   // TXT_ILHA_ITEM: nome numa linha de resultado (600)
  { 19, PESO_REGULAR },   // TXT_ILHA_META: ano · duracao · tipo do melhor resultado
  { 17, PESO_REGULAR },   // TXT_ILHA_GENERO
  { 16, PESO_REGULAR },   // TXT_ILHA_APOIO: meta das linhas, dicas do rodape
  { 36, PESO_BOLD    },   // TXT_ILHA_PERGUNTA: a pergunta da confirmacao
  { 20, PESO_REGULAR },   // TXT_ILHA_TEXTO: o texto corrido da confirmacao
  { NV_FT_BODY, PESO_BOLD },           // destaque na frase da ilha (TXT_ILHA_FORTE)
  // Ajustes no Glass UI (text.h). 600/800 claros sobre o miolo escuro: Bold.
  { 23, PESO_MEDIUM  },   // TXT_AJ_ITEM: categoria no indice (mockup 21/500)
  { 25, PESO_MEDIUM  },   // TXT_AJ_ROTULO: nome na linha (23/500)
  { 22, PESO_MEDIUM  },   // TXT_AJ_VALOR: valor na linha (20/500)
  { 18, PESO_BOLD    },   // TXT_AJ_CHIP: "Ligado" / "Desligado" (17/600)
  { 33, PESO_BOLD    },   // TXT_AJ_INSP: titulo do inspetor (32/700)
  { 15, PESO_BOLD    },   // TXT_AJ_KBD: tecla das dicas (14/700)
  { 18, PESO_REGULAR },   // TXT_AJ_ESTADO: meta e texto de apoio (17/400)
  { 14, PESO_BOLD    },   // TXT_AJ_CAPS13: marca pequena em caixa alta (13/700)
  {  9, PESO_REGULAR },   // TXT_AJ_MINI9: texto da home em miniatura
  {  9, PESO_BOLD    },   // TXT_AJ_MINI9B
  { 19, PESO_MEDIUM  },   // TXT_AJ_VALOR18: celulas da folha de fileiras (18/500)
  { 58, PESO_BOLD    },   // TXT_AJ_NUM58: numero do painel de memoria
  { 64, PESO_BOLD    },   // TXT_AJ_NUM64: codigo do vinculo
  { 110, PESO_BOLD   },   // TXT_AJ_NUM110: numeros dos editores e do teste
  { 29, PESO_BOLD    },   // TXT_AJ_TIT28: titulo do painel lateral (28/700)
  { 13, PESO_BOLD    },   // TXT_AJ_MINI12 (12/700)
  { 14, PESO_REGULAR },   // TXT_AJ_MINI13: eixos dos graficos (13/400)
  { 15, PESO_REGULAR },   // TXT_AJ_MINI14 (14/400)
  { 17, PESO_BOLD    },   // TXT_AJ_16B: rotulo das miniaturas (16/600)
  { 20, PESO_REGULAR },   // TXT_AJ_SUB: subtitulo e ajuda (19/400)
  { 20, PESO_BOLD    },   // TXT_AJ_SEG: segmentado e chip (19/600)
  { 19, PESO_REGULAR },   // TXT_AJ_18: estado curto da acao (18/400)
  { 23, PESO_BOLD    },   // TXT_AJ_SECAO: cabecalho de grupo (22/800)
  { 22, PESO_REGULAR },   // TXT_AJ_TEXTO: texto corrido dos modais (20/400)
  { 25, PESO_BOLD    },   // TXT_AJ_NOME: botao e nome forte (24/600)
  // Escala do player no Glass UI (text.h, TXT_G*), na mesma ordem do enum.
  { 14, PESO_BOLD    },   // TXT_G14B
  { 16, PESO_BOLD    },   // TXT_G16B
  { 18, PESO_REGULAR },   // TXT_G18R
  { 18, PESO_MEDIUM  },   // TXT_G18M
  { 19, PESO_MEDIUM  },   // TXT_G19M
  { 20, PESO_BOLD    },   // TXT_G20B
  { 20, PESO_MEDIUM  },   // TXT_G20M
  { 21, PESO_BOLD    },   // TXT_G21B
  { 22, PESO_MEDIUM  },   // TXT_G22M
  { 23, PESO_BOLD    },   // TXT_G23B
  { 26, PESO_BOLD    },   // TXT_G26B
  { 28, PESO_BOLD    },   // TXT_G28B
  { 30, PESO_BOLD    },   // TXT_G30B
  { 30, PESO_MEDIUM  },   // TXT_G30M
  { 52, PESO_BOLD    },   // TXT_G52B
  // Registro do app (text.h, TXT_MONO* e TXT_LOG*), na mesma ordem do enum.
  { 18, PESO_MONO_R  },   // TXT_MONO18
  { 18, PESO_MONO_B  },   // TXT_MONO18B
  { 16, PESO_MONO_R  },   // TXT_MONO16
  { 15, PESO_MONO_R  },   // TXT_MONO15
  { 14, PESO_MONO_R  },   // TXT_MONO14
  { 13, PESO_MONO_R  },   // TXT_MONO13
  { 19, PESO_MONO_R  },   // TXT_MONO19
  { 44, PESO_BOLD    },   // TXT_LOG_N44
  { 35, PESO_BOLD    },   // TXT_LOG_T34 (34 no CSS; a InterDisplay e mais estreita)
  { 88, PESO_BOLD    },   // TXT_LOG_COD
  { 19, PESO_BOLD    },   // TXT_LOG_19B
  { 18, PESO_BOLD    },   // TXT_LOG_18B
  { 14, PESO_MONO_B  },   // TXT_MONO14B
  { 31, PESO_BOLD    },   // TXT_LOG_T31
  { 51, PESO_BOLD    },   // TXT_NOV_TITULO (mockup 50/700)
  { 28, PESO_REGULAR },   // TXT_G28R
  { 33, PESO_MEDIUM  },   // TXT_V2_MENU
  { 33, PESO_BOLD    },   // TXT_V2_MENU_B
  { 26, PESO_REGULAR },   // TXT_V2_26
  { 54, PESO_BOLD    },   // TXT_V2_TIT
  { 19, PESO_BOLD    },   // TXT_V2_KICK
  { 23, PESO_BOLD    },   // TXT_V2_CHIP
  { 29, PESO_BOLD    },   // TXT_V2_GRUPO
  { 24, PESO_REGULAR },   // TXT_V2_24
  { 34, PESO_MEDIUM  },   // TXT_V2_ROT
  { 28, PESO_REGULAR },   // TXT_V2_28
  { 25, PESO_BOLD    },   // TXT_V2_SEG
  { 42, PESO_BOLD    },   // TXT_V2_INSP
  { 21, PESO_BOLD    },   // TXT_V2_KBD20
  { 19, PESO_BOLD    },   // TXT_V2_KBD18
  { 53, PESO_BOLD    },   // TXT_V2_NUM
  { 172, PESO_BOLD    },   // TXT_V2_NUM150
  { 36, PESO_BOLD    },   // TXT_V2_36B
  { 18, PESO_REGULAR },   // TXT_V2_18
  { 26, PESO_MEDIUM  },   // TXT_V2_LN
  { 26, PESO_BOLD    },   // TXT_V2_LN_B
  { 48, PESO_BOLD    },   // TXT_V2_A3TIT
  { 28, PESO_BOLD    },   // TXT_ILHA_NOME_L (24 + 17 %)
  { 22, PESO_REGULAR },   // TXT_ILHA_SUB_L (19 + 16 %)
  { 17, PESO_REGULAR },   // TXT_ILHA_HORA_L (15 + 13 %)
  { 124, PESO_BOLD   },   // TXT_W20_HERO (mockup 120/800)
  { 24, PESO_BOLD    },   // TXT_W20_24B (24/600)
  { 230, PESO_FINO   },   // TXT_DESC_HORA: numeral do relogio da tela de descanso
  { 41, PESO_BOLD    },   // TXT_V3_NOME
  { 33, PESO_REGULAR },   // TXT_V3_VALOR
  { 29, PESO_BOLD    },   // TXT_V3_CHIP
  { 29, PESO_REGULAR },   // TXT_V3_CHIP_R
  { 36, PESO_BOLD    },   // TXT_V3_DESC
  { 29, PESO_REGULAR },   // TXT_V3_SUB
  { 32, PESO_MEDIUM  },   // TXT_V3_LN
  { 32, PESO_BOLD    },   // TXT_V3_LN_B
  { 32, PESO_BOLD    },   // TXT_V3_GRP
  { 32, PESO_REGULAR },   // TXT_V3_VAL
  { 25, PESO_REGULAR },   // TXT_V3_BEN
  { 26, PESO_BOLD    },   // TXT_V3_PILL
  { 18, PESO_BOLD    },   // TXT_V3_SELO
  { 28, PESO_REGULAR },   // TXT_V3_INSP
  { 28, PESO_BOLD    },   // TXT_V3_INSP_B
  { 26, PESO_BOLD   },   // TXT_DET_META_FORTE (meta fica em 26)
  { 26, PESO_MEDIUM },   // TXT_DET_META_GEN
  { 25, PESO_MEDIUM },   // TXT_TV_ROTULO: item da barra Apple TV (25/500)
  { 24, PESO_BOLD   },   // TXT_TV_SECAO: "STREAMING" em caixa alta (24/700)
  { 24, PESO_REGULAR },  // TXT_HERO_SIN_GRANDE
  { 19, PESO_REGULAR }, { 21, PESO_REGULAR }, { 22, PESO_REGULAR }, { 23, PESO_REGULAR },
  { 24, PESO_REGULAR }, { 25, PESO_REGULAR }, { 26, PESO_REGULAR }, { 27, PESO_REGULAR },
  { 28, PESO_REGULAR }, { 29, PESO_REGULAR }, { 30, PESO_REGULAR }, { 31, PESO_REGULAR },
  { 33, PESO_REGULAR }, { 34, PESO_REGULAR }, { 35, PESO_REGULAR }, { 39, PESO_REGULAR },
  { 20, PESO_REGULAR }, // TXT_SINOPSE_20
  { 58, PESO_BOLD }, { 27, PESO_REGULAR }, { 25, PESO_MEDIUM },
  { 16, PESO_BOLD }, { 17, PESO_REGULAR }, { 16, PESO_REGULAR },
  { 24, PESO_MEDIUM },  // TXT_HERO_META_G
  { 27, PESO_MEDIUM },  // TXT_HERO_META_GG
  { 22, PESO_BOLD }, { 22, PESO_REGULAR }, // parental: 11sp at 2 scene units/sp
};
int rh_text_style(TxtEstilo s,int *size,int *weight){if((unsigned)s>=TXT_NFONTES||!size||!weight)return 0;*size=ESTILOS[s].corpo;*weight=ESTILOS[s].peso;return 1;}
