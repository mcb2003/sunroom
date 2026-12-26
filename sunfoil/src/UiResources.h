// SPDX-License-Identifier: MIT

#pragma once

#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/Plugin.h>
#include <RmlUi/Core/StyleSheetContainer.h>
#include <RmlUi/Core/Types.h>

namespace Sunfoil {

class ResourceProvider;

class ResourceFiles final : public Rml::FileInterface {
public:
	explicit ResourceFiles(ResourceProvider& provider) : provider(provider) {}

	Rml::FileHandle Open(const Rml::String& path) override;
	void Close(Rml::FileHandle file) override;
	size_t Read(void* buffer, size_t size, Rml::FileHandle file) override;
	bool Seek(Rml::FileHandle file, long offset, int origin) override;
	size_t Tell(Rml::FileHandle file) override;
	size_t Length(Rml::FileHandle file) override;

private:
	ResourceProvider& provider;
};

class DefaultStyles final : public Rml::Plugin {
public:
	DefaultStyles();
	int GetEventClasses() override;
	void OnDocumentLoad(Rml::ElementDocument* document) override;
	void OnShutdown() override;

private:
	Rml::SharedPtr<Rml::StyleSheetContainer> defaults;
};

} // namespace Sunfoil
