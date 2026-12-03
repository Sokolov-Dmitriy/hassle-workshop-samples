#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

#include "rh_workshop_sdk.h"
#include "hub_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::mutex g_mu;
bool g_visible = false;
bool g_pageRegistered = false;
uint64_t g_seq = 0;
uint64_t g_selfEchoCount = 0;
std::string g_authorDir;
std::string g_lastMsg = "Хаб инициализирован.";

WsHandle g_subClientCmd = WS_INVALID_HANDLE;
WsHandle g_subSelfPing = WS_INVALID_HANDLE;
WsHandle g_evHidden = WS_INVALID_HANDLE;

std::string ReadAuthorDir(const WsHostV1* host)
{
    if (!host || !WS_HOST_HAS(host, author_get_data_dir)) return {};
    char probe[1]{};
    size_t need = 0;
    const uint32_t rc = host->author_get_data_dir(host, probe, sizeof(probe), &need);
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
    const bool clientLoaded = WS_HOST_HAS(host, author_is_loaded)
                                  ? (host->author_is_loaded(host, sample_ipc_hub::kClientId) != 0)
                                  : false;
    std::string text;
    bool vis = false;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        vis = g_visible;
        text = std::string("Клиент (sample.ipc-client): ") + (clientLoaded ? "загружен" : "не загружен") +
               "\nСвои ping возвращены себе: " + std::to_string(g_selfEchoCount) + " (ожидается 0)" +
               "\nОбщая папка: " + (g_authorDir.empty() ? std::string("—") : g_authorDir) +
               "\n\n" + g_lastMsg;
    }
    if (!vis) return;
    const std::string js = sample_ipc_hub::BuildOutputScript(text);
    host->ui_page_eval(host, sample_ipc_hub::kPageId, js.c_str());
}

void SetVisible(const WsHostV1* host, bool show)
{
    if (!host || !g_pageRegistered) return;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = show;
    }
    if (show) {
        if (WS_HOST_HAS(host, ui_page_show)) host->ui_page_show(host, sample_ipc_hub::kPageId);
        UpdateView(host);
    } else {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_ipc_hub::kPageId);
    }
}

void OnAuthorMessage(const char* sender_id, const char* topic, const char* payload, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !topic) return;

    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (std::strcmp(topic, sample_ipc_hub::kTopicPing) == 0) {
            ++g_selfEchoCount;
        }
        g_lastMsg = std::string("Получено от ") + (sender_id ? sender_id : "?") +
                    " [" + topic + "]: " + (payload ? payload : "");
    }
    UpdateView(host);
}

void WriteSharedFile(const WsHostV1* host)
{
    std::string dir;
    uint64_t seq = 0;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        dir = g_authorDir;
        seq = ++g_seq;
    }
    if (dir.empty()) return;
    const std::string json = sample_ipc_hub::BuildSharedStateJson(seq, "Активно от хаба");
    const auto path = std::filesystem::u8path(dir) / "shared_state.json";
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (out.is_open()) {
        out.write(json.data(), static_cast<std::streamsize>(json.size()));
    }
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_lastMsg = "Записан shared_state.json (seq=" + std::to_string(seq) + ").";
    }
    UpdateView(host);
}

