// SPDX-License-Identifier: MIT

#pragma once

#include <optional>
#include <string>
#include <string_view>

namespace Sunfoil {

// Resolve relative to a logical document path and reject escapes from the root.
std::optional<std::string> JoinResourcePath(std::string_view document, std::string_view path);

} // namespace Sunfoil
