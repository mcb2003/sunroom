// SPDX-License-Identifier: MIT

#include "Images.h"
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/Log.h>
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <cstring>
#include <memory>

namespace Sunfoil {

std::optional<DecodedImage> DecodeImage(const Rml::String& path)
{
	Rml::String bytes;
	if (!Rml::GetFileInterface()->LoadFile(path, bytes))
		return std::nullopt;

	SDL_IOStream* stream = SDL_IOFromConstMem(bytes.data(), bytes.size());
	if (!stream)
		return std::nullopt;

	using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
	Surface decoded(IMG_Load_IO(stream, true), SDL_DestroySurface);
	if (!decoded)
	{
		Rml::Log::Message(Rml::Log::LT_WARNING, "Could not decode %s: %s", path.c_str(), SDL_GetError());
		return std::nullopt;
	}

	Surface rgba(SDL_ConvertSurface(decoded.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
	if (!rgba || !SDL_PremultiplySurfaceAlpha(rgba.get(), false) || !SDL_LockSurface(rgba.get()))
		return std::nullopt;

	const size_t row_size = size_t(rgba->w) * 4;
	DecodedImage result{{rgba->w, rgba->h}, Rml::Vector<Rml::byte>(row_size * size_t(rgba->h))};
	for (int y = 0; y < rgba->h; ++y)
		std::memcpy(result.pixels.data() + size_t(y) * row_size,
			static_cast<const Rml::byte*>(rgba->pixels) + size_t(y) * size_t(rgba->pitch), row_size);
	SDL_UnlockSurface(rgba.get());
	return result;
}

} // namespace Sunfoil
