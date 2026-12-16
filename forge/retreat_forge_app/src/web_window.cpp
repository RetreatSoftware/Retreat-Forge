// clang-format off
#include "web_window.hpp"

#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl.h>

#include <WebView2.h>

#include <chrono>
#include <deque>
#include <atomic>
#include <format>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>
#include <thread>
#include <vector>

namespace retreat::forge_app {
namespace {

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

constexpr UINT reply_ready_message = WM_APP + 1;
constexpr const wchar_t* window_class_name = L"RetreatForgeWindow";
constexpr std::chrono::seconds browser_exit_wait{10};
constexpr std::string_view page_origin = "https://forge.ui/";

// The page's side of the two messages. `__forgeHost.dispatch(line)` answers with the parsed Response.
constexpr const wchar_t* bridge_script =
    LR"JS((() => {
  const waiting = new Map();
  let sent = 0;
  window.chrome.webview.addEventListener("message", (event) => {
    const { id, response } = event.data;
    const done = waiting.get(id);
    if (done) {
      waiting.delete(id);
      done(response);
    }
  });
  window.__forgeHost = {
    dispatch(line) {
      return new Promise((resolve) => {
        sent += 1;
        waiting.set(sent, resolve);
        window.chrome.webview.postMessage({ id: sent, line });
      });
    },
  };
})();)JS";

[[nodiscard]] std::wstring to_wide(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    return wide;
}

[[nodiscard]] std::string to_utf8(const wchar_t* wide) {
    if (wide == nullptr || *wide == L'\0') {
        return {};
    }
    const int length = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
    std::string text(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, -1, text.data(), length, nullptr, nullptr);
    text.pop_back();  // the terminating zero
    return text;
}

// A string the system allocated (CoTaskMemAlloc), freed on every path.
struct CoTaskFree {
    void operator()(wchar_t* text) const { CoTaskMemFree(text); }
};
using CoTaskString = std::unique_ptr<wchar_t, CoTaskFree>;

[[nodiscard]] std::string hresult_text(HRESULT result) {
    return std::format("HRESULT 0x{:08X}", static_cast<unsigned>(result));
}

struct Worker {
    std::shared_ptr<std::atomic<bool>> done{};
    std::jthread thread{};
};

// Everything the window and its callbacks share. Lives on `run_window`'s stack; callbacks hold a plain pointer to it and
// never outlive the message loop.
struct Host {
    const CommandHandler* handler = nullptr;
    HWND window = nullptr;
    HWND dialog_owner = nullptr;
    std::filesystem::path ui_folder{};
    ComPtr<ICoreWebView2Environment> environment{};
    ComPtr<ICoreWebView2Controller> controller{};
    ComPtr<ICoreWebView2> view{};
    // Why the window could not start, or empty.
    std::string failure{};
    // Replies of command threads, waiting for the window's thread to post them to the page.
    std::mutex replies_lock{};
    std::deque<std::string> replies{};
    // The command threads not yet joined; finished ones are dropped when the next command starts.
    std::vector<Worker> workers{};
    LONG min_width = 0;
    LONG min_height = 0;
    bool browser_exited = false;
    bool closing = false;
};

void fail(Host& host, const std::string& message) {
    if (host.failure.empty()) {
        host.failure = message;
    }
    PostQuitMessage(1);
}

[[nodiscard]] std::optional<std::filesystem::path> pick_folder_dialog(HWND owner, const std::string& title) {
    // This thread is a command thread: it needs its own COM apartment for the dialog.
    const HRESULT initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool must_uninitialize = SUCCEEDED(initialized);
    std::optional<std::filesystem::path> chosen;
    {
        ComPtr<IFileOpenDialog> dialog;
        if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dialog)))) {
            DWORD options = 0;
            dialog->GetOptions(&options);
            dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
            const std::wstring wide_title = to_wide(title);
            dialog->SetTitle(wide_title.c_str());
            if (SUCCEEDED(dialog->Show(owner))) {
                ComPtr<IShellItem> item;
                if (SUCCEEDED(dialog->GetResult(&item))) {
                    PWSTR raw = nullptr;
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw))) {
                        const CoTaskString path(raw);
                        chosen = std::filesystem::path(path.get());
                    }
                }
            }
        }
    }
    if (must_uninitialize) {
        CoUninitialize();
    }
    return chosen;
}

// Runs one command on its own thread and queues the answer for the window's thread.
void start_command(Host& host, int id, std::string line) {
    // The page asks every 200 ms while something runs: join what has ended, or a long build keeps thousands of threads.
    std::erase_if(host.workers, [](const Worker& worker) { return worker.done->load(); });
    auto done = std::make_shared<std::atomic<bool>>(false);
    std::jthread thread([&host, id, done, command = std::move(line)] {
        const FolderPicker picker = [&host](const std::string& title) {
            return pick_folder_dialog(host.dialog_owner, title);
        };
        std::string answer;
        try {
            answer = (*host.handler)(command, picker);
        } catch (const std::exception& problem) {
            nlohmann::json shown;
            shown["error"] = std::string("Forge stopped unexpectedly: ") + problem.what();
            answer = shown.dump();
        }
        const std::string text = std::format(R"({{"id":{},"response":{}}})", id, answer);
        {
            const std::scoped_lock lock(host.replies_lock);
            host.replies.push_back(text);
        }
        PostMessageW(host.window, reply_ready_message, 0, 0);
        done->store(true);
    });
    host.workers.push_back(Worker{.done = std::move(done), .thread = std::move(thread)});
}

