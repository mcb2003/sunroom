// SPDX-License-Identifier: MIT

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/EventListener.h>
#include <SDL3/SDL_filesystem.h>
#include <Sunfoil/Application.h>
#include <Sunfoil/Window.h>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <format>
#include <numbers>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

constexpr int minutes_per_day = 1440;
constexpr std::array buttons{
	std::pair{"hour-earlier", -60}, std::pair{"hour-later", 60},
	std::pair{"quarter-earlier", -15}, std::pair{"quarter-later", 15},
};

std::string FindAssets()
{
	const char* base_path = SDL_GetBasePath();
	if (!base_path)
		throw std::runtime_error("Could not locate Daylight's executable directory");
	const std::filesystem::path base(base_path);
	const auto local = base / "daylight-assets";
	if (std::filesystem::is_directory(local))
		return local.string();
	return (base / DAYLIGHT_INSTALLED_ASSETS).lexically_normal().string();
}

class DaylightWindow final : public Sunfoil::Window, private Rml::EventListener {
public:
	explicit DaylightWindow(Sunfoil::Application& application) : Window(application, {.title = "Daylight"})
	{
		document = GetContext().LoadDocument("title:daylight.rml");
		if (!document)
			throw std::runtime_error("Could not load daylight.rml");

		Refresh();
		for (auto [id, minutes] : buttons)
			GetElement(id).AddEventListener(Rml::EventId::Click, this);

		document->Show();
		GetElement("hour-earlier").Focus(true);
	}

	~DaylightWindow() override
	{
		for (auto [id, minutes] : buttons)
			GetElement(id).RemoveEventListener(Rml::EventId::Click, this);
	}

private:
	Rml::Element& GetElement(const char* id)
	{
		auto* element = document->GetElementById(id);
		if (!element)
			throw std::runtime_error(std::string("Missing Daylight element: ") + id);
		return *element;
	}

	void ProcessEvent(Rml::Event& event) override
	{
		const auto& id = event.GetCurrentElement()->GetId();
		for (auto [button, minutes] : buttons)
		{
			if (id == button)
			{
				time = (time + minutes + minutes_per_day) % minutes_per_day;
				Refresh();
				break;
			}
		}
	}

	void Refresh()
	{
		const char* phase = time < 300 || time >= 1260 ? "Night" :
			time < 480 ? "Dawn" : time < 1080 ? "Daytime" : "Dusk";
		const int hour = time / 60;
		const auto label = std::format("{}:{:02} {} · {}", (hour + 11) % 12 + 1, time % 60, hour < 12 ? "AM" : "PM", phase);
		GetElement("time").SetInnerRML(label);

		auto& sky = GetElement("sky");
		sky.SetClass("night", time < 300 || time >= 1260);
		sky.SetClass("dawn", time >= 300 && time < 480);
		sky.SetClass("dusk", time >= 1080 && time < 1260);

		const bool daylight = time >= 360 && time <= 1200;
		auto& sun = GetElement("sun");
		sun.SetClass("below-horizon", !daylight);
		if (daylight)
		{
			const double progress = (time - 360) / 840.0;
			sun.SetProperty("left", std::to_string(10 + progress * 80) + "%");
			sun.SetProperty("top", std::to_string(83 - std::sin(progress * std::numbers::pi) * 66) + "%");
		}
	}

	Rml::ElementDocument* document = nullptr;
	int time = 780;
};

void LoadFonts()
{
	if (!Rml::LoadFontFace("title:fonts/LatoLatin-Regular.ttf") ||
		!Rml::LoadFontFace("title:fonts/LatoLatin-Bold.ttf") ||
		!Rml::LoadFontFace("title:fonts/Cairo-Regular.ttf") ||
		!Rml::LoadFontFace("title:fonts/Poppins-Regular.ttf"))
		throw std::runtime_error("Could not load Daylight's bundled fonts");
}

} // namespace

int main()
{
	try
	{
		Sunfoil::Application application({.app_id = "org.sunroom.Daylight", .resource_root = FindAssets()});
		LoadFonts();
		DaylightWindow window(application);
		return application.Run();
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "Daylight: %s\n", error.what());
		return 1;
	}
}
