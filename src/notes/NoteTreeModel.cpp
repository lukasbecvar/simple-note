#include "notes/NoteTreeModel.h"
#include "base/Text.h"
#include "platform/Paths.h"
#include <algorithm>
#include <functional>

namespace sn
{
	namespace
	{
		std::string fromPath(const std::filesystem::path &path)
		{
			return paths::clean(notes::pathToUtf8(path));
		}

		std::filesystem::path toPath(const std::string &path)
		{
			return notes::pathFromUtf8(path);
		}

		bool contains(const std::vector<std::string> &list, const std::string &value)
		{
			return std::find(list.begin(), list.end(), value) != list.end();
		}

		int countNotes(const std::vector<notes::NoteEntry> &entries)
		{
			int n = 0;
			for (const auto &e : entries)
			{
				n += e.isFolder ? countNotes(e.children) : 1;
			}
			return n;
		}
	}

	void NoteTreeModel::setTree(const std::string &root, std::vector<notes::NoteEntry> tree)
	{
		m_root = root;
		m_tree = std::move(tree);
		m_noteCount = countNotes(m_tree);
		rebuild();
	}

	void NoteTreeModel::setExternal(const std::vector<std::string> &paths)
	{
		m_external = paths;
		rebuild();
	}

	void NoteTreeModel::setPinned(const std::vector<std::string> &paths)
	{
		m_pinned = paths;
		rebuild();
	}

	bool NoteTreeModel::hasSections() const
	{
		return std::any_of(m_rows.begin(), m_rows.end(), [](const Row &row) { return row.section == Section::Pinned || row.section == Section::External; });
	}

	std::vector<std::string> NoteTreeModel::visiblePinned() const
	{
		std::vector<std::string> paths;
		for (const Row &row : m_rows)
		{
			if (row.section == Section::Pinned)
			{
				paths.push_back(row.path);
			}
		}
		return paths;
	}

	void NoteTreeModel::clear()
	{
		m_root.clear();
		m_tree.clear();
		m_expanded.clear();
		m_external.clear();
		m_pinned.clear();
		m_noteCount = 0;
		rebuild();
	}

	void NoteTreeModel::setFilter(const std::string &filter)
	{
		if (filter == m_filter)
		{
			return;
		}
		m_filter = filter;
		rebuild();
	}

	std::vector<std::string> NoteTreeModel::expandedFolders() const
	{
		return std::vector<std::string>(m_expanded.begin(), m_expanded.end());
	}

	void NoteTreeModel::setExpandedFolders(const std::vector<std::string> &folders)
	{
		m_expanded = std::set<std::string>(folders.begin(), folders.end());
		rebuild();
	}

	bool NoteTreeModel::isTreeNote(const std::string &path) const
	{
		std::function<bool(const std::vector<notes::NoteEntry> &)> find = [&](const auto &entries)
		{
			for (const auto &entry : entries)
			{
				if (entry.isFolder ? find(entry.children) : fromPath(entry.path) == path)
				{
					return true;
				}
			}
			return false;
		};
		return find(m_tree);
	}

	NoteTreeModel::Row NoteTreeModel::noteRow(const std::filesystem::path &path, bool external) const
	{
		Row row;
		row.path = fromPath(path);
		row.name = notes::NoteManager::displayName(path);
		row.plainText = notes::NoteManager::isPlainTextFile(path);
		row.pinned = contains(m_pinned, row.path);
		row.external = external;
		const std::string folder = paths::parent(row.path);
		if (external)
		{
			row.subtitle = paths::display(folder);
		}
		else
		{
			const std::string relative = paths::relative(folder, m_root);
			row.subtitle = relative == "." ? std::string() : relative;
		}
		return row;
	}

