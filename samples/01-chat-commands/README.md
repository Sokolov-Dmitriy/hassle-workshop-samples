# Пример 01: Чат и команды (`sample.chat-commands`)

Минимальный пример подключения к `WsHostV1`: жизненный цикл плагина, подписка на чат, локальные сообщения, регистрация своих команд и отправка серверной команды по действию игрока.

## Какие функции SDK показаны
- `WorkshopPluginInit`, `WorkshopPluginShutdown`, `WS_HOST_HAS`
- `log` (`WS_LOG_INFO`, `WS_LOG_WARN`, `WS_LOG_ERROR`)
- `session_info` (`WsSessionInfo`)
- `chat_subscribe`, `chat_post`, `unsubscribe`
- `command_register` (безопасные команды с префиксом `/ws_sample_chat_commands_*`)
- `command_register_raw` (`/shelp` и демонстрация отказа `WS_ERR_DENIED` на зарезервированной команде `/help`)
- `send_command` (отправка `/time` в общую очередь хоста)
- `settings_add_toggle`, `settings_set`, `settings_on_event`

## Проверка в игре
1. Введите `/shelp` — в чат выведется список команд примера.
2. Введите `/ws_sample_chat_commands_info` — покажет ник, сервер, число строк чата и код проверки `/help` (`3` = `WS_ERR_DENIED`).
3. Введите `/ws_sample_chat_commands_listen off` или переключите тумблер «Слушать чат и подсвечивать совпадения» во вкладке **МОДЫ**.
4. Введите `/ws_sample_chat_commands_time` — плагин отправит серверную команду `/time`.
