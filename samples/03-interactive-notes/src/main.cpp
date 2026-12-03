#include <atomic>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#include "rh_workshop_sdk.h"
#include "notes_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::mutex g_mu;
std::vector<sample_notes::NoteItem> g_notes;
std::string g_draft;
std::string g_tag = "Обычная";
std::string g_status = "Готово к работе.";
std::string g_dataDir;
bool g_visible = false;
bool g_pageRegistered = false;
bool g_hotkeyEnabled = true;

WsHandle g_hotkeyHandle = WS_INVALID_HANDLE;
WsHandle g_evHiddenHandle = WS_INVALID_HANDLE;

std::string ReadDataDir(const WsHostV1* host)
{
    if (!host || !WS_HOST_HAS(host, get_data_dir)) return {};
    size_t need = 0;
    const uint32_t rc = host->get_data_dir(host, nullptr, 0, &need);
    if ((rc != WS_ERR_BUFFER && rc != WS_OK) || need == 0) return {};
    std::string buf(need, '\0');
    size_t got = 0;
    if (host->get_data_dir(host, buf.data(), buf.size() + 1, &got) != WS_OK) return {};
    buf.resize(got);
    return buf;
}

void LoadNotesFromDisk()
{
    std::string dir;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        dir = g_dataDir;
    }
    if (dir.empty()) return;
    std::error_code ec;
    const auto path = std::filesystem::u8path(dir) / "notes.json";
    if (!std::filesystem::exists(path, ec)) return;
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return;
    const std::string raw((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    auto loaded = sample_notes::ParseNotesJson(raw);
    std::lock_guard<std::mutex> lk(g_mu);
    g_notes = std::move(loaded);
}

void SaveNotesAsync(const WsHostV1* host)
{
    if (!host || !WS_HOST_HAS(host, task_post)) return;
    host->task_post(host, [](void*) {
        std::string dir;
        std::string json;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            dir = g_dataDir;
            json = sample_notes::SerializeNotesJson(g_notes);
        }
        if (dir.empty()) return;
        const auto path = std::filesystem::u8path(dir) / "notes.json";
        std::ofstream out(path, std::ios::binary | std::ios::trunc);
        if (out.is_open()) {
            out.write(json.data(), static_cast<std::streamsize>(json.size()));
        }
    }, nullptr);
}

void RenderIfVisible(const WsHostV1* host)
{
    if (!host || !g_pageRegistered || !WS_HOST_HAS(host, ui_page_eval)) return;
    std::string script;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (!g_visible) return;
        script = sample_notes::BuildRenderScript(g_notes, g_draft, g_tag, g_status);
    }
    host->ui_page_eval(host, sample_notes::kPageId, script.c_str());
}

void SetWindowVisible(const WsHostV1* host, bool show)
{
    if (!host || !g_pageRegistered) return;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = show;
    }
    if (show) {
        if (WS_HOST_HAS(host, ui_page_show)) host->ui_page_show(host, sample_notes::kPageId);
        RenderIfVisible(host);
    } else {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_notes::kPageId);
    }
}

int OnHotkey(uint32_t, uint32_t, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return 0;
    bool next = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        next = !g_visible;
    }
    SetWindowVisible(host, next);
    return 1; // перехватываем клавишу
}

void UpdateHotkeyRegistration(const WsHostV1* host, bool enable)
{
    if (!host) return;
    if (enable && g_hotkeyHandle == WS_INVALID_HANDLE && WS_HOST_HAS(host, hotkey_register)) {
        // Alt+N (VK_N = 0x4E)
        const uint32_t rc = host->hotkey_register(host, 'N', WS_MOD_ALT, OnHotkey, nullptr, &g_hotkeyHandle);
        if (rc != WS_OK && WS_HOST_HAS(host, log)) {
            host->log(host, WS_LOG_WARN, "sample.notes: не удалось зарегистрировать Alt+N");
        }
    } else if (!enable && g_hotkeyHandle != WS_INVALID_HANDLE && WS_HOST_HAS(host, unsubscribe)) {
        host->unsubscribe(host, g_hotkeyHandle);
        g_hotkeyHandle = WS_INVALID_HANDLE;
    }
    std::lock_guard<std::mutex> lk(g_mu);
    g_hotkeyEnabled = enable;
}

