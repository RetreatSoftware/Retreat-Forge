// A folder of its own under the system's temporary directory, removed when the test is over.
#pragma once

#include <process.h>

#include <atomic>
#include <filesystem>
#include <format>
#include <fstream>
#include <string>

namespace retreat::forge_window_test {

class Scratch {
public:
    Scratch() {
        static std::atomic<int> count{0};
        path_ = std::filesystem::temp_directory_path() /
                std::format("retreat_forge_window_test_{}_{}", _getpid(), count.fetch_add(1));
        std::error_code error;
        std::filesystem::remove_all(path_, error);
        std::filesystem::create_directories(path_, error);
    }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    ~Scratch() {  // NOLINT(bugprone-exception-escape): path destructors allocate nothing that matters in a test
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }
    [[nodiscard]] const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_{};
};

inline void write_text(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream stream(path, std::ios::binary);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

}  // namespace retreat::forge_window_test
