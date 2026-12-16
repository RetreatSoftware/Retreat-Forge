// A scratch folder per test under the system temp folder, removed at the end; and a small file helper.
#pragma once

#include <filesystem>
#include <fstream>
#include <string>

namespace retreat::forge_run_test {

class Scratch {
public:
    explicit Scratch(const std::string& name)
        : path_(std::filesystem::temp_directory_path() / ("retreat_forge_run_test_" + name)) {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
        std::filesystem::create_directories(path_, error);
    }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    Scratch(Scratch&& other) noexcept : path_(std::move(other.path_)) {
        other.path_.clear();
    }
    Scratch& operator=(Scratch&&) = delete;
    ~Scratch() {  // NOLINT(bugprone-exception-escape): path destructors allocate nothing that matters in a test
        if (!path_.empty()) {
            std::error_code error;
            std::filesystem::remove_all(path_, error);
        }
    }
    [[nodiscard]] const std::filesystem::path& path() const {
        return path_;
    }

private:
    std::filesystem::path path_;
};

inline void write_text(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream stream(path, std::ios::binary);
    stream.write(text.data(), static_cast<std::streamsize>(text.size()));
}

}  // namespace retreat::forge_run_test
