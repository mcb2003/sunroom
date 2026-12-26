// SPDX-License-Identifier: MIT

#include "Resources.h"
#include <SDL3/SDL_storage.h>
#include <Sunfoil/Resources.h>
#include <stdexcept>

namespace Sunfoil {
namespace {

class TitleResources final : public ResourceProvider {
public:
	explicit TitleResources(std::string_view root) :
		storage(SDL_OpenTitleStorage(root.empty() ? nullptr : std::string(root).c_str(), 0), SDL_CloseStorage)
	{
		if (!storage)
			throw std::runtime_error(SDL_GetError());
	}

	std::optional<std::vector<std::byte>> Load(std::string_view path) override
	{
		const auto name = JoinResourcePath({}, path);
		if (!name || !SDL_StorageReady(storage.get()))
			return std::nullopt;

		Uint64 size = 0;
		if (!SDL_GetStorageFileSize(storage.get(), name->c_str(), &size) || size > std::vector<std::byte>().max_size())
			return std::nullopt;

		std::vector<std::byte> bytes(static_cast<size_t>(size));
		if (!bytes.empty() && !SDL_ReadStorageFile(storage.get(), name->c_str(), bytes.data(), size))
			return std::nullopt;
		return bytes;
	}

private:
	std::unique_ptr<SDL_Storage, decltype(&SDL_CloseStorage)> storage;
};

} // namespace

std::optional<std::string> JoinResourcePath(std::string_view document, std::string_view path)
{
	if (path.empty() || path.find_first_of("\\:") != path.npos || path.find('\0') != path.npos)
		return std::nullopt;

	std::string joined;
	if (!path.starts_with('/'))
	{
		const size_t slash = document.rfind('/');
		if (slash != document.npos)
			joined = document.substr(0, slash + 1);
	}
	joined += path;

	std::string result;
	std::string_view remaining(joined);
	while (!remaining.empty())
	{
		const size_t end = remaining.find('/');
		const auto part = remaining.substr(0, end);
		if (part == "..")
		{
			if (result.empty())
				return std::nullopt;
			const auto last = result.rfind('/');
			result.resize(last == result.npos ? 0 : last);
		}
		else if (!part.empty() && part != ".")
		{
			if (!result.empty())
				result += '/';
			result += part;
		}
		if (end == remaining.npos)
			break;
		remaining.remove_prefix(end + 1);
	}

	if (result.empty())
		return std::nullopt;
	return result;
}

std::unique_ptr<ResourceProvider> OpenTitleResources(std::string_view root)
{
	return std::make_unique<TitleResources>(root);
}

} // namespace Sunfoil
