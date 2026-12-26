// settings: files written by the qt versions, escaping, paths and the trash
#include "TemporaryFolder.h"
#include "platform/Trash.h"
#include "settings/Settings.h"
#include <catch2/catch_test_macros.hpp>
#include <fstream>

using namespace sn;

namespace
{
	void write(const std::string &path, const std::string &content)
	{
		std::ofstream(path, std::ios::binary) << content;
	}
}

TEST_CASE("Settings written by the Qt versions are read", "[settings]")
{
	const TemporaryFolder folder;
	const std::string file = folder.filePath("s.ini");
	write(file, "[notes]\ndirectory=/home/u/Pozn\\xe1mky\nexpandedFolders=/a/b, \"/a/c, d\", /a/\xC4\x8D\nexternal=/one.md\npinned=@Invalid()\n\n"
		"[ui]\ncollapsedSections=\"pinned,external\"\nscale=1.25\nsidebarVisible=false\nsidebarWidth=277\nunknown=@ByteArray(\\x1\\0)\n");
	{
		Settings settings(file);
		CHECK(settings.notesDirectory() == "/home/u/Poznámky");
		CHECK(settings.expandedFolders() == std::vector<std::string>{"/a/b", "/a/c, d", "/a/č"});
		CHECK(settings.externalNotes() == std::vector<std::string>{"/one.md"});
		CHECK(settings.pinnedNotes().empty());
		CHECK(settings.value("collapsedSections") == "pinned,external");
		CHECK(settings.uiScale() == 1.25);
		CHECK_FALSE(settings.boolValue("sidebarVisible", true));
		CHECK(settings.sidebarWidth() == 277);
		settings.setSidebarWidth(300);
	}
	std::string saved;
	REQUIRE(notes::readFile(notes::pathFromUtf8(file), &saved, nullptr));
	CHECK(saved.find("unknown=@ByteArray(\\x1\\0)\n") != std::string::npos);
	CHECK(saved.find("sidebarWidth=300\n") != std::string::npos);
}

TEST_CASE("Unusual values survive saving", "[settings]")
{
	const TemporaryFolder folder;
	const std::string file = folder.filePath("sub/s.ini");
	const std::vector<std::string> values{"/a, b", " spaces ", "quote\"s", "back\\slash", "@at", "semi;colon", "ěšč 📝", ""};
	{
		Settings settings(file);
		settings.setPinnedNotes(values);
		settings.setExternalNotes({});
		settings.setValue("text", "a,b");
	}
	const Settings settings(file);
	CHECK(settings.pinnedNotes() == values);
	CHECK(settings.externalNotes().empty());
	CHECK(settings.value("text") == "a,b");
}

TEST_CASE("Paths and urls", "[settings]")
{
	// the current drive on windows
	const std::string root = paths::clean("/");
	CHECK(paths::clean("/a/./b/../c/") == root + "a/c");
	CHECK(paths::resolve("file:///tmp/a%20b.md") == root + "tmp/a b.md");
	CHECK(paths::toFileUrl("/tmp/a b#1.md") == "file:///tmp/a%20b%231.md");
	CHECK(paths::resolve("~/x") == paths::home() + "/x");
	CHECK(paths::baseName("/a/b.c.md") == "b.c");
	CHECK(paths::isUnder("/a/b", "/a"));
	CHECK_FALSE(paths::isUnder("/ab", "/a"));
}

#ifndef _WIN32
TEST_CASE("Deleted files go to the trash", "[settings]")
{
	const std::string folder = paths::home() + "/notes";
	std::filesystem::create_directories(folder);
	for (const char *content : {"first", "second"})
	{
		write(folder + "/a b.md", content);
		REQUIRE(moveToTrash(folder + "/a b.md"));
		CHECK_FALSE(paths::exists(folder + "/a b.md"));
	}
	const std::string trash = paths::dataHome() + "/Trash";
	CHECK(paths::exists(trash + "/files/a b.md"));
	CHECK(paths::exists(trash + "/files/a b.md.2"));
	std::string info;
	REQUIRE(notes::readFile(notes::pathFromUtf8(trash + "/info/a b.md.trashinfo"), &info, nullptr));
	CHECK(info.find("Path=" + paths::percentEncode(folder) + "/a%20b.md\n") != std::string::npos);
}
#endif
