#pragma once
#include "base/Signal.h"
#include "notes/NoteManager.h"
#include <set>
#include <string>
#include <vector>

namespace sn
{
	// rows of the sidebar: pinned notes, the folder tree and files from elsewhere
	class NoteTreeModel
	{
		public:
			enum class Section
			{
				None,
				Pinned,
				Notes,
				External
			};

			struct Row
			{
				std::string path;
				std::string name;
				std::string subtitle;
				bool isFolder = false;
				int depth = 0;
				bool expanded = false;
				bool plainText = false;
				bool pinned = false;
				bool external = false;
				Section section = Section::None;
				bool operator==(const Row &) const = default;
			};

			const std::vector<Row> &rows() const { return m_rows; }
			int rowCount() const { return static_cast<int>(m_rows.size()); }
			void setTree(const std::string &root, std::vector<notes::NoteEntry> tree);
			void clear();
			const std::string &filter() const { return m_filter; }
			void setFilter(const std::string &filter);
			std::vector<std::string> expandedFolders() const;
			void setExpandedFolders(const std::vector<std::string> &folders);
			int noteCount() const { return m_noteCount; }
			void setExternal(const std::vector<std::string> &paths);
			void setPinned(const std::vector<std::string> &paths);
			bool hasSections() const;
			std::vector<std::string> visiblePinned() const;
			int pinnedCount() const { return static_cast<int>(visiblePinned().size()); }
			void toggleExpanded(int row);
			void setExpanded(const std::string &folder, bool expanded);
			void reveal(const std::string &path);
			int rowOf(const std::string &path) const;
			std::string firstNote() const;
			Signal<> changed;
			Signal<> expandedFoldersChanged;

		private:
			std::vector<Row> buildRows() const;
			Row noteRow(const std::filesystem::path &path, bool external) const;
			bool isTreeNote(const std::string &path) const;
			void rebuild();
			std::string m_root;
			std::vector<notes::NoteEntry> m_tree;
			std::vector<Row> m_rows;
			std::set<std::string> m_expanded;
			std::vector<std::string> m_external;
			std::vector<std::string> m_pinned;
			std::string m_filter;
			int m_noteCount = 0;
	};
}
