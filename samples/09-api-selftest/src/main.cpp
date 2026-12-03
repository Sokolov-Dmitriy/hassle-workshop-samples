#include <atomic>
#include <cmath>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "rh_workshop_sdk.h"
#include "selftest_logic.hpp"

namespace {

std::atomic<const WsHostV1*> g_host{nullptr};
std::mutex g_mu;
bool g_visible = false;
bool g_pageRegistered = false;
bool g_running = false;
std::vector<sample_selftest::TestCaseResult> g_results;

WsHandle g_evHidden = WS_INVALID_HANDLE;
WsHandle g_testTimer = WS_INVALID_HANDLE;

void RenderReport(const WsHostV1* host)
{
    if (!host || !g_pageRegistered || !WS_HOST_HAS(host, ui_page_eval)) return;
    std::string js;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (!g_visible) return;
        const auto rep = sample_selftest::BuildReport(g_results, g_running);
        js = sample_selftest::BuildRenderScript(rep);
    }
    host->ui_page_eval(host, sample_selftest::kPageId, js.c_str());
}

void RecordResult(const WsHostV1* host, std::string name, bool passed, std::string detail)
{
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_results.push_back({std::move(name), passed, std::move(detail)});
    }
    RenderReport(host);
}

void SetVisible(const WsHostV1* host, bool show)
{
    if (!host || !g_pageRegistered) return;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = show;
    }
    if (show) {
        if (WS_HOST_HAS(host, ui_page_show)) host->ui_page_show(host, sample_selftest::kPageId);
        RenderReport(host);
    } else {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_selftest::kPageId);
    }
}

void DummyCmd(const char*, void*) {}
int DummyHotkey(uint32_t, uint32_t, void*) { return 0; }
void DummyHttp(const WsHttpResponse*, void*) {}
void DummyAuthorMsg(const char*, const char*, const char*, void*) {}

bool CheckAllHostFieldsPresent(const WsHostV1* h)
{
    return WS_HOST_HAS(h, log) &&
           WS_HOST_HAS(h, get_data_dir) &&
           WS_HOST_HAS(h, unsubscribe) &&
           WS_HOST_HAS(h, chat_subscribe) &&
           WS_HOST_HAS(h, chat_post) &&
           WS_HOST_HAS(h, command_register) &&
           WS_HOST_HAS(h, command_register_raw) &&
           WS_HOST_HAS(h, send_command) &&
           WS_HOST_HAS(h, ui_subscribe) &&
           WS_HOST_HAS(h, ui_execute) &&
           WS_HOST_HAS(h, session_info) &&
           WS_HOST_HAS(h, event_subscribe) &&
           WS_HOST_HAS(h, task_post) &&
           WS_HOST_HAS(h, task_timer) &&
           WS_HOST_HAS(h, http_request) &&
           WS_HOST_HAS(h, settings_add_button) &&
           WS_HOST_HAS(h, settings_add_toggle) &&
           WS_HOST_HAS(h, settings_add_slider) &&
           WS_HOST_HAS(h, settings_set) &&
           WS_HOST_HAS(h, settings_on_event) &&
           WS_HOST_HAS(h, position_subscribe) &&
           WS_HOST_HAS(h, ui_page_register) &&
           WS_HOST_HAS(h, ui_page_unregister) &&
           WS_HOST_HAS(h, ui_page_show) &&
           WS_HOST_HAS(h, ui_page_hide) &&
           WS_HOST_HAS(h, ui_page_eval) &&
           WS_HOST_HAS(h, ui_page_on_event) &&
           WS_HOST_HAS(h, game_is_focused) &&
           WS_HOST_HAS(h, window_is_open) &&
           WS_HOST_HAS(h, ui_page_set_options) &&
           WS_HOST_HAS(h, hotkey_register) &&
           WS_HOST_HAS(h, clipboard_read) &&
           WS_HOST_HAS(h, send_client_event) &&
           WS_HOST_HAS(h, prefs_get_str) &&
           WS_HOST_HAS(h, prefs_set_str) &&
           WS_HOST_HAS(h, prefs_get_num) &&
           WS_HOST_HAS(h, prefs_set_num) &&
           WS_HOST_HAS(h, prefs_remove) &&
           WS_HOST_HAS(h, author_get_data_dir) &&
           WS_HOST_HAS(h, author_publish) &&
           WS_HOST_HAS(h, author_subscribe) &&
           WS_HOST_HAS(h, clipboard_write) &&
           WS_HOST_HAS(h, notify_toast) &&
           WS_HOST_HAS(h, author_is_loaded) &&
           WS_HOST_HAS(h, notify_ex) &&
           WS_HOST_HAS(h, notify_dismiss);
}

