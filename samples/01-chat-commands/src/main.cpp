#include <atomic>
#include <cstring>
#include <string>

#include "rh_workshop_sdk.h"
#include "chat_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::atomic<uint64_t> g_totalChatLines{0};
std::atomic<uint64_t> g_matchedLines{0};
std::atomic<bool> g_listening{true};
std::atomic<uint32_t> g_reservedConflictRc{WS_OK};

WsHandle g_chatHandle = WS_INVALID_HANDLE;

void OnChatLine(const char* line, void*);

void SetChatListening(const WsHostV1* host, bool enable, bool syncToggle)
{
    if (!host) return;
    if (enable && g_chatHandle == WS_INVALID_HANDLE && WS_HOST_HAS(host, chat_subscribe)) {
        const uint32_t rc = host->chat_subscribe(host, OnChatLine, nullptr, &g_chatHandle);
        if (rc == WS_OK) {
            g_listening.store(true, std::memory_order_release);
        }
    } else if (!enable && g_chatHandle != WS_INVALID_HANDLE && WS_HOST_HAS(host, unsubscribe)) {
        host->unsubscribe(host, g_chatHandle);
        g_chatHandle = WS_INVALID_HANDLE;
        g_listening.store(false, std::memory_order_release);
    } else {
        g_listening.store(enable, std::memory_order_release);
    }

    if (syncToggle && WS_HOST_HAS(host, settings_set)) {
        host->settings_set(host, sample_chat::kCtrlListen, enable ? 1.0 : 0.0);
    }
}

void OnChatLine(const char* line, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !line) return;

    const std::string_view sv(line);
    if (sample_chat::IsOwnLocalMessage(sv)) return;

    g_totalChatLines.fetch_add(1, std::memory_order_relaxed);

    WsSessionInfo si{};
    si.struct_size = sizeof(si);
    if (WS_HOST_HAS(host, session_info)) {
        host->session_info(host, &si);
    }

    std::string reason;
    if (sample_chat::MatchInterestingLine(sv, si.nickname, reason)) {
        const uint64_t count = g_matchedLines.fetch_add(1, std::memory_order_relaxed) + 1;
        const std::string msg = std::string(sample_chat::kChatPrefix) +
                                " Найдено (" + reason + "), всего: " + std::to_string(count);
        if (WS_HOST_HAS(host, chat_post)) {
            host->chat_post(host, msg.c_str());
        }
    }
}

void OnCmdInfo(const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !WS_HOST_HAS(host, chat_post)) return;

    WsSessionInfo si{};
    si.struct_size = sizeof(si);
    if (WS_HOST_HAS(host, session_info)) {
        host->session_info(host, &si);
    }

    const std::string line = sample_chat::FormatSessionLine(
        si.nickname,
        si.server,
        g_totalChatLines.load(std::memory_order_relaxed),
        g_matchedLines.load(std::memory_order_relaxed),
        g_listening.load(std::memory_order_acquire),
        g_reservedConflictRc.load(std::memory_order_relaxed));
    host->chat_post(host, line.c_str());
}

void OnCmdListen(const char* args, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;

    const std::string arg = args ? sample_chat::TrimAscii(args) : std::string{};
    bool next = !g_listening.load(std::memory_order_acquire);
    if (arg == "on" || arg == "1" || arg == "вкл") next = true;
    else if (arg == "off" || arg == "0" || arg == "выкл") next = false;

    SetChatListening(host, next, true);
    if (WS_HOST_HAS(host, chat_post)) {
        const std::string msg = std::string(sample_chat::kChatPrefix) +
                                (next ? " Прослушка чата включена." : " Прослушка чата выключена.");
        host->chat_post(host, msg.c_str());
    }
}

void OnCmdTime(const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !WS_HOST_HAS(host, send_command)) return;

    const uint32_t rc = host->send_command(host, "/time");
    if (WS_HOST_HAS(host, chat_post)) {
        const std::string msg = std::string(sample_chat::kChatPrefix) +
                                " Отправлена серверная команда /time (код " + std::to_string(rc) + ").";
        host->chat_post(host, msg.c_str());
    }
}

void OnCmdShelp(const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !WS_HOST_HAS(host, chat_post)) return;
    host->chat_post(host, sample_chat::FormatHelpLine().c_str());
}

void OnCmdDeniedDummy(const char*, void*) {}

void OnSettingsEvent(const char* control_id, double value, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;
    if (std::strcmp(control_id, sample_chat::kCtrlListen) == 0) {
        SetChatListening(host, value != 0.0, false);
    }
}

} // namespace

extern "C" __declspec(dllexport) uint32_t WorkshopPluginInit(const WsHostV1* host)
{
    if (!host || host->sdk_abi < WS_SDK_ABI || host->struct_size < sizeof(WsHostV1)) {
        return WS_ERR_UNSUPPORTED;
    }
    if (!WS_HOST_HAS(host, log) || !WS_HOST_HAS(host, chat_subscribe) ||
        !WS_HOST_HAS(host, chat_post) || !WS_HOST_HAS(host, command_register)) {
        return WS_ERR_UNSUPPORTED;
    }

    g_host.store(host, std::memory_order_release);

    host->log(host, WS_LOG_INFO, "sample.chat-commands: инициализация");

    host->command_register(host, "info", OnCmdInfo, nullptr);
    host->command_register(host, "listen", OnCmdListen, nullptr);
    host->command_register(host, "time", OnCmdTime, nullptr);

    if (WS_HOST_HAS(host, command_register_raw)) {
        const uint32_t rawRc = host->command_register_raw(host, "/shelp", OnCmdShelp, nullptr);
        if (rawRc != WS_OK) {
            host->log(host, WS_LOG_WARN, "sample.chat-commands: не удалось занять /shelp");
        }
        // Намеренно пробуем зарезервированную команду /help, чтобы продемонстрировать WS_ERR_DENIED.
        const uint32_t conflictRc = host->command_register_raw(host, "/help", OnCmdDeniedDummy, nullptr);
        g_reservedConflictRc.store(conflictRc, std::memory_order_relaxed);
        if (conflictRc == WS_ERR_DENIED) {
            host->log(host, WS_LOG_INFO, "sample.chat-commands: /help ожидаемо отклонён (WS_ERR_DENIED)");
        } else {
            host->log(host, WS_LOG_ERROR, "sample.chat-commands: неожиданный код для /help");
        }
    }

    if (WS_HOST_HAS(host, settings_add_toggle) && WS_HOST_HAS(host, settings_on_event)) {
        host->settings_add_toggle(host, sample_chat::kCtrlListen, "Слушать чат и подсвечивать совпадения", 1);
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }

    SetChatListening(host, true, false);
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    if (g_chatHandle != WS_INVALID_HANDLE && WS_HOST_HAS(host, unsubscribe)) {
        host->unsubscribe(host, g_chatHandle);
        g_chatHandle = WS_INVALID_HANDLE;
    }
    if (WS_HOST_HAS(host, settings_on_event)) {
        host->settings_on_event(host, nullptr, nullptr);
    }
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.chat-commands: выгружен");
    }
}
