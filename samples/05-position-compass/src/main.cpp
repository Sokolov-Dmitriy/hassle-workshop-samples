#include <atomic>
#include <cstring>
#include <mutex>
#include <string>

#include "rh_workshop_sdk.h"
#include "compass_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::mutex g_mu;
sample_compass::CompassState g_state;
bool g_visible = true;
bool g_pageRegistered = false;

WsHandle g_posHandle = WS_INVALID_HANDLE;
WsHandle g_evUiReady = WS_INVALID_HANDLE;
WsHandle g_evWinOpen = WS_INVALID_HANDLE;

void RenderHud(const WsHostV1* host)
{
    if (!host || !g_pageRegistered) return;
    bool vis = false;
    std::string script;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        vis = g_visible;
        if (vis) script = sample_compass::BuildUpdateScript(g_state);
    }
    if (vis && WS_HOST_HAS(host, ui_page_show) && WS_HOST_HAS(host, ui_page_eval)) {
        host->ui_page_show(host, sample_compass::kPageId);
        host->ui_page_eval(host, sample_compass::kPageId, script.c_str());
    } else if (!vis && WS_HOST_HAS(host, ui_page_hide)) {
        host->ui_page_hide(host, sample_compass::kPageId);
    }
}

void OnPosition(float x, float y, float z, int interior, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;

    const sample_compass::Vec3 cur{x, y, z};
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_state.hasPos && g_state.interior == interior) {
            const double step = sample_compass::Distance3D(g_state.pos, cur);
            if (step < 500.0) { // отсекаем телепорты
                g_state.totalDistance += step;
            }
        }
        g_state.hasPos = true;
        g_state.pos = cur;
        g_state.interior = interior;
    }
    RenderHud(host);
}

void ResubscribePosition(const WsHostV1* host)
{
    if (!host || !WS_HOST_HAS(host, position_subscribe)) return;
    if (g_posHandle != WS_INVALID_HANDLE && WS_HOST_HAS(host, unsubscribe)) {
        host->unsubscribe(host, g_posHandle);
        g_posHandle = WS_INVALID_HANDLE;
    }

    uint32_t intervalMs = 1000;
    float minDist = 2.0f;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        intervalMs = g_state.intervalMs;
        minDist = g_state.minDistM;
    }
    host->position_subscribe(host, intervalMs, minDist, OnPosition, nullptr, &g_posHandle);
}

void SaveCurrentMark(const WsHostV1* host)
{
    if (!host) return;
    sample_compass::Vec3 pos{};
    bool ok = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_state.hasPos) {
            g_state.hasMark = true;
            g_state.mark = g_state.pos;
            pos = g_state.pos;
            ok = true;
        }
    }
    if (!ok) {
        if (WS_HOST_HAS(host, chat_post)) {
            host->chat_post(host, "[Навигатор] Позиция ещё не получена — немного пройдитесь в игре.");
        }
        return;
    }
    if (WS_HOST_HAS(host, prefs_set_num)) {
        host->prefs_set_num(host, sample_compass::kPrefMarkX, pos.x);
        host->prefs_set_num(host, sample_compass::kPrefMarkY, pos.y);
        host->prefs_set_num(host, sample_compass::kPrefMarkZ, pos.z);
    }
    if (WS_HOST_HAS(host, chat_post)) {
        const std::string msg = fmt::format("[Навигатор] Точка сохранена: {:.1f}, {:.1f}, {:.1f}",
                                            pos.x, pos.y, pos.z);
        host->chat_post(host, msg.c_str());
    }
    RenderHud(host);
}

void OnSettingsEvent(const char* control_id, double value, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;

    if (std::strcmp(control_id, sample_compass::kCtrlVisible) == 0) {
        const bool vis = (value != 0.0);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_visible = vis;
        }
        if (WS_HOST_HAS(host, prefs_set_num)) {
            host->prefs_set_num(host, sample_compass::kPrefVisible, vis ? 1.0 : 0.0);
        }
        RenderHud(host);
    } else if (std::strcmp(control_id, sample_compass::kCtrlInterval) == 0) {
        const uint32_t ms = sample_compass::ClampIntervalMs(value);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_state.intervalMs = ms;
        }
        if (WS_HOST_HAS(host, prefs_set_num)) {
            host->prefs_set_num(host, sample_compass::kPrefInterval, static_cast<double>(ms));
        }
        ResubscribePosition(host);
        RenderHud(host);
    } else if (std::strcmp(control_id, sample_compass::kCtrlMinDist) == 0) {
        const float dist = sample_compass::ClampMinDist(value);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_state.minDistM = dist;
        }
        if (WS_HOST_HAS(host, prefs_set_num)) {
            host->prefs_set_num(host, sample_compass::kPrefMinDist, static_cast<double>(dist));
        }
        ResubscribePosition(host);
        RenderHud(host);
    } else if (std::strcmp(control_id, sample_compass::kCtrlMark) == 0) {
        SaveCurrentMark(host);
    } else if (std::strcmp(control_id, sample_compass::kCtrlClearMark) == 0) {
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_state.hasMark = false;
        }
        if (WS_HOST_HAS(host, prefs_remove)) {
            host->prefs_remove(host, sample_compass::kPrefMarkX);
            host->prefs_remove(host, sample_compass::kPrefMarkY);
            host->prefs_remove(host, sample_compass::kPrefMarkZ);
        }
        RenderHud(host);
    } else if (std::strcmp(control_id, sample_compass::kCtrlResetPath) == 0) {
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_state.totalDistance = 0.0;
        }
        RenderHud(host);
    }
}