void OnPageEvent(const char* page_id, const char* event, const char* payload, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !page_id || !event) return;
    if (std::strcmp(page_id, sample_notes::kPageId) != 0) return;

    const std::string_view ev(event);
    const std::string_view pl = payload ? std::string_view(payload) : std::string_view{};

    if (ev == "close") {
        SetWindowVisible(host, false);
        return;
    }
    if (ev == "draft") {
        std::lock_guard<std::mutex> lk(g_mu);
        g_draft = sample_notes::TrimAndClamp(pl, sample_notes::kMaxNoteLen);
        return;
    }
    if (ev == "tag") {
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_tag = sample_notes::SanitizeTag(pl);
        }
        RenderIfVisible(host);
        return;
    }
    if (ev == "add") {
        bool added = false;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            const std::string clean = sample_notes::TrimAndClamp(g_draft, sample_notes::kMaxNoteLen);
            if (clean.empty()) {
                g_status = "Введите текст перед добавлением.";
            } else if (g_notes.size() >= sample_notes::kMaxNotes) {
                g_status = "Достигнут лимит заметок (" + std::to_string(sample_notes::kMaxNotes) + ").";
            } else {
                g_notes.push_back({sample_notes::SanitizeTag(g_tag), clean});
                g_draft.clear();
                g_status = "Заметка добавлена и сохраняется на диск.";
                added = true;
            }
        }
        if (added) SaveNotesAsync(host);
        RenderIfVisible(host);
        return;
    }
    if (ev == "paste") {
        if (!WS_HOST_HAS(host, clipboard_read)) return;
        size_t need = 0;
        const uint32_t rc1 = host->clipboard_read(host, nullptr, 0, &need);
        if (rc1 == WS_ERR_BUFFER && need > 0) {
            std::string clip(need, '\0');
            size_t got = 0;
            if (host->clipboard_read(host, clip.data(), clip.size() + 1, &got) == WS_OK) {
                clip.resize(got);
                std::lock_guard<std::mutex> lk(g_mu);
                g_draft = sample_notes::TrimAndClamp(clip, sample_notes::kMaxNoteLen);
                g_status = "Текст вставлен из буфера обмена.";
            }
        } else {
            std::lock_guard<std::mutex> lk(g_mu);
            g_status = (rc1 == WS_OK || rc1 == WS_ERR_BUFFER)
                           ? "Буфер обмена пуст."
                           : ("Ошибка чтения буфера: код " + std::to_string(rc1));
        }
        RenderIfVisible(host);
        return;
    }
    if (ev == "copy") {
        if (!WS_HOST_HAS(host, clipboard_write)) return;
        const size_t idx = static_cast<size_t>(std::strtoull(std::string(pl).c_str(), nullptr, 10));
        std::string toCopy;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            if (idx < g_notes.size()) toCopy = g_notes[idx].text;
        }
        if (!toCopy.empty()) {
            const uint32_t rc = host->clipboard_write(host, toCopy.c_str());
            {
                std::lock_guard<std::mutex> lk(g_mu);
                g_status = (rc == WS_OK)
                               ? "Заметка скопирована в буфер обмена."
                               : ("Ошибка записи в буфер: код " + std::to_string(rc));
            }
            RenderIfVisible(host);
        }
        return;
    }
    if (ev == "delete") {
        const size_t idx = static_cast<size_t>(std::strtoull(std::string(pl).c_str(), nullptr, 10));
        bool deleted = false;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            if (idx < g_notes.size()) {
                g_notes.erase(g_notes.begin() + static_cast<std::ptrdiff_t>(idx));
                g_status = "Заметка удалена.";
                deleted = true;
            }
        }
        if (deleted) SaveNotesAsync(host);
        RenderIfVisible(host);
        return;
    }
    if (ev == "probe_clip") {
        if (!WS_HOST_HAS(host, task_post)) return;
        host->task_post(host, [](void*) {
            const WsHostV1* h = g_host.load(std::memory_order_acquire);
            if (!h || !WS_HOST_HAS(h, clipboard_read)) return;
            char buf[32]{};
            size_t len = 0;
            const uint32_t rc = h->clipboard_read(h, buf, sizeof(buf), &len);
            {
                std::lock_guard<std::mutex> lk(g_mu);
                g_status = "Проверка clipboard_read с воркера (ожидается WS_ERR_DENIED=3): код " +
                           std::to_string(rc);
            }
            RenderIfVisible(h);
        }, nullptr);
    }
}

