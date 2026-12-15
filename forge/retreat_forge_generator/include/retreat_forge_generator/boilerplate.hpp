// The files every project gets whatever it selects, kept as real files in `boilerplate/` (so they can be read, diffed
// and tested) and compiled into the library at configure time. The path is the project path: a name starting `dot_`
// becomes a dot file (`dot_gitignore` is `.gitignore`: git would obey a real one here), and a trailing `.lf` is dropped
// (the file is stored with LF and written with CRLF where Windows needs it, see `needs_crlf`).
#pragma once

#include <span>
#include <string>
#include <string_view>

namespace retreat::forge_generator {

struct BoilerplateFile {
    std::string_view path;
    std::string_view content;
};

// Every embedded file, in the order of the file names in `boilerplate/`. Generated at configure time (CMakeLists.txt).
[[nodiscard]] std::span<const BoilerplateFile> boilerplate_files();

// `.bat` and `.cmd` files are written with CRLF line endings (cmd.exe misreads LF).
[[nodiscard]] bool needs_crlf(std::string_view path);

// `text` with every `@name@` of `values` replaced; used for `@RETREAT_PACKAGE@` and `@RETREAT_TITLE@`.
[[nodiscard]] std::string with_tokens(std::string_view text, std::string_view package, std::string_view title);

}  // namespace retreat::forge_generator
