// SPDX-License-Identifier: MIT

#pragma once

#include <RmlUi/Core/FileInterface.h>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Sunfoil {

inline constexpr std::string_view title_scheme = "title:";
inline constexpr std::string_view user_scheme = "user:";

// Unqualified paths inherit the document scheme or default to title:.
std::optional<std::string> JoinResourcePath(std::string_view document, std::string_view path);
std::optional<std::string> StoragePath(std::string_view document, std::string_view path);

class ResourceFiles final : public Rml::FileInterface {
public:
	explicit ResourceFiles(std::vector<std::unique_ptr<Rml::FileInterface>> providers);
	void AddProvider(std::unique_ptr<Rml::FileInterface> provider);

	Rml::FileHandle Open(const Rml::String& path) override;
	void Close(Rml::FileHandle file) override;
	size_t Read(void* buffer, size_t size, Rml::FileHandle file) override;
	bool Seek(Rml::FileHandle file, long offset, int origin) override;
	size_t Tell(Rml::FileHandle file) override;
	size_t Length(Rml::FileHandle file) override;

private:
	std::vector<std::unique_ptr<Rml::FileInterface>> providers;
};

} // namespace Sunfoil
