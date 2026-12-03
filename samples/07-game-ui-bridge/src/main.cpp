#include <atomic>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>

#include "rh_workshop_sdk.h"
#include "bridge_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::atomic<uint64_t> g_scriptCount{0};
std::atomic<uint64_t> g_uiExecCount{0};
std::atomic<bool> g_pendingUiExec{false};

std::mutex g_mu;
bool g_visible = false;
bool g_pageRegistered = false;
std::string g_lastStatus = "Нажмите кнопку для проверки моста UI.";
std::deque<std::string> g_logLines;

WsHandle g_uiHandle = WS_INVALID_HANDLE;
WsHandle g_evWinOpen = WS_INVALID_HANDLE;
WsHandle g_evWinClose = WS_INVALID_HANDLE;
WsHandle g_evHidden = WS_INVALID_HANDLE;

void PushLogLineLocked(const std::string& line)
{
    g_logLines.push_back(line);
    while (g_logLines.size() > 6) g_logLines.pop_front();
}

void RenderIfVisible(const WsHostV1* host)
{
    if (!host || !g_pageRegistered || !WS_HOST_HAS(host, ui_page_eval)) return;
    std::string js;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (!g_visible) return;
        js = sample_bridge::BuildRenderScript(
            g_scriptCount.load(std::memory_order_relaxed),
            g_uiExecCount.load(std::memory_order_relaxed),
            g_lastStatus,
            g_logLines);
    }
    host->ui_page_eval(host, sample_bridge::kPageId, js.c_str());
}

void SetVisible(const WsHostV1* host, bool show)
{
    if (!host || !g_pageRegistered) return;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = show;
    }
    if (show) {
        if (WS_HOST_HAS(host, ui_page_show)) host->ui_page_show(host, sample_bridge::kPageId);
        RenderIfVisible(host);
    } else {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_bridge::kPageId);
    }
}

void OnUiScript(void* view, const char* script, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !script) return;

    g_scriptCount.fetch_add(1, std::memory_order_relaxed);
    const std::string iface = sample_bridge::ExtractOpenInterfaceName(script);
    if (!iface.empty()) {
        std::lock_guard<std::mutex> lk(g_mu);
        PushLogLineLocked("openInterface('" + iface + "')");
    }

    // ui_execute можно вызывать ТОЛЬКО синхронно внутри колбэка игрового потока (здесь).
    if (g_pendingUiExec.exchange(false, std::memory_order_acq_rel) && WS_HOST_HAS(host, ui_execute)) {
        host->ui_execute(
            host,
            view,
            "try{window.__wsSampleBridgePing=(typeof window.getInterfaceStatus==='function');}catch(e){}");
        const uint64_t n = g_uiExecCount.fetch_add(1, std::memory_order_relaxed) + 1;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_lastStatus = "ui_execute выполнен внутри ws_ui_cb (всего раз: " + std::to_string(n) + ").";
        }
        RenderIfVisible(host);
    }
}

void OnWindowEvent(uint32_t event, const char* payload, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;
    if (event == WS_EV_PAGE_HIDDEN) {
        if (payload && std::strcmp(payload, sample_bridge::kPageId) == 0) {
            std::lock_guard<std::mutex> lk(g_mu);
            g_visible = false;
        }
        return;
    }
    const char* name = (payload && *payload) ? payload : "?";
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (event == WS_EV_WINDOW_OPEN) PushLogLineLocked(std::string("Открыто окно: ") + name);
        else if (event == WS_EV_WINDOW_CLOSE) PushLogLineLocked(std::string("Закрыто окно: ") + name);
    }
    RenderIfVisible(host);
}

void UpdateWindowCheckStatus(const WsHostV1* host)
{
    const bool mm = WS_HOST_HAS(host, window_is_open) ? (host->window_is_open(host, "MainMenu") != 0) : false;
    const bool inv = WS_HOST_HAS(host, window_is_open) ? (host->window_is_open(host, "InventoryNew") != 0) : false;
    const bool phone = WS_HOST_HAS(host, window_is_open) ? (host->window_is_open(host, "Phone") != 0) : false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_lastStatus = std::string("window_is_open -> MainMenu: ") + (mm ? "да" : "нет") +
                       ", InventoryNew: " + (inv ? "да" : "нет") +
                       ", Phone: " + (phone ? "да" : "нет");
    }
    RenderIfVisible(host);
}

