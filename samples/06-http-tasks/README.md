# Пример 06: Фоновые задачи и HTTP (`sample.http-client`)

Показывает правильную работу с сетью и фоновыми воркерами в Hassle Workshop: `http_request` разрешён только из `task_post` / `task_timer` и только на домены из `network_allowlist` в `plugin.json`.

## Какие функции SDK показаны
- `task_post`, `task_timer`, `unsubscribe`
- `http_request` (`WsHttpRequest`, `WsHttpResponse`):
  - `GET https://httpbin.org/get` с заголовками и разбором JSON через `yyjson`
  - `POST https://httpbin.org/post` с JSON-телом
  - таймаут `timeout_ms = 1000` на `/delay/3` → `WS_HTTP_ERR_TIMEOUT`
  - домен вне `network_allowlist` (`https://example.com/`) → `WS_ERR_DENIED`
  - вызов из игрового потока → `WS_ERR_STATE`
- `notify_toast`

## Проверка в игре
1. Откройте окно кнопкой **Открыть HTTP-клиент** во вкладке **МОДЫ** или командой `/ws_sample_http_client_open`.
2. Последовательно проверьте кнопки сценариев в окне и тумблер **Автопроверка GET каждые 10 с**.
