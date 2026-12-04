# Примеры модов для Hassle Workshop (`hassle-workshop-samples`)

Официальный набор рабочих примеров плагинов для **Hassle Workshop** (SDK ABI v1, [rh_workshop_sdk.h](v1/rh_workshop_sdk.h)).  
Репозиторий решает две задачи:
1. Служит понятной документацией и готовой базой для сторонних разработчиков (каждая папка в `samples/` — самостоятельный проект со своим `plugin.json`, `CMakeLists.txt`, исходниками, тестами на `doctest` и русскоязычным интерфейсом).
2. Позволяет проверять работу всех **46 функций `WsHostV1`**, всех **6 событий `WS_EV_*`** и ограничений песочницы прямо в игре.

---

## Состав примеров (10 плагинов)

| Папка | ID плагина | Название | Что показывает |
|---|---|---|---|
| [samples/01-chat-commands](samples/01-chat-commands) | `sample.chat-commands` | Пример 01: Чат и команды | Подписка на чат, локальный вывод, префиксированные и raw-команды, `send_command`, `session_info`, `log` |
| [samples/02-hud-settings-prefs](samples/02-hud-settings-prefs) | `sample.hud-prefs` | Пример 02: HUD, настройки и хранение | Неинтерактивный HUD, все контролы «МОДЫ» + `settings_set`, `prefs_*`, `get_data_dir`, события жизненного цикла |
| [samples/03-interactive-notes](samples/03-interactive-notes) | `sample.notes` | Пример 03: Блокнот, хоткей и буфер | Интерактивное окно (`Esc`, ввод, переключатели тегов), хоткей `Alt+N`, `clipboard_read`/`write`, `nlohmann_json` |
| [samples/04-notifications-lab](samples/04-notifications-lab) | `sample.notifications` | Пример 04: Уведомления и прогресс | `notify_toast`, `notify_ex` (`COMPACT`, `LARGE`, `tag`, `badge`, `facts`, `progress`), `notify_dismiss` |
| [samples/05-position-compass](samples/05-position-compass) | `sample.compass` | Пример 05: Навигатор и координаты | `position_subscribe`, переподписка с новыми порогами, расчёт расстояния и курса, библиотека `fmt` |
| [samples/06-http-tasks](samples/06-http-tasks) | `sample.http-client` | Пример 06: Фоновые задачи и HTTP | `task_post`, `task_timer`, `http_request` (GET/POST/таймаут/allowlist/запрет в потоке игры), `yyjson` |
| [samples/07-game-ui-bridge](samples/07-game-ui-bridge) | `sample.game-bridge` | Пример 07: Мост с UI игры | `ui_subscribe`, `ui_execute`, `window_is_open`, `send_client_event` и политика `client_events` |
| [samples/08-author-ipc/hub](samples/08-author-ipc/hub) | `sample.ipc-hub` | Пример 08а: IPC-хаб автора | `author_get_data_dir`, `author_publish` (`NONE`/`STICKY`/`NULL`), `author_subscribe`, `author_is_loaded` |
| [samples/08-author-ipc/client](samples/08-author-ipc/client) | `sample.ipc-client` | Пример 08б: IPC-клиент автора | Зависимость `"requires": ["sample.ipc-hub"]`, приём `sticky` при поздней подписке, чтение общего файла |
| [samples/09-api-selftest](samples/09-api-selftest) | `sample.selftest` | Пример 09: Автотест API в игре | Диагностический прогон контрактов и кодов возврата (`WS_OK`, `WS_ERR_*`) в запущенной игре (`/sselftest`) |

---

## Матрица покрытия SDK v1

### Все 46 функций таблицы `WsHostV1`

| Подсистема | Функции `WsHostV1` | Где реализовано |
|---|---|---|
| База и журнал | `log`, `get_data_dir`, `unsubscribe` | `01`, `02`, `03`, `09` |
| Чат и команды | `chat_subscribe`, `chat_post`, `command_register`, `command_register_raw`, `send_command` | `01`, `09` |
| UI игры и события | `ui_subscribe`, `ui_execute`, `send_client_event` | `07`, `09` |
| Сессия и окна | `session_info`, `event_subscribe`, `game_is_focused`, `window_is_open` | `01`, `02`, `03`, `07`, `09` |
| Воркеры и сеть | `task_post`, `task_timer`, `http_request` | `04`, `06`, `09` |
| Настройки («МОДЫ») | `settings_add_button`, `settings_add_toggle`, `settings_add_slider`, `settings_set`, `settings_on_event` | `01`, `02`, `05` |
| Позиция игрока | `position_subscribe` | `05` |
| Страницы Gameface | `ui_page_register`, `ui_page_unregister`, `ui_page_show`, `ui_page_hide`, `ui_page_eval`, `ui_page_on_event`, `ui_page_set_options` | `02`, `03`, `04`, `05`, `06`, `07`, `08`, `09` |
| Горячие клавиши и буфер | `hotkey_register`, `clipboard_read`, `clipboard_write` | `03`, `09` |
| Хранилище `prefs` | `prefs_get_str`, `prefs_set_str`, `prefs_get_num`, `prefs_set_num`, `prefs_remove` | `02`, `05`, `09` |
| Межплагиновый IPC | `author_get_data_dir`, `author_publish`, `author_subscribe`, `author_is_loaded` | `08`, `09` |
| Уведомления | `notify_toast`, `notify_ex`, `notify_dismiss` | `04`, `06`, `08b`, `09` |