void RunSyncGameThreadSuite(const WsHostV1* host, bool insidePageEvent)
{
    // 1. Таблица хоста (все 46 функций)
    RecordResult(host, "WsHostV1: ABI и все 46 полей WS_HOST_HAS",
                 host->sdk_abi >= WS_SDK_ABI && CheckAllHostFieldsPresent(host),
                 "sdk_abi=" + std::to_string(host->sdk_abi));

    // 2. log
    host->log(host, WS_LOG_INFO, "sample.selftest: старт автотеста (INFO)");
    RecordResult(host, "log(INFO)", true, "запись выполнена");

    // 3. get_data_dir (WS_ERR_BUFFER + WS_OK)
    {
        char tiny[1]{};
        size_t need = 0;
        const uint32_t rc1 = host->get_data_dir(host, tiny, sizeof(tiny), &need);
        bool ok = (rc1 == WS_ERR_BUFFER && need > 0);
        if (ok) {
            std::string buf(need, '\0');
            size_t got = 0;
            const uint32_t rc2 = host->get_data_dir(host, buf.data(), buf.size() + 1, &got);
            ok = (rc2 == WS_OK && got == need);
        }
        RecordResult(host, "get_data_dir (WS_ERR_BUFFER -> WS_OK)", ok,
                     "len=" + std::to_string(need));
    }

    // 4. author_get_data_dir (WS_ERR_BUFFER + WS_OK)
    {
        char tiny[1]{};
        size_t need = 0;
        const uint32_t rc1 = host->author_get_data_dir(host, tiny, sizeof(tiny), &need);
        bool ok = (rc1 == WS_ERR_BUFFER && need > 0);
        if (ok) {
            std::string buf(need, '\0');
            size_t got = 0;
            const uint32_t rc2 = host->author_get_data_dir(host, buf.data(), buf.size() + 1, &got);
            ok = (rc2 == WS_OK && got == need);
        }
        RecordResult(host, "author_get_data_dir (WS_ERR_BUFFER -> WS_OK)", ok,
                     "len=" + std::to_string(need));
    }

    // 5. session_info (WS_ERR_ARGUMENT + WS_OK)
    {
        WsSessionInfo bad{};
        bad.struct_size = 4;
        const uint32_t rcBad = host->session_info(host, &bad);

        WsSessionInfo good{};
        good.struct_size = sizeof(good);
        const uint32_t rcGood = host->session_info(host, &good);
        const bool ok = (rcBad == WS_ERR_ARGUMENT && rcGood == WS_OK);
        RecordResult(host, "session_info (WS_ERR_ARGUMENT -> WS_OK)", ok,
                     "server=" + std::to_string(good.server));
    }

    // 6. game_is_focused / window_is_open
    {
        const int f = host->game_is_focused(host);
        const int w = host->window_is_open(host, "Hud");
        RecordResult(host, "game_is_focused / window_is_open",
                     (f == 0 || f == 1) && (w == 0 || w == 1),
                     "focus=" + std::to_string(f) + ", Hud=" + std::to_string(w));
    }

    // 7. prefs_* (NOT_FOUND, BUFFER, STATE, set/get/NULL/remove)
    {
        host->prefs_remove(host, "_st_str");
        host->prefs_remove(host, "_st_num");
        char buf[32]{};
        size_t len = 0;
        const uint32_t rcMiss = host->prefs_get_str(host, "_st_str", buf, sizeof(buf), &len);
        const uint32_t rcSetS = host->prefs_set_str(host, "_st_str", "проверка");
        char smallBuf[2]{};
        const uint32_t rcSmall = host->prefs_get_str(host, "_st_str", smallBuf, sizeof(smallBuf), &len);
        const uint32_t rcGetS = host->prefs_get_str(host, "_st_str", buf, sizeof(buf), &len);
        const std::string gotStr = (rcGetS == WS_OK) ? std::string(buf, len) : std::string();
        double numOut = 0.0;
        const uint32_t rcWrongNum = host->prefs_get_num(host, "_st_str", &numOut);
        const uint32_t rcSetN = host->prefs_set_num(host, "_st_num", 42.5);
        const uint32_t rcGetN = host->prefs_get_num(host, "_st_num", &numOut);
        const double gotNum = numOut;
        const uint32_t rcWrongStr = host->prefs_get_str(host, "_st_num", buf, sizeof(buf), &len);
        const uint32_t rcDelNull = host->prefs_set_str(host, "_st_str", nullptr);
        const uint32_t rcAfterDelS = host->prefs_get_str(host, "_st_str", buf, sizeof(buf), &len);
        const uint32_t rcRemN = host->prefs_remove(host, "_st_num");
        const uint32_t rcAfterRemN = host->prefs_get_num(host, "_st_num", &numOut);
        const uint32_t rcRemAgain = host->prefs_remove(host, "_st_num");

        const bool ok = (rcMiss == WS_ERR_NOT_FOUND) &&
                        (rcSetS == WS_OK) &&
                        (rcSmall == WS_ERR_BUFFER) &&
                        (rcGetS == WS_OK && gotStr == "проверка") &&
                        (rcWrongNum == WS_ERR_STATE) &&
                        (rcSetN == WS_OK && rcGetN == WS_OK && std::abs(gotNum - 42.5) < 0.001) &&
                        (rcWrongStr == WS_ERR_STATE) &&
                        (rcDelNull == WS_OK && rcAfterDelS == WS_ERR_NOT_FOUND) &&
                        (rcRemN == WS_OK && rcAfterRemN == WS_ERR_NOT_FOUND && rcRemAgain == WS_OK);
        const std::string detail = ok
            ? "все коды совпали"
            : ("miss=" + std::to_string(rcMiss) +
               " setS=" + std::to_string(rcSetS) +
               " small=" + std::to_string(rcSmall) +
               " getS=" + std::to_string(rcGetS) +
               " wNum=" + std::to_string(rcWrongNum) +
               " setN=" + std::to_string(rcSetN) +
               " getN=" + std::to_string(rcGetN) +
               " wStr=" + std::to_string(rcWrongStr) +
               " delN=" + std::to_string(rcDelNull) +
               " afterS=" + std::to_string(rcAfterDelS) +
               " remN=" + std::to_string(rcRemN) +
               " afterN=" + std::to_string(rcAfterRemN) +
               " remAgain=" + std::to_string(rcRemAgain));
        RecordResult(host, "prefs_* (NOT_FOUND, BUFFER, STATE, NULL, remove)", ok, detail);
    }

    // 8. command_register_raw("/help") -> WS_ERR_DENIED
    {
        const uint32_t rc = host->command_register_raw(host, "/help", DummyCmd, nullptr);
        RecordResult(host, "command_register_raw('/help') -> WS_ERR_DENIED",
                     rc == WS_ERR_DENIED, "код=" + std::to_string(rc));
    }

    // 9. hotkey_register + unsubscribe
    {
        WsHandle hk = WS_INVALID_HANDLE;
        const uint32_t rc1 = host->hotkey_register(host, 0x78 /*F9*/, WS_MOD_ALT | WS_MOD_SHIFT,
                                                   DummyHotkey, nullptr, &hk);
        const uint32_t rc2 = (hk != WS_INVALID_HANDLE) ? host->unsubscribe(host, hk) : WS_ERR_ARGUMENT;
        RecordResult(host, "hotkey_register + unsubscribe",
                     rc1 == WS_OK && rc2 == WS_OK,
                     "reg=" + std::to_string(rc1) + ", unsub=" + std::to_string(rc2));
    }

    // 10. clipboard_write + clipboard_read внутри ws_page_cb (с восстановлением буфера)
    if (insidePageEvent) {
        std::string savedClip;
        bool hadSaved = false;
        char probe[1]{};
        size_t need = 0;
        const uint32_t rcProbe = host->clipboard_read(host, probe, sizeof(probe), &need);
        if (rcProbe == WS_ERR_BUFFER && need > 0 && need <= 4096) {
            savedClip.resize(need, '\0');
            size_t got = 0;
            if (host->clipboard_read(host, savedClip.data(), savedClip.size() + 1, &got) == WS_OK) {
                savedClip.resize(got);
                hadSaved = true;
            }
        }

        const uint32_t rcW = host->clipboard_write(host, "ws_selftest_clip_123");
        char readBack[64]{};
        size_t rbLen = 0;
        const uint32_t rcR = host->clipboard_read(host, readBack, sizeof(readBack), &rbLen);

        if (hadSaved) {
            host->clipboard_write(host, savedClip.c_str());
        } else {
            host->clipboard_write(host, "");
        }

        const bool ok = (rcW == WS_OK && rcR == WS_OK &&
                         std::string_view(readBack, rbLen) == "ws_selftest_clip_123");
        RecordResult(host, "clipboard_write + clipboard_read (внутри ws_page_cb)", ok,
                     "write=" + std::to_string(rcW) + ", read=" + std::to_string(rcR));
    }

    // 11. send_client_event незаявленное -> WS_ERR_DENIED
    {
        const uint32_t rc = host->send_client_event(host, "UndeclaredSelftestEvent", "[]");
        RecordResult(host, "send_client_event (незаявленное -> WS_ERR_DENIED)",
                     rc == WS_ERR_DENIED, "код=" + std::to_string(rc));
    }

    // 12. http_request из игрового потока -> WS_ERR_STATE
    {
        WsHttpRequest req{};
        req.struct_size = sizeof(req);
        req.method = "GET";
        req.url = "https://httpbin.org/get";
        const uint32_t rc = host->http_request(host, &req, DummyHttp, nullptr);
        RecordResult(host, "http_request из игрового потока -> WS_ERR_STATE",
                     rc == WS_ERR_STATE, "код=" + std::to_string(rc));
    }

    // 13. notify_toast + notify_ex + notify_dismiss
    {
        const uint32_t rcT = host->notify_toast(host, "Автотест", "Проверка notify_toast.", WS_TOAST_INFO);
        WsNotification n{};
        n.struct_size = sizeof(n);
        n.kind = WS_TOAST_INFO;
        n.style = WS_NOTIFY_COMPACT;
        n.progress = 50;
        n.tag = "selftest_prog";
        n.title = "Автотест прогресса";
        n.text = "Проверка notify_ex";
        n.badge = "ТЕСТ";
        const uint32_t rcEx = host->notify_ex(host, &n);
        const uint32_t rcDis = host->notify_dismiss(host, "selftest_prog");
        RecordResult(host, "notify_toast + notify_ex(progress) + notify_dismiss",
                     rcT == WS_OK && rcEx == WS_OK && rcDis == WS_OK,
                     "toast=" + std::to_string(rcT) + ", ex=" + std::to_string(rcEx) +
                         ", dismiss=" + std::to_string(rcDis));
    }

    // 14. ui_page_register / ui_page_set_options / ui_page_unregister временной страницы
    {
        const uint32_t rcReg = host->ui_page_register(host, "selftest_tmp_page", "<div>tmp</div>");
        const uint32_t rcOpt = host->ui_page_set_options(host, "selftest_tmp_page", WS_PAGE_OPT_NONE);
        const uint32_t rcUnreg = host->ui_page_unregister(host, "selftest_tmp_page");
        RecordResult(host, "ui_page_register / set_options / unregister",
                     rcReg == WS_OK && rcOpt == WS_OK && rcUnreg == WS_OK,
                     "reg=" + std::to_string(rcReg) + ", unreg=" + std::to_string(rcUnreg));
    }
}

