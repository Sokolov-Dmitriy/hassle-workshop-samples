# Пример 02: HUD, настройки и хранение (`sample.hud-prefs`)

Показывает создание неинтерактивного HUD-виджета (`WS_PAGE_OPT_NONE`), все три типа настроек вкладки «МОДЫ», `SharedPreferences`, файловое хранилище в `get_data_dir()` и события жизненного цикла.

## Какие функции SDK показаны
- `ui_page_register`, `ui_page_unregister`, `ui_page_show`, `ui_page_hide`, `ui_page_eval`, `ui_page_set_options`
- `settings_add_toggle`, `settings_add_slider`, `settings_add_button`, `settings_set`, `settings_on_event`
- `prefs_get_str`, `prefs_set_str` (включая удаление передачей `NULL`), `prefs_get_num`, `prefs_set_num`, `prefs_remove`
- `get_data_dir` (двухфазное чтение с проверкой `WS_ERR_BUFFER`, запись в `session_log.txt`)
- `event_subscribe` (`WS_EV_UI_READY`, `WS_EV_SESSION_START`, `WS_EV_SESSION_END`, `WS_EV_WINDOW_OPEN`, `WS_EV_WINDOW_CLOSE`)
- `game_is_focused`, `window_is_open`

## Проверка в игре
1. В левом верхнем углу экрана появится плашка «Статус сессии».
2. Откройте вкладку **МОДЫ** (клавиша `Insert`) — проверьте тумблер, слайдер размера шрифта, кнопку записи в файл и кнопку «Сбросить настройки» (`settings_set`).
3. Команда `/ws_sample_hud_prefs_label Мой текст` изменит заголовок и сохранит его в `prefs.json`; `/ws_sample_hud_prefs_clearlabel` удалит ключ через `NULL`.
