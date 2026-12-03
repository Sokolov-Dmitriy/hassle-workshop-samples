# Пример 08: Связка модов одного автора (`sample.ipc-hub` + `sample.ipc-client`)

Демонстрирует архитектуру «ядро + расширение» для модов одного автора (одинаковый префикс `id` до первой точки — `sample.`):
- `hub/` (`sample.ipc-hub`) — базовый мод, публикующий события (`WS_IPC_NONE`, `WS_IPC_STICKY`, очистка sticky через `NULL`) и записывающий общий файл в `author_get_data_dir()`.
- `client/` (`sample.ipc-client`) — зависимый мод с `"requires": ["sample.ipc-hub"]` в `plugin.json`, читающий общий файл, получающий sticky-состояние при поздней подписке и отправляющий команды обратно хабу.

## Какие функции SDK показаны
- `author_get_data_dir` (общая папка `data/_author/sample/`)
- `author_publish`, `author_subscribe`, `unsubscribe`
- `author_is_loaded`
- `requires` в `plugin.json`
- `notify_toast`

## Проверка в игре
1. Убедитесь, что в `dev/` лежат оба плагина (`sample.ipc-hub` и `sample.ipc-client`).
2. Откройте окно хаба кнопкой во вкладке **МОДЫ** (или `/ws_sample_ipc_hub_open`) и окно клиента (`/ws_sample_ipc_client_open`).
3. Проверьте отправку обычного `ping`, `sticky` статуса, его очистку через `NULL`, запись/чтение `shared_state.json` и отправку команды от клиента хабу.
