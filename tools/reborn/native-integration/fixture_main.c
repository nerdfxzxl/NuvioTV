/* Standalone, OFFLINE native Home surface fixture. This is not the production
 * application router: never call app_iniciar, app_atualizar, player or sync.
 * SDL owns the thread and GL context. All native UI state is thread-confined.
 */
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <android/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "legacy_home_api.h"
#include "dpad_gestures.h"
#include "catalog_mailbox.h"
#include "home_action.h"
#include "fileiras.h"
#include "dados.h"
#include "ajustes.h"
#include "addons.h"
#include "artehero.h"
#include "corviva.h"
#include "ctxmenu.h"
#include "gfx.h"
#include "ilha.h"
#include "layout.h"
#include "menu.h"
#include "ponteiro.h"
#include "tex_cache.h"
#include "text.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "RebornNativeFixture", __VA_ARGS__)
#define ROWS 4
#define ITEMS 12
static CatItem items[ROWS * ITEMS];
static CatFileira rows[ROWS];
static int running = 1;
static int live_home, dpad_mode = 1;
static char diagnostic_path[600];
static unsigned long frame_number;
static RbDpad dpad;
static SDL_FingerID dpad_finger;
static int dpad_finger_active;
static uint64_t render_generation, render_sequence;

static void checkpoint(const char *stage) {
    if (!diagnostic_path[0]) return;
    FILE *f = fopen(diagnostic_path, "w");
    if (f) { fprintf(f, "frame=%lu stage=%s\n", frame_number, stage); fclose(f); }
    LOG("frame=%lu stage=%s", frame_number, stage);
}
static void early_stage(const char *stage) {
    if (frame_number <= 4 || frame_number % 120 == 0) checkpoint(stage);
}

static void seed_catalog(const char *art) {
    static const char *keys[] = {"continue_watching", "popular_movie", "popular_series", "top10_movie"};
    static const char *titles[] = {"Continue Watching", "Popular Movies", "Popular Series", "Top 10 Movies"};
    memset(items, 0, sizeof items);
    memset(rows, 0, sizeof rows);
    int total = 0;
    for (int r = 0; r < ROWS; ++r) {
        CatFileira *row = &rows[r];
        snprintf(row->chave, sizeof row->chave, "%s", keys[r]);
        snprintf(row->titulo, sizeof row->titulo, "%s", titles[r]);
        snprintf(row->tipo, sizeof row->tipo, "%s", r == 0 || r == 2 ? "series" : "movie");
        snprintf(row->catId, sizeof row->catId, "%s", keys[r]);
        row->ini = total;
        row->n = r == 0 ? 6 : ITEMS;
        for (int c = 0; c < row->n; ++c) {
            int i = row->ini + c, a = i % 12;
            CatItem *it = &items[i];
            snprintf(it->imdb, sizeof it->imdb, "tt90%05d", i);
            snprintf(it->tipo, sizeof it->tipo, "%s", row->tipo);
            snprintf(it->titulo, sizeof it->titulo, "Fixture title %02d", i + 1);
            snprintf(it->genero, sizeof it->genero, "%s · Drama", r == 0 || r == 2 ? "Series" : "Movie");
            snprintf(it->meta, sizeof it->meta, "2026 · 112 min");
            snprintf(it->sinopse, sizeof it->sinopse, "Local fixture data. This screen is rendered by the original Legacy native Home, without an account or network connection.");
            snprintf(it->backdrop, sizeof it->backdrop, "%s/%02d.jpg", art, a);
            snprintf(it->backdropCatalogo, sizeof it->backdropCatalogo, "%s", it->backdrop);
            snprintf(it->poster, sizeof it->poster, "%s/poster/%02d.jpg", art, a);
            it->nota = 84;
            it->ranking = c + 1;
            if (r == 0) {
                it->progresso = 20 + c * 9;
                it->temporada = 1; it->episodio = c + 1;
                it->restanteMin = 40 - c * 3;
            }
        }
        total += row->n;
    }
    reborn_legacy_home_api.publish_catalog(items, total, rows, ROWS);
}

