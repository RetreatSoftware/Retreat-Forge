// clang-format off
#include <windows.h>

#include <algorithm>
#include <array>
#include <span>
#include <chrono>
#include <optional>
#include <condition_variable>
#include <deque>
#include <format>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "retreat_forge_run/process.hpp"

namespace retreat::forge_run {
namespace {

using forge_generator::GeneratorErrorCode;
using std::chrono::milliseconds;
using std::chrono::seconds;

// How often a quiet program is looked at: has it ended, or is it to be ended.
constexpr milliseconds look_every{50};
// How long the last output is waited for once every process was ended.
constexpr seconds last_output{5};
// How long ending the job may take.
constexpr seconds end_limit{10};
// How often ending the job looks whether every process is gone. Ending takes a few milliseconds; looking every 50 ms
// (as before 2026-12-17) made every stop and every orphaned child cost at least 50 ms.
constexpr milliseconds end_look_every{1};

struct HandleCloser {
    using pointer = HANDLE;
    void operator()(HANDLE handle) const {
        if (handle != nullptr && handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
    }
};
using Handle = std::unique_ptr<void, HandleCloser>;

[[nodiscard]] std::unexpected<GeneratorError> failure(std::string message) {
    return std::unexpected(GeneratorError{GeneratorErrorCode::Io, std::move(message)});
}

[[nodiscard]] std::wstring to_wide(const std::string& text) {
    if (text.empty()) {
        return {};
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring wide(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), length);
    return wide;
}

[[nodiscard]] std::string system_message(DWORD code) {
    wchar_t* raw = nullptr;
    const DWORD length = FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                            FORMAT_MESSAGE_IGNORE_INSERTS,
                                        nullptr, code, 0, reinterpret_cast<LPWSTR>(&raw), 0, nullptr);  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): the API's buffer-out convention
    std::string text = std::format("error {}", code);
    if (length != 0 && raw != nullptr) {
        const int size = WideCharToMultiByte(CP_UTF8, 0, raw, static_cast<int>(length), nullptr, 0, nullptr, nullptr);
        std::string utf8(static_cast<std::size_t>(size), '\0');
        WideCharToMultiByte(CP_UTF8, 0, raw, static_cast<int>(length), utf8.data(), size, nullptr, nullptr);
        while (!utf8.empty() && (utf8.back() == '\n' || utf8.back() == '\r' || utf8.back() == ' ')) {
            utf8.pop_back();
        }
        text = std::format("{} ({})", utf8, code);
    }
    LocalFree(raw);
    return text;
}

// One argument as CommandLineToArgvW reads it back.
[[nodiscard]] std::wstring quoted(const std::wstring& argument) {
    if (!argument.empty() && argument.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        return argument;
    }
    std::wstring text = L"\"";
    std::size_t backslashes = 0;
    for (const wchar_t character : argument) {
        if (character == L'\\') {
            ++backslashes;
            continue;
        }
        if (character == L'"') {
            text.append(backslashes * 2 + 1, L'\\');
            text.push_back(L'"');
        } else {
            text.append(backslashes, L'\\');
            text.push_back(character);
        }
        backslashes = 0;
    }
    text.append(backslashes * 2, L'\\');
    text.push_back(L'"');
    return text;
}

// Lines read from the pipes by their own threads, taken by the calling thread.
class LineQueue {
public:
    void push(std::string line) {
        {
            const std::scoped_lock lock(lock_);
            lines_.push_back(std::move(line));
        }
        changed_.notify_all();
    }
    void reader_done() {
        {
            const std::scoped_lock lock(lock_);
            ++readers_done_;
        }
        changed_.notify_all();
    }
    // Waits up to `limit` for a line; none when it ran out or every reader is done and nothing is left.
    [[nodiscard]] std::optional<std::string> take(milliseconds limit, std::size_t readers) {
        std::unique_lock lock(lock_);
        changed_.wait_for(lock, limit, [&] { return !lines_.empty() || readers_done_ == readers; });
        if (lines_.empty()) {
            return std::nullopt;
        }
        std::string line = std::move(lines_.front());
        lines_.pop_front();
        return line;
    }
    [[nodiscard]] bool finished(std::size_t readers) {
        const std::scoped_lock lock(lock_);
        return lines_.empty() && readers_done_ == readers;
    }

private:
    std::mutex lock_{};
    std::condition_variable changed_{};
    std::deque<std::string> lines_{};
    std::size_t readers_done_ = 0;
};

// Sends each line of `pipe` (ended by `\n` or `\r`) to `queue`; ends when the pipe closes or is cancelled.
void read_lines(HANDLE pipe, LineQueue& queue) {
    std::string pending;
    std::array<char, 4096> block{};
    const auto send = [&] {
        if (!pending.empty()) {
            queue.push(lossy_utf8(pending));
            pending.clear();
        }
    };
    for (;;) {
        DWORD read = 0;
        if (ReadFile(pipe, block.data(), static_cast<DWORD>(block.size()), &read, nullptr) == FALSE || read == 0) {
            break;
        }
        for (DWORD index = 0; index < read; ++index) {
            const char byte = block[index];
            if (byte == '\n' || byte == '\r') {
                send();
            } else {
                pending.push_back(byte);
            }
        }
    }
    send();
    queue.reader_done();
}

[[nodiscard]] DWORD active_processes(HANDLE job) {
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION accounting{};
    if (QueryInformationJobObject(job, JobObjectBasicAccountingInformation, &accounting, sizeof(accounting), nullptr) ==
        FALSE) {
        return 0;
    }
    return accounting.ActiveProcesses;
}

// Handles to the processes in the job now (each opened to wait for its end).
[[nodiscard]] std::vector<Handle> job_processes(HANDLE job) {
    // The list's header plus room for this many ids; a job with more is still ended, only not waited for one by one.
    constexpr std::size_t most = 256;
    std::vector<ULONG_PTR> storage(most + 2);
    auto* list = reinterpret_cast<JOBOBJECT_BASIC_PROCESS_ID_LIST*>(storage.data());  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): the API's variable-length list in caller storage
    std::vector<Handle> processes;
    if (QueryInformationJobObject(job, JobObjectBasicProcessIdList, list,
                                  static_cast<DWORD>(storage.size() * sizeof(ULONG_PTR)), nullptr) == FALSE) {
        return processes;
    }
    const std::span<const ULONG_PTR> ids(&list->ProcessIdList[0], list->NumberOfProcessIdsInList);
    for (const ULONG_PTR id : ids) {
        if (HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(id)); process != nullptr) {
            processes.emplace_back(process);
        }
    }
    return processes;
}

