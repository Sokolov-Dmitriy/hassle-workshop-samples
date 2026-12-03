#include <atomic>
#include <cstring>
#include <mutex>
#include <string>

#include "rh_workshop_sdk.h"
#include "http_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::mutex g_mu;
bool g_visible = false;
bool g_pageRegistered = false;
std::string g_output = "Выберите тест выше для выполнения запроса.";
WsHandle g_evHidden = WS_INVALID_HANDLE;
WsHandle g_autoTimer = WS_INVALID_HANDLE;

void SetOutput(const WsHostV1* host, std::string text)
{
    if (!host) return;
    bool vis = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_output = std::move(text);
        vis = g_visible;
    }
    if (vis && g_pageRegistered && WS_HOST_HAS(host, ui_page_eval)) {
        const std::string js = sample_http::BuildOutputScript(g_output);
        host->ui_page_eval(host, sample_http::kPageId, js.c_str());
    }
}

void SetVisible(const WsHostV1* host, bool show)
{
    if (!host || !g_pageRegistered) return;
    std::string js;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = show;
        if (show) js = sample_http::BuildOutputScript(g_output);
    }
    if (show) {
        if (WS_HOST_HAS(host, ui_page_show)) host->ui_page_show(host, sample_http::kPageId);
        if (WS_HOST_HAS(host, ui_page_eval)) host->ui_page_eval(host, sample_http::kPageId, js.c_str());
    } else {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_http::kPageId);
    }
}

void OnHttpDone(const WsHttpResponse* resp, void* user_data)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !resp) return;
    const char* label = user_data ? static_cast<const char*>(user_data) : "HTTP";

    std::string msg = std::string(label) + ": error=" +
                      sample_http::HttpErrorName(resp->error) + " (" + std::to_string(resp->error) + ")";
    if (resp->error == WS_HTTP_OK) {
        const std::string_view bodySv(
            resp->body ? static_cast<const char*>(resp->body) : "",
            resp->body_len);
        msg += ", status=" + std::to_string(resp->status) +
               "\nРазбор (yyjson): " + sample_http::SummarizeHttpBinJson(bodySv);
        if (WS_HOST_HAS(host, notify_toast)) {
            const std::string toastText = std::string(label) + ": HTTP " + std::to_string(resp->status);
            host->notify_toast(host, "HTTP-пример", toastText.c_str(), WS_TOAST_SUCCESS);
        }
    } else {
        if (WS_HOST_HAS(host, notify_toast)) {
            const std::string toastText = std::string(label) + ": " + sample_http::HttpErrorName(resp->error);
            host->notify_toast(host, "HTTP-пример", toastText.c_str(), WS_TOAST_WARN);
        }
    }
    SetOutput(host, std::move(msg));
}

void StartGetRequest(const WsHostV1* host, void*)
{
    if (!host || !WS_HOST_HAS(host, http_request)) return;
    WsHttpRequest req{};
    req.struct_size = sizeof(req);
    req.timeout_ms = 8000;
    req.method = "GET";
    req.url = "https://httpbin.org/get?source=hassle-workshop";
    req.headers = "X-Workshop-Sample: 06\r\nAccept: application/json";
    const uint32_t rc = host->http_request(host, &req, OnHttpDone, const_cast<char*>("GET /get"));
    if (rc != WS_OK) {
        SetOutput(host, "GET /get не поставлен в очередь: код " + std::to_string(rc));
    }
}

void StartPostRequest(const WsHostV1* host, void*)
{
    if (!host || !WS_HOST_HAS(host, http_request)) return;
    static constexpr char kBody[] = "{\"plugin\":\"sample.http-client\",\"lang\":\"ru\"}";
    WsHttpRequest req{};
    req.struct_size = sizeof(req);
    req.timeout_ms = 8000;
    req.method = "POST";
    req.url = "https://httpbin.org/post";
    req.headers = "Content-Type: application/json\r\nAccept: application/json";
    req.body = kBody;
    req.body_len = sizeof(kBody) - 1;
    const uint32_t rc = host->http_request(host, &req, OnHttpDone, const_cast<char*>("POST /post"));
    if (rc != WS_OK) {
        SetOutput(host, "POST /post не поставлен в очередь: код " + std::to_string(rc));
    }
}