void FinishWorkerSuite(const WsHostV1* host)
{
    {
        std::lock_guard<std::mutex> lk(g_mu);
        g_running = false;
    }
    RenderReport(host);
}

void OnWorkerTimerCheck(void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;
    WsHandle h = WS_INVALID_HANDLE;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        h = g_testTimer;
        g_testTimer = WS_INVALID_HANDLE;
    }
    uint32_t rcUnsub = WS_ERR_ARGUMENT;
    if (h != WS_INVALID_HANDLE && WS_HOST_HAS(host, unsubscribe)) {
        rcUnsub = host->unsubscribe(host, h);
    }
    RecordResult(host, "task_timer + unsubscribe на воркере",
                 rcUnsub == WS_OK, "unsub=" + std::to_string(rcUnsub));
    FinishWorkerSuite(host);
}

void RunWorkerSuite(void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;

    // 15. clipboard_read вне ws_page_cb -> WS_ERR_DENIED
    {
        char buf[16]{};
        size_t len = 0;
        const uint32_t rc = host->clipboard_read(host, buf, sizeof(buf), &len);
        RecordResult(host, "clipboard_read на воркере -> WS_ERR_DENIED",
                     rc == WS_ERR_DENIED, "код=" + std::to_string(rc));
    }

    // 16. http_request на запрещённый домен -> WS_ERR_DENIED
    {
        WsHttpRequest req{};
        req.struct_size = sizeof(req);
        req.method = "GET";
        req.url = "https://example.com/";
        const uint32_t rc = host->http_request(host, &req, DummyHttp, nullptr);
        RecordResult(host, "http_request вне allowlist -> WS_ERR_DENIED",
                     rc == WS_ERR_DENIED, "код=" + std::to_string(rc));
    }

    // 17. author_is_loaded, author_subscribe, author_publish, unsubscribe (отдельный топик)
    {
        const int loaded = host->author_is_loaded(host, "sample.selftest");
        WsHandle sub = WS_INVALID_HANDLE;
        const uint32_t rcS = host->author_subscribe(host, "selftest_ping", DummyAuthorMsg, nullptr, &sub);
        const uint32_t rcP = host->author_publish(host, "selftest_ping", "ok", WS_IPC_NONE);
        const uint32_t rcU = (sub != WS_INVALID_HANDLE) ? host->unsubscribe(host, sub) : WS_ERR_ARGUMENT;
        RecordResult(host, "author_* (subscribe / publish / is_loaded / unsubscribe)",
                     (loaded == 0 || loaded == 1) && rcS == WS_OK && rcP == WS_OK && rcU == WS_OK,
                     "loaded=" + std::to_string(loaded) + ", pub=" + std::to_string(rcP));
    }

    // 18. task_timer: интервал < 1000 мс -> WS_ERR_ARGUMENT, затем рабочий таймер на 1000 мс
    {
        WsHandle badTh = WS_INVALID_HANDLE;
        const uint32_t rcBad = host->task_timer(host, 500, OnWorkerTimerCheck, nullptr, &badTh);
        RecordResult(host, "task_timer(500мс) -> WS_ERR_ARGUMENT",
                     rcBad == WS_ERR_ARGUMENT, "код=" + std::to_string(rcBad));

        WsHandle th = WS_INVALID_HANDLE;
        const uint32_t rc = host->task_timer(host, 1000, OnWorkerTimerCheck, nullptr, &th);
        if (rc == WS_OK) {
            std::lock_guard<std::mutex> lk(g_mu);
            g_testTimer = th;
        } else {
            RecordResult(host, "task_timer + unsubscribe на воркере", false,
                         "task_timer вернул код " + std::to_string(rc));
            FinishWorkerSuite(host);
        }
    }
}

