// SPDX-License-Identifier: MIT

#pragma once

#include "FontEngineInterfaceHarfBuzz.h"
#include "Resources.h"
#include "UiResources.h"
#include "sdl/SdlPlatform.h"
#include <RmlUi/Accessibility/AccessibilityBridge.h>
#include <Sunfoil/Application.h>
#include <optional>
#include <unordered_map>

namespace Sunfoil {

struct Application::Data {
	explicit Data(const Options& options, std::vector<std::unique_ptr<Rml::FileInterface>> providers);
	~Data();

	// Run after construction so failures here still run ~Data.
	void Initialise();
	void Wake(Rml::AccessibilityContext* target = nullptr) const noexcept;

	class SdlSession {
	public:
		explicit SdlSession(const std::string& app_id);
		~SdlSession();

	private:
		static inline bool active = false;
	};

	SdlSession sdl; // SDL video must outlive the system interface's cursors.
	ResourceFiles files;
	SystemInterface_SDL system;
	FontEngineInterfaceHarfBuzz fonts;
	std::optional<Rml::AccessibilityBridge> bridge;
	std::optional<DefaultStyles> styles;
	std::unordered_map<SDL_WindowID, Window*> windows;
	Uint32 wake_event = 0;
	bool rml_initialised = false;
	bool quit_requested = false;
	bool started = false;
};

} // namespace Sunfoil
