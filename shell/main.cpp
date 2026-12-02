// WinCust: the window. It shows the local page in WebView2 and passes messages to the engine. It changes nothing itself.
#include <windows.h>
#include <ole2.h>  // not part of the lean windows.h, WebView2.h needs it
#include <WebView2.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl.h>

#include <condition_variable>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include <nlohmann/json.hpp>

#include "engine_client.h"
#include "engine_service.h"
#include "pipe_server.h"

namespace {

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

constexpr wchar_t kClassName[] = L"WinCustWindow";
constexpr wchar_t kHost[] = L"wincust.example";  // reserved name, never resolved on the network
constexpr wchar_t kOrigin[] = L"https://wincust.example/";
constexpr wchar_t kDesktopHost[] = L"desktop.wincust.example";  // only the small wallpaper copy
constexpr UINT kMsgReply = WM_APP + 1;

std::filesystem::path exeDir() {
    std::wstring path(32768, L'\0');
    path.resize(GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size())));
    return std::filesystem::path(path).parent_path();
}

std::filesystem::path enginePath() {
    return exeDir() / L"WinCustEngine.exe";
}

std::filesystem::path dataDir() {
    PWSTR path = nullptr;
    std::filesystem::path dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path))) dir = path;
    CoTaskMemFree(path);
    return dir / L"WinCust";
}

// The file dialog belongs to the window, so the page never gets to name a file itself.
std::optional<std::wstring> pickPicture(HWND owner) {
    Microsoft::WRL::ComPtr<IFileOpenDialog> dialog;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) return std::nullopt;
    const COMDLG_FILTERSPEC types[] = {{L"Pictures", L"*.jpg;*.jpeg;*.png;*.bmp"}};
    dialog->SetFileTypes(1, types);
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    Microsoft::WRL::ComPtr<IShellItem> item;
    PWSTR path = nullptr;
    if (FAILED(dialog->Show(owner)) || FAILED(dialog->GetResult(&item)) || FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
        return std::nullopt;
    }
    std::wstring result = path;
    CoTaskMemFree(path);
    return result;
}

std::filesystem::path webViewDir() {
    PWSTR path = nullptr;
    std::filesystem::path dir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &path))) dir = path;
    CoTaskMemFree(path);
    return dir / L"WinCust" / L"webview";
}

bool startEngine() {
    const auto path = enginePath();
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(path.c_str(), nullptr, nullptr, nullptr, FALSE, 0, nullptr, exeDir().c_str(), &si, &pi)) return false;
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

bool isOurEngine(DWORD pid) {
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    std::wstring path(32768, L'\0');
    DWORD size = static_cast<DWORD>(path.size());
    const BOOL ok = QueryFullProcessImageNameW(process, 0, path.data(), &size);
    CloseHandle(process);
    if (!ok) return false;
    path.resize(size);
    std::error_code ec;
    return std::filesystem::equivalent(path, enginePath(), ec) && !ec;
}

std::string toUtf8(const std::wstring& text) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
    return out;
}

std::wstring toWide(const std::string& text) {
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
    return out;
}

// Talks to the engine on its own thread, so the window never waits.
std::wstring processPath(DWORD pid) {
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return {};
    std::wstring path(32768, L'\0');
    DWORD size = static_cast<DWORD>(path.size());
    const BOOL ok = QueryFullProcessImageNameW(process, 0, path.data(), &size);
    CloseHandle(process);
    path.resize(ok ? size : 0);
    return path;
}

// The page hears why there is no reply right away, instead of waiting for its own timeout.
// otherCopy: another WinCust (often one started from a different folder) holds the engine pipe.
std::optional<std::string> failure(const std::string& line, const wincust::EngineClient& client) {
    const auto message = nlohmann::json::parse(line, nullptr, false);
    if (!message.is_object() || !message.contains("id")) return std::nullopt;
    nlohmann::json reply = {{"id", message.at("id")}, {"ok", false}, {"error", "engine"}};
    if (client.problem() == wincust::EngineClient::Problem::OtherCopy) {
        reply["error"] = "otherCopy";
        reply["path"] = toUtf8(processPath(client.otherPid()));
    }
    return reply.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
}

class Worker {
public:
    explicit Worker(HWND window) : window_(window), thread_([this] { run(); }) {}
    ~Worker() {
        {
            std::lock_guard lock(mutex_);
            stop_ = true;
        }
        wake_.notify_one();
        // The thread may sit in a blocking read of a silent engine.
        while (WaitForSingleObject(thread_.native_handle(), 50) == WAIT_TIMEOUT) CancelSynchronousIo(thread_.native_handle());
        thread_.join();
    }
    void post(std::string line) {
        {
            std::lock_guard lock(mutex_);
            if (queue_.size() >= 64) return;  // the page gets a timeout instead of filling the memory
            queue_.push_back(std::move(line));
        }
        wake_.notify_one();
    }

private:
    void run() {
        wincust::EngineClient client({wincust::userPipeName(), startEngine, isOurEngine, 5000});
        for (;;) {
            std::string line;
            {
                std::unique_lock lock(mutex_);
                wake_.wait(lock, [this] { return stop_ || !queue_.empty(); });
                if (stop_) return;
                line = std::move(queue_.front());
                queue_.pop_front();
            }
            auto reply = client.request(line);
            if (!reply) reply = failure(line, client);
            if (!reply) continue;
            auto text = std::make_unique<std::wstring>(toWide(*reply));
            if (PostMessageW(window_, kMsgReply, 0, reinterpret_cast<LPARAM>(text.get()))) text.release();
        }
    }

