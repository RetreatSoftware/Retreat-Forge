// Files in memory: a project is prepared as a map from its path (`/` separated, relative to the project folder) to its
// bytes, checked, and only then written. The map is ordered, so the same input gives the same files in the same order.
#pragma once

#include <map>
#include <string>

namespace retreat::forge_generator {

using FileMap = std::map<std::string, std::string, std::less<>>;

// The fingerprint `retreat-project.json` records for each generated file, to tell later whether the user edited it:
// `fnv1a64:<16 hex digits>` of the bytes. Not a security hash.
[[nodiscard]] std::string fingerprint_of(std::string_view bytes);

}  // namespace retreat::forge_generator