### События `WS_EV_*` и политики `plugin.json`
- `WS_EV_UI_READY`, `WS_EV_SESSION_START`, `WS_EV_SESSION_END`, `WS_EV_WINDOW_OPEN`, `WS_EV_WINDOW_CLOSE` → `02`, `05`, `07`
- `WS_EV_PAGE_HIDDEN` → `03`, `04`, `06`, `07`, `08`, `09`
- Политики `plugin.json`: `network_allowlist` (`06`, `09`), `client_events` (`07`), `requires` (`08b`), `notifications: true` (`06`, `08b`), `notifications: {"enabled": true, "progress": true}` (`04`, `09`)
- Зависимости из `deps/deps.json`: `nlohmann_json` (`03`, `08`), `fmt` (`05`), `yyjson` (`06`), `doctest` (все тесты)

---

## Сборка, тесты и запуск в игре (Windows x64)

Откройте **Developer PowerShell for VS** (или терминал с окружением `vcvars64.bat`) в корне репозитория:

```powershell
# 1. Конфигурация (зависимости из deps/deps.json скачиваются и проверяются по SHA-256 автоматически)
cmake --preset x64-release

# 2. Сборка всех 10 DLL и юнит-тестов
cmake --build --preset release

# 3. Прогон всех юнит-тестов (doctest)
ctest --preset release-tests --output-on-failure

# 4. Установка всех .dll и .json в %USERPROFILE%\Documents\Hassle Online\Workshop\dev\
cmake --build --preset deploy-dev
```

После копирования при первом добавлении нового мода введите в чате игры `/ws load <id>` (или перезапустите игру; при добавлении `sample.ipc-client` сначала загрузите `sample.ipc-hub`). Для обновления уже загруженных dev-модов используйте `/ws reload` или `/ws reload <id>`.

---

## Правила для разработчиков модов
1. **UI на Coherent Gameface и фокус**:
   - Не используйте тег `<button>` с кириллицей — используйте `<div data-ws-action="...">Текст</div>`.
   - Не используйте CSS `gap` — задавайте отступы через `margin-right` / `margin-bottom`.
   - Явно задавайте `font-family: 'Hassle Open Sans', sans-serif` на `<input>` и `<textarea>` (в Gameface шрифт в поля ввода не наследуется от родителя, без него кириллица отображается квадратиками).
   - Используйте переключатели на `<div>` вместо `<select>` (в Gameface нативный `<select>` выводится раскрытым блоком).
   - Для неинтерактивных оверлеев поверх HUD выставляйте `WS_PAGE_OPT_NONE` (клики и ввод проходят в игру), для диалоговых окон с кнопками и вводом — `WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE` (хост удерживает курсор, клавиатуру и закрывает окно по `Esc`).
   - `<script>` и `<link>` в HTML страницы `ui_page_register` вырезаются хостом; динамически обновляйте DOM через `ui_page_eval` (внутри доступна переменная `root`).
2. **Потоки, сеть и контракты хоста**:
   - Колбэки игрового потока (`chat`, `ui`, `event`, `settings`, `position`, `page`, `command`, `hotkey`) должны быть быстрыми — без сети, дискового ввода-вывода и блокировок.
   - `task_timer` принимает минимальный интервал `1000 мс` (меньше — `WS_ERR_ARGUMENT`).
   - `http_request` разрешён только из `task_post` / `task_timer` и только на домены из `network_allowlist`.
   - `clipboard_read` / `clipboard_write` разрешены только синхронно внутри `ws_page_cb`.
   - `prefs_remove` идемпотентна (всегда возвращает `WS_OK`, если ключ валидный); `prefs_get_str` обнуляет `*out_len = 0` в начале вызова.
   - В `window_is_open` и `WS_EV_WINDOW_OPEN`/`CLOSE` приходят реальные имена `openInterface(...)` в Hassle Online (`InventoryNew`, `MainMenu`, `Phone`, `Stall`, `Diagnostics`, `TradeItems`, `Interactions`; `Hud` и чат не входят).
3. **Проверка перед публикацией в каталог**:
   - Каждый пример совместим со статическим сканером `scan_sources.py` конвейера Hassle Workshop.
   - При публикации своего мода используйте шаблон [hassle-workshop-sdk](https://github.com/Sokolov-Dmitriy/hassle-workshop-sdk) или скопируйте нужный пример из `samples/`, заменив `id` (`<author>.<slug>`) и скопировав актуальные `v1/` и `deps/` (для автономной сборки).
