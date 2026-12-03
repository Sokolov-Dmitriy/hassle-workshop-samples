#include <atomic>
#include <cstring>
#include <mutex>
#include <string>

#include "rh_workshop_sdk.h"
#include "notif_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::mutex g_mu;
bool g_visible = false;
bool g_pageRegistered = false;
uint32_t g_compactCount = 0;
int g_progressPct = -1;
WsHandle g_progressTimer = WS_INVALID_HANDLE;
WsHandle g_evHidden = WS_INVALID_HANDLE;

void SetStatus(const WsHostV1* host, std::string_view msg)
{
    if (!host || !g_pageRegistered || !WS_HOST_HAS(host, ui_page_eval)) return;
    bool vis = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        vis = g_visible;
    }
    if (!vis) return;
    const std::string js = sample_notif::BuildStatusScript(msg);
    host->ui_page_eval(host, sample_notif::kPageId, js.c_str());
}

void StopProgressTimer(const WsHostV1* host)
{
    WsHandle h = WS_INVALID_HANDLE;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        h = g_progressTimer;
        g_progressTimer = WS_INVALID_HANDLE;
        g_progressPct = -1;
    }
    if (h != WS_INVALID_HANDLE && host && WS_HOST_HAS(host, unsubscribe)) {
        host->unsubscribe(host, h);
    }
}

void SendProgressTick(const WsHostV1* host, int pct)
{
    if (!host || !WS_HOST_HAS(host, notify_ex)) return;
    const std::string text = sample_notif::ProgressText(pct);
    WsNotification n{};
    n.struct_size = sizeof(n);
    n.kind = (pct >= 100) ? WS_TOAST_SUCCESS : WS_TOAST_INFO;
    n.style = WS_NOTIFY_LARGE;
    n.duration_ms = WS_NOTIFY_DURATION_DEFAULT;
    n.progress = pct;
    n.tag = sample_notif::kTagProgress;
    n.title = "Синхронизация данных";
    n.text = text.c_str();
    n.badge = "RH";
    host->notify_ex(host, &n);
}

void OnProgressTimer(void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;

    int nextPct = 0;
    bool done = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_progressPct < 0) return;
        g_progressPct += 20;
        if (g_progressPct >= 100) {
            g_progressPct = 100;
            done = true;
        }
        nextPct = g_progressPct;
    }

    SendProgressTick(host, nextPct);
    if (done) {
        StopProgressTimer(host);
        SetStatus(host, "Прогресс-операция завершена на 100%.");
    } else {
        SetStatus(host, "Прогресс обновлён: " + std::to_string(nextPct) + "%.");
    }
}

void SetVisible(const WsHostV1* host, bool show)
{
    if (!host || !g_pageRegistered) return;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = show;
    }
    if (show) {
        if (WS_HOST_HAS(host, ui_page_show)) host->ui_page_show(host, sample_notif::kPageId);
    } else {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_notif::kPageId);
    }
}