void StartFullSelftest(const WsHostV1* host, bool insidePageEvent)
{
    if (!host) return;
    {
        std::lock_guard<std::mutex> lk(g_mu);
        if (g_running) return;
        g_running = true;
        g_results.clear();
    }
    RunSyncGameThreadSuite(host, insidePageEvent);
    if (WS_HOST_HAS(host, task_post)) {
        const uint32_t rc = host->task_post(host, RunWorkerSuite, nullptr);
        if (rc != WS_OK) {
            RecordResult(host, "task_post", false, "код=" + std::to_string(rc));
            FinishWorkerSuite(host);
        }
    } else {
        FinishWorkerSuite(host);
    }
}

void OnPageEvent(const char* page_id, const char* event, const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !page_id || !event) return;
    if (std::strcmp(page_id, sample_selftest::kPageId) != 0) return;

    const std::string_view ev(event);
    if (ev == "close") {
        SetVisible(host, false);
        return;
    }
    if (ev == "clear") {
        {
            std::lock_guard<std::mutex> lk(g_mu);
            if (!g_running) g_results.clear();
        }
        RenderReport(host);
        return;
    }
    if (ev == "run_all") {
        StartFullSelftest(host, true);
    }
}

void OnPageHidden(uint32_t event, const char* payload, void*)
{
    if (event == WS_EV_PAGE_HIDDEN && payload && std::strcmp(payload, sample_selftest::kPageId) == 0) {
        std::lock_guard<std::mutex> lk(g_mu);
        g_visible = false;
    }
}

