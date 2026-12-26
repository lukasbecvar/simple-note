// note files: atomic writes, unicode names, bom and line ending handling
#include "TemporaryFolder.h"
#include "notes/NoteFile.h"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>

using namespace sn::notes;
using sn::TemporaryFolder;
namespace fs = std::filesystem;

namespace
{
	fs::path tempRoot(TemporaryFolder &dir)
	{
		return pathFromUtf8(dir.path());
	}

	std::string contentOf(const fs::path &path)
	{
		std::string content;
		REQUIRE(readFile(path, &content, nullptr));
		return content;
	}
}

TEST_CASE("Atomic write creates and replaces files", "[filesystem]")
{
	TemporaryFolder dir;
	const fs::path file = tempRoot(dir) / "note.md";

	REQUIRE(writeFileAtomic(file, "first", nullptr));
	CHECK(contentOf(file) == "first");
	REQUIRE(writeFileAtomic(file, "second, longer content", nullptr));
	CHECK(contentOf(file) == "second, longer content");
	REQUIRE(writeFileAtomic(file, "", nullptr));
	CHECK(contentOf(file).empty());

	// no temporary files left behind
	int count = 0;
	for ([[maybe_unused]] const auto &entry : fs::directory_iterator(tempRoot(dir)))
	{
		++count;
	}
	CHECK(count == 1);
}

TEST_CASE("Atomic write fails cleanly in a missing directory", "[filesystem]")
{
	TemporaryFolder dir;
	std::string error;
	CHECK_FALSE(writeFileAtomic(tempRoot(dir) / "missing" / "x.md", "x", &error));
	CHECK_FALSE(error.empty());
}

TEST_CASE("Unicode file names", "[filesystem]")
{
	TemporaryFolder dir;
	const fs::path file = tempRoot(dir) / pathFromUtf8("Poznámky – ěščř 📝.md");
	REQUIRE(writeFileAtomic(file, "obsah", nullptr));
	CHECK(fs::exists(file));
	CHECK(pathToUtf8(file.filename()) == "Poznámky – ěščř 📝.md");
	CHECK(contentOf(file) == "obsah");
}

TEST_CASE("Reading a missing file fails with a message", "[filesystem]")
{
	TemporaryFolder dir;
	std::string content = "unchanged";
	std::string error;
	CHECK_FALSE(readFile(tempRoot(dir) / "nope.md", &content, &error));
	CHECK(content == "unchanged");
	CHECK_FALSE(error.empty());
}

TEST_CASE("Note decoding keeps BOM and line ending style", "[filesystem]")
{
	const NoteText windows = decodeNote("\xEF\xBB\xBF# A\r\n\r\nb\r\n");
	CHECK(windows.hadBom);
	CHECK(windows.crlf);
	CHECK(windows.text == "# A\n\nb\n");
	CHECK(encodeNote(windows.text, windows.hadBom, windows.crlf) == "\xEF\xBB\xBF# A\r\n\r\nb\r\n");

	const NoteText unix = decodeNote("a\nb\n");
	CHECK_FALSE(unix.hadBom);
	CHECK_FALSE(unix.crlf);
	CHECK(encodeNote(unix.text, false, false) == "a\nb\n");
}

TEST_CASE("Content hash distinguishes content", "[filesystem]")
{
	CHECK(contentHash("a") == contentHash("a"));
	CHECK(contentHash("a") != contentHash("b"));
	CHECK(contentHash("") != contentHash(" "));
}
