// SPDX-License-Identifier: MIT

#pragma once

#include "FontEngineInterfaceHarfBuzz.h"
#include "UiResources.h"
#include "sdl/SdlPlatform.h"
#include <RmlUi/Accessibility/AccessibilityBridge.h>
#include <Sunfoil/Application.h>
#include <optional>

namespace Sunfoil {

struct Application::Data {
	explicit Data(const Options& options, std::unique_ptr<ResourceProvider> custom_provider);
	~Data();

	// Run after construction so failures here still run ~Data.
	void Initialise();
	void Wake() const noexcept;

	class SdlSession {
	public:
		explicit SdlSession(const std::string& app_id);
		~SdlSession();

	private:
		static inline bool active = false;
	};

	SdlSession sdl; // SDL video must outlive the system interface's cursors.
	std::unique_ptr<ResourceProvider> provider;
	ResourceFiles files;
	SystemInterface_SDL system;
	FontEngineInterfaceHarfBuzz fonts;
	std::optional<Rml::AccessibilityBridge> bridge;
	std::optional<DefaultStyles> styles;
	Window* window = nullptr;
	Uint32 wake_event = 0;
	bool rml_initialised = false;
	bool quit_requested = false;
	bool started = false;
};

} // namespace Sunfoil
