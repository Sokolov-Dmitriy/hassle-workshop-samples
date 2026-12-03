#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#include "rh_workshop_sdk.h"
#include "hud_prefs_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::mutex g_mu;
sample_hud::HudSnapshot g_state;
bool g_hudVisible = true;
bool g_pageRegistered = false;
std::string g_dataDir;

WsHandle g_evUiReady = WS_INVALID_HANDLE;
WsHandle g_evSessionStart = WS_INVALID_HANDLE;
WsHandle g_evSessionEnd = WS_INVALID_HANDLE;
WsHandle g_evWinOpen = WS_INVALID_HANDLE;
WsHandle g_evWinClose = WS_INVALID_HANDLE;
WsHandle g_timer = WS_INVALID_HANDLE;

std::string ReadDataDirTwoPhase(const WsHostV1* host)
{
    if (!host || !WS_HOST_HAS(host, get_data_dir)) return {};
    // Фаза 1: намеренно передаём буфер в 1 байт, чтобы получить требуемую длину и WS_ERR_BUFFER.
    char probe[1]{};
    size_t needed = 0;
    const uint32_t rc1 = host->get_data_dir(host, probe, sizeof(probe), &needed);
    if (rc1 != WS_ERR_BUFFER && rc1 != WS_OK) return {};
    if (needed == 0) return {};

    std::string dir(needed, '\0');
    size_t written = 0;
    if (host->get_data_dir(host, dir.data(), dir.size() + 1, &written) != WS_OK) {
        return {};
    }
    dir.resize(written);
    return dir;
}

std::string ReadPrefStrTwoPhase(const WsHostV1* host, const char* key, bool& outWrongType)
{
    outWrongType = false;
    if (!host || !WS_HOST_HAS(host, prefs_get_str)) return {};
    size_t needed = 0;
    const uint32_t rc1 = host->prefs_get_str(host, key, nullptr, 0, &needed);
    if (rc1 == WS_ERR_NOT_FOUND) return {};
    if (rc1 == WS_ERR_STATE) {
        outWrongType = true;
        return {};
    }
    if (rc1 != WS_ERR_BUFFER && rc1 != WS_OK) return {};
    if (needed == 0) return {};

    std::string val(needed, '\0');
    size_t got = 0;
    if (host->prefs_get_str(host, key, val.data(), val.size() + 1, &got) != WS_OK) {
        return {};
    }
    val.resize(got);
    return val;
}

uint64_t CountLogLines(const std::string& dir)
{
    if (dir.empty()) return 0;
    std::error_code ec;
    const std::filesystem::path p = std::filesystem::u8path(dir) / "session_log.txt";
    if (!std::filesystem::exists(p, ec)) return 0;
    std::ifstream in(p);
    uint64_t count = 0;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty()) ++count;
    }
    return count;
}

void AppendSessionLogRecord(const WsHostV1* host, const std::string& reason)
{
    std::string dir;
    std::string nick;
    int32_t srv = 0;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        dir = g_dataDir;
        nick = g_state.nickname;
        srv = g_state.server;
    }
    if (dir.empty()) return;

    std::error_code ec;
    const std::filesystem::path p = std::filesystem::u8path(dir) / "session_log.txt";
    std::ofstream out(p, std::ios::app);
    if (out.is_open()) {
        out << reason << " | ник=" << (nick.empty() ? "-" : nick)
            << " | сервер=" << srv << "\n";
        out.flush();
    }
    const uint64_t lines = CountLogLines(dir);
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_state.savedRecords = lines;
    }
    if (host && WS_HOST_HAS(host, log)) {
        const std::string msg = "sample.hud-prefs: добавлена запись в session_log.txt (" + reason + ")";
        host->log(host, WS_LOG_INFO, msg.c_str());
    }
    (void)ec;
}

void RefreshLiveStateAndRender(const WsHostV1* host)
{
    if (!host || !g_pageRegistered) return;

    WsSessionInfo si{};
    si.struct_size = sizeof(si);
    if (WS_HOST_HAS(host, session_info)) {
        host->session_info(host, &si);
    }
    const bool focused = WS_HOST_HAS(host, game_is_focused) ? (host->game_is_focused(host) != 0) : false;
    const bool invOpen = WS_HOST_HAS(host, window_is_open) ? (host->window_is_open(host, "InventoryNew") != 0) : false;
    const bool phoneOpen = WS_HOST_HAS(host, window_is_open) ? (host->window_is_open(host, "Phone") != 0) : false;
    const bool menuOpen = WS_HOST_HAS(host, window_is_open) ? (host->window_is_open(host, "MainMenu") != 0) : false;

    bool visible = false;
    std::string script;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_state.nickname = si.nickname;
        g_state.server = si.server;
        g_state.gameFocused = focused;
        g_state.inventoryOpen = invOpen;
        g_state.phoneOpen = phoneOpen;
        g_state.mainMenuOpen = menuOpen;
        visible = g_hudVisible;
        if (visible) {
            script = sample_hud::BuildHudUpdateScript(g_state);
        }
    }

    if (visible && WS_HOST_HAS(host, ui_page_show) && WS_HOST_HAS(host, ui_page_eval)) {
        host->ui_page_show(host, sample_hud::kPageId);
        host->ui_page_eval(host, sample_hud::kPageId, script.c_str());
    } else if (!visible && WS_HOST_HAS(host, ui_page_hide)) {
        host->ui_page_hide(host, sample_hud::kPageId);
    }
}

