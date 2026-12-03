#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

#include "rh_workshop_sdk.h"
#include "client_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::mutex g_mu;
bool g_visible = false;
bool g_pageRegistered = false;
uint64_t g_cmdSeq = 0;
std::string g_authorDir;
std::string g_lastStatusMsg = "нет";
std::string g_lastPingMsg = "нет";
std::string g_fileInfo = "файл ещё не прочитан";

WsHandle g_subStatus = WS_INVALID_HANDLE;
WsHandle g_subPing = WS_INVALID_HANDLE;
WsHandle g_evHidden = WS_INVALID_HANDLE;

std::string ReadAuthorDir(const WsHostV1* host)
{
    if (!host || !WS_HOST_HAS(host, author_get_data_dir)) return {};
    size_t need = 0;
    const uint32_t rc = host->author_get_data_dir(host, nullptr, 0, &need);
    if ((rc != WS_ERR_BUFFER && rc != WS_OK) || need == 0) return {};
    std::string dir(need, '\0');
    size_t got = 0;
    if (host->author_get_data_dir(host, dir.data(), dir.size() + 1, &got) != WS_OK) return {};
    dir.resize(got);
    return dir;
}

void UpdateView(const WsHostV1* host)
{
    if (!host || !g_pageRegistered || !WS_HOST_HAS(host, ui_page_eval)) return;
    const bool hubLoaded = WS_HOST_HAS(host, author_is_loaded)
                               ? (host->author_is_loaded(host, sample_ipc_client::kHubId) != 0)
                               : false;
    std::string text;
    bool vis = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        vis = g_visible;
        text = std::string("Хаб (sample.ipc-hub): ") + (hubLoaded ? "активен" : "не найден") +
               "\nПоследний status (sticky): " + g_lastStatusMsg +
               "\nПоследний ping: " + g_lastPingMsg +
               "\n" + g_fileInfo;
    }
    if (!vis) return;
    const std::string js = sample_ipc_client::BuildOutputScript(text);
    host->ui_page_eval(host, sample_ipc_client::kPageId, js.c_str());
}

void SetVisible(const WsHostV1* host, bool show)
{
    if (!host || !g_pageRegistered) return;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = show;
    }
    if (show) {
        if (WS_HOST_HAS(host, ui_page_show)) host->ui_page_show(host, sample_ipc_client::kPageId);
        UpdateView(host);
    } else {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_ipc_client::kPageId);
    }
}

void OnHubMessage(const char* sender_id, const char* topic, const char* payload, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !topic) return;

    const std::string text = (payload && *payload) ? std::string(payload) : std::string("<пусто / сброшен>");
    const std::string from = sender_id ? sender_id : "?";
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (std::strcmp(topic, sample_ipc_client::kTopicStatus) == 0) {
            g_lastStatusMsg = text + " (от " + from + ")";
        } else if (std::strcmp(topic, sample_ipc_client::kTopicPing) == 0) {
            g_lastPingMsg = text + " (от " + from + ")";
        }
    }
    if (WS_HOST_HAS(host, notify_toast)) {
        const std::string toastMsg = "[" + std::string(topic) + "] " + text;
        host->notify_toast(host, "IPC-клиент", toastMsg.c_str(), WS_TOAST_INFO);
    }
    UpdateView(host);
}

void ReadSharedFile(const WsHostV1* host)
{
    std::string dir;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        dir = g_authorDir;
    }
    std::string summary = "общая папка не определена";
    if (!dir.empty()) {
        std::error_code ec;
        const auto path = std::filesystem::u8path(dir) / "shared_state.json";
        if (std::filesystem::exists(path, ec)) {
            std::ifstream in(path, std::ios::binary);
            if (in.is_open()) {
                const std::string raw((std::istreambuf_iterator<char>(in)),
                                      std::istreambuf_iterator<char>());
                summary = sample_ipc_client::SummarizeSharedFile(raw);
            }
        } else {
            summary = "shared_state.json пока не создан хабом";
        }
    }
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_fileInfo = summary;
    }
    UpdateView(host);
}

