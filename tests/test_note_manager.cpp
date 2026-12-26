// note manager: scanning, creating, renaming, moving and deleting notes
#include "TemporaryFolder.h"
#include "notes/NoteManager.h"
#include <catch2/catch_test_macros.hpp>
#include <filesystem>

using namespace sn::notes;
namespace fs = std::filesystem;

namespace
{
	fs::path tempRoot(sn::TemporaryFolder &dir)
	{
		return pathFromUtf8(dir.path());
	}

	void touch(const fs::path &p, const std::string &content = "")
	{
		fs::create_directories(p.parent_path());
		REQUIRE(writeFileAtomic(p, content, nullptr));
	}

	std::string contentOf(const fs::path &path)
	{
		std::string content;
		REQUIRE(readFile(path, &content, nullptr));
		return content;
	}

	fs::path newNote(NoteManager &manager, std::string_view baseName = "Untitled", std::string_view content = {}, std::string_view extension = ".md")
	{
		const auto path = manager.createNote({}, baseName, content, extension, nullptr);
		REQUIRE(path);
		return *path;
	}

	fs::path newFolder(NoteManager &manager, std::string_view baseName = "New folder")
	{
		const auto path = manager.createFolder({}, baseName, nullptr);
		REQUIRE(path);
		return *path;
	}
}

TEST_CASE("Scan lists folders first and only notes (.md, .txt)", "[notes]")
{
	sn::TemporaryFolder dir;
	const fs::path root = tempRoot(dir);
	touch(root / "b.md");
	touch(root / "A.md");
	touch(root / "image.png");
	touch(root / ".hidden.md");
	touch(root / "Projects" / "Simple Note.md");
	touch(root / "Projects" / "notes.txt");
	fs::create_directories(root / ".git");

	NoteManager const manager(root);
	const auto entries = manager.scan();
	REQUIRE(entries.size() == 3);
	CHECK(entries[0].isFolder);
	CHECK(entries[0].name == "Projects");
	REQUIRE(entries[0].children.size() == 2);
	CHECK(entries[0].children[0].name == "notes");
	CHECK(NoteManager::isPlainTextFile(entries[0].children[0].path));
	CHECK(entries[0].children[1].name == "Simple Note");
	CHECK(entries[1].name == "A");
	CHECK(entries[2].name == "b");
}

TEST_CASE("New notes get unique default names", "[notes]")
{
	sn::TemporaryFolder dir;
	NoteManager manager(tempRoot(dir));
	CHECK(newNote(manager).filename() == "Untitled.md");
	CHECK(newNote(manager).filename() == "Untitled 2.md");
	CHECK(newNote(manager).filename() == "Untitled 3.md");
	CHECK(newFolder(manager).filename() == "New folder");
	CHECK(newFolder(manager).filename() == "New folder 2");
}

TEST_CASE("Renaming notes and folders", "[notes]")
{
	sn::TemporaryFolder dir;
	const fs::path root = tempRoot(dir);
	NoteManager manager(root);
	const fs::path note = newNote(manager, "Untitled", "text");

	const fs::path renamed = manager.rename(note, "Ideas", nullptr).value();
	CHECK(renamed == root / "Ideas.md");
	CHECK(contentOf(renamed) == "text");
	CHECK_FALSE(fs::exists(note));

	// a typed extension is tolerated
	CHECK(manager.rename(renamed, "Ideas 2.md", nullptr) == root / "Ideas 2.md");

	newNote(manager, "Taken");
	CHECK_FALSE(manager.rename(root / "Ideas 2.md", "Taken", nullptr).has_value());
	CHECK_FALSE(manager.rename(root / "Ideas 2.md", "a/b", nullptr).has_value());
	CHECK_FALSE(manager.rename(root / "Ideas 2.md", "", nullptr).has_value());
	CHECK_FALSE(manager.rename(root / "Ideas 2.md", "CON", nullptr).has_value());

	const fs::path folder = newFolder(manager, "Work");
	CHECK(manager.rename(folder, "Personal", nullptr) == root / "Personal");
}

TEST_CASE("Deleting never touches non-note files", "[notes]")
{
	sn::TemporaryFolder dir;
	const fs::path root = tempRoot(dir);
	touch(root / "keep.pdf");
	touch(root / "Only notes" / "a.md");
	touch(root / "Only notes" / "sub" / "b.md");
	touch(root / "Mixed" / "c.md");
	touch(root / "Mixed" / "photo.jpg");
	NoteManager manager(root);

	CHECK_FALSE(manager.remove(root / "keep.pdf", nullptr));
	CHECK(fs::exists(root / "keep.pdf"));
	CHECK_FALSE(manager.remove(root / "Mixed", nullptr));
	CHECK(fs::exists(root / "Mixed" / "photo.jpg"));
	REQUIRE(manager.remove(root / "Only notes", nullptr));
	CHECK_FALSE(fs::exists(root / "Only notes"));
	REQUIRE(manager.remove(root / "Mixed" / "c.md", nullptr));
	CHECK_FALSE(fs::exists(root / "Mixed" / "c.md"));
}

TEST_CASE("Paths outside the notes folder are rejected", "[notes]")
{
	sn::TemporaryFolder dir;
	const fs::path root = tempRoot(dir) / "notes";
	fs::create_directories(root);
	touch(tempRoot(dir) / "outside.md");
	NoteManager manager(root);
	CHECK(manager.contains(root / "x.md"));
	CHECK(manager.contains(root / "a" / ".." / "x.md"));
	CHECK_FALSE(manager.contains(root / ".." / "outside.md"));
	CHECK_FALSE(manager.contains(tempRoot(dir) / "notes2" / "x.md"));
	CHECK_FALSE(manager.remove(root / ".." / "outside.md", nullptr));
	CHECK(fs::exists(tempRoot(dir) / "outside.md"));
	CHECK_FALSE(manager.remove(root, nullptr));
}

TEST_CASE("Moving notes between folders", "[notes]")
{
	sn::TemporaryFolder dir;
	const fs::path root = tempRoot(dir);
	NoteManager manager(root);
	const fs::path note = newNote(manager, "Plan");
	const fs::path folder = newFolder(manager, "Work");
	CHECK(manager.move(note, folder, nullptr) == folder / "Plan.md");
	CHECK(manager.move(folder / "Plan.md", root, nullptr) == root / "Plan.md");
	CHECK_FALSE(manager.move(folder, folder, nullptr).has_value());
}

TEST_CASE("Plain text notes keep their type, and a typed extension changes it", "[notes]")
{
	sn::TemporaryFolder dir;
	const fs::path root = tempRoot(dir);
	NoteManager manager(root);
	const fs::path txt = newNote(manager, "Untitled", "hello", ".txt");
	CHECK(txt.filename() == "Untitled.txt");
	CHECK(newNote(manager, "Untitled", {}, ".txt").filename() == "Untitled 2.txt");
	CHECK_FALSE(manager.createNote({}, "Bad", {}, ".exe", nullptr).has_value());

	// renaming keeps ".txt"
	const fs::path todo = manager.rename(txt, "Todo", nullptr).value();
	CHECK(todo == root / "Todo.txt");
	CHECK(contentOf(todo) == "hello");

	// a typed extension switches between markdown and plain text
	const fs::path md = manager.rename(todo, "Todo.md", nullptr).value();
	CHECK(md == root / "Todo.md");
	CHECK(manager.rename(md, "Todo.TXT", nullptr) == root / "Todo.txt");
	CHECK(NoteManager::displayName(root / "Todo.txt") == "Todo");
}