// Ends every process of the job and waits until they are gone. The job's count of active processes drops a moment
// before a process has closed its handles (files, mutexes), so each process is also waited for until it has ended.
[[nodiscard]] std::expected<void, GeneratorError> end_all(HANDLE job) {
    const std::vector<Handle> processes = job_processes(job);
    TerminateJobObject(job, 1);
    const auto deadline = std::chrono::steady_clock::now() + end_limit;
    for (const Handle& process : processes) {
        const auto left = std::chrono::duration_cast<milliseconds>(deadline - std::chrono::steady_clock::now());
        if (WaitForSingleObject(process.get(), static_cast<DWORD>(std::max<long long>(left.count(), 0))) != WAIT_OBJECT_0) {
            return failure("could not end the programs that were started: some are still running after 10 s");
        }
    }
    while (active_processes(job) != 0) {
        if (std::chrono::steady_clock::now() > deadline) {
            return failure("could not end the programs that were started: some are still running after 10 s");
        }
        std::this_thread::sleep_for(end_look_every);
    }
    return {};
}

struct Pipe {
    Handle read{};
    Handle write{};
};

// A pipe whose write end the child inherits and whose read end stays ours.
[[nodiscard]] std::expected<Pipe, GeneratorError> make_pipe() {
    SECURITY_ATTRIBUTES inheritable{};
    inheritable.nLength = sizeof(inheritable);
    inheritable.bInheritHandle = TRUE;
    HANDLE read = nullptr;
    HANDLE write = nullptr;
    if (CreatePipe(&read, &write, &inheritable, 0) == FALSE) {
        return failure(std::format("cannot make a pipe for the program's output: {}", system_message(GetLastError())));
    }
    Pipe pipe{.read = Handle(read), .write = Handle(write)};
    SetHandleInformation(pipe.read.get(), HANDLE_FLAG_INHERIT, 0);
    return pipe;
}

