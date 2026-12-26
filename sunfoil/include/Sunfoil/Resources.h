// SPDX-License-Identifier: MIT

#pragma once

#include <RmlUi/Core/FileInterface.h>
#include <memory>
#include <string_view>

namespace Sunfoil {

// Bundled assets under title:. An empty root uses SDL's platform default.
std::unique_ptr<Rml::FileInterface> OpenTitleResources(std::string_view root = {});
// App-specific storage under user:.
std::unique_ptr<Rml::FileInterface> OpenUserResources(const char* organisation, const char* application);
// Local files under file: followed by an absolute filesystem path.
std::unique_ptr<Rml::FileInterface> OpenFileResources();

} // namespace Sunfoil