void StartTimeoutRequest(const WsHostV1* host, void*)
{
    if (!host || !WS_HOST_HAS(host, http_request)) return;
    WsHttpRequest req{};
    req.struct_size = sizeof(req);
    req.timeout_ms = 1000; // /delay/3 отвечает через 3 секунды -> WS_HTTP_ERR_TIMEOUT
    req.method = "GET";
    req.url = "https://httpbin.org/delay/3";
    const uint32_t rc = host->http_request(host, &req, OnHttpDone, const_cast<char*>("Таймаут /delay/3"));
    if (rc != WS_OK) {
        SetOutput(host, "Таймаут-запрос не поставлен в очередь: код " + std::to_string(rc));
    }
}

void StartDeniedDomainRequest(const WsHostV1* host, void*)
{
    if (!host || !WS_HOST_HAS(host, http_request)) return;
    WsHttpRequest req{};
    req.struct_size = sizeof(req);
    req.method = "GET";
    req.url = "https://example.com/";
    const uint32_t rc = host->http_request(host, &req, OnHttpDone, const_cast<char*>("Вне allowlist"));
    SetOutput(host, "Запрос на https://example.com/ (вне allowlist): ожидается WS_ERR_DENIED(3), получено код " +
                        std::to_string(rc));
}

void OnAutoTimer(void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (host) StartGetRequest(host, nullptr);
}

void OnPageEvent(const char* page_id, const char* event, const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !page_id || !event) return;
    if (std::strcmp(page_id, sample_http::kPageId) != 0) return;

    const std::string_view ev(event);
    if (ev == "close") {
        SetVisible(host, false);
        return;
    }
    if (ev == "req_get" && WS_HOST_HAS(host, task_post)) {
        SetOutput(host, "Отправка GET https://httpbin.org/get ...");
        host->task_post(host, [](void*) {
            if (const WsHostV1* h = g_host.load(std::memory_order_acquire)) StartGetRequest(h, nullptr);
        }, nullptr);
        return;
    }
    if (ev == "req_post" && WS_HOST_HAS(host, task_post)) {
        SetOutput(host, "Отправка POST https://httpbin.org/post ...");
        host->task_post(host, [](void*) {
            if (const WsHostV1* h = g_host.load(std::memory_order_acquire)) StartPostRequest(h, nullptr);
        }, nullptr);
        return;
    }
    if (ev == "req_timeout" && WS_HOST_HAS(host, task_post)) {
        SetOutput(host, "Отправка GET /delay/3 с таймаутом 1000 мс ...");
        host->task_post(host, [](void*) {
            if (const WsHostV1* h = g_host.load(std::memory_order_acquire)) StartTimeoutRequest(h, nullptr);
        }, nullptr);
        return;
    }
    if (ev == "req_denied" && WS_HOST_HAS(host, task_post)) {
        host->task_post(host, [](void*) {
            if (const WsHostV1* h = g_host.load(std::memory_order_acquire)) StartDeniedDomainRequest(h, nullptr);
        }, nullptr);
        return;
    }
    if (ev == "req_gamethread" && WS_HOST_HAS(host, http_request)) {
        // Намеренно вызываем http_request синхронно в колбэке игрового потока -> WS_ERR_STATE(4).
        WsHttpRequest req{};
        req.struct_size = sizeof(req);
        req.method = "GET";
        req.url = "https://httpbin.org/get";
        const uint32_t rc = host->http_request(host, &req, OnHttpDone, nullptr);
        SetOutput(host, "Вызов http_request из игрового потока: ожидается WS_ERR_STATE(4), получено код " +
                            std::to_string(rc));
    }
}