	std::vector<NoteTreeModel::Row> NoteTreeModel::buildRows() const
	{
		std::vector<Row> rows;
		const std::string needle = text::trimmed(m_filter);

		if (!needle.empty())
		{
			auto consider = [&](const std::filesystem::path &path, bool external)
			{
				const std::string name = notes::NoteManager::displayName(path);
				if (text::containsIgnoreCase(name, needle))
				{
					rows.push_back(noteRow(path, external));
				}
			};
			std::function<void(const std::vector<notes::NoteEntry> &)> collect = [&](const auto &entries)
			{
				for (const auto &entry : entries)
				{
					if (entry.isFolder)
					{
						collect(entry.children);
					}
					else
					{
						consider(entry.path, false);
					}
				}
			};
			collect(m_tree);
			for (const std::string &path : m_external)
			{
				consider(toPath(path), true);
			}
			std::stable_sort(rows.begin(), rows.end(),
				[&](const Row &a, const Row &b)
				{
					const bool as = text::startsWithIgnoreCase(a.name, needle);
					const bool bs = text::startsWithIgnoreCase(b.name, needle);
					if (as != bs)
					{
						return as;
					}
					return text::compareIgnoreCase(a.name, b.name) < 0;
				}
			);
			return rows;
		}

		for (const std::string &path : m_pinned)
		{
			const bool external = contains(m_external, path);
			if (external || isTreeNote(path))
			{
				Row row = noteRow(toPath(path), external);
				row.section = Section::Pinned;
				rows.push_back(row);
			}
		}

		std::function<void(const std::vector<notes::NoteEntry> &, int)> walk = [&](const auto &entries, int depth)
		{
			for (const auto &entry : entries)
			{
				Row row;
				row.path = fromPath(entry.path);
				if (!entry.isFolder && contains(m_pinned, row.path))
				{
					continue; // listed at the top
				}
				row.name = entry.name;
				row.isFolder = entry.isFolder;
				row.depth = depth;
				row.expanded = entry.isFolder && m_expanded.contains(row.path);
				row.plainText = !entry.isFolder && notes::NoteManager::isPlainTextFile(entry.path);
				row.section = Section::Notes;
				rows.push_back(row);
				if (row.expanded)
				{
					walk(entry.children, depth + 1);
				}
			}
		};
		walk(m_tree, 0);

		for (const std::string &path : m_external)
		{
			if (!contains(m_pinned, path))
			{
				Row row = noteRow(toPath(path), true);
				row.section = Section::External;
				rows.push_back(row);
			}
		}
		return rows;
	}

	void NoteTreeModel::rebuild()
	{
		m_rows = buildRows();
		changed.emit();
	}

	void NoteTreeModel::toggleExpanded(int row)
	{
		if (row >= 0 && row < rowCount() && m_rows[static_cast<std::size_t>(row)].isFolder)
		{
			const std::string folder = m_rows[static_cast<std::size_t>(row)].path;
			setExpanded(folder, !m_expanded.contains(folder));
		}
	}

	void NoteTreeModel::setExpanded(const std::string &folder, bool expanded)
	{
		const bool has = m_expanded.contains(folder);
		if (has == expanded)
		{
			return;
		}
		if (expanded)
		{
			m_expanded.insert(folder);
		}
		else
		{
			m_expanded.erase(folder);
		}
		rebuild();
		expandedFoldersChanged.emit();
	}

	void NoteTreeModel::reveal(const std::string &path)
	{
		if (m_root.empty() || contains(m_pinned, path) || contains(m_external, path))
		{
			return;
		}
		bool opened = false;
		std::string dir = paths::parent(path);
		while (dir != m_root && paths::isUnder(dir, m_root))
		{
			if (!m_expanded.contains(dir))
			{
				m_expanded.insert(dir);
				opened = true;
			}
			dir = paths::parent(dir);
		}
		if (opened)
		{
			rebuild();
			expandedFoldersChanged.emit();
		}
	}

	int NoteTreeModel::rowOf(const std::string &path) const
	{
		for (std::size_t i = 0; i < m_rows.size(); ++i)
		{
			if (m_rows[i].path == path)
			{
				return static_cast<int>(i);
			}
		}
		return -1;
	}

	std::string NoteTreeModel::firstNote() const
	{
		const std::vector<Row> rows = buildRows();
		for (const Row &row : rows)
		{
			if (row.section == Section::Pinned)
			{
				return row.path;
			}
		}
		std::function<std::string(const std::vector<notes::NoteEntry> &)> find = [&](const auto &entries) -> std::string
		{
			// notes at this level first, then folders
			for (const auto &entry : entries)
			{
				if (!entry.isFolder)
				{
					return fromPath(entry.path);
				}
			}
			for (const auto &entry : entries)
			{
				if (entry.isFolder)
				{
					if (const std::string found = find(entry.children); !found.empty())
					{
						return found;
					}
				}
			}
			return {};
		};
		if (const std::string found = find(m_tree); !found.empty())
		{
			return found;
		}
		for (const Row &row : rows)
		{
			if (row.section == Section::External)
			{
				return row.path; // only files from elsewhere are left
			}
		}
		return {};
	}
}
