// WinCustEngine: owns the settings, the rollback countdown and the tray icon.
// Built a second time with WINCUST_TEST_HOST, which can only reach the test registry key.
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <wtsapi32.h>

#include <filesystem>
#include <memory>
#include <mutex>
#include <string>

#include "accounts.h"
#include "advisor.h"
#include "autostart.h"
#include "bios_rules.h"
#include "engine_service.h"
#include "installed_apps.h"
#include "pipe_server.h"
#include "system_actions.h"
#include "wallpaper_apps.h"
#include "windows_settings.h"
#include "desktop_image.h"
#include "music.h"
#include "restore_point.h"
#include "net.h"
#include "widgets/widget_manager.h"

namespace {

using namespace wincust;

constexpr UINT kMsgTray = WM_APP + 1;
constexpr UINT kMsgRearm = WM_APP + 2;
constexpr UINT kMsgConfig = WM_APP + 3;
constexpr UINT kMsgEdit = WM_APP + 4;
constexpr UINT kMsgMusic = WM_APP + 5;
constexpr UINT kMsgProfile = WM_APP + 6;
constexpr UINT_PTR kTickTimer = 1;
constexpr UINT_PTR kWidgetTimer = 2;
constexpr UINT kTrayId = 1;
enum MenuId : UINT { kMenuOpen = 1, kMenuUndo, kMenuRestore, kMenuExit };

struct App {
    std::mutex mutex;  // guards service: the pipe thread and the window thread both use it
    std::unique_ptr<EngineService> service;
    std::unique_ptr<WidgetManager> widgets;  // window thread only
    std::unique_ptr<MusicService> music;     // has its own lock: downloads must not block the rollback
    HWND window = nullptr;
    UINT taskbarCreated = 0;
    bool tray = true;
};
App g;

// Tells Explorer to pick up changed settings. Runs on a pool thread: broadcasting can take a while.
void CALLBACK broadcastChange(PTP_CALLBACK_INSTANCE, void*) {
    for (const wchar_t* area : {L"ImmersiveColorSet", L"TraySettings"}) {
        SendMessageTimeoutW(HWND_BROADCAST, WM_SETTINGCHANGE, 0, reinterpret_cast<LPARAM>(area),
                            SMTO_ABORTIFHUNG, 200, nullptr);
    }
    SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);  // Explorer windows redraw their file names
}

std::filesystem::path dataDir() {
    PWSTR path = nullptr;
    std::filesystem::path dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path))) dir = path;
    CoTaskMemFree(path);
    return dir.empty() ? dir : dir / L"WinCust";
}

void addTrayIcon() {
    if (!g.tray) return;
    NOTIFYICONDATAW icon{sizeof(icon)};
    icon.hWnd = g.window;
    icon.uID = kTrayId;
    icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    icon.uCallbackMessage = kMsgTray;
    icon.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(1));
    wcscpy_s(icon.szTip, L"WinCust");
    Shell_NotifyIconW(NIM_ADD, &icon);
}

void removeTrayIcon() {
    NOTIFYICONDATAW icon{sizeof(icon)};
    icon.hWnd = g.window;
    icon.uID = kTrayId;
    Shell_NotifyIconW(NIM_DELETE, &icon);
}

