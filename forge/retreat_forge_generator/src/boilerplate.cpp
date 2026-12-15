#include "retreat_forge_generator/boilerplate.hpp"

#include <string>
#include <string_view>

namespace retreat::forge_generator {
namespace {

void replace_all(std::string& text, std::string_view from, std::string_view to) {
    std::size_t position = 0;
    while ((position = text.find(from, position)) != std::string::npos) {
        text.replace(position, from.size(), to);
        position += to.size();
    }
}

}  // namespace

bool needs_crlf(std::string_view path) {
    return path.ends_with(".bat") || path.ends_with(".cmd");
}

std::string with_tokens(std::string_view text, std::string_view package, std::string_view title) {
    std::string result(text);
    replace_all(result, "@RETREAT_PACKAGE@", package);
    replace_all(result, "@RETREAT_TITLE@", title);
    return result;
}

}  // namespace retreat::forge_generator