void OnSettingsEvent(const char* control_id, double, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host || !control_id) return;
    if (std::strcmp(control_id, sample_selftest::kCtrlOpen) == 0) {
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
    SetVisible(host, true);
}

void OnCmdRun(const char*, void*)
{
    const WsHostV1* host = g_host.load(std::memory_order_acquire);
    if (!host) return;
    SetVisible(host, true);
    StartFullSelftest(host, false);
}

} // namespace

extern "C" __declspec(dllexport) uint32_t WorkshopPluginInit(const WsHostV1* host)
{
    if (!host || host->sdk_abi < WS_SDK_ABI || host->struct_size < sizeof(WsHostV1)) {
        return WS_ERR_UNSUPPORTED;
    }
    if (!WS_HOST_HAS(host, ui_page_register) || !WS_HOST_HAS(host, ui_page_on_event)) {
        return WS_ERR_UNSUPPORTED;
    }

    g_host.store(host, std::memory_order_release);

    const std::string html = sample_selftest::PageHtml();
    const uint32_t rc = host->ui_page_register(host, sample_selftest::kPageId, html.c_str());
    if (rc != WS_OK) return rc;
    g_pageRegistered = true;

    host->ui_page_set_options(host, sample_selftest::kPageId,
                              WS_PAGE_OPT_INTERACTIVE | WS_PAGE_OPT_ESC_CLOSE);
    host->ui_page_on_event(host, OnPageEvent, nullptr);

    if (WS_HOST_HAS(host, event_subscribe)) {
        host->event_subscribe(host, WS_EV_PAGE_HIDDEN, OnPageHidden, nullptr, &g_evHidden);
    }
    if (WS_HOST_HAS(host, settings_add_button) && WS_HOST_HAS(host, settings_on_event)) {
        host->settings_add_button(host, sample_selftest::kCtrlOpen, "Открыть окно автотеста SDK");
        host->settings_on_event(host, OnSettingsEvent, nullptr);
    }
    if (WS_HOST_HAS(host, command_register)) {
        host->command_register(host, "run", OnCmdRun, nullptr);
    }
    if (WS_HOST_HAS(host, command_register_raw)) {
        host->command_register_raw(host, "/sselftest", OnCmdOpen, nullptr);
    }
    if (WS_HOST_HAS(host, log)) {
        host->log(host, WS_LOG_INFO, "sample.selftest: инициализирован (/sselftest)");
    }
    return WS_OK;
}