void OnLifecycleEvent(uint32_t event, const char* payload, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;
    if (event == WS_EV_UI_READY ||
        (event == WS_EV_WINDOW_OPEN && payload && std::strcmp(payload, "Hud") == 0)) {
        RenderHud(host);
    }
}

void OnCmdMark(const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (host) SaveCurrentMark(host);
}

} // namespace

extern "C" __declspec(dllexport) uint32_t WorkshopPluginInit(const WsHostV1* host)
{
    if (!host || host->sdk_abi < WS_SDK_ABI || host->struct_size < sizeof(WsHostV1)) {
        return WS_ERR_UNSUPPORTED;
    }
    if (!WS_HOST_HAS(host, position_subscribe) || !WS_HOST_HAS(host, ui_page_register) ||
        !WS_HOST_HAS(host, ui_page_show) || !WS_HOST_HAS(host, ui_page_eval) ||
        !WS_HOST_HAS(host, ui_page_set_options)) {
        return WS_ERR_UNSUPPORTED;
    }

    g_host.store(host, std::memory_order_release);

    bool vis = true;
    uint32_t intervalMs = 1000;
    float minDist = 2.0f;
    bool hasMark = false;
    sample_compass::Vec3 mark{};

    if (WS_HOST_HAS(host, prefs_get_num)) {
        double v = 0.0;
        if (host->prefs_get_num(host, sample_compass::kPrefVisible, &v) == WS_OK) vis = (v != 0.0);
        if (host->prefs_get_num(host, sample_compass::kPrefInterval, &v) == WS_OK) {
            intervalMs = sample_compass::ClampIntervalMs(v);
        }
        if (host->prefs_get_num(host, sample_compass::kPrefMinDist, &v) == WS_OK) {
            minDist = sample_compass::ClampMinDist(v);
        }
        double mx = 0.0, my = 0.0, mz = 0.0;
        if (host->prefs_get_num(host, sample_compass::kPrefMarkX, &mx) == WS_OK &&
            host->prefs_get_num(host, sample_compass::kPrefMarkY, &my) == WS_OK &&
            host->prefs_get_num(host, sample_compass::kPrefMarkZ, &mz) == WS_OK) {
            hasMark = true;
            mark = {static_cast<float>(mx), static_cast<float>(my), static_cast<float>(mz)};
        }
    }

    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = vis;
        g_state.intervalMs = intervalMs;
        g_state.minDistM = minDist;
        g_state.hasMark = hasMark;
        g_state.mark = mark;
    }

    const std::string html = sample_compass::CompassPageHtml();
    const uint32_t rc = host->ui_page_register(host, sample_compass::kPageId, html.c_str());
    if (rc != WS_OK) return rc;
    g_pageRegistered = true;
    host->ui_page_set_options(host, sample_compass::kPageId, WS_PAGE_OPT_NONE);

    if (WS_HOST_HAS(host, settings_add_toggle)) {
        host->settings_add_toggle(host, sample_compass::kCtrlVisible, "Показывать навигатор", vis ? 1 : 0);
    }
    if (WS_HOST_HAS(host, settings_add_slider)) {
        host->settings_add_slider(host, sample_compass::kCtrlInterval, "Интервал опроса (мс)",
                                  500, 5000, 500, static_cast<int>(intervalMs));
        host->settings_add_slider(host, sample_compass::kCtrlMinDist, "Минимальный сдвиг (м)",
                                  1, 20, 1, static_cast<int>(minDist));
    }
    if (WS_HOST_HAS(host, settings_add_button)) {
        host->settings_add_button(host, sample_compass::kCtrlMark, "Запомнить текущую точку");
        host->settings_add_button(host, sample_compass::kCtrlClearMark, "Сбросить метку");
        host->settings_add_button(host, sample_compass::kCtrlResetPath, "Сбросить счётчик пути");
    }
    if (WS_HOST_HAS(host, settings_on_event)) {
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }
    if (WS_HOST_HAS(host, command_register)) {
        host->command_register(host, "mark", OnCmdMark, nullptr);
    }
    if (WS_HOST_HAS(host, event_subscribe)) {
        host->event_subscribe(host, WS_EV_UI_READY, OnLifecycleEvent, nullptr, &g_evUiReady);
        host->event_subscribe(host, WS_EV_WINDOW_OPEN, OnLifecycleEvent, nullptr, &g_evWinOpen);
    }

    ResubscribePosition(host);
    RenderHud(host);
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.compass: инициализирован");
    }
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    if (WS_HOST_HAS(host, unsubscribe)) {
        WsHandle* hs[] = {&g_posHandle, &g_evUiReady, &g_evWinOpen};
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
    if (g_pageRegistered) {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_compass::kPageId);
        if (WS_HOST_HAS(host, ui_page_unregister)) host->ui_page_unregister(host, sample_compass::kPageId);
        g_pageRegistered = false;
    }
}