void OnPageHidden(uint32_t event, const char* payload, void*)
{
    if (event != WS_EV_PAGE_HIDDEN || !payload) return;
    if (std::strcmp(payload, sample_notes::kPageId) == 0) {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = false;
    }
}

void OnSettingsEvent(const char* control_id, double value, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;
    if (std::strcmp(control_id, sample_notes::kCtrlOpen) == 0) {
        bool next = false;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            next = !g_visible;
        }
        SetWindowVisible(host, next);
    } else if (std::strcmp(control_id, sample_notes::kCtrlHotkey) == 0) {
        UpdateHotkeyRegistration(host, value != 0.0);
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
    SetWindowVisible(host, next);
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
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_dataDir = ReadDataDir(host);
    }
    LoadNotesFromDisk();

    const std::string html = sample_notes::NotesPageHtml();
    const uint32_t rc = host->ui_page_register(host, sample_notes::kPageId, html.c_str());
    if (rc != WS_OK) return rc;
    g_pageRegistered = true;

    host->ui_page_set_options(host, sample_notes::kPageId,
                              WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE);
    host->ui_page_on_event(host, OnPageEvent, nullptr);

    if (WS_HOST_HAS(host, event_subscribe)) {
        host->event_subscribe(host, WS_EV_PAGE_HIDDEN, OnPageHidden, nullptr, &g_evHiddenHandle);
    }

    UpdateHotkeyRegistration(host, true);

    if (WS_HOST_HAS(host, settings_add_button)) {
        host->settings_add_button(host, sample_notes::kCtrlOpen, "Открыть / скрыть блокнот");
    }
    if (WS_HOST_HAS(host, settings_add_toggle)) {
        host->settings_add_toggle(host, sample_notes::kCtrlHotkey, "Горячая клавиша Alt+N", 1);
    }
    if (WS_HOST_HAS(host, settings_on_event)) {
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }
    if (WS_HOST_HAS(host, command_register)) {
        host->command_register(host, "open", OnCmdOpen, nullptr);
    }
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.notes: инициализирован (Alt+N)");
    }
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    if (WS_HOST_HAS(host, unsubscribe)) {
        if (g_hotkeyHandle != WS_INVALID_HANDLE) {
            host->unsubscribe(host, g_hotkeyHandle);
            g_hotkeyHandle = WS_INVALID_HANDLE;
        }
        if (g_evHiddenHandle != WS_INVALID_HANDLE) {
            host->unsubscribe(host, g_evHiddenHandle);
            g_evHiddenHandle = WS_INVALID_HANDLE;
        }
    }
    if (WS_HOST_HAS(host, settings_on_event)) {
        host->settings_on_event(host, nullptr, nullptr);
    }
    if (WS_HOST_HAS(host, ui_page_on_event)) {
        host->ui_page_on_event(host, nullptr, nullptr);
    }
    if (g_pageRegistered) {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_notes::kPageId);
        if (WS_HOST_HAS(host, ui_page_unregister)) host->ui_page_unregister(host, sample_notes::kPageId);
        g_pageRegistered = false;
    }
}
