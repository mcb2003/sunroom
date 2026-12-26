// SPDX-License-Identifier: MIT

#include "Images.h"
#include "Resources.h"
#include "UiResources.h"
#include <RmlUi/Core/Core.h>
#include <Sunfoil/Resources.h>
#include <array>
#include <climits>
#include <cstdio>
#include <stdexcept>

namespace {

void Check(bool condition, const char* message)
{
	if (!condition)
		throw std::runtime_error(message);
}

class TestResources final : public Sunfoil::ResourceProvider {
public:
	std::optional<std::vector<std::byte>> Load(std::string_view path) override
	{
		if (path == "data/empty")
			return std::vector<std::byte>{};
		if (path == "data/bytes")
			return std::vector{std::byte{1}, std::byte{2}, std::byte{3}};
		if (path == "data/pixel.png")
		{
			// One RGBA pixel with colour (128, 64, 32) and alpha 128.
			constexpr unsigned char png[] = {
				0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00,
				0x00, 0x0d, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01,
				0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0x1f,
				0x15, 0xc4, 0x89, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x44, 0x41,
				0x54, 0x78, 0x9c, 0x63, 0x68, 0x70, 0x50, 0x68, 0x00, 0x00,
				0x03, 0x85, 0x01, 0x61, 0x0b, 0xea, 0xbe, 0xa8, 0x00, 0x00,
				0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae, 0x42, 0x60, 0x82
			};
			const auto* begin = reinterpret_cast<const std::byte*>(png);
			return std::vector<std::byte>(begin, begin + sizeof(png));
		}
		return std::nullopt;
	}
};

} // namespace

int main()
{
	try
	{
		using Sunfoil::JoinResourcePath;
		Check(JoinResourcePath("views/main.rml", "../data/./empty") == "data/empty", "Document-relative path");
		Check(JoinResourcePath("views/main.rml", "/data//bytes") == "data/bytes", "Root-relative path");
		Check(!JoinResourcePath("views/main.rml", "../../data/bytes"), "Path escaped the root");
		Check(!JoinResourcePath({}, "file:foo"), "Unexpected URI accepted");
		Check(!JoinResourcePath({}, "data\\bytes"), "Unexpected backslash accepted");

		TestResources provider;
		Sunfoil::ResourceFiles files(provider);
		const auto empty = files.Open("data/empty");
		Check(empty && files.Length(empty) == 0, "An empty resource should open");
		files.Close(empty);
		Check(!files.Open("data/missing"), "A missing resource should fail to open");

		const auto bytes = files.Open("data/bytes");
		Check(bytes && files.Length(bytes) == 3, "File length");
		Check(files.Seek(bytes, -2, SEEK_END) && files.Tell(bytes) == 1, "Seek from end");
		Check(!files.Seek(bytes, LONG_MIN, SEEK_CUR) && !files.Seek(bytes, LONG_MAX, SEEK_CUR), "Invalid seek succeeded");
		Check(files.Tell(bytes) == 1, "Invalid seek moved the cursor");
		std::array<unsigned char, 4> buffer{};
		Check(files.Read(buffer.data(), buffer.size(), bytes) == 2, "Read should stop at EOF");
		Check(buffer[0] == 2 && buffer[1] == 3 && files.Tell(bytes) == 3, "Read bytes and position");
		files.Close(bytes);

		Rml::SetFileInterface(&files);
		const auto image = Sunfoil::DecodeImage("data/pixel.png");
		Rml::SetFileInterface(nullptr);
		Check(image && image->dimensions == Rml::Vector2i(1, 1), "PNG decode");
		Check(image->pixels == Rml::Vector<Rml::byte>{64, 32, 16, 128}, "Premultiplied RGBA conversion");
		return 0;
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
}
