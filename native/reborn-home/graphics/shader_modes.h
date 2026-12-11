#ifndef RH_SHADER_MODES_H
#define RH_SHADER_MODES_H
/* Original Legacy gfx.h mode enum, preserve numeric IDs. */
typedef enum {
  GFX_CARD   = 0,  // textura com cantos, parallax e especular
  GFX_SOMBRA = 1,  // mancha difusa (cor de uCor; `foco` = intensidade)
  GFX_COR    = 2,  // retangulo/pill de cor solida
  GFX_HERO   = 3,  // arte com gradiente para o fundo (aceita alpha p/ crossfade)
  GFX_VEU    = 4,  // veu escuro na base do card, sob texto sobreposto
  GFX_TEXTO  = 5,  // glifo: a forma vem do alpha da textura, nao do RGB
  GFX_FUNDO  = 6,  // arte desfocada por mipmap; `foco` carrega o bias
  GFX_VEU_TOPO = 7,// degrade escuro do topo para baixo (barra de cabecalho)
  GFX_SNAP   = 8,  // imagem ja pronta: sem SDF, sem efeito, so o quad
  GFX_PLAY   = 9,  // triangulo de "reproduzir", apontando para a direita
  GFX_BLUR   = 10, // uma passada de desfoque gaussiano; uPar da a direcao
  // Fundo da tela de DETALHE: a arte em "cover" ja fundida na vinheta
  // horizontal do app web. Um modo so, e nao arte + veu por cima, porque sao
  // duas camadas de tela CHEIA — nesta GPU o custo e de preenchimento, e a
  // segunda passada sozinha derrubava o quadro.
  GFX_DETALHE = 11,
  // Hero em tela cheia. Mesma ideia do GFX_HERO, com as rampas do OUTRO estado
  // da preferencia: cobrem mais da tela e sao mais fundas. Dois modos e nao um
  // parametrizado porque as paradas estao anotadas junto das medidas, e e assim
  // que este shader vem sendo mantido.
  GFX_HERO_CHEIO = 12,
  // Contorno sem miolo, cheio ou tracejado. Usa o mesmo SDF dos outros modos —
  // o traco e `-espessura < d < 0`, POR DENTRO do rect —, entao serve para
  // retangulo arredondado tanto quanto para circulo (raio 0.5 = circulo).
  // Prefira gfx_anel / gfx_anel_fora, que recebem a espessura em pixels.
  //
  // Passe a espessura em `parx`, na mesma escala normalizada de `raio`, e o
  // numero de tracos do pontilhado em `pary` (0 = anel continuo). Exemplo, o
  // circulo tracejado de "episodio nao assistido":
  //
  //   gfx_rect(r, 0, GFX_ANEL, 0, 0.06f, 12.0f, 0.5f, 1,1,1, 0.55f);
  //
  // Nao pinte o miolo da cor do fundo para simular anel: onde o veu esta em
  // 0.06 o fundo aparece atraves dele e o tampao se ve como mancha clara.
  GFX_ANEL = 13,
  // Icones dos botoes redondos da tela de titulo. Existem como SDF pelo mesmo
  // motivo do GFX_PLAY: os glifos sao SVG no web e a familia embarcada nao
  // garante simbolo nenhum. Antes os tres botoes eram "+" e dois "...", que nao
  // dizem o que fazem.
  //
  // GFX_OLHO — "marcar como assistido". Lente (dois arcos), iris cheia e, com
  // `parx > 0.5`, o risco na diagonal do estado "nao assistido".
  GFX_OLHO = 14,
  // GFX_FONTES — tres barras empilhadas, simbolo de "lista de fontes". Ocupou o
  // lugar do glifo do YouTube: este app nao toca trailer do YouTube (nao ha
  // extrator de stream), e um botao que promete o que nao faz e pior que um
  // botao com outra funcao. Fontes e coisa que o app SABE fazer.
  GFX_FONTES = 15,
  // GFX_MARCA — logo de UMA COR: a forma vem do ALPHA da textura e a cor vem de
  // uCor. E o oposto do GFX_TEXTO, que preserva o RGB da textura.
  //
  // Existe para o logo do titulo. O TMDB serve logos claros e escuros sem
  // marcar qual e qual, e logo preto sobre backdrop escuro some. Tingir pelo
  // GFX_TEXTO nao serve: la o RGB da textura passa direto, e TEM de passar —
  // senao o logo do IMDb vira silhueta branca e todo texto colorido da tela
  // perde a cor, que ja vem assada pelo SDL_ttf.
  //
  // Use SO com arte de uma cor. Logo colorido (o dourado, o vermelho) vai por
  // GFX_CARD, senao vira mancha chapada.
  GFX_MARCA = 16,
  // GFX_VEU_BAIXO — degrade PURAMENTE VERTICAL, transparente em cima e opaco
  // na base. E o par do GFX_VEU_TOPO.
  //
  // A COR DA BASE E A QUE VOCE PASSA (uCor.rgb). Para escurecer, passe 0,0,0.
  // Para APAGAR uma arte contra o fundo da pagina, passe a cor do fundo e
  // alfa 1: convergir para preto onde a pagina e #0D0D0D deixa uma emenda reta
  // na altura em que a arte acaba.
  //
  // O player usava GFX_VEU aqui, que escurece a base E A ESQUERDA. Aquele veu
  // foi feito para o hero da home, onde o texto fica no canto inferior
  // esquerdo; no player a componente lateral deixava o canto superior esquerdo
  // do retangulo escuro enquanto o direito era transparente, e a borda entre os
  // dois lia como uma placa — o "retangulo reto" que o dono apontou.
  //
  // A curva e o smoothstep ELEVADO AO QUADRADO: um smoothstep simples ainda
  // deixa uma banda percebivel onde a rampa comeca, porque o olho enxerga a
  // segunda derivada. Ao quadrado o inicio e quase plano e a transicao some.
  GFX_VEU_BAIXO = 17,
  GFX_SOCIAL = 18, // static wine/coral ambient background, no texture or blur
  // Foto circular sem o SDF de card. O disco tem sua propria mascara radial,
  // para a borda ficar uniforme e sem rebarbas em qualquer tamanho.
  GFX_AVATAR = 19,
  // Retrato editorial: foto limpa ancorada a direita, dessaturada e dissolvida
  // no fundo. Feito para pessoas, nao para backdrops 16:9 com texto embutido.
  GFX_RETRATO = 20,
  // Disco geometrico sólido. Usado como base do avatar e do foco para que o
  // contorno seja sempre concentrico, em vez de ser pintado sobre a foto.
  GFX_DISCO = 21,
  GFX_EDITORIAL = 22, // unmodified cinematic art, edge fade only; caller fits aspect
  // GFX_VEU_CARD — o veu do card de episodio, com a rampa AVALIADA POR PIXEL e
  // respeitando os cantos arredondados.
  //
  // Existia como 14 retangulos empilhados, um por degrau da rampa. Numa TV de
  // 55" isso e visivel: o dono mandou a foto do card com as faixas contadas a
  // olho, "da pra ver a graduacao do degrade". Nao adianta subir o numero de
  // degraus — o olho enxerga a SEGUNDA derivada, e a emenda entre faixas
  // continua aparecendo (e a mesma razao por que GFX_VEU_BAIXO eleva o
  // smoothstep ao quadrado). Cada faixa ainda era um quad de largura inteira
  // com SDF, entao eram 14 passadas de preenchimento por card.
  //
  // A rampa e a MESMA de antes, a do `linear-gradient` do app web: alfa 0.06 no
  // topo, 0.18 a 22%, 0.62 a 52%, 0.86 a 82% e 0.95 na base — so que agora
  // interpolada no fragmento.
  GFX_VEU_CARD = 23,
  // GFX_BRILHO_TOPO — realce CLARO no alto do card, com a rampa por pixel e
  // respeitando os cantos arredondados. E o par claro do GFX_VEU_CARD.
  //
  // Existe porque o "efeito de profundidade" (cardDepth* do web) era desenhado
  // com DOIS RETANGULOS CHAPADOS: um branco de 12 a 30 px no topo e outro
  // cobrindo 28% da altura. O dono descreveu o resultado como "uma barra grossa
  // no topo, fica estranho", e era literalmente isso — inclusive passando por
  // cima dos cantos arredondados, porque gfx_cor com raio proprio nao
  // acompanha o canto do card embaixo.
  //
  // uPar.x = ate onde a rampa vai, em fracao da ALTURA DESTE retangulo. A cor
  // vem de uCor.rgb (branco para realce), o alfa de uCor.a.
  // uPar.y > 0 inverte o sentido: cheia da BASE ate uPar.y, zero em uPar.x
  // (medidos da base) — o veu escuro da legenda do cartao deitado.
  GFX_BRILHO_TOPO = 24,
  // GFX_ARTE — a imagem como ela e, so que com os CANTOS ARREDONDADOS.
  //
  // Existe por causa do logo de canal que traz fundo proprio (o quadrado preto
  // do HBO Max, o cinza do Disney+): ele era desenhado por GFX_TEXTO, que nao
  // tem SDF nenhum, entao o quadrado do arquivo aparecia com canto vivo dentro
  // de um cartao arredondado — foi o que o dono viu.
  //
  // Nenhum dos modos que ja tinham SDF servia: o GFX_CARD escurece a arte em
  // 20% quando `foco` e 0 e ainda recorta 3% de cada borda para o parallax
  // (over-scan), o que num logo come a margem que o proprio arquivo reserva; o
  // GFX_MARCA joga fora o RGB e pinta de uma cor so. Aqui o RGB e o alpha vao
  // inteiros, multiplicados so pela mascara do SDF.
  GFX_ARTE = 25,
  // GFX_LUZ — luz difusa DENTRO de um retangulo arredondado: a queda radial
  // do GFX_SOMBRA, so que recortada pelos cantos do painel (uRaio) em vez de
  // pela tesoura. Existe para a "luz entrando pelo canto" dos paineis
  // flutuantes (menu.c, 21/09/2026): com gfx_recorte a mancha pintava o
  // canto por fora do arredondado e o cartao saia com um canto QUADRADO — foi
  // o que a captura do cartao de lembrete mostrou. Aqui um so desenho do
  // tamanho do painel faz os dois, e ainda custa menos preenchimento que uma
  // mancha de 1,3x a largura sob a tesoura.
  //
  //   uPar.xy = centro da luz, em fracao do retangulo (pode ficar fora dele)
  //   uFoco   = alcance da luz, em fracao da ALTURA do retangulo
  //   uCor    = cor e alfa no centro; falloff suave usa highp quando disponivel
  //             e smoothstep cubico elevado ao quadrado para abrir a penumbra.
  //
  // Use gfx_luz_canto, que faz essa conta em pixels.
  GFX_LUZ = 26,
  // GFX_SINO — glifo vetorial do toast de avisos. O toast aparece antes que o
  // cache de texturas tenha necessariamente terminado de carregar, entao o
  // sino nao pode depender de PNG assincrono para existir no primeiro quadro.
  GFX_SINO = 27,
  // GFX_ESQUELETO — superficie de card CARREGANDO com uma faixa de luz que
  // atravessa a tela (skeleton shimmer). Use gfx_esqueleto, que calcula a onda
  // e cai no GFX_COR parado com animacoes reduzidas.
  GFX_ESQUELETO = 28,
  // GFX_LINHA — segmento de reta com nucleo e halo, resolvido no fragmento.
  // Existe para a constelacao da tela Explorar: nao havia primitiva de linha
  // (so retangulos alinhados), e pontilhar com dezenas de discos custava um
  // desenho por ponto. O segmento vai de um canto ao oposto do retangulo,
  // descontada a margem do halo:
  //   uPar.x = 0 -> do alto-esquerda ao baixo-direita; 1 -> baixo-esq ao alto-dir
  //   uFoco  = meia espessura do nucleo, em fracao da ALTURA do retangulo
  //   uRaio  = alcance do halo (e margem), na mesma unidade
  // O retangulo e o envelope do segmento: quem chama parte linhas longas em
  // pedacos para o envelope nao virar area de tela cheia (ver explorar.c).
  GFX_LINHA = 29,
  // GFX_CEU — ceu procedural da Explorar numa passada: base escura, nebulosa
  // tingida por uCor e estrelas por celula de grade com cintilacao.
  //   uPar  = deriva da grade (parallax), em celulas
  //   uFoco = tempo em segundos (0 = parado, para animacoes reduzidas)
  // Substitui o preenchimento de fundo da tela, entao nao soma camada cheia.
  GFX_CEU = 30,
  // COR VIVA (corviva.h). Os dois primeiros NAO se pedem pelo nome: gfx_rect
  // troca GFX_COR e GFX_ANEL por eles quando a cor passada e exatamente o
  // destaque vivo e o tema e "Dinâmica gradiente" ou "imersiva" — e assim que
  // o botao, a linha em foco e o anel de ~40 arquivos viram degrade sem que
  // nenhum mude. As paradas vem de nv_grad_viva, e a luz anda devagar com
  // nv_tempo_viva (o degrade "respira"; parado com animacoes reduzidas).
  GFX_COR_GRAD = 31,
  GFX_ANEL_GRAD = 32,
  // GFX_AMBIENTE — a cor da arte VAZANDO na interface: quatro luzes grandes e
  // macias (esquerda, direita, topo, base) com as cores de regiao da arte,
  // numa passada so de tela cheia, com dither contra faixas. Use gfx_ambiente.
  GFX_AMBIENTE = 33,
  // GFX_COPIA — a textura INTEIRA, RGB e ALPHA, sem SDF nem efeito. E a
  // ampliacao do alvo interno de 1280x720 (gpunivel.h, nivel 2): o alpha tem
  // de passar junto, senao o furo do plano de video some. uPar.y > 0.5 = a
  // fonte e um FBO (origem embaixo), como no GFX_SNAP.
  GFX_COPIA = 36,
  // GFX_VITRINE — a arte do destaque nos layouts PADRAO e DINAMICA da home
  // (ajustes_home_layout). Cover com ANCORAGEM vertical, cantos por SDF, o veu
  // de leitura (esquerda e base) ASSADO na propria passada, e um esvanecer
  // opcional da base em ALFA. Um modo so e nao arte + veu por cima, pelo mesmo
  // motivo do GFX_DETALHE: o custo desta GPU e o de preenchimento, e cada
  // camada extra de um destaque de ponta a ponta e uma tela cheia a mais.
  //
  //   uPar.x  = ancoragem vertical do recorte, 0 (topo) a 1 (base); 0,5 = centro
  //   uPar.y  = 1 dissolve a base em alfa (o fundo atras aparece);
  //             0 deixa a arte inteira
  //   uCor.r  = inicio do veu inferior em 0..1; 0 usa o padrao 0,38
  //   uCor.a  = alfa da arte; uCor.g/b nao sao usados
  //   uFoco   = forca do veu de leitura, 0 a 1 (0 = arte pura, sobre o trailer)
  //   uRaio   = canto, como no GFX_CARD (fracao da altura)
  //   uTexAsp = w/h da textura (gfx_tex_aspect_atual)
  GFX_VITRINE = 34,
  // GFX_FUNDO_DIN — o fundo da home DINAMICA: SO COR, um degrade vertical de
  // uma cor (a do titulo em foco). Sem textura e sem arte desfocada.
  //   uCor.rgb = cor do topo; uCor.a = alfa
  //   uFoco    = quanto da cor sobra na base (0..1)
  //   uPar.x   = 0 = alfa cheio ate a base; > 0 = onde o ALFA comeca a
  //              esvair (fracao da altura, 1-smoothstep ate a base)
  //   uPar.y   = fade endpoint when > uPar.x; otherwise the bottom edge
  GFX_FUNDO_DIN = 35,
  // GFX_HERO_CAM / GFX_HERO_CHEIO_CAM — as camadas do destaque numa passada
  // (o crossfade). So por gfx_hero_camadas.
  GFX_HERO_CAM = 37,
  GFX_HERO_CHEIO_CAM = 38,
  // GFX_JANELA — o CARTAO DO CARROSSEL da Dinamica (detail.c): a arte em
  // "cover" na TELA CHEIA, vista por uma janela arredondada. A arte nunca
  // escala: o rect e a abertura, e gfx_janela_atual diz onde ela fica no
  // quadro da arte (x, y, w, h em fracao da tela). Esticar o cartao so
  // aumenta a abertura. Leva a vinheta do GFX_DETALHE (mesma curva, medida no
  // quadro da arte) com forca em uFoco, e o apagar da pagina rolada em
  // uPar.x (mistura com o fundo, opaco); uPar.y escolhe o veu: 0 = so o canto
  // de baixo a esquerda (cartao), 1 = a vinheta da pagina — no cartao do tamanho da tela os
  // dois modos dao o mesmo pixel, e a troca entre eles nao se ve.
  // Cor com r < 0.5 = SO O VEU (cor do fundo com alpha, sem a arte): por cima
  // do furo do trailer que toca no cartao.
  GFX_JANELA = 39,
  // VEU EM DEGRADE DE CSS (Glass UI do player, 03/10): o preto (ou uCor.rgb)
  // cheio numa borda do rect e zero na outra, pelo dither de nv_dither. Os
  // veus do mockup sao linear-gradient de varias paradas; aqui viram uma curva
  // so: (1-d)^uFoco com uFoco > 0, ou 1-smoothstep(d) com uFoco = 0. `d` e a
  // distancia da borda cheia, em fracao do rect, dividida por uPar.y (o ponto
  // em que o veu zera; 1 = a borda oposta). uPar.x escolhe a borda cheia:
  // 0 = baixo, 1 = cima, 2 = esquerda, 3 = direita. Use por gfx_veu_css.
  GFX_VEU_CSS = 40,
  // GFX_MINI — o alvo de uma miniatura (gfx_mini_desenhar): FBO lido de cabeca
  // para cima, cantos por SDF.
  GFX_MINI = 41,
  // GFX_TEXTURA — o recorte do titulo numa pilula/barra (cor de destaque
  // "Textura"). Nao se pede direto: gfx_rect troca para ele todo GFX_COR
  // cheio na cor exata do destaque enquanto gfx_textura_definir tem textura.
  GFX_TEXTURA = 42,
  // GFX_VIDRO — o vidro do PlxNative (fs_glass): o backdrop desfocado da
  // propria tela (uTex, meia resolucao, coordenada de tela) com lente, luz de
  // borda, aro e scrim; sem uTex sai chapado. Nao se pede direto: gfx_vidro.
  GFX_VIDRO = 43,
  // GFX_VITRINE_DIN — o GFX_VITRINE OPACO sobre o fundo da Dinamica
  // (GFX_FUNDO_DIN) calculado no proprio fragmento: o destaque e o fundo numa
  // passada so. Nao se pede direto: gfx_rect troca o GFX_VITRINE por ele
  // quando o fundo da Dinamica esta pendente e o destaque cobre o topo da tela
  // (ver gfx_fundo_din_desenhar). uDin = cor do topo e queda.
  GFX_VITRINE_DIN = 44,
  // GFX_HOLOFOTE — the Stage row spotlight in ONE full-screen pass: a tinted
  // dark veil everywhere except a soft ellipse, plus a faint beam from the top
  // edge down to the lit poster. No texture, no blur.
  //   uPar     = ellipse centre (fraction of the rect)
  //   uRaio    = ellipse x radius, uFoco = y radius (fractions of the HEIGHT)
  //   uCor.a   = veil alpha outside the light
  //   uCor.r   = poster floor y (fraction of height)
  //   uCor.g   = beam x (fraction of width), uCor.b = floor pool radius
  //              (fraction of height). uAcento = current app accent.
  GFX_HOLOFOTE = 45,
  // Selected internally for GFX_CARD while the Hero reading tint is active.
  GFX_CARD_HERO = 46,
  GFX_PALCO_CHAO = 47, // Stage floor glow without a fullscreen veil.
  // GFX_PALCO_ARTE — Stage backdrop art, one pass, alpha-faded into the page.
  //   uPar.x = 0 Cortina (left/bottom mask), 1 Aura (saturated, vignette;
  //            pass the gfx_desfocado copy), 2 Triptych centre panel,
  //            3 Triptych side panel (grey, dim), 4 Monument (accent duotone)
  //   uPar.y = horizontal cover anchor, 0 left .. 1 right
  //   uFoco  = Triptych skew: top edge shift, in fractions of the rect width
  //   uCor.a = alpha; uTexAsp = texture w/h
  GFX_PALCO_ARTE = 48,
  // Integer prescale with a bilinear transition. uPar=inverse source size,
  // uFoco=integer scale; alpha remains the original bilinear sample.
  GFX_COPIA_NITIDA = 49,
// Opt-in upscalers (Settings > This TV > Upscaling algorithm), compiled on demand
  // on first use. Source = internal FBO: uPar = source size in texels.
  GFX_COPIA_EASU = 50,     // FSR 1 EASU
  GFX_COPIA_LANCZOS = 51,  // Lanczos3
  GFX_RCAS = 52,           // FSR 1 RCAS (sharpening after upscale)
  GFX_HDR_OUTPUT = 53,     // Final SDR UI to HDR conversion; preserves all color accuracy
  // P2: official cinematic TopEnd backdrop and four exact opacity stops.
  GFX_CINE_ARTE = 54,
  GFX_CINE_GRAD = 55,
  GFX_NMODOS = 56
} GfxModo;

#endif
