// SPDX-License-Identifier: MIT

#include "Resources.h"
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_storage.h>
#include <Sunfoil/Resources.h>
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <utility>

namespace Sunfoil {
namespace {

constexpr std::string_view file_scheme = "file:";

struct StorageFile {
	std::vector<std::byte> bytes;
	size_t position = 0;
};

StorageFile& GetStorageFile(Rml::FileHandle file)
{
	return *reinterpret_cast<StorageFile*>(file);
}

class StorageResources final : public Rml::FileInterface {
public:
	using Storage = std::unique_ptr<SDL_Storage, decltype(&SDL_CloseStorage)>;

	StorageResources(std::string_view scheme, Storage storage) : scheme(scheme), storage(std::move(storage))
	{
		if (!this->storage)
			throw std::runtime_error(SDL_GetError());
	}

	Rml::FileHandle Open(const Rml::String& path) override
	{
		if (!path.starts_with(scheme))
			return {};

		const auto name = StoragePath({}, std::string_view(path).substr(scheme.size()));
		if (!name || !SDL_StorageReady(storage.get()))
			return {};

		Uint64 size = 0;
		auto file = std::make_unique<StorageFile>();
		if (!SDL_GetStorageFileSize(storage.get(), name->c_str(), &size) || size > file->bytes.max_size())
			return {};
		file->bytes.resize(static_cast<size_t>(size));
		if (!file->bytes.empty() && !SDL_ReadStorageFile(storage.get(), name->c_str(), file->bytes.data(), size))
			return {};
		return reinterpret_cast<Rml::FileHandle>(file.release());
	}

	void Close(Rml::FileHandle file) override { delete &GetStorageFile(file); }
	size_t Tell(Rml::FileHandle file) override { return GetStorageFile(file).position; }
	size_t Length(Rml::FileHandle file) override { return GetStorageFile(file).bytes.size(); }

	size_t Read(void* buffer, size_t size, Rml::FileHandle file) override
	{
		auto& resource = GetStorageFile(file);
		const size_t count = std::min(size, resource.bytes.size() - resource.position);
		if (count != 0)
			std::memcpy(buffer, resource.bytes.data() + resource.position, count);
		resource.position += count;
		return count;
	}

	bool Seek(Rml::FileHandle file, long offset, int origin) override
	{
		auto& resource = GetStorageFile(file);
		const size_t length = resource.bytes.size();
		size_t base = 0;
		switch (origin)
		{
		case SEEK_SET: break;
		case SEEK_CUR: base = resource.position; break;
		case SEEK_END: base = length; break;
		default: return false;
		}
		if (offset < 0)
		{
			const auto backward = static_cast<unsigned long>(-(offset + 1)) + 1;
			if (backward > base)
				return false;
			resource.position = base - backward;
		}
		else
		{
			const auto forward = static_cast<unsigned long>(offset);
			if (forward > length - base)
				return false;
			resource.position = base + forward;
		}
		return true;
	}

private:
	std::string_view scheme;
	Storage storage;
};

SDL_IOStream* GetStream(Rml::FileHandle file)
{
	return reinterpret_cast<SDL_IOStream*>(file);
}

class LocalFiles final : public Rml::FileInterface {
public:
	Rml::FileHandle Open(const Rml::String& path) override
	{
		if (!path.starts_with(file_scheme) || path.find('\0') != path.npos)
			return {};

		auto name = std::string_view(path).substr(file_scheme.size());
		constexpr std::string_view local_authority = "//localhost";
		if (name.starts_with("///"))
			name.remove_prefix(2);
		else if (name.starts_with("//localhost/"))
			name.remove_prefix(local_authority.size());
		else if (name.starts_with("//"))
			return {};
		if (!std::filesystem::path(std::u8string(name.begin(), name.end())).is_absolute())
			return {};

		auto stream = std::unique_ptr<SDL_IOStream, decltype(&SDL_CloseIO)>(SDL_IOFromFile(name.data(), "rb"), SDL_CloseIO);
		if (!stream || !std::in_range<size_t>(SDL_GetIOSize(stream.get())))
			return {};
		return reinterpret_cast<Rml::FileHandle>(stream.release());
	}

	void Close(Rml::FileHandle file) override { SDL_CloseIO(GetStream(file)); }
	size_t Read(void* buffer, size_t size, Rml::FileHandle file) override { return SDL_ReadIO(GetStream(file), buffer, size); }
	size_t Tell(Rml::FileHandle file) override { return static_cast<size_t>(std::max<Sint64>(0, SDL_TellIO(GetStream(file)))); }
	size_t Length(Rml::FileHandle file) override { return static_cast<size_t>(std::max<Sint64>(0, SDL_GetIOSize(GetStream(file)))); }

	bool Seek(Rml::FileHandle file, long offset, int origin) override
	{
		switch (origin)
		{
		case SEEK_SET: return SDL_SeekIO(GetStream(file), offset, SDL_IO_SEEK_SET) >= 0;
		case SEEK_CUR: return SDL_SeekIO(GetStream(file), offset, SDL_IO_SEEK_CUR) >= 0;
		case SEEK_END: return SDL_SeekIO(GetStream(file), offset, SDL_IO_SEEK_END) >= 0;
		default: return false;
		}
	}
};

} // namespace

std::unique_ptr<Rml::FileInterface> OpenTitleResources(std::string_view root)
{
	StorageResources::Storage storage(SDL_OpenTitleStorage(root.empty() ? nullptr : std::string(root).c_str(), 0), SDL_CloseStorage);
	return std::make_unique<StorageResources>(title_scheme, std::move(storage));
}

std::unique_ptr<Rml::FileInterface> OpenUserResources(const char* organisation, const char* application)
{
	StorageResources::Storage storage(SDL_OpenUserStorage(organisation, application, 0), SDL_CloseStorage);
	return std::make_unique<StorageResources>(user_scheme, std::move(storage));
}

std::unique_ptr<Rml::FileInterface> OpenFileResources()
{
	return std::make_unique<LocalFiles>();
}

} // namespace Sunfoil