void deliver_replies(Host& host) {
    for (;;) {
        std::string text;
        {
            const std::scoped_lock lock(host.replies_lock);
            if (host.replies.empty()) {
                return;
            }
            text = std::move(host.replies.front());
            host.replies.pop_front();
        }
        if (host.view != nullptr && !host.closing) {
            host.view->PostWebMessageAsJson(to_wide(text).c_str());
        }
    }
}

void resize_view(const Host& host) {
    if (host.controller == nullptr) {
        return;
    }
    RECT bounds{};
    GetClientRect(host.window, &bounds);
    host.controller->put_Bounds(bounds);
}

[[nodiscard]] bool setup_page(Host& host) {
    ComPtr<ICoreWebView2_3> view3;
    if (FAILED(host.view.As(&view3))) {
        fail(host, "the installed WebView2 is too old for Forge; update Microsoft Edge");
        return false;
    }
    const std::wstring folder = host.ui_folder.wstring();
    if (FAILED(view3->SetVirtualHostNameToFolderMapping(L"forge.ui", folder.c_str(),
                                                        COREWEBVIEW2_HOST_RESOURCE_ACCESS_KIND_ALLOW))) {
        fail(host, std::format("cannot show the page: {} cannot be used as the page's folder", host.ui_folder.string()));
        return false;
    }
    ComPtr<ICoreWebView2Settings> settings;
    if (SUCCEEDED(host.view->get_Settings(&settings))) {
        settings->put_AreDefaultContextMenusEnabled(FALSE);
        settings->put_IsStatusBarEnabled(FALSE);
        settings->put_IsZoomControlEnabled(FALSE);
    }
    host.view->AddScriptToExecuteOnDocumentCreated(bridge_script, nullptr);
    EventRegistrationToken token{};
    host.view->add_WebMessageReceived(
        Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [&host](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                PWSTR raw = nullptr;
                if (FAILED(args->get_WebMessageAsJson(&raw))) {
                    return S_OK;
                }
                const CoTaskString json(raw);
                const nlohmann::json message = nlohmann::json::parse(to_utf8(json.get()), nullptr, false);
                if (message.is_object() && message.contains("id") && message["id"].is_number_integer() &&
                    message["id"].get<int>() > 0 && message.contains("line") &&
                    message["line"].is_string()) {
                    start_command(host, message["id"].get<int>(), message["line"].get<std::string>());
                }
                return S_OK;
            })
            .Get(),
        &token);
    // Only the page's own files are ever shown: a link or a script cannot take the window elsewhere.
    host.view->add_NavigationStarting(
        Callback<ICoreWebView2NavigationStartingEventHandler>(
            [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) -> HRESULT {
                PWSTR raw = nullptr;
                if (SUCCEEDED(args->get_Uri(&raw))) {
                    const CoTaskString uri(raw);
                    if (!to_utf8(uri.get()).starts_with(page_origin)) {
                        args->put_Cancel(TRUE);
                    }
                }
                return S_OK;
            })
            .Get(),
        &token);
    host.view->Navigate(to_wide(std::string(page_origin) + "index.html").c_str());
    return true;
}

[[nodiscard]] HRESULT on_controller_ready(Host& host, HRESULT result, ICoreWebView2Controller* controller) {
    if (FAILED(result) || controller == nullptr) {
        fail(host, std::format("the web view could not be created ({})", hresult_text(result)));
        return S_OK;
    }
    host.controller = controller;
    controller->get_CoreWebView2(&host.view);
    resize_view(host);
    if (setup_page(host)) {
        controller->put_IsVisible(TRUE);
    }
    return S_OK;
}

[[nodiscard]] HRESULT on_environment_ready(Host& host, HRESULT result, ICoreWebView2Environment* environment) {
    if (FAILED(result) || environment == nullptr) {
        fail(host, std::format("Retreat Forge needs Microsoft Edge WebView2, which could not start ({}). It comes with "
                               "Windows 11 and Microsoft Edge; otherwise install the Evergreen runtime from "
                               "https://developer.microsoft.com/microsoft-edge/webview2 and start Forge again",
                               hresult_text(result)));
        return S_OK;
    }
    host.environment = environment;
    const HRESULT started = environment->CreateCoreWebView2Controller(
        host.window, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                         [&host](HRESULT done, ICoreWebView2Controller* controller) -> HRESULT {
                             return on_controller_ready(host, done, controller);
                         })
                         .Get());
    if (FAILED(started)) {
        fail(host, std::format("the web view could not be created ({})", hresult_text(started)));
    }
    return S_OK;
}

