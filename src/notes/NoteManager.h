#pragma once
#include "notes/NoteFile.h"
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace sn::notes
{
	struct NoteEntry
	{
		std::filesystem::path path;
		std::string name;
		bool isFolder = false;
		std::vector<NoteEntry> children;
	};

	class NoteManager
	{
		public:
			explicit NoteManager(std::filesystem::path root);
			const std::filesystem::path &root() const { return m_root; }
			std::vector<NoteEntry> scan() const;
			[[nodiscard]] std::optional<std::filesystem::path> createNote(const std::filesystem::path &folder, std::string_view baseName, std::string_view content, std::string_view extension, std::string *error);
			[[nodiscard]] std::optional<std::filesystem::path> createFolder(const std::filesystem::path &folder, std::string_view baseName, std::string *error);
			[[nodiscard]] std::optional<std::filesystem::path> rename(const std::filesystem::path &entry, std::string_view newName, std::string *error);
			[[nodiscard]] std::optional<std::filesystem::path> move(const std::filesystem::path &entry, const std::filesystem::path &targetFolder, std::string *error);
			[[nodiscard]] bool remove(const std::filesystem::path &entry, std::string *error);
			bool folderContainsOnlyNotes(const std::filesystem::path &folder) const;
			bool contains(const std::filesystem::path &path) const;
			static bool isNoteFile(const std::filesystem::path &path);
			static bool isPlainTextFile(const std::filesystem::path &path);
			[[nodiscard]] static std::string validateName(std::string_view name);
			static std::string displayName(const std::filesystem::path &path);

		private:
			std::optional<std::filesystem::path> uniquePath(const std::filesystem::path &folder, std::string_view baseName, std::string_view extension, std::string *error) const;
			bool isInside(const std::filesystem::path &path, std::string *error) const;
			std::filesystem::path m_root;
	};
}