void OnPageEvent(const char* page_id, const char* event, const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !page_id || !event) return;
    if (std::strcmp(page_id, sample_ipc_client::kPageId) != 0) return;

    const std::string_view ev(event);
    if (ev == "close") {
        SetVisible(host, false);
        return;
    }
    if (ev == "send_cmd" && WS_HOST_HAS(host, author_publish)) {
        uint64_t seq = 0;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            seq = ++g_cmdSeq;
        }
        const std::string msg = "Привет от клиента #" + std::to_string(seq);
        host->author_publish(host, sample_ipc_client::kTopicClientCmd, msg.c_str(), WS_IPC_NONE);
        return;
    }
    if (ev == "read_file" && WS_HOST_HAS(host, task_post)) {
        host->task_post(host, [](void*) {
            if (const WsHostV1* h = g_host.load(std::memory_order_acquire)) ReadSharedFile(h);
        }, nullptr);
        return;
    }
    if (ev == "resub_status" && WS_HOST_HAS(host, author_subscribe)) {
        if (g_subStatus != WS_INVALID_HANDLE && WS_HOST_HAS(host, unsubscribe)) {
            host->unsubscribe(host, g_subStatus);
            g_subStatus = WS_INVALID_HANDLE;
        }
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_lastStatusMsg = "ожидание sticky при переподписке...";
        }
        host->author_subscribe(host, sample_ipc_client::kTopicStatus, OnHubMessage, nullptr, &g_subStatus);
        UpdateView(host);
    }
}

void OnPageHidden(uint32_t event, const char* payload, void*)
{
    if (event == WS_EV_PAGE_HIDDEN && payload && std::strcmp(payload, sample_ipc_client::kPageId) == 0) {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = false;
    }
}

void OnSettingsEvent(const char* control_id, double, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;
    if (std::strcmp(control_id, sample_ipc_client::kCtrlOpen) == 0) {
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
    if (!WS_HOST_HAS(host, author_subscribe) || !WS_HOST_HAS(host, author_publish) ||
        !WS_HOST_HAS(host, author_get_data_dir) || !WS_HOST_HAS(host, author_is_loaded)) {
        return WS_ERR_UNSUPPORTED;
    }

    g_host.store(host, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_authorDir = ReadAuthorDir(host);
    }

    const std::string html = sample_ipc_client::PageHtml();
    if (WS_HOST_HAS(host, ui_page_register) &&
        host->ui_page_register(host, sample_ipc_client::kPageId, html.c_str()) == WS_OK) {
        g_pageRegistered = true;
        host->ui_page_set_options(host, sample_ipc_client::kPageId,
                                  WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE);
        host->ui_page_on_event(host, OnPageEvent, nullptr);
    }

    host->author_subscribe(host, sample_ipc_client::kTopicStatus, OnHubMessage, nullptr, &g_subStatus);
    host->author_subscribe(host, sample_ipc_client::kTopicPing, OnHubMessage, nullptr, &g_subPing);

    if (WS_HOST_HAS(host, task_post)) {
        host->task_post(host, [](void*) {
            if (const WsHostV1* h = g_host.load(std::memory_order_acquire)) ReadSharedFile(h);
        }, nullptr);
    }
    if (WS_HOST_HAS(host, event_subscribe)) {
        host->event_subscribe(host, WS_EV_PAGE_HIDDEN, OnPageHidden, nullptr, &g_evHidden);
    }
    if (WS_HOST_HAS(host, settings_add_button) && WS_HOST_HAS(host, settings_on_event)) {
        host->settings_add_button(host, sample_ipc_client::kCtrlOpen, "Открыть окно IPC-клиента");
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }
    if (WS_HOST_HAS(host, command_register)) {
        host->command_register(host, "open", OnCmdOpen, nullptr);
    }
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.ipc-client: инициализирован");
    }
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    if (WS_HOST_HAS(host, unsubscribe)) {
        WsHandle* hs[] = {&g_subStatus, &g_subPing, &g_evHidden};
        for (WsHandle* h : hs) {
            if (*h != WS_INVALID_HANDLE) {
                host->unsubscribe(host, *h);
                *h = WS_INVALID_HANDLE;
            }
        }
    }
    if (WS_HOST_HAS(host, settings_on_event)) host->settings_on_event(host, nullptr, nullptr);
    if (WS_HOST_HAS(host, ui_page_on_event)) host->ui_page_on_event(host, nullptr, nullptr);
    if (g_pageRegistered) {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_ipc_client::kPageId);
        if (WS_HOST_HAS(host, ui_page_unregister)) host->ui_page_unregister(host, sample_ipc_client::kPageId);
        g_pageRegistered = false;
    }
}