struct AttributeListDeleter {
    void operator()(LPPROC_THREAD_ATTRIBUTE_LIST list) const { DeleteProcThreadAttributeList(list); }
};

}  // namespace

std::string lossy_utf8(std::string_view bytes) {
    std::string kept;
    kept.reserve(bytes.size());
    std::size_t index = 0;
    const auto continuation = [&](std::size_t at) {
        return at < bytes.size() && (static_cast<unsigned char>(bytes[at]) & 0xC0U) == 0x80U;
    };
    while (index < bytes.size()) {
        const auto lead = static_cast<unsigned char>(bytes[index]);
        std::size_t length = 0;
        if (lead < 0x80U) {
            length = 1;
        } else if (lead >= 0xC2U && lead <= 0xDFU) {
            length = 2;
        } else if (lead >= 0xE0U && lead <= 0xEFU) {
            length = 3;
        } else if (lead >= 0xF0U && lead <= 0xF4U) {
            length = 4;
        }
        bool good = length != 0;
        for (std::size_t extra = 1; good && extra < length; ++extra) {
            good = continuation(index + extra);
        }
        if (good && length == 3) {
            const auto second = static_cast<unsigned char>(bytes[index + 1]);
            good = !(lead == 0xE0U && second < 0xA0U) && !(lead == 0xEDU && second > 0x9FU);
        } else if (good && length == 4) {
            const auto second = static_cast<unsigned char>(bytes[index + 1]);
            good = !(lead == 0xF0U && second < 0x90U) && !(lead == 0xF4U && second > 0x8FU);
        }
        if (good) {
            kept.append(bytes.substr(index, length));
            index += length;
        } else {
            kept.append("\xEF\xBF\xBD");
            ++index;
        }
    }
    return kept;
}