static void deliver(const SDL_Event *e) {
    if (e->type == SDL_QUIT) { running = 0; return; }
    if (e->type == SDL_KEYDOWN && e->key.keysym.sym == SDLK_AC_BACK) {
        SDL_Event back = *e;
        back.key.keysym.sym = SDLK_ESCAPE;
        deliver(&back);
        return;
    }
    if (ctx_aberto()) ctx_evento(e);
    else if (menu_aberto()) menu_evento(e);
    else if (ilha_relogio_focado()) {
        if (e->type == SDL_KEYDOWN &&
            (e->key.keysym.sym == SDLK_DOWN || e->key.keysym.sym == SDLK_ESCAPE))
            ilha_relogio_focar(0);
        /* Home clock actions intentionally unassigned. */
    } else {
        reborn_legacy_home_api.event(e);
        if (reborn_legacy_home_api.consume_menu()) menu_abrir();
        if (reborn_legacy_home_api.consume_clock()) ilha_relogio_focar(1);
    }
}

static void gesture_key(RbKey key, int down, void *unused) {
    (void)unused;
    static const SDL_Keycode codes[] = {SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_RETURN};
    SDL_Event e;
    SDL_zero(e);
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    e.key.state = down ? SDL_PRESSED : SDL_RELEASED;
    e.key.keysym.sym = codes[key];
    e.key.keysym.scancode = SDL_GetScancodeFromKey(codes[key]);
    deliver(&e);
}
static int gesture_event(const SDL_Event *e) {
    Uint32 now = SDL_GetTicks();
    switch (e->type) {
    case SDL_FINGERDOWN:
        if (dpad_finger_active) { rb_dpad_cancel(&dpad); return 1; }
        dpad_finger = e->tfinger.fingerId; dpad_finger_active = 1;
        rb_dpad_down(&dpad, e->tfinger.x, e->tfinger.y, now); return 1;
    case SDL_FINGERMOTION:
        if (dpad_finger_active && dpad_finger == e->tfinger.fingerId)
            rb_dpad_move(&dpad, e->tfinger.x, e->tfinger.y, gesture_key, NULL);
        return 1;
    case SDL_FINGERUP:
        if (dpad_finger_active && dpad_finger == e->tfinger.fingerId) {
            rb_dpad_tick(&dpad, now, NV_HOLD_MS, gesture_key, NULL);
            rb_dpad_up(&dpad, e->tfinger.x, e->tfinger.y, now, gesture_key, NULL);
            dpad_finger_active = 0;
        }
        return 1;
    default: return 0;
    }
}
/* Only on the owning SDL thread, outside modal interaction. The fixture has
 * no producer, so it retains its sample catalog until a live host begins. */
static void apply_pending_catalog(void) {
    uint64_t generation=0;
    RebornCatalog next={0};
    int ready=rb_catalog_take(&generation,&next);
    if(!generation) return;
    if(generation!=render_generation) {
        reborn_legacy_home_api.publish_catalog(NULL,0,NULL,0);
        home_ir_topo();
        render_generation=generation; render_sequence=0; rb_action_clear();
    }
    if(ready) {
        unsigned before=cat_revisao();
        for(int i=0;i<next.row_count;i++) {
            CatFileira *r=&next.rows[i];
            if(strcmp(r->chave,"continue_watching")) fil_registrar(r->chave,r->titulo,"reborn",r->tipo,r->n);
        }
        reborn_legacy_home_api.publish_catalog(next.items,next.item_count,next.rows,next.row_count);
        if(cat_revisao()!=before) { render_sequence=next.sequence; rb_catalog_ack(next.generation,next.sequence); }
        reborn_catalog_free(&next);
    }
}
static void publish_title_action(int kind) {
    if(!render_generation || !render_sequence) return;
    HomeItem focused;
    if(!reborn_legacy_home_api.focused_item(&focused)) return;
    const CatItem *item=cat_item(focused.indice);
    if(!item) return;
    RbHomeAction a={.generation=render_generation,.sequence=render_sequence,
        .kind=kind,.season=item->temporada,.episode=item->episodio};
    int matches=0;
    for(int i=0;i<cat_n_fileiras();i++) {
        const CatFileira *row=cat_fileira(i);
        if(row && focused.indice>=row->ini && focused.indice-row->ini<row->n) {
            snprintf(a.row,sizeof a.row,"%s",row->chave); matches++;
        }
    }
    if(matches!=1) return;
    snprintf(a.id,sizeof a.id,"%s",item->imdb);
    snprintf(a.type,sizeof a.type,"%s",item->tipo);
    rb_action_offer(&a);
}
static int resize(SDL_Window *window, int *w, int *h) {
    int nw, nh;
    SDL_GL_GetDrawableSize(window, &nw, &nh);
    if (nw <= 0 || nh <= 0) return 0;
    if (*w != nw || *h != nh) {
        *w = nw; *h = nh;
        layout_tela_definir(nw, nh);
        layout_modo_definir(1);
        glViewport(0, 0, nw, nh);
        gfx_tamanho_alvo(nw, nh);
    }
    return 1;
}