void OnPageEvent(const char* page_id, const char* event, const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !page_id || !event) return;
    if (std::strcmp(page_id, sample_ipc_hub::kPageId) != 0) return;

    const std::string_view ev(event);
    if (ev == "close") {
        SetVisible(host, false);
        return;
    }
    if (ev == "pub_sticky" && WS_HOST_HAS(host, author_publish)) {
        uint64_t seq = 0;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            seq = ++g_seq;
        }
        const std::string payload = "Хаб в сети, версия состояния #" + std::to_string(seq);
        const uint32_t rc = host->author_publish(host, sample_ipc_hub::kTopicStatus, payload.c_str(), WS_IPC_STICKY);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_lastMsg = "author_publish(status, STICKY) -> код " + std::to_string(rc);
        }
        UpdateView(host);
        return;
    }
    if (ev == "pub_ping" && WS_HOST_HAS(host, author_publish)) {
        uint64_t seq = 0;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            seq = ++g_seq;
        }
        const std::string payload = "Импульс от хаба #" + std::to_string(seq);
        const uint32_t rc = host->author_publish(host, sample_ipc_hub::kTopicPing, payload.c_str(), WS_IPC_NONE);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_lastMsg = "author_publish(ping, NONE) -> код " + std::to_string(rc);
        }
        UpdateView(host);
        return;
    }
    if (ev == "clear_sticky" && WS_HOST_HAS(host, author_publish)) {
        const uint32_t rc = host->author_publish(host, sample_ipc_hub::kTopicStatus, nullptr, WS_IPC_STICKY);
        {
            std::lock_guard<std::mutex> lk(g_mu);
            g_lastMsg = "Очистка sticky (payload=NULL) -> код " + std::to_string(rc);
        }
        UpdateView(host);
        return;
    }
    if (ev == "write_file" && WS_HOST_HAS(host, task_post)) {
        host->task_post(host, [](void*) {
            if (const WsHostV1* h = g_host.load(std::memory_order_acquire)) WriteSharedFile(h);
        }, nullptr);
        return;
    }
    if (ev == "check_client") {
        UpdateView(host);
    }
}

void OnPageHidden(uint32_t event, const char* payload, void*)
{
    if (event == WS_EV_PAGE_HIDDEN && payload && std::strcmp(payload, sample_ipc_hub::kPageId) == 0) {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = false;
    }
}

void OnSettingsEvent(const char* control_id, double, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;
    if (std::strcmp(control_id, sample_ipc_hub::kCtrlOpen) == 0) {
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
    if (!WS_HOST_HAS(host, author_get_data_dir) || !WS_HOST_HAS(host, author_publish) ||
        !WS_HOST_HAS(host, author_subscribe) || !WS_HOST_HAS(host, author_is_loaded)) {
        return WS_ERR_UNSUPPORTED;
    }

    g_host.store(host, std::memory_order_release);
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_authorDir = ReadAuthorDir(host);
    }

    const std::string html = sample_ipc_hub::PageHtml();
    if (WS_HOST_HAS(host, ui_page_register) &&
        host->ui_page_register(host, sample_ipc_hub::kPageId, html.c_str()) == WS_OK) {
        g_pageRegistered = true;
        host->ui_page_set_options(host, sample_ipc_hub::kPageId,
                                  WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE);
        host->ui_page_on_event(host, OnPageEvent, nullptr);
    }

    host->author_subscribe(host, sample_ipc_hub::kTopicClientCmd, OnAuthorMessage, nullptr, &g_subClientCmd);
    // Подписываемся и на ping: собственная публикация не должна возвращаться себе.
    host->author_subscribe(host, sample_ipc_hub::kTopicPing, OnAuthorMessage, nullptr, &g_subSelfPing);

    // Публикуем начальное sticky-состояние, чтобы поздний клиент получил его сразу.
    host->author_publish(host, sample_ipc_hub::kTopicStatus, "Хаб запущен (начальное sticky-состояние)", WS_IPC_STICKY);

    if (WS_HOST_HAS(host, task_post)) {
        host->task_post(host, [](void*) {
            if (const WsHostV1* h = g_host.load(std::memory_order_acquire)) WriteSharedFile(h);
        }, nullptr);
    }

    if (WS_HOST_HAS(host, event_subscribe)) {
        host->event_subscribe(host, WS_EV_PAGE_HIDDEN, OnPageHidden, nullptr, &g_evHidden);
    }
    if (WS_HOST_HAS(host, settings_add_button) && WS_HOST_HAS(host, settings_on_event)) {
        host->settings_add_button(host, sample_ipc_hub::kCtrlOpen, "Открыть окно IPC-хаба");
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }
    if (WS_HOST_HAS(host, command_register)) {
        host->command_register(host, "open", OnCmdOpen, nullptr);
    }
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.ipc-hub: инициализирован");
    }
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    if (WS_HOST_HAS(host, unsubscribe)) {
        WsHandle* hs[] = {&g_subClientCmd, &g_subSelfPing, &g_evHidden};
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
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_ipc_hub::kPageId);
        if (WS_HOST_HAS(host, ui_page_unregister)) host->ui_page_unregister(host, sample_ipc_hub::kPageId);
        g_pageRegistered = false;
    }
}
