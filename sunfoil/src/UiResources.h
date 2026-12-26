// SPDX-License-Identifier: MIT

#pragma once

#include <RmlUi/Core/Plugin.h>
#include <RmlUi/Core/StyleSheetContainer.h>
#include <RmlUi/Core/Types.h>

namespace Sunfoil {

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