void OnSettingsEvent(const char* control_id, double value, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;

    if (std::strcmp(control_id, sample_hud::kCtrlVisible) == 0) {
        const bool vis = (value != 0.0);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_hudVisible = vis;
        }
        if (WS_HOST_HAS(host, prefs_set_num)) {
            host->prefs_set_num(host, sample_hud::kPrefVisible, vis ? 1.0 : 0.0);
        }
        RefreshLiveStateAndRender(host);
    } else if (std::strcmp(control_id, sample_hud::kCtrlFontSize) == 0) {
        const int sz = sample_hud::ClampFontSize(value);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_state.fontSize = sz;
        }
        if (WS_HOST_HAS(host, prefs_set_num)) {
            host->prefs_set_num(host, sample_hud::kPrefFontSize, static_cast<double>(sz));
        }
        RefreshLiveStateAndRender(host);
    } else if (std::strcmp(control_id, sample_hud::kCtrlWriteLog) == 0) {
        if (WS_HOST_HAS(host, task_post)) {
            host->task_post(host, [](void*) {
                const WsHostV1* h = g_host.load(std::memory_order_acquire);
                if (!h) return;
                AppendSessionLogRecord(h, "кнопка в настройках");
                RefreshLiveStateAndRender(h);
            }, nullptr);
        }
    } else if (std::strcmp(control_id, sample_hud::kCtrlReset) == 0) {
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_hudVisible = true;
            g_state.fontSize = sample_hud::kDefaultFontSize;
            g_state.label = sample_hud::kDefaultLabel;
        }
        if (WS_HOST_HAS(host, prefs_remove)) {
            host->prefs_remove(host, sample_hud::kPrefVisible);
            host->prefs_remove(host, sample_hud::kPrefFontSize);
            host->prefs_remove(host, sample_hud::kPrefCustomLabel);
        }
        if (WS_HOST_HAS(host, settings_set)) {
            host->settings_set(host, sample_hud::kCtrlVisible, 1.0);
            host->settings_set(host, sample_hud::kCtrlFontSize, static_cast<double>(sample_hud::kDefaultFontSize));
        }
        RefreshLiveStateAndRender(host);
    }
}

void OnLifecycleEvent(uint32_t event, const char* payload, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;

    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (event == WS_EV_SESSION_START) {
            g_state.sessionActive = true;
        } else if (event == WS_EV_SESSION_END) {
            g_state.sessionActive = false;
        } else if (event == WS_EV_WINDOW_OPEN && payload && *payload) {
            g_state.lastWindowEvent = std::string("открыто ") + payload;
        } else if (event == WS_EV_WINDOW_CLOSE && payload && *payload) {
            g_state.lastWindowEvent = std::string("закрыто ") + payload;
        }
    }

    if (event == WS_EV_SESSION_START && WS_HOST_HAS(host, task_post)) {
        host->task_post(host, [](void*) {
            const WsHostV1* h = g_host.load(std::memory_order_acquire);
            if (h) AppendSessionLogRecord(h, "вход в сессию");
        }, nullptr);
    }
    RefreshLiveStateAndRender(host);
}

void OnCmdLabel(const char* args, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;
    const std::string text = (args && *args) ? std::string(args) : std::string(sample_hud::kDefaultLabel);
    if (WS_HOST_HAS(host, prefs_set_str)) {
        host->prefs_set_str(host, sample_hud::kPrefCustomLabel, text.c_str());
    }
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_state.label = text;
    }
    RefreshLiveStateAndRender(host);
    if (WS_HOST_HAS(host, chat_post)) {
        const std::string msg = "[HUD-пример] Заголовок сохранён в prefs: " + text;
        host->chat_post(host, msg.c_str());
    }
}

void OnCmdClearLabel(const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;
    // Передача NULL в prefs_set_str удаляет строковый ключ.
    if (WS_HOST_HAS(host, prefs_set_str)) {
        host->prefs_set_str(host, sample_hud::kPrefCustomLabel, nullptr);
    }
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_state.label = sample_hud::kDefaultLabel;
    }
    RefreshLiveStateAndRender(host);
    if (WS_HOST_HAS(host, chat_post)) {
        host->chat_post(host, "[HUD-пример] Пользовательский заголовок удалён (prefs_set_str(..., NULL)).");
    }
}

void OnStatusTimer(void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (host) RefreshLiveStateAndRender(host);
}

} // namespace

