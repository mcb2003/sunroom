// SPDX-License-Identifier: MIT

#include "UiResources.h"
#include "Defaults.h"
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Factory.h>
#include <stdexcept>

namespace Sunfoil {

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
