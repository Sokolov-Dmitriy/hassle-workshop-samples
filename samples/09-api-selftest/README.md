# Пример 09: Автотест API в игре (`sample.selftest`)

Диагностический стенд для быстрой проверки контрактов и кодов возврата `WsHostV1` (`WS_OK`, `WS_ERR_ARGUMENT`, `WS_ERR_BUFFER`, `WS_ERR_NOT_FOUND`, `WS_ERR_STATE`, `WS_ERR_DENIED`) в живом окружении игры.

## Что проверяется
- Наличие всех 46 полей `WsHostV1` через `WS_HOST_HAS`
- Граничные ошибки и успешные пути `get_data_dir`, `author_get_data_dir`, `session_info`, `prefs_*`, `command_register_raw`, `hotkey_register`, `clipboard_read`/`clipboard_write` (включая отказ с воркера), `send_client_event`, `http_request` (запрет из игрового потока и вне `network_allowlist`), `task_post`, `task_timer`, `notify_toast`, `notify_ex`, `notify_dismiss`, `author_*`, `ui_page_*`

## Проверка в игре
1. Откройте окно командой `/sselftest` или кнопкой **Открыть окно автотеста SDK** во вкладке **МОДЫ**.
2. Нажмите **Запустить все проверки** (полный прогон, включая синхронные тесты буфера обмена внутри `ws_page_cb`).
3. Команда `/ws_sample_selftest_run` запускает проверки без буфера обмена сразу из чата.
