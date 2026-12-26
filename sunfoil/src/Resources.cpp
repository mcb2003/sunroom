// SPDX-License-Identifier: MIT

#include "Resources.h"
#include <utility>

namespace Sunfoil {
namespace {

std::string_view Scheme(std::string_view path)
{
	constexpr std::string_view letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
	const auto colon = path.find(':');
	if (colon == path.npos || colon == 0 || letters.find(path.front()) == letters.npos)
		return {};
	if (path.substr(0, colon).find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+.-") != path.npos)
		return {};
	return path.substr(0, colon + 1);
}

std::string_view Directory(std::string_view path)
{
	const auto slash = path.rfind('/');
	return slash == path.npos ? std::string_view{} : path.substr(0, slash + 1);
}

struct OpenResource {
	Rml::FileInterface* provider;
	Rml::FileHandle handle;
};

OpenResource& GetResource(Rml::FileHandle file)
{
	return *reinterpret_cast<OpenResource*>(file);
}

} // namespace

std::optional<std::string> StoragePath(std::string_view document, std::string_view path)
{
	if (path.empty() || path.find_first_of("\\:") != path.npos || path.find('\0') != path.npos)
		return std::nullopt;

	std::string joined;
	if (!path.starts_with('/'))
		joined = Directory(document);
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

std::optional<std::string> JoinResourcePath(std::string_view document, std::string_view path)
{
	if (path.empty() || path.find('\0') != path.npos)
		return std::nullopt;
	if (!Scheme(path).empty())
		return std::string(path);

	auto scheme = Scheme(document);
	document.remove_prefix(scheme.size());
	if (scheme.empty())
		scheme = title_scheme;

	if (scheme == title_scheme || scheme == user_scheme)
	{
		const auto name = StoragePath(document, path);
		if (!name)
			return std::nullopt;
		return std::string(scheme) + *name;
	}

	document = document.substr(0, document.find_first_of("?#"));
	std::string result(scheme);
	if (document.starts_with("//"))
	{
		const auto authority_end = document.find('/', 2);
		const auto authority = document.substr(0, authority_end);
		result += authority;
		document.remove_prefix(authority.size());
		if (document.empty() && !path.starts_with('/'))
			result += '/';
	}
	if (!path.starts_with('/'))
		result += Directory(document);
	result += path;
	return result;
}

ResourceFiles::ResourceFiles(std::vector<std::unique_ptr<Rml::FileInterface>> providers) : providers(std::move(providers)) {}

void ResourceFiles::AddProvider(std::unique_ptr<Rml::FileInterface> provider)
{
	providers.push_back(std::move(provider));
}

Rml::FileHandle ResourceFiles::Open(const Rml::String& path)
{
	const auto resolved = JoinResourcePath({}, path);
	if (!resolved)
		return {};

	auto file = std::make_unique<OpenResource>();
	for (const auto& provider : providers)
	{
		if (!provider)
			continue;
		if (const auto handle = provider->Open(*resolved))
		{
			*file = {provider.get(), handle};
			return reinterpret_cast<Rml::FileHandle>(file.release());
		}
	}
	return {};
}

void ResourceFiles::Close(Rml::FileHandle file)
{
	const std::unique_ptr<OpenResource> resource(&GetResource(file));
	resource->provider->Close(resource->handle);
}

size_t ResourceFiles::Read(void* buffer, size_t size, Rml::FileHandle file)
{
	const auto& resource = GetResource(file);
	return resource.provider->Read(buffer, size, resource.handle);
}

bool ResourceFiles::Seek(Rml::FileHandle file, long offset, int origin)
{
	const auto& resource = GetResource(file);
	return resource.provider->Seek(resource.handle, offset, origin);
}

size_t ResourceFiles::Tell(Rml::FileHandle file)
{
	const auto& resource = GetResource(file);
	return resource.provider->Tell(resource.handle);
}

size_t ResourceFiles::Length(Rml::FileHandle file)
{
	const auto& resource = GetResource(file);
	return resource.provider->Length(resource.handle);
}

} // namespace Sunfoil
