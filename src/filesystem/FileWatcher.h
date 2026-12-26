#pragma once
#include "base/EventLoop.h"
#include "base/Signal.h"
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace sn
{
	class FileWatcher
	{
		public:
			FileWatcher();
			~FileWatcher();
			FileWatcher(const FileWatcher &) = delete;
			FileWatcher &operator=(const FileWatcher &) = delete;
			void setRoot(const std::string &root);
			void setExtraFolders(const std::vector<std::string> &folders);
			void setWatchedFile(const std::string &file);
			const std::string &watchedFile() const { return m_file; }
			void refreshFolders();
			Signal<> treeChanged;
			Signal<std::string> fileChanged;

		private:
			class Backend;
			void onChange(const std::string &folder, const std::string &name, bool structural);
			std::string m_root;
			std::vector<std::string> m_extraFolders;
			std::string m_file;
			Timer m_treeTimer;
			Timer m_fileTimer;
			std::unique_ptr<Backend> m_backend;
	};
}