    HWND window_;
    std::mutex mutex_;
    std::condition_variable wake_;
    std::deque<std::string> queue_;
    bool stop_ = false;
    std::thread thread_;
};

struct Shell {
    HWND window = nullptr;
    ComPtr<ICoreWebView2Controller> controller;
    ComPtr<ICoreWebView2> web;
    std::unique_ptr<Worker> worker;
};
Shell g;

void failAndClose(const wchar_t* text) {
    MessageBoxW(g.window, text, L"WinCust", MB_OK | MB_ICONERROR);
    DestroyWindow(g.window);
}

bool isOurPage(LPCWSTR uri) {
    return uri && std::wstring_view(uri).starts_with(kOrigin);
}

HRESULT lockDown() {
    ComPtr<ICoreWebView2Settings> settings;
    HRESULT hr = g.web->get_Settings(&settings);
    if (FAILED(hr)) return hr;
#ifdef NDEBUG
    settings->put_AreDevToolsEnabled(FALSE);
#endif
    settings->put_AreDefaultContextMenusEnabled(FALSE);
    settings->put_AreDefaultScriptDialogsEnabled(FALSE);
    settings->put_AreHostObjectsAllowed(FALSE);
    settings->put_IsStatusBarEnabled(FALSE);
    settings->put_IsZoomControlEnabled(FALSE);
    ComPtr<ICoreWebView2Settings3> settings3;
    if (SUCCEEDED(settings.As(&settings3))) settings3->put_AreBrowserAcceleratorKeysEnabled(FALSE);
    ComPtr<ICoreWebView2Settings4> settings4;
    if (SUCCEEDED(settings.As(&settings4))) {
        settings4->put_IsPasswordAutosaveEnabled(FALSE);
        settings4->put_IsGeneralAutofillEnabled(FALSE);
    }
    ComPtr<ICoreWebView2Settings8> settings8;
    // The page is local, so no address has to be sent to a reputation service.
    if (SUCCEEDED(settings.As(&settings8))) settings8->put_IsReputationCheckingRequired(FALSE);

    EventRegistrationToken token{};
    hr = g.web->add_NavigationStarting(
        Callback<ICoreWebView2NavigationStartingEventHandler>(
            [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                LPWSTR uri = nullptr;
                args->get_Uri(&uri);
                if (!isOurPage(uri)) args->put_Cancel(TRUE);
                CoTaskMemFree(uri);
                return S_OK;
            })
            .Get(),
        &token);
    if (FAILED(hr)) return hr;
    hr = g.web->add_NewWindowRequested(
        Callback<ICoreWebView2NewWindowRequestedEventHandler>(
            [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) -> HRESULT { return args->put_Handled(TRUE); })
            .Get(),
        &token);
    if (FAILED(hr)) return hr;
    hr = g.web->add_PermissionRequested(
        Callback<ICoreWebView2PermissionRequestedEventHandler>(
            [](ICoreWebView2*, ICoreWebView2PermissionRequestedEventArgs* args) -> HRESULT {
                return args->put_State(COREWEBVIEW2_PERMISSION_STATE_DENY);
            })
            .Get(),
        &token);
    if (FAILED(hr)) return hr;
    ComPtr<ICoreWebView2_4> web4;
    hr = g.web.As(&web4);
    if (FAILED(hr)) return hr;
    hr = web4->add_DownloadStarting(
        Callback<ICoreWebView2DownloadStartingEventHandler>(
            [](ICoreWebView2*, ICoreWebView2DownloadStartingEventArgs* args) -> HRESULT { return args->put_Cancel(TRUE); })
            .Get(),
        &token);
    if (FAILED(hr)) return hr;
    hr = g.web->add_WebMessageReceived(
        Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                LPWSTR source = nullptr;
                LPWSTR text = nullptr;
                args->get_Source(&source);
                if (isOurPage(source) && SUCCEEDED(args->TryGetWebMessageAsString(&text)) && text && g.worker) {
                    const std::string line = toUtf8(text);
                    const auto message = nlohmann::json::parse(line, nullptr, false);
                    const std::string cmd = message.is_object() ? message.value("cmd", std::string()) : std::string();
                    if (cmd == "setWallpaper") {
                        // Only the window program names the file, after the user picked it in its own dialog.
                    } else if (cmd == "pickWallpaper") {
                        const auto id = message.value("id", nlohmann::json());
                        if (const auto picked = pickPicture(g.window)) {
                            g.worker->post(nlohmann::json{{"id", id}, {"cmd", "setWallpaper"}, {"path", toUtf8(*picked)}}.dump());
                        } else if (g.web) {
                            g.web->PostWebMessageAsString(toWide(nlohmann::json{{"id", id}, {"ok", false}, {"error", "cancelled"}}.dump()).c_str());
                        }
                    } else if (cmd == "restorePoint") {
                        // The UAC prompt is owned by this window; from the engine alone it would open minimized.
                        nlohmann::json withOwner = message;
                        withOwner["window"] = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(g.window));
                        g.worker->post(withOwner.dump());
                    } else {
                        g.worker->post(line);
                    }
                }
                CoTaskMemFree(source);
                CoTaskMemFree(text);
                return S_OK;
            })
            .Get(),
        &token);
    if (FAILED(hr)) return hr;

    ComPtr<ICoreWebView2_3> web3;
    hr = g.web.As(&web3);
    if (FAILED(hr)) return hr;
    std::error_code ec;
    std::filesystem::create_directories(dataDir() / L"preview", ec);
    hr = web3->SetVirtualHostNameToFolderMapping(kDesktopHost, (dataDir() / L"preview").c_str(),
                                                COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);
    if (FAILED(hr)) return hr;
    return web3->SetVirtualHostNameToFolderMapping(kHost, (exeDir() / L"ui").c_str(),
                                                   COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_DENY_CORS);
}