extern "C" __declspec(dllexport) void WorkshopPluginShutdown(void)
{
    const WsHostV1* host = g_host.exchange(nullptr, std::memory_order_acq_rel);
    if (!host) return;

    if (WS_HOST_HAS(host, notify_dismiss)) {
        host->notify_dismiss(host, nullptr);
    }
    if (WS_HOST_HAS(host, unsubscribe)) {
        WsHandle t = WS_INVALID_HANDLE;
        {
            std::lock_guard<std::mutex> lk(g_mu);
            t = g_testTimer;
            g_testTimer = WS_INVALID_HANDLE;
        }
        if (t != WS_INVALID_HANDLE) host->unsubscribe(host, t);
        if (g_evHidden != WS_INVALID_HANDLE) {
            host->unsubscribe(host, g_evHidden);
            g_evHidden = WS_INVALID_HANDLE;
        }
    }
    if (WS_HOST_HAS(host, settings_on_event)) host->settings_on_event(host, nullptr, nullptr);
    if (WS_HOST_HAS(host, ui_page_on_event)) host->ui_page_on_event(host, nullptr, nullptr);
    if (g_pageRegistered) {
        if (WS_HOST_HAS(host, ui_page_hide)) host->ui_page_hide(host, sample_selftest::kPageId);
        if (WS_HOST_HAS(host, ui_page_unregister)) host->ui_page_unregister(host, sample_selftest::kPageId);
        g_pageRegistered = false;
    }
}