extern "C" __declspec(dllexport) uint32_t WorkshopPluginInit(const WsHostV1* host)
{
    if (!host || host->sdk_abi < WS_SDK_ABI || host->struct_size < sizeof(WsHostV1)) {
        return WS_ERR_UNSUPPORTED;
    }
    if (!WS_HOST_HAS(host, ui_page_register) || !WS_HOST_HAS(host, ui_page_show) ||
        !WS_HOST_HAS(host, ui_page_eval) || !WS_HOST_HAS(host, ui_page_set_options) ||
        !WS_HOST_HAS(host, event_subscribe)) {
        return WS_ERR_UNSUPPORTED;
    }

    g_host.store(host, std::memory_order_release);

    const std::string dir = ReadDataDirTwoPhase(host);
    const uint64_t existingLines = CountLogLines(dir);

    bool visible = true;
    int fontSize = sample_hud::kDefaultFontSize;
    std::string label = sample_hud::kDefaultLabel;

    if (WS_HOST_HAS(host, prefs_get_num)) {
        double v = 0.0;
        if (host->prefs_get_num(host, sample_hud::kPrefVisible, &v) == WS_OK) {
            visible = (v != 0.0);
        }
        if (host->prefs_get_num(host, sample_hud::kPrefFontSize, &v) == WS_OK) {
            fontSize = sample_hud::ClampFontSize(v);
        }
        // Пример обработки ошибки типа: читаем строковый ключ как число -> WS_ERR_STATE или WS_ERR_NOT_FOUND.
        double dummy = 0.0;
        const uint32_t probeRc = host->prefs_get_num(host, sample_hud::kPrefCustomLabel, &dummy);
        if (probeRc == WS_ERR_STATE && WS_HOST_HAS(host, log)) {
            host->log(host, WS_LOG_INFO, "sample.hud-prefs: проверка несовпадения типа prefs дала WS_ERR_STATE");
        }
    }

    bool wrongType = false;
    const std::string savedLabel = ReadPrefStrTwoPhase(host, sample_hud::kPrefCustomLabel, wrongType);
    if (!savedLabel.empty()) {
        label = savedLabel;
    }

    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_dataDir = dir;
        g_hudVisible = visible;
        g_state.label = label;
        g_state.fontSize = fontSize;
        g_state.savedRecords = existingLines;
    }

    const std::string html = sample_hud::HudPageHtml();
    const uint32_t regRc = host->ui_page_register(host, sample_hud::kPageId, html.c_str());
    if (regRc != WS_OK) return regRc;
    g_pageRegistered = true;
    host->ui_page_set_options(host, sample_hud::kPageId, WS_PAGE_OPT_NONE);

    if (WS_HOST_HAS(host, settings_add_toggle)) {
        host->settings_add_toggle(host, sample_hud::kCtrlVisible, "Показывать HUD-виджет", visible ? 1 : 0);
    }
    if (WS_HOST_HAS(host, settings_add_slider)) {
        host->settings_add_slider(host, sample_hud::kCtrlFontSize, "Размер шрифта HUD (px)",
                                  sample_hud::kMinFontSize, sample_hud::kMaxFontSize, 1, fontSize);
    }
    if (WS_HOST_HAS(host, settings_add_button)) {
        host->settings_add_button(host, sample_hud::kCtrlWriteLog, "Записать отметку в файл");
        host->settings_add_button(host, sample_hud::kCtrlReset, "Сбросить настройки");
    }
    if (WS_HOST_HAS(host, settings_on_event)) {
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }

    if (WS_HOST_HAS(host, command_register)) {
        host->command_register(host, "label", OnCmdLabel, nullptr);
        host->command_register(host, "clearlabel", OnCmdClearLabel, nullptr);
    }

    host->event_subscribe(host, WS_EV_UI_READY, OnLifecycleEvent, nullptr, &g_evUiReady);
    host->event_subscribe(host, WS_EV_SESSION_START, OnLifecycleEvent, nullptr, &g_evSessionStart);
    host->event_subscribe(host, WS_EV_SESSION_END, OnLifecycleEvent, nullptr, &g_evSessionEnd);
    host->event_subscribe(host, WS_EV_WINDOW_OPEN, OnLifecycleEvent, nullptr, &g_evWinOpen);
    host->event_subscribe(host, WS_EV_WINDOW_CLOSE, OnLifecycleEvent, nullptr, &g_evWinClose);

    if (WS_HOST_HAS(host, task_timer)) {
        host->task_timer(host, 1000, OnStatusTimer, nullptr, &g_timer);
    }

    RefreshLiveStateAndRender(host);
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.hud-prefs: инициализирован");
    }
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    if (WS_HOST_HAS(host, unsubscribe)) {
        WsHandle* handles[] = {&g_timer, &g_evUiReady, &g_evSessionStart,
                              &g_evSessionEnd, &g_evWinOpen, &g_evWinClose};
        for (WsHandle* h : handles) {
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
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_hud::kPageId);
        if (WS_HOST_HAS(host, ui_page_unregister)) host->ui_page_unregister(host, sample_hud::kPageId);
        g_pageRegistered = false;
    }
}