void resize() {
    if (!g.controller) return;
    RECT bounds{};
    GetClientRect(g.window, &bounds);
    g.controller->put_Bounds(bounds);
}

HRESULT controllerReady(HRESULT result, ICoreWebView2Controller* controller) {
    if (FAILED(result) || !controller || !g.window) {
        if (g.window) failAndClose(L"WebView2 could not start.");
        return S_OK;
    }
    g.controller = controller;
    if (FAILED(controller->get_CoreWebView2(&g.web)) || FAILED(lockDown())) {
        // Without every restriction in place the page is not shown.
        failAndClose(L"WebView2 is too old for WinCust. Update the WebView2 Runtime.");
        return S_OK;
    }
    resize();
    g.web->Navigate((std::wstring(kOrigin) + L"index.html").c_str());
    return S_OK;
}

void createWebView() {
    const auto data = webViewDir();
    const HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, data.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
                if (FAILED(result) || !environment || !g.window) {
                    if (g.window) failAndClose(L"The WebView2 Runtime is missing.");
                    return S_OK;
                }
                return environment->CreateCoreWebView2Controller(
                    g.window, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(controllerReady).Get());
            })
            .Get());
    if (FAILED(hr)) failAndClose(L"The WebView2 Runtime is missing.");
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
        case WM_SIZE:
            resize();
            if (g.controller) g.controller->put_IsVisible(wParam != SIZE_MINIMIZED);
            return 0;
        case WM_GETMINMAXINFO:
            reinterpret_cast<MINMAXINFO*>(lParam)->ptMinTrackSize = {MulDiv(900, GetDpiForWindow(window), 96),
                                                                    MulDiv(560, GetDpiForWindow(window), 96)};
            return 0;
        case WM_DPICHANGED: {
            const auto* r = reinterpret_cast<const RECT*>(lParam);
            SetWindowPos(window, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case kMsgReply: {
            const std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(lParam));
            if (g.web) g.web->PostWebMessageAsString(text->c_str());
            return 0;
        }
        case WM_DESTROY:
            if (g.controller) g.controller->Close();
            g.web.Reset();
            g.controller.Reset();
            g.window = nullptr;
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(window, message, wParam, lParam);
    }
}

}  // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    const HANDLE single = CreateMutexW(nullptr, TRUE, L"Local\\WinCustWindow");
    if (!single || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (const HWND other = FindWindowW(kClassName, nullptr)) {
            if (IsIconic(other)) ShowWindow(other, SW_RESTORE);
            SetForegroundWindow(other);
        }
        return 0;
    }
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) return 1;

    WNDCLASSW wc{};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    wc.hbrBackground = CreateSolidBrush(RGB(0x17, 0x19, 0x1c));
    wc.lpszClassName = kClassName;
    if (!RegisterClassW(&wc)) return 1;
    const UINT dpi = GetDpiForSystem();
    g.window = CreateWindowExW(0, kClassName, L"WinCust", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                               MulDiv(1180, dpi, 96), MulDiv(720, dpi, 96), nullptr, nullptr, instance, nullptr);
    if (!g.window) return 1;
    g.worker = std::make_unique<Worker>(g.window);
    ShowWindow(g.window, show);
    createWebView();

    MSG message;
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    g.worker.reset();
    CoUninitialize();
    return 0;
}
