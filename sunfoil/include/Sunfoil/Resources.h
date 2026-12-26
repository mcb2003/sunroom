// SPDX-License-Identifier: MIT

#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

namespace Sunfoil {

class ResourceProvider {
public:
	virtual ~ResourceProvider() = default;

	// Paths are normalised and relative to the application's resource root.
	// Return nullopt on failure and an empty vector for an empty resource.
	virtual std::optional<std::vector<std::byte>> Load(std::string_view path) = 0;
};

// An empty root uses SDL's platform default title storage.
std::unique_ptr<ResourceProvider> OpenTitleResources(std::string_view root = {});

} // namespace Sunfoil
