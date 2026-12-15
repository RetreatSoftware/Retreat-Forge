// Why a Forge request was refused: what is wrong and what to do, in words for the person who asked (port of
// `ForgeError` in Retreat-Forge's Rust crate). The message is the contract: tests and the window show it as it is.
#pragma once

#include <cstdint>
#include <string>
#include <utility>

namespace retreat::forge_generator {

// What kind of refusal it is, for callers that react to it (the message is always complete by itself).
enum class GeneratorErrorCode : std::uint8_t {
    // The request: a choice, an option or a name is wrong.
    InvalidRequest,
    // The template folder or its template.json is missing or unusable.
    InvalidTemplate,
    // The modules the selection makes do not fit together or are not available.
    ModulesDoNotFit,
    // The destination folder cannot be used.
    UnusableFolder,
    // A file or a program (git) failed.
    Io,
};

struct GeneratorError {
    GeneratorErrorCode code = GeneratorErrorCode::InvalidRequest;
    std::string message{};

    GeneratorError() = default;
    GeneratorError(GeneratorErrorCode error_code, std::string error_message)
        : code(error_code), message(std::move(error_message)) {}
};

}  // namespace retreat::forge_generator
