#pragma once
#include "notes/NoteFile.h"
#include "platform/Paths.h"
#include <filesystem>
#include <random>
#include <string>
#include <system_error>

namespace sn
{
	// folder removed at the end of a test
	class TemporaryFolder
	{
		public:
			TemporaryFolder(): m_path(paths::clean(notes::pathToUtf8(std::filesystem::temp_directory_path())) + "/simple-note-" + std::to_string(std::random_device{}()))
			{
				std::filesystem::create_directories(notes::pathFromUtf8(m_path));
			}

			~TemporaryFolder()
			{
				std::error_code ignored;
				std::filesystem::remove_all(notes::pathFromUtf8(m_path), ignored);
			}

			TemporaryFolder(const TemporaryFolder &) = delete;
			TemporaryFolder &operator=(const TemporaryFolder &) = delete;
			const std::string &path() const { return m_path; }
			std::string filePath(const std::string &name) const { return m_path + "/" + name; }

		private:
			std::string m_path;
	};
}
