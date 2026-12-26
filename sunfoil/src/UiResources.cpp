// SPDX-License-Identifier: MIT

#include "UiResources.h"
#include "Defaults.h"
#include "Resources.h"
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/StyleSheetContainer.h>
#include <Sunfoil/Resources.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>
#include <stdexcept>

namespace Sunfoil {
namespace {

struct ResourceFile {
	std::vector<std::byte> bytes;
	size_t position = 0;
};

ResourceFile& GetFile(Rml::FileHandle file)
{
	return *reinterpret_cast<ResourceFile*>(file);
}

} // namespace

Rml::FileHandle ResourceFiles::Open(const Rml::String& path)
{
	const auto name = JoinResourcePath({}, path);
	if (name)
	{
		auto bytes = provider.Load(*name);
		if (bytes)
			return reinterpret_cast<Rml::FileHandle>(new ResourceFile{std::move(*bytes)});
	}
	return {};
}

void ResourceFiles::Close(Rml::FileHandle file)
{
	delete &GetFile(file);
}

size_t ResourceFiles::Read(void* buffer, size_t size, Rml::FileHandle file)
{
	auto& resource = GetFile(file);
	const size_t count = std::min(size, resource.bytes.size() - resource.position);
	if (count != 0)
		std::memcpy(buffer, resource.bytes.data() + resource.position, count);
	resource.position += count;
	return count;
}

bool ResourceFiles::Seek(Rml::FileHandle file, long offset, int origin)
{
	auto& resource = GetFile(file);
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

size_t ResourceFiles::Tell(Rml::FileHandle file)
{
	return GetFile(file).position;
}

size_t ResourceFiles::Length(Rml::FileHandle file)
{
	return GetFile(file).bytes.size();
}

DefaultStyles::DefaultStyles() : defaults(Rml::Factory::InstanceStyleSheetString(default_style))
{
	if (!defaults)
		throw std::runtime_error("Could not parse the Sunfoil default stylesheet");
	Rml::RegisterPlugin(this);
}

int DefaultStyles::GetEventClasses()
{
	return EVT_BASIC | EVT_DOCUMENT;
}

void DefaultStyles::OnDocumentLoad(Rml::ElementDocument* document)
{
	const auto* styles = document->GetStyleSheetContainer();
	document->SetStyleSheetContainer(styles ? defaults->CombineStyleSheetContainer(*styles) : defaults);
}

void DefaultStyles::OnShutdown()
{
	defaults.reset();
}

} // namespace Sunfoil