void OnPageHidden(uint32_t event, const char* payload, void*)
{
    if (event == WS_EV_PAGE_HIDDEN && payload && std::strcmp(payload, sample_http::kPageId) == 0) {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = false;
    }
}

void OnSettingsEvent(const char* control_id, double value, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;

    if (std::strcmp(control_id, sample_http::kCtrlOpen) == 0) {
        bool next = false;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            next = !g_visible;
        }
        SetVisible(host, next);
    } else if (std::strcmp(control_id, sample_http::kCtrlAutoTimer) == 0) {
        const bool enable = (value != 0.0);
        if (enable && g_autoTimer == WS_INVALID_HANDLE && WS_HOST_HAS(host, task_timer)) {
            host->task_timer(host, 10000, OnAutoTimer, nullptr, &g_autoTimer);
        } else if (!enable && g_autoTimer != WS_INVALID_HANDLE && WS_HOST_HAS(host, unsubscribe)) {
            host->unsubscribe(host, g_autoTimer);
            g_autoTimer = WS_INVALID_HANDLE;
        }
    }
}

void OnCmdOpen(const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;
    bool next = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        next = !g_visible;
    }
    SetVisible(host, next);
}

} // namespace

extern "C" __declspec(dllexport) uint32_t WorkshopPluginInit(const WsHostV1* host)
{
    if (!host || host->sdk_abi < WS_SDK_ABI || host->struct_size < sizeof(WsHostV1)) {
        return WS_ERR_UNSUPPORTED;
    }
    if (!WS_HOST_HAS(host, task_post) || !WS_HOST_HAS(host, http_request) ||
        !WS_HOST_HAS(host, ui_page_register) || !WS_HOST_HAS(host, ui_page_on_event)) {
        return WS_ERR_UNSUPPORTED;
    }

    g_host.store(host, std::memory_order_release);

    const std::string html = sample_http::PageHtml();
    const uint32_t rc = host->ui_page_register(host, sample_http::kPageId, html.c_str());
    if (rc != WS_OK) return rc;
    g_pageRegistered = true;

    host->ui_page_set_options(host, sample_http::kPageId,
                              WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE);
    host->ui_page_on_event(host, OnPageEvent, nullptr);

    if (WS_HOST_HAS(host, event_subscribe)) {
        host->event_subscribe(host, WS_EV_PAGE_HIDDEN, OnPageHidden, nullptr, &g_evHidden);
    }
    if (WS_HOST_HAS(host, settings_add_button)) {
        host->settings_add_button(host, sample_http::kCtrlOpen, "Открыть HTTP-клиент");
    }
    if (WS_HOST_HAS(host, settings_add_toggle)) {
        host->settings_add_toggle(host, sample_http::kCtrlAutoTimer, "Автопроверка GET каждые 10 с", 0);
    }
    if (WS_HOST_HAS(host, settings_on_event)) {
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }
    if (WS_HOST_HAS(host, command_register)) {
        host->command_register(host, "open", OnCmdOpen, nullptr);
    }
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.http-client: инициализирован");
    }
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    if (WS_HOST_HAS(host, unsubscribe)) {
        if (g_autoTimer != WS_INVALID_HANDLE) {
            host->unsubscribe(host, g_autoTimer);
            g_autoTimer = WS_INVALID_HANDLE;
        }
        if (g_evHidden != WS_INVALID_HANDLE) {
            host->unsubscribe(host, g_evHidden);
            g_evHidden = WS_INVALID_HANDLE;
        }
    }
    if (WS_HOST_HAS(host, settings_on_event)) {
        host->settings_on_event(host, nullptr, nullptr);
    }
    if (WS_HOST_HAS(host, ui_page_on_event)) {
        host->ui_page_on_event(host, nullptr, nullptr);
    }
    if (g_pageRegistered) {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_http::kPageId);
        if (WS_HOST_HAS(host, ui_page_unregister)) host->ui_page_unregister(host, sample_http::kPageId);
        g_pageRegistered = false;
    }
}
