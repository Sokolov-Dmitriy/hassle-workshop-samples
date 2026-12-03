# Пример 03: Блокнот, хоткей и буфер обмена (`sample.notes`)

Интерактивное окно на Coherent Gameface с поддержкой ввода, закрытия по `Esc`, глобальной горячей клавишей, работой с буфером обмена и сохранением списка в JSON через библиотеку `nlohmann_json` из `deps/deps.json`.

## Какие функции SDK показаны
- `ui_page_register`, `ui_page_unregister`, `ui_page_show`, `ui_page_hide`, `ui_page_eval`, `ui_page_on_event`
- `ui_page_set_options` (`WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE`)
- `event_subscribe` (`WS_EV_PAGE_HIDDEN`)
- `hotkey_register` (`Alt+N`, `WS_MOD_ALT`) + отписка через `unsubscribe`
- `clipboard_read`, `clipboard_write` (разрешены только синхронно в `ws_page_cb`; в окне есть кнопка проверки отказа `WS_ERR_DENIED` вне UI-колбэка)
- `get_data_dir` (сохранение `notes.json`)

## Проверка в игре
1. Нажмите **Alt+N**, введите `/ws_sample_notes_open` или нажмите кнопку во вкладке **МОДЫ**.
2. Введите текст, выберите категорию и нажмите **Добавить**.
3. Нажмите **Вставить из буфера** или **Копировать** на любой заметке.
4. Закройте окно клавишей **Esc** — придёт `WS_EV_PAGE_HIDDEN`, и следующее нажатие `Alt+N` снова откроет окно с первой попытки.
