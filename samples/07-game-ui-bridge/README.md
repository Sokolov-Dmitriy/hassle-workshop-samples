# Пример 07: Мост с UI игры (`sample.game-bridge`)

Показывает взаимодействие с клиентским интерфейсом Coherent Gameface игры: наблюдение за вызовами скриптов, безопасный `ui_execute` внутри `ws_ui_cb`, проверку состояния окон и отправку разрешённого клиентского события.

## Какие функции SDK показаны
- `ui_subscribe`, `ui_execute`
- `send_client_event` (требует объявления события в массиве `"client_events"` манифеста `plugin.json`; для незаявленного события возвращается `WS_ERR_DENIED`)
- `window_is_open`
- `event_subscribe` (`WS_EV_WINDOW_OPEN`, `WS_EV_WINDOW_CLOSE`, `WS_EV_PAGE_HIDDEN`)

## Проверка в игре
1. Откройте окно кнопкой **Открыть окно моста UI** во вкладке **МОДЫ** или командой `/ws_sample_game_bridge_open`.
2. Нажмите **Обновить статус окон**, **Запланировать ui_execute**, **Отправить OnPlayerClientSideKey** и **Проверить запрет события**.