void openWindow() {
    std::wstring self(32768, L'\0');
    self.resize(GetModuleFileNameW(nullptr, self.data(), static_cast<DWORD>(self.size())));
    const auto exe = std::filesystem::path(self).parent_path() / L"WinCust.exe";
    ShellExecuteW(nullptr, L"open", exe.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

bool ukrainian() {
    std::lock_guard lock(g.mutex);
    const std::string& language = g.service->config().language;
    if (!language.empty()) return language == "uk";
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_UKRAINIAN;
}

void restoreFromTray() {
    const bool uk = ukrainian();
    ApplyService::RestoreReport report;
    {
        std::lock_guard lock(g.mutex);
        report = g.service->restoreAll(false);
    }
    if (report.done || report.changedOutside.empty()) return;
    const int answer = MessageBoxW(g.window,
                                   uk ? L"Деякі налаштування змінено поза WinCust. Повернути й їх до початкових значень?"
                                      : L"Some settings were changed outside WinCust. Overwrite them with the original values?",
                                   L"WinCust", MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2);
    if (answer != IDYES) return;
    std::lock_guard lock(g.mutex);
    g.service->restoreAll(true);
}

void showMenu() {
    const bool uk = ukrainian();
    const HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, kMenuOpen, uk ? L"Відкрити WinCust" : L"Open WinCust");
    AppendMenuW(menu, MF_STRING, kMenuUndo, uk ? L"Скасувати останню зміну" : L"Undo last change");
    AppendMenuW(menu, MF_STRING, kMenuRestore, uk ? L"Повернути все" : L"Return everything");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kMenuExit, uk ? L"Вийти" : L"Exit");
    {
        std::lock_guard lock(g.mutex);
        EnableMenuItem(menu, kMenuUndo, g.service->needsTick() ? MF_ENABLED : MF_GRAYED);
    }
    POINT at{};
    GetCursorPos(&at);
    SetForegroundWindow(g.window);
    const UINT chosen = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, 0, g.window, nullptr);
    DestroyMenu(menu);

    switch (chosen) {
        case kMenuOpen:
            openWindow();
            break;
        case kMenuUndo: {
            std::lock_guard lock(g.mutex);
            g.service->shutdown();
            break;
        }
        case kMenuRestore:
            restoreFromTray();
            break;
        case kMenuExit:
            DestroyWindow(g.window);
            break;
    }
}

// Called on the window thread when the user dropped a widget at a new place.
void saveWidgetPlace(WidgetId id, int x, int y) {
    std::lock_guard lock(g.mutex);
    Config config = g.service->config();
    config.move(id, x, y);
    g.service->setConfig(config);
}

