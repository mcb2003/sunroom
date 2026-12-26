// SPDX-License-Identifier: MIT

#include "Images.h"
#include "Resources.h"
#include <RmlUi/Core/Core.h>
#include <Sunfoil/Resources.h>
#include <array>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <stdexcept>

namespace {

void Check(bool condition, const char* message)
{
	if (!condition)
		throw std::runtime_error(message);
}

class TestResources final : public Rml::FileInterface {
public:
	explicit TestResources(const std::filesystem::path& root) : storage(Sunfoil::OpenTitleResources(root.string())) {}

	Rml::FileHandle Open(const Rml::String& path) override
	{
		if (path == "title:data/bytes" || path == "test:bytes" || path == "smb://tv/share/bytes")
			return storage->Open("title:override");
		return {};
	}

	void Close(Rml::FileHandle file) override { storage->Close(file); }
	size_t Read(void* buffer, size_t size, Rml::FileHandle file) override { return storage->Read(buffer, size, file); }
	bool Seek(Rml::FileHandle file, long offset, int origin) override { return storage->Seek(file, offset, origin); }
	size_t Tell(Rml::FileHandle file) override { return storage->Tell(file); }
	size_t Length(Rml::FileHandle file) override { return storage->Length(file); }

private:
	std::unique_ptr<Rml::FileInterface> storage;
};

void WriteFile(const std::filesystem::path& path, std::string_view bytes)
{
	std::ofstream stream(path, std::ios::binary);
	stream.exceptions(std::ios::failbit | std::ios::badbit);
	if (!bytes.empty())
		stream.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
	stream.close();
}

} // namespace

int main(int argc, char** argv)
{
	try
	{
		using Sunfoil::JoinResourcePath;
		Check(argc == 2, "Expected the fixture directory");
		Check(JoinResourcePath("views/main.rml", "../data/./empty") == "title:data/empty", "Implicit title path");
		Check(JoinResourcePath("title:views/main.rml", "/data//bytes") == "title:data/bytes", "Root-relative title path");
		Check(JoinResourcePath("user:theme/main.rml", "../bytes") == "user:bytes", "Document-relative user path");
		Check(!JoinResourcePath("title:views/main.rml", "../../data/bytes"), "Path escaped the root");
		Check(JoinResourcePath("file:/tmp/main.rml", "theme.rcss") == "file:/tmp/theme.rcss", "Local document-relative path");
		Check(JoinResourcePath("smb://tv/share/main.rml", "bytes") == "smb://tv/share/bytes", "Preserve remote authority");
		Check(JoinResourcePath("smb://tv/share/main.rml", "/bytes") == "smb://tv/bytes", "Remote root-relative path");
		Check(JoinResourcePath("title:main.rml", "smb://tv/share/bytes") == "smb://tv/share/bytes", "Explicit path should keep its scheme");
		Check(!JoinResourcePath({}, "data\\bytes"), "Unexpected backslash accepted");

		const std::filesystem::path root(argv[1]);
		std::filesystem::create_directories(root / "data");
		WriteFile(root / "data/empty", "");
		WriteFile(root / "data/bytes", "fallback");
		WriteFile(root / "override", "\x01\x02\x03");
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
		WriteFile(root / "data/pixel.png", {reinterpret_cast<const char*>(png), sizeof(png)});

		Sunfoil::ResourceFiles files({});
		files.AddProvider(std::make_unique<TestResources>(root));
		files.AddProvider(Sunfoil::OpenTitleResources(root.string()));
		files.AddProvider(Sunfoil::OpenFileResources());

		const auto empty = files.Open("data/empty");
		Check(empty && files.Length(empty) == 0, "An empty resource should open through the fallback provider");
		Check(!files.Open("data/missing"), "A missing resource should fail to open");
		Check(!files.Open("title:../override"), "Explicit title path escaped the root");
		Check(!files.Open("file:data/bytes"), "Relative filesystem path should fail to open");

		const auto bytes = files.Open("data/bytes");
		Check(bytes && files.Length(bytes) == 3, "First matching provider should win");
		Check(files.Length(empty) == 0, "Open handles should keep their own provider");
		files.Close(empty);
		Check(files.Seek(bytes, -2, SEEK_END) && files.Tell(bytes) == 1, "Seek from end");
		Check(!files.Seek(bytes, LONG_MIN, SEEK_CUR) && !files.Seek(bytes, LONG_MAX, SEEK_CUR), "Invalid seek succeeded");
		Check(files.Tell(bytes) == 1, "Invalid seek moved the cursor");
		std::array<unsigned char, 4> buffer{};
		Check(files.Read(buffer.data(), buffer.size(), bytes) == 2, "Read should stop at EOF");
		Check(buffer[0] == 2 && buffer[1] == 3 && files.Tell(bytes) == 3, "Read bytes and position");
		files.Close(bytes);

		for (const std::string_view path : {"test:bytes", "smb://tv/share/bytes"})
		{
			const auto file = files.Open(Rml::String(path));
			Check(file && files.Length(file) == 3, "One provider should handle multiple schemes");
			files.Close(file);
		}
		const auto local = files.Open("file:" + (root / "data/bytes").generic_string());
		Check(local && files.Length(local) == 8, "Filesystem provider should open an explicit path");
		Check(files.Read(buffer.data(), buffer.size(), local) == 4 && buffer[0] == 'f', "Filesystem read");
		files.Close(local);

		// CTest redirects SDL's Linux user storage into the fixture directory.
		const auto user_root = root / "user-storage";
		if (const char* data_home = std::getenv("XDG_DATA_HOME"); data_home && user_root == data_home)
		{
			const auto app_storage = user_root / "Sunfoil" / "ResourceTest";
			std::filesystem::create_directories(app_storage);
			WriteFile(app_storage / "theme", "custom");
			files.AddProvider(Sunfoil::OpenUserResources("Sunfoil", "ResourceTest"));
			const auto user = files.Open("user:theme");
			Check(user && files.Length(user) == 6, "User storage provider");
			files.Close(user);
		}

		Rml::SetFileInterface(&files);
		const auto image = Sunfoil::DecodeImage("title:data/pixel.png");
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