void OnPageEvent(const char* page_id, const char* event, const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !page_id || !event) return;
    if (std::strcmp(page_id, sample_bridge::kPageId) != 0) return;

    const std::string_view ev(event);
    if (ev == "close") {
        SetVisible(host, false);
        return;
    }
    if (ev == "refresh") {
        UpdateWindowCheckStatus(host);
        return;
    }
    if (ev == "ui_exec") {
        g_pendingUiExec.store(true, std::memory_order_release);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_lastStatus = "Запланировано выполнение ui_execute на следующем вызове скрипта игры.";
        }
        RenderIfVisible(host);
        return;
    }
    if (ev == "ev_allowed" && WS_HOST_HAS(host, send_client_event)) {
        const uint32_t rc = host->send_client_event(host, "OnPlayerClientSideKey", "[18]");
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_lastStatus = "send_client_event('OnPlayerClientSideKey', '[18]') -> код " + std::to_string(rc);
        }
        RenderIfVisible(host);
        return;
    }
    if (ev == "ev_denied" && WS_HOST_HAS(host, send_client_event)) {
        const uint32_t rc = host->send_client_event(host, "UndeclaredTestEvent", "[]");
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_lastStatus = "send_client_event('UndeclaredTestEvent') -> ожидается WS_ERR_DENIED(3), получено код " +
                           std::to_string(rc);
        }
        RenderIfVisible(host);
    }
}

void OnSettingsEvent(const char* control_id, double, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;
    if (std::strcmp(control_id, sample_bridge::kCtrlOpen) == 0) {
        bool next = false;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            next = !g_visible;
        }
        SetVisible(host, next);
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
    if (!WS_HOST_HAS(host, ui_subscribe) || !WS_HOST_HAS(host, ui_execute) ||
        !WS_HOST_HAS(host, send_client_event) || !WS_HOST_HAS(host, ui_page_register)) {
        return WS_ERR_UNSUPPORTED;
    }

    g_host.store(host, std::memory_order_release);

    const std::string html = sample_bridge::PageHtml();
    const uint32_t rc = host->ui_page_register(host, sample_bridge::kPageId, html.c_str());
    if (rc != WS_OK) return rc;
    g_pageRegistered = true;

    host->ui_page_set_options(host, sample_bridge::kPageId,
                              WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE);
    host->ui_page_on_event(host, OnPageEvent, nullptr);

    host->ui_subscribe(host, OnUiScript, nullptr, &g_uiHandle);
    if (WS_HOST_HAS(host, event_subscribe)) {
        host->event_subscribe(host, WS_EV_WINDOW_OPEN, OnWindowEvent, nullptr, &g_evWinOpen);
        host->event_subscribe(host, WS_EV_WINDOW_CLOSE, OnWindowEvent, nullptr, &g_evWinClose);
        host->event_subscribe(host, WS_EV_PAGE_HIDDEN, OnWindowEvent, nullptr, &g_evHidden);
    }
    if (WS_HOST_HAS(host, settings_add_button) && WS_HOST_HAS(host, settings_on_event)) {
        host->settings_add_button(host, sample_bridge::kCtrlOpen, "Открыть окно моста UI");
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }
    if (WS_HOST_HAS(host, command_register)) {
        host->command_register(host, "open", OnCmdOpen, nullptr);
    }
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.game-bridge: инициализирован");
    }
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    if (WS_HOST_HAS(host, unsubscribe)) {
        WsHandle* hs[] = {&g_uiHandle, &g_evWinOpen, &g_evWinClose, &g_evHidden};
        for (WsHandle* h : hs) {
            if (*h != WS_INVALID_HANDLE) {
                host->unsubscribe(host, *h);
                *h = WS_INVALID_HANDLE;
            }
        }
    }
    if (WS_HOST_HAS(host, settings_on_event)) {
        host->settings_on_event(host, nullptr, nullptr);
    }
    if (WS_HOST_HAS(host, ui_page_on_event)) {
        host->ui_page_on_event(host, nullptr, nullptr);
    }
    if (g_pageRegistered) {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_bridge::kPageId);
        if (WS_HOST_HAS(host, ui_page_unregister)) host->ui_page_unregister(host, sample_bridge::kPageId);
        g_pageRegistered = false;
    }
}