// Closes the web view and waits, pumping messages, until its browser processes are gone: a check then sees none left.
void close_view(Host& host) {
    host.closing = true;
    ComPtr<ICoreWebView2Environment5> environment5;
    EventRegistrationToken token{};
    if (host.environment != nullptr && SUCCEEDED(host.environment.As(&environment5))) {
        environment5->add_BrowserProcessExited(
            Callback<ICoreWebView2BrowserProcessExitedEventHandler>(
                [&host](ICoreWebView2Environment*, ICoreWebView2BrowserProcessExitedEventArgs*) -> HRESULT {
                    host.browser_exited = true;
                    return S_OK;
                })
                .Get(),
            &token);
    } else {
        host.browser_exited = true;
    }
    if (host.controller != nullptr) {
        host.controller->Close();
    }
    host.view.Reset();
    host.controller.Reset();
    host.environment.Reset();
    const auto deadline = std::chrono::steady_clock::now() + browser_exit_wait;
    MSG message{};
    while (!host.browser_exited && std::chrono::steady_clock::now() < deadline) {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 50, QS_ALLINPUT);
    }
}

LRESULT CALLBACK window_procedure(HWND window, UINT message, WPARAM wide_parameter, LPARAM long_parameter) {
    auto* host = reinterpret_cast<Host*>(GetWindowLongPtrW(window, GWLP_USERDATA));  // NOLINT(performance-no-int-to-ptr): the system stores the pointer as an integer
    switch (message) {
        case WM_SIZE:
            if (host != nullptr) {
                resize_view(*host);
            }
            return 0;
        case reply_ready_message:
            if (host != nullptr) {
                deliver_replies(*host);
            }
            return 0;
        case WM_GETMINMAXINFO:
            if (host != nullptr) {
                auto* limits = reinterpret_cast<MINMAXINFO*>(long_parameter);  // NOLINT(performance-no-int-to-ptr): the system passes a pointer as an integer
                limits->ptMinTrackSize.x = host->min_width;
                limits->ptMinTrackSize.y = host->min_height;
                return 0;
            }
            break;
        case WM_CLOSE:
            DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(window, message, wide_parameter, long_parameter);
}

[[nodiscard]] std::wstring default_user_data_folder() {
    PWSTR raw = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &raw))) {
        return {};
    }
    const CoTaskString base(raw);
    return (std::filesystem::path(base.get()) / L"Retreat Forge" / L"WebView2").wstring();
}

}  // namespace

std::expected<void, AppError> run_window(const WindowSettings& settings, const CommandHandler& handler,
                                         const std::function<void()>& on_close) {
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
        return std::unexpected(AppError{"the system's component library could not start (CoInitializeEx failed)"});
    }
    Host host;
    host.handler = &handler;
    host.ui_folder = settings.ui_folder;
    host.min_width = settings.min_width;
    host.min_height = settings.min_height;

    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.lpfnWndProc = window_procedure;
    window_class.hInstance = GetModuleHandleW(nullptr);
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);  // NOLINT(performance-no-int-to-ptr): the system's colour index as a brush
    window_class.lpszClassName = window_class_name;
    window_class.hIcon = LoadIconW(window_class.hInstance, MAKEINTRESOURCEW(1));
    RegisterClassExW(&window_class);

    host.window = CreateWindowExW(0, window_class_name, to_wide(settings.title).c_str(), WS_OVERLAPPEDWINDOW,
                                  CW_USEDEFAULT, CW_USEDEFAULT, settings.width, settings.height, nullptr, nullptr,
                                  window_class.hInstance, nullptr);
    if (host.window == nullptr) {
        CoUninitialize();
        return std::unexpected(AppError{"the window could not be created"});
    }
    host.dialog_owner = host.window;
    SetWindowLongPtrW(host.window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&host));
    ShowWindow(host.window, SW_SHOWNORMAL);
    UpdateWindow(host.window);

    const std::wstring data_folder = default_user_data_folder();
    const HRESULT creating = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, data_folder.empty() ? nullptr : data_folder.c_str(), nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [&host](HRESULT result, ICoreWebView2Environment* environment) -> HRESULT {
                return on_environment_ready(host, result, environment);
            })
            .Get());
    if (FAILED(creating)) {
        fail(host, std::format("Retreat Forge needs Microsoft Edge WebView2, which could not start ({}). It comes with "
                               "Windows 11 and Microsoft Edge; otherwise install the Evergreen runtime from "
                               "https://developer.microsoft.com/microsoft-edge/webview2 and start Forge again",
                               hresult_text(creating)));
    }

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    if (IsWindow(host.window) != FALSE) {
        DestroyWindow(host.window);
    }
    host.closing = true;
    // What the commands started is ended first, at once: the game must not outlive the window while the web view closes,
    // and a command thread waiting for it can then finish and be joined.
    on_close();
    close_view(host);
    host.workers.clear();
    CoUninitialize();
    if (!host.failure.empty()) {
        return std::unexpected(AppError{host.failure});
    }
    return {};
}

}  // namespace retreat::forge_app