__attribute__((visibility("default")))
int reborn_fixture_main(int argc, char **argv) {
    running = 1;
    if (argc != 3 && argc != 4) { LOG("Expected resource and sandbox paths; argc=%d", argc); return 1; }
    live_home = argc == 4;
    dpad_mode = !live_home || !strcmp(argv[3],"live-dpad");
    if(live_home) setenv("REBORN_LIVE_HOME","1",1); else unsetenv("REBORN_LIVE_HOME");
    const char *resources = argv[1], *data = argv[2];
    char art[512], cache[512];
    if (snprintf(art, sizeof art, "%s/art", resources) >= (int)sizeof art ||
        snprintf(cache, sizeof cache, "%s/cache", data) >= (int)sizeof cache) return 1;
    snprintf(diagnostic_path, sizeof diagnostic_path, "%s/last-stage.txt", data);
    frame_number = 0;
    render_generation = render_sequence = 0;
    rb_action_clear();
    checkpoint("native-entry");
    setenv("NUVIO_DADOS", data, 1);
    setenv("NUVIO_CACHE", cache, 1);
    setenv("NUVIO_CACHE_ROOT", cache, 1);
    mkdir(cache, 0700);
    dados_iniciar(art);
    if (strcmp(dados_dir(), data) != 0) { LOG("Unexpected data directory"); return 1; }
    ajustes_dir(data);
    checkpoint("settings-loaded");
    ajustes_trailer_hero_vetar("offline native fixture");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) { LOG("SDL init: %s", SDL_GetError()); return 1; }
    IMG_Init(IMG_INIT_JPG | IMG_INIT_PNG);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_Window *window = SDL_CreateWindow("Reborn Native Fixture", SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED, 1920, 1080, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    SDL_GLContext gl = window ? SDL_GL_CreateContext(window) : NULL;
    int graphics = 0, text = 0, textures = 0, result = 1, w = 0, h = 0;
    if (!gl || !resize(window, &w, &h)) { LOG("GL startup: %s", SDL_GetError()); goto done; }
    SDL_GL_SetSwapInterval(1);
    if (!(graphics = gfx_iniciar())) { LOG("gfx init failed"); goto done; }
    if (!(text = txt_iniciar(resources, (float)w / NV_TELA_W))) { LOG("text init failed"); goto done; }
    tex_escala((float)w / NV_TELA_W);
    checkpoint("texture-init");
    if (!(textures = tex_iniciar(192))) { LOG("texture init failed"); goto done; }
    gfx_borrao_iniciar(480, 270);
    checkpoint("native-home-init");
    artehero_definir_falhou(tex_falhou);
    tex_cache_dir(cache);
    gfx_icones_dir(art);
    gfx_escala_txt_definir(ajustes_escala_texto());
    ponteiro_iniciar();
    menu_iniciar();
    if (!reborn_legacy_home_api.initialize(art)) { LOG("Home init failed"); goto done; }
    /* The original Home requires an enabled addon even for a local fixture.
     * This placeholder is loopback-only and the APK has no INTERNET permission. */
    AddonRemoto addon = { .nome = "Offline fixture", .url = "http://127.0.0.1:1/manifest.json", .ativo = 1 };
    addons_definir_lista(&addon, 1);
    if(live_home) {
        ctx_abrir_sessao(); home_abrir_sessao();
        reborn_legacy_home_api.publish_catalog(NULL,0,NULL,0);
    } else seed_catalog(art);
    checkpoint("catalog-published");
    home_ir_topo();
    Uint32 previous = SDL_GetTicks();
    int first_frame = 1, paused = 0;
    LOG("Home initialized: drawable %dx%d, original layout %d", w, h, ajustes_home_layout());
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_APP_WILLENTERBACKGROUND) {
                paused = 1;
                ponteiro_cancelar_toque();
                rb_dpad_cancel(&dpad); dpad_finger_active = 0;
                continue;
            }
            if (event.type == SDL_APP_DIDENTERFOREGROUND) {
                paused = 0; previous = SDL_GetTicks(); continue;
            }
            if (!(dpad_mode && gesture_event(&event)) && !ponteiro_evento(&event, deliver)) deliver(&event);
        }
        if (!running) break;
        if (paused || !resize(window, &w, &h)) { SDL_Delay(25); continue; }
        Uint32 now = SDL_GetTicks();
        rb_dpad_tick(&dpad, now, NV_HOLD_MS, gesture_key, NULL);
        float dt = (now - previous) / 1000.0f;
        previous = now;
        if (dt > .05f) dt = .05f;
        ++frame_number;
        cat_quadro();
        if (!ctx_aberto() && !menu_aberto() && !dpad.held && !dpad.active) apply_pending_catalog();
        early_stage("artwork-upload");
        tex_bombear(3);
        early_stage("home-update");
        reborn_legacy_home_api.update(dt, now);
        ctx_atualizar(dt, now);
        menu_pilula_mostrar(home_topo_fracao());
        menu_atualizar(dt, now);
        corviva_quadro(dt, ajustes_cor_viva(), ajustes_cor_logo(), ajustes_animacoes_reduzidas());
        int open = reborn_legacy_home_api.consume_open(), resume = home_pediu_tocar();
        if (open || resume) {
            publish_title_action(resume ? RB_ACTION_RESUME : RB_ACTION_OPEN);
            HomeItem focused;
            LOG("Fixture action: open/resume, focus=%s", reborn_legacy_home_api.focused_item(&focused) ? focused.titulo : "unknown");
        }
        if (menu_escolheu()) {
            int dest=menu_destino();
            if(live_home && (dest==MENU_EXPLORAR || dest==MENU_BUSCAR || dest==MENU_BIBLIOTECA || dest==MENU_AGENDA || dest==MENU_PERFIL || dest==MENU_AJUSTES)) {
                RbHomeAction a={.generation=render_generation,.sequence=render_sequence,.kind=RB_ACTION_MENU,.season=dest};
                rb_action_offer(&a);
            }
            menu_definir_destino(MENU_INICIO);
        }
        if (home_quer_sair()) { checkpoint("home-requested-exit"); running = 0; break; }
        ponteiro_quadro(now);
        gfx_novo_quadro(); tex_novo_quadro();
        gfx_sem_recorte();
        gfx_ambiente_preparar();
        txt_novo_quadro();
        glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT);
        gfx_ambiente(1.0f);
        early_stage("home-draw");
        reborn_legacy_home_api.draw(now);
        early_stage("overlays-draw");
        menu_desenhar(now);
        home_holofote_desenhar(now);
        ctx_desenhar(now);
        ilha_relogio_visivel(1);
        ilha_posicionar(0);
        ilha_desenhar(now);
        ponteiro_desenhar();
        gfx_ambiente_descarregar();
        early_stage("swap");
        SDL_GL_SwapWindow(window);
        if (first_frame) { checkpoint("FIRST_NATIVE_HOME_FRAME"); first_frame = 0; }
        else if (frame_number == 60) checkpoint("60_FRAMES_RENDERED");
        SDL_Delay(1);
    }
    checkpoint("native-loop-exit");
    reborn_legacy_home_api.close();
    result = 0;
done:
    if (textures) tex_encerrar();
    if (text) txt_encerrar();
    if (graphics) { gfx_borrao_encerrar(); gfx_encerrar(); }
    if (gl) SDL_GL_DeleteContext(gl);
    if (window) SDL_DestroyWindow(window);
    IMG_Quit(); SDL_Quit();
    checkpoint(result == 0 ? "normal-exit" : "startup-failure");
    LOG("Fixture stopped: %d", result);
    return result;
}
