// SPDX-License-Identifier: MIT

#pragma once

#include <RmlUi/Core/Types.h>
#include <optional>

namespace Sunfoil {

struct DecodedImage {
	Rml::Vector2i dimensions;
	Rml::Vector<Rml::byte> pixels;
};

std::optional<DecodedImage> DecodeImage(const Rml::String& path);

} // namespace Sunfoil