void OnPageEvent(const char* page_id, const char* event, const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !page_id || !event) return;
    if (std::strcmp(page_id, sample_notif::kPageId) != 0) return;

    const std::string_view ev(event);
    if (ev == "close") {
        SetVisible(host, false);
        return;
    }

    if (ev == "toast_info" && WS_HOST_HAS(host, notify_toast)) {
        const uint32_t rc = host->notify_toast(host, "Информация", "Обычный информационный тост.", WS_TOAST_INFO);
        SetStatus(host, "notify_toast(INFO) -> код " + std::to_string(rc));
        return;
    }
    if (ev == "toast_ok" && WS_HOST_HAS(host, notify_toast)) {
        const uint32_t rc = host->notify_toast(host, "Успех", "Операция выполнена корректно.", WS_TOAST_SUCCESS);
        SetStatus(host, "notify_toast(SUCCESS) -> код " + std::to_string(rc));
        return;
    }
    if (ev == "toast_warn" && WS_HOST_HAS(host, notify_toast)) {
        const uint32_t rc = host->notify_toast(host, "Внимание", "Предупреждение от примера 04.", WS_TOAST_WARN);
        SetStatus(host, "notify_toast(WARN) -> код " + std::to_string(rc));
        return;
    }
    if (ev == "toast_err" && WS_HOST_HAS(host, notify_toast)) {
        const uint32_t rc = host->notify_toast(host, "Ошибка", "Демонстрационное уведомление об ошибке.", WS_TOAST_ERROR);
        SetStatus(host, "notify_toast(ERROR) -> код " + std::to_string(rc));
        return;
    }

    if (ev == "ex_compact" && WS_HOST_HAS(host, notify_ex)) {
        uint32_t cnt = 0;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            cnt = ++g_compactCount;
        }
        const std::string text = sample_notif::CompactText(cnt);
        WsNotification n{};
        n.struct_size = sizeof(n);
        n.kind = WS_TOAST_INFO;
        n.style = WS_NOTIFY_COMPACT;
        n.duration_ms = 4000;
        n.progress = WS_NOTIFY_PROGRESS_NONE;
        n.tag = sample_notif::kTagCompact;
        n.title = "Компактная карточка";
        n.text = text.c_str();
        n.badge = "ТЕСТ";
        const uint32_t rc = host->notify_ex(host, &n);
        SetStatus(host, "notify_ex(COMPACT, tag) -> код " + std::to_string(rc));
        return;
    }

    if (ev == "ex_large" && WS_HOST_HAS(host, notify_ex)) {
        WsNotification n{};
        n.struct_size = sizeof(n);
        n.kind = WS_TOAST_SUCCESS;
        n.style = WS_NOTIFY_LARGE;
        n.duration_ms = 6000;
        n.progress = WS_NOTIFY_PROGRESS_NONE;
        n.tag = sample_notif::kTagLarge;
        n.title = "Расширенная карточка";
        n.text = "Демонстрация стиля LARGE с монограммой и тремя чипами фактов.";
        n.badge = "RH";
        n.facts = "Сервер: 20\nРежим: Тест\nСтатус: ОК";
        const uint32_t rc = host->notify_ex(host, &n);
        SetStatus(host, "notify_ex(LARGE, facts) -> код " + std::to_string(rc));
        return;
    }

    if (ev == "prog_start" && WS_HOST_HAS(host, task_timer) && WS_HOST_HAS(host, task_post)) {
        StopProgressTimer(host);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_progressPct = 0;
        }
        host->task_post(host, [](void*) {
            const WsHostV1* h = g_host.load(std::memory_order_acquire);
            if (h) SendProgressTick(h, 0);
        }, nullptr);

        WsHandle th = WS_INVALID_HANDLE;
        const uint32_t rc = host->task_timer(host, 1000, OnProgressTimer, nullptr, &th);
        if (rc == WS_OK) {
            {
                std::lock_guard<std::mutex> lk(g_mu);
                g_progressTimer = th;
            }
            SetStatus(host, "Прогресс-операция запущена (шаг 20% раз в 1 с).");
        } else {
            StopProgressTimer(host);
            SetStatus(host, "Ошибка запуска task_timer: код " + std::to_string(rc));
        }
        return;
    }

    if (ev == "prog_cancel") {
        StopProgressTimer(host);
        if (WS_HOST_HAS(host, notify_dismiss)) {
            const uint32_t rc = host->notify_dismiss(host, sample_notif::kTagProgress);
            SetStatus(host, "Прогресс прерван: notify_dismiss -> код " + std::to_string(rc));
        }
        return;
    }

    if (ev == "dismiss_all" && WS_HOST_HAS(host, notify_dismiss)) {
        StopProgressTimer(host);
        const uint32_t rc = host->notify_dismiss(host, nullptr);
        SetStatus(host, "notify_dismiss(NULL) снял все карточки мода -> код " + std::to_string(rc));
    }
}

void OnPageHidden(uint32_t event, const char* payload, void*)
{
    if (event != WS_EV_PAGE_HIDDEN || !payload) return;
    if (std::strcmp(payload, sample_notif::kPageId) == 0) {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = false;
    }
}

void OnSettingsEvent(const char* control_id, double, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;
    if (std::strcmp(control_id, sample_notif::kCtrlOpen) == 0) {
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
    if (!WS_HOST_HAS(host, ui_page_register) || !WS_HOST_HAS(host, ui_page_show) ||
        !WS_HOST_HAS(host, ui_page_hide) || !WS_HOST_HAS(host, ui_page_eval) ||
        !WS_HOST_HAS(host, ui_page_on_event) || !WS_HOST_HAS(host, ui_page_set_options)) {
        return WS_ERR_UNSUPPORTED;
    }

    g_host.store(host, std::memory_order_release);

    const std::string html = sample_notif::PageHtml();
    const uint32_t rc = host->ui_page_register(host, sample_notif::kPageId, html.c_str());
    if (rc != WS_OK) return rc;
    g_pageRegistered = true;

    host->ui_page_set_options(host, sample_notif::kPageId,
                              WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE);
    host->ui_page_on_event(host, OnPageEvent, nullptr);

    if (WS_HOST_HAS(host, event_subscribe)) {
        host->event_subscribe(host, WS_EV_PAGE_HIDDEN, OnPageHidden, nullptr, &g_evHidden);
    }
    if (WS_HOST_HAS(host, settings_add_button) && WS_HOST_HAS(host, settings_on_event)) {
        host->settings_add_button(host, sample_notif::kCtrlOpen, "Открыть витрину уведомлений");
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }
    if (WS_HOST_HAS(host, command_register)) {
        host->command_register(host, "open", OnCmdOpen, nullptr);
    }
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.notifications: инициализирован");
    }
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    StopProgressTimer(host);
    if (WS_HOST_HAS(host, notify_dismiss)) {
        host->notify_dismiss(host, nullptr);
    }
    if (g_evHidden != WS_INVALID_HANDLE && WS_HOST_HAS(host, unsubscribe)) {
        host->unsubscribe(host, g_evHidden);
        g_evHidden = WS_INVALID_HANDLE;
    }
    if (WS_HOST_HAS(host, settings_on_event)) {
        host->settings_on_event(host, nullptr, nullptr);
    }
    if (WS_HOST_HAS(host, ui_page_on_event)) {
        host->ui_page_on_event(host, nullptr, nullptr);
    }
    if (g_pageRegistered) {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_notif::kPageId);
        if (WS_HOST_HAS(host, ui_page_unregister)) host->ui_page_unregister(host, sample_notif::kPageId);
        g_pageRegistered = false;
    }
}
