#include "legacy_home_api.h"
/* Actual native functions, not Kotlin/Compose approximations. */
const RebornLegacyHomeApi reborn_legacy_home_api = {
    .initialize = home_iniciar,
    .event = home_evento,
    .update = home_atualizar,
    .draw = home_desenhar,
    .close = home_encerrar,
    .publish_catalog = cat_definir_tudo,
    .focused_item = home_item_focado,
    .consume_open = home_pediu_abrir,
    .consume_menu = home_pediu_menu,
    .consume_clock = home_pediu_relogio
};