std::expected<Ending, GeneratorError> run_tree(const std::filesystem::path& folder, const Invocation& invocation,
                                               const std::atomic<bool>& stop,
                                               const std::function<void(const std::string&)>& on_line) {
    const auto cannot_start = [&](const std::string& why) {
        return failure(std::format("cannot start `{}` ({}). Install it, then start Forge again", invocation.program, why));
    };
    // The job first: a process it holds cannot escape it, even through a child started a moment after the start.
    const Handle job(CreateJobObjectW(nullptr, nullptr));
    if (job == nullptr) {
        return cannot_start(system_message(GetLastError()));
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (SetInformationJobObject(job.get(), JobObjectExtendedLimitInformation, &limits, sizeof(limits)) == FALSE) {
        return cannot_start(system_message(GetLastError()));
    }
    auto out = make_pipe();
    if (!out.has_value()) {
        return std::unexpected(out.error());
    }
    auto errors = make_pipe();
    if (!errors.has_value()) {
        return std::unexpected(errors.error());
    }
    SECURITY_ATTRIBUTES inheritable{};
    inheritable.nLength = sizeof(inheritable);
    inheritable.bInheritHandle = TRUE;
    const Handle no_input(CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inheritable, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, nullptr));
    if (no_input.get() == INVALID_HANDLE_VALUE) {
        return cannot_start(system_message(GetLastError()));
    }

    // Only these three handles are inherited, so a program Forge starts at the same moment does not hold our pipes.
    std::array<HANDLE, 3> inherited{no_input.get(), out->write.get(), errors->write.get()};
    SIZE_T attribute_size = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attribute_size);
    std::vector<char> attribute_storage(attribute_size);
    auto* attributes = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attribute_storage.data());  // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast): the API wants its list in caller storage
    if (InitializeProcThreadAttributeList(attributes, 1, 0, &attribute_size) == FALSE) {
        return cannot_start(system_message(GetLastError()));
    }
    const std::unique_ptr<std::remove_pointer_t<LPPROC_THREAD_ATTRIBUTE_LIST>, AttributeListDeleter> attribute_guard(
        attributes);
    if (UpdateProcThreadAttribute(attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, static_cast<void*>(inherited.data()),
                                  inherited.size() * sizeof(HANDLE), nullptr, nullptr) == FALSE) {
        return cannot_start(system_message(GetLastError()));
    }

    STARTUPINFOEXW startup{};
    startup.StartupInfo.cb = sizeof(startup);
    startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    startup.StartupInfo.hStdInput = no_input.get();
    startup.StartupInfo.hStdOutput = out->write.get();
    startup.StartupInfo.hStdError = errors->write.get();
    startup.lpAttributeList = attributes;

    std::wstring command_line = quoted(to_wide(invocation.program));
    for (const std::string& argument : invocation.arguments) {
        command_line += L' ';
        command_line += quoted(to_wide(argument));
    }
    const std::wstring working_folder = folder.wstring();
    PROCESS_INFORMATION started{};
    // No console window of its own beside the app; suspended until it is in the job.
    const DWORD flags = CREATE_NO_WINDOW | CREATE_SUSPENDED | EXTENDED_STARTUPINFO_PRESENT;
    if (CreateProcessW(nullptr, command_line.data(), nullptr, nullptr, TRUE, flags, nullptr, working_folder.c_str(),
                       &startup.StartupInfo, &started) == FALSE) {
        return cannot_start(system_message(GetLastError()));
    }
    const Handle process(started.hProcess);
    const Handle thread(started.hThread);
    if (AssignProcessToJobObject(job.get(), process.get()) == FALSE) {
        const std::string why = system_message(GetLastError());
        TerminateProcess(process.get(), 1);
        return cannot_start(why);
    }
    ResumeThread(thread.get());
    // The child holds the write ends now; ours are closed so that the pipes end with the last process.
    out->write.reset();
    errors->write.reset();

    LineQueue queue;
    constexpr std::size_t readers = 2;
    std::vector<std::jthread> threads;
    threads.emplace_back([&] { read_lines(out->read.get(), queue); });
    threads.emplace_back([&] { read_lines(errors->read.get(), queue); });

    Ending ending;
    for (;;) {
        if (stop.load()) {
            ending.kind = Ending::Kind::Stopped;
            break;
        }
        if (const auto line = queue.take(look_every, readers); line.has_value()) {
            on_line(*line);
        }
        // The program itself, not the job: what it leaves behind is ended below.
        if (WaitForSingleObject(process.get(), 0) == WAIT_OBJECT_0) {
            DWORD code = 0;
            GetExitCodeProcess(process.get(), &code);
            ending.kind = Ending::Kind::Exited;
            ending.code = static_cast<int>(code);
            break;
        }
    }
    const auto ended = end_all(job.get());
    // The last output: until every pipe is closed, or a program that escaped holds one open (then it is cut).
    const auto deadline = std::chrono::steady_clock::now() + last_output;
    while (!queue.finished(readers) && std::chrono::steady_clock::now() < deadline) {
        if (const auto line = queue.take(look_every, readers); line.has_value()) {
            on_line(*line);
        }
    }
    // Again until both readers are out: a cancel that comes just before a reader's next ReadFile does nothing.
    while (!queue.finished(readers)) {
        CancelIoEx(out->read.get(), nullptr);
        CancelIoEx(errors->read.get(), nullptr);
        if (const auto line = queue.take(look_every, readers); line.has_value()) {
            on_line(*line);
        }
    }
    threads.clear();
    while (const auto line = queue.take(milliseconds(0), readers)) {
        on_line(*line);
    }
    if (!ended.has_value()) {
        return std::unexpected(ended.error());
    }
    return ending;
}

}  // namespace retreat::forge_run