void applyWidgets() {
    Config config;
    bool hidden = false;
    {
        std::lock_guard lock(g.mutex);
        config = g.service->config();
        hidden = g.service->activeProfile() == "games";
    }
    g.widgets->setHidden(hidden);
    g.widgets->apply(config);
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == g.taskbarCreated && g.taskbarCreated != 0) {
        addTrayIcon();  // Explorer restarted
        return 0;
    }
    switch (message) {
        case kMsgRearm: {
            std::lock_guard lock(g.mutex);
            if (g.service->needsTick()) SetTimer(window, kTickTimer, 250, nullptr);
            return 0;
        }
        case kMsgProfile:
        case kMsgConfig:
            if (g.widgets) applyWidgets();
            return 0;
        case kMsgEdit:
            if (g.widgets) g.widgets->setEditing(wParam != 0);
            return 0;
        case kMsgMusic:
            if (g.widgets) g.widgets->onMusic();
            return 0;
        case WM_DISPLAYCHANGE:
            if (g.widgets) g.widgets->onDisplayChange();
            return 0;
        case WM_TIMECHANGE:
            if (g.widgets) g.widgets->onTimer();
            return 0;
        case WM_WTSSESSION_CHANGE:
            if (g.widgets && wParam == WTS_SESSION_LOCK) g.widgets->setLocked(true);
            if (g.widgets && wParam == WTS_SESSION_UNLOCK) g.widgets->setLocked(false);
            return 0;
        case WM_POWERBROADCAST:
            if (wParam == PBT_POWERSETTINGCHANGE && g.widgets) {
                const auto* setting = reinterpret_cast<const POWERBROADCAST_SETTING*>(lParam);
                if (IsEqualGUID(setting->PowerSetting, GUID_CONSOLE_DISPLAY_STATE) && setting->DataLength >= sizeof(DWORD)) {
                    g.widgets->setDisplayOff(*reinterpret_cast<const DWORD*>(setting->Data) == 0);
                }
            }
            return TRUE;
        case WM_TIMER: {
            if (wParam == kWidgetTimer) {
                if (g.widgets) g.widgets->onTimer();
                return 0;
            }
            std::lock_guard lock(g.mutex);
            g.service->tick();
            if (!g.service->needsTick()) KillTimer(window, kTickTimer);  // no timer while idle
            return 0;
        }
        case kMsgTray:
            if (LOWORD(lParam) == WM_RBUTTONUP) showMenu();
            if (LOWORD(lParam) == WM_LBUTTONDBLCLK) openWindow();
            return 0;
        case WM_ENDSESSION:
            if (wParam) {
                std::lock_guard lock(g.mutex);
                g.service->shutdown();
            }
            return 0;
        case WM_DESTROY:
            WTSUnRegisterSessionNotification(window);
            removeTrayIcon();
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

struct Options {
    RegistryRoot root;
    std::filesystem::path dir;
    std::wstring pipe;
    uint64_t countdownMs = 15000;
};

int runEngine(HINSTANCE instance, Options options) {
    EngineService::Hooks hooks;
    hooks.nowMs = [] { return GetTickCount64(); };
    hooks.countdownMs = options.countdownMs;
    hooks.configChanged = [](const Config&) { PostMessageW(g.window, kMsgConfig, 0, 0); };
    hooks.profileChanged = [](const std::string&) { PostMessageW(g.window, kMsgProfile, 0, 0); };
    hooks.editWidgets = [](bool on) { PostMessageW(g.window, kMsgEdit, on ? 1 : 0, 0); };
#ifndef WINCUST_TEST_HOST
    hooks.settingsChanged = [] { TrySubmitThreadpoolCallback(broadcastChange, nullptr, nullptr); };
    hooks.autostartGet = autostartEnabled;
    hooks.autostartSet = setAutostart;
    hooks.pcInfo = [] { return toJson(readPcInfo()); };
    hooks.advice = [] { return toJson(advise(readPcInfo(), nlohmann::json::parse(kBiosRules))); };
    hooks.installedApps = [] { return toJson(findApps(AppSources::windows())); };
    hooks.accounts = [] {
        auto list = nlohmann::json::array();
        for (const Account& a : listAccounts()) list.push_back({{"name", a.name}, {"current", a.current}});
        return list;
    };
    hooks.uninstallApp = startUninstaller;
    hooks.restartToFirmware = restartToFirmware;
    // Never freed: its thread may still wait for the elevated copy when the engine exits.
    static auto* const restorePoint = new RestorePointRunner();
    hooks.startRestorePoint = [](uint64_t window) { return restorePoint->start(window); };
    hooks.restorePointState = [] { return restorePoint->state(); };
    hooks.wallpaperApps = [] { return toJson(findWallpaperApps(AppSources::windows())); };
    hooks.openWallpaperApp = openWallpaperApp;
    hooks.openLink = openLink;
    hooks.prepareWallpaper = [dir = options.dir](const std::wstring& path) { return prepareWallpaper(dir, path); };
    hooks.desktopPreview = [dir = options.dir] { return writeDesktopPreview(dir); };
    MusicService::Hooks music;
    music.fetch = httpsGet;
    music.spotifyInstalled = spotifyInstalled;
    music.open = openTarget;
    music.allowed = [] {
        std::lock_guard lock(g.mutex);
        return g.service->config().musicOnline;
    };
    g.music = std::make_unique<MusicService>(std::move(music));
#endif
    g.service = std::make_unique<EngineService>(std::move(options.root), std::move(options.dir), std::move(hooks));
    g.service->start();

    WNDCLASSW wc{};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"WinCustEngine";
    if (!RegisterClassW(&wc)) return 1;
    g.taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    // A hidden top-level window: message-only windows do not receive WM_ENDSESSION.
    g.window = CreateWindowExW(WS_EX_TOOLWINDOW, wc.lpszClassName, L"WinCust", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr,
                               instance, nullptr);
    if (!g.window) return 1;

    PipeServer server(std::move(options.pipe), [](const std::string& line) {
        if (g.music && line.size() <= kMaxMessageBytes) {
            const auto message = nlohmann::json::parse(line, nullptr, false);
            if (message.is_object()) {
                if (auto music = g.music->handle(message)) return music->dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
            }
        }
        std::string reply;
        {
            std::lock_guard lock(g.mutex);
            reply = g.service->handleMessage(line);
        }
        PostMessageW(g.window, kMsgRearm, 0, 0);
        return reply;
    }, [] { PostMessageW(g.window, kMsgEdit, 0, 0); });  // a closed window must not leave the widgets movable
    if (!server.start()) {
        DestroyWindow(g.window);
        return 1;
    }
    addTrayIcon();
    g.widgets = std::make_unique<WidgetManager>(instance, g.window, kWidgetTimer, kMsgMusic, saveWidgetPlace);
    applyWidgets();
    WTSRegisterSessionNotification(g.window, NOTIFY_FOR_THIS_SESSION);
    const HPOWERNOTIFY power =
        RegisterPowerSettingNotification(g.window, &GUID_CONSOLE_DISPLAY_STATE, DEVICE_NOTIFY_WINDOW_HANDLE);
    PostMessageW(g.window, kMsgRearm, 0, 0);

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    server.stop();
    if (power) UnregisterPowerSettingNotification(power);
    g.widgets.reset();
    g.service->shutdown();
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
#ifdef WINCUST_TEST_HOST
    if (__argc != 5) return 2;
    const std::wstring prefix = __wargv[1];
    if (!prefix.starts_with(LR"(Software\WinCust\Test\)")) return 3;
    g.tray = false;
    return runEngine(instance, {RegistryRoot(prefix), __wargv[2], __wargv[3], std::stoull(__wargv[4])});
#else
    // For the CI check only: runs the restore point command without UAC. The Rollback tab never uses this.
    if (__argc == 2 && std::wstring_view(__wargv[1]) == L"--restore-point") return runRestorePointNow();

    const std::filesystem::path dir = dataDir();
    const std::wstring pipe = userPipeName();
    if (dir.empty() || pipe.empty()) return 1;

    // Before the folder is deleted: settings back, autostart off, data gone. 2: the engine is still running.
    if (__argc == 2 && std::wstring_view(__wargv[1]) == L"--remove") {
        const HANDLE running = OpenMutexW(SYNCHRONIZE, FALSE, (L"Global\\WinCustEngine-" + currentUserSid()).c_str());
        if (running) {
            CloseHandle(running);
            return 2;
        }
        ApplyService service(RegistryRoot(L"", std::make_shared<WindowsSettings>(dir)), dir, [] { broadcastChange(nullptr, nullptr); });
        if (!service.restoreOriginal(false).done || !setAutostart(false)) return 1;
        std::error_code ec;
        std::filesystem::remove_all(dir, ec);  // safety: --remove deletes only WinCust's own data folder
        return ec ? 1 : 0;
    }

    if (__argc == 2 && std::wstring_view(__wargv[1]) == L"--restore") {
        ApplyService service(RegistryRoot(L"", std::make_shared<WindowsSettings>(dir)), dir, [] { broadcastChange(nullptr, nullptr); });
        return service.restoreOriginal(false).done ? 0 : 1;
    }

    const std::wstring mutexName = L"Global\\WinCustEngine-" + currentUserSid();
    const HANDLE single = CreateMutexW(nullptr, TRUE, mutexName.c_str());
    if (!single || GetLastError() == ERROR_ALREADY_EXISTS) return 0;
    return runEngine(instance, {RegistryRoot(L"", std::make_shared<WindowsSettings>(dir)), dir, pipe, 15000});
#endif
}
