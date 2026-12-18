#include "notes/NoteTreeModel.h"
#include <QDir>
#include <QFileInfo>
#include <algorithm>
#include <functional>

namespace sn
{
	namespace
	{
		QString toQString(const std::filesystem::path &path)
		{
			return QDir::fromNativeSeparators(QString::fromStdString(notes::pathToUtf8(path)));
		}

		std::filesystem::path toPath(const QString &path)
		{
			return notes::pathFromUtf8(path.toStdString());
		}

		QString displayFolder(const QString &folder)
		{
			const QString home = QDir::homePath();
			if (folder == home)
			{
				return QStringLiteral("~");
			}
			if (folder.startsWith(home + QLatin1Char('/')))
			{
				return QStringLiteral("~") + folder.mid(home.size());
			}
			return QDir::toNativeSeparators(folder);
		}

		const QString kSectionPinned = QStringLiteral("pinned");
		const QString kSectionExternal = QStringLiteral("external");
		const QString kSectionNotes = QStringLiteral("notes");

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

	NoteTreeModel::NoteTreeModel(QObject *parent): QAbstractListModel(parent) {}

	int NoteTreeModel::rowCount(const QModelIndex &parent) const
	{
		return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
	}

	QVariant NoteTreeModel::data(const QModelIndex &index, int role) const
	{
		if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
		{
			return {};
		}
		const Row &row = m_rows[static_cast<std::size_t>(index.row())];
		switch (role)
		{
			case Qt::DisplayRole:
			case kNameRole:
				return row.name;
			case kPathRole:
				return row.path;
			case kIsFolderRole:
				return row.isFolder;
			case kDepthRole:
				return row.depth;
			case kExpandedRole:
				return row.isFolder && m_expanded.contains(row.path);
			case kHasChildrenRole:
				return row.hasChildren;
			case kSubtitleRole:
				return row.subtitle;
			case kPlainTextRole:
				return row.plainText;
			case kPinnedRole:
				return row.pinned;
			case kExternalRole:
				return row.external;
			case kSectionRole:
				return row.section;
			default:
				return {};
		}
	}

	QHash<int, QByteArray> NoteTreeModel::roleNames() const
	{
		return {
			{kNameRole, "name"},
			{kPathRole, "path"},
			{kIsFolderRole, "isFolder"},
			{kDepthRole, "depth"},
			{kExpandedRole, "expanded"},
			{kHasChildrenRole, "hasChildren"},
			{kSubtitleRole, "subtitle"},
			{kPlainTextRole, "plainText"},
			{kPinnedRole, "pinned"},
			{kExternalRole, "external"},
			{kSectionRole, "section"}
		};
	}

	void NoteTreeModel::setTree(const QString &root, std::vector<notes::NoteEntry> tree)
	{
		m_root = root;
		m_tree = std::move(tree);
		m_noteCount = countNotes(m_tree);
		rebuild();
	}

	void NoteTreeModel::setExternal(const QStringList &paths)
	{
		m_external = paths;
		rebuild();
	}

	void NoteTreeModel::setPinned(const QStringList &paths)
	{
		m_pinned = paths;
		rebuild();
	}

	bool NoteTreeModel::hasSections() const
	{
		return std::any_of(m_rows.begin(), m_rows.end(), [](const Row &row) { return row.section == kSectionPinned || row.section == kSectionExternal; });
	}

	QStringList NoteTreeModel::visiblePinned() const
	{
		QStringList paths;
		for (const Row &row : m_rows)
		{
			if (row.section == kSectionPinned)
			{
				paths << row.path;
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

	void NoteTreeModel::setFilter(const QString &filter)
	{
		if (filter == m_filter)
		{
			return;
		}
		m_filter = filter;
		rebuild();
		emit filterChanged();
	}

	QStringList NoteTreeModel::expandedFolders() const
	{
		return QStringList(m_expanded.begin(), m_expanded.end());
	}

	void NoteTreeModel::setExpandedFolders(const QStringList &folders)
	{
		m_expanded = QSet<QString>(folders.begin(), folders.end());
		rebuild();
	}

	bool NoteTreeModel::isTreeNote(const QString &path) const
	{
		std::function<bool(const std::vector<notes::NoteEntry> &)> find = [&](const auto &entries)
		{
			for (const auto &entry : entries)
			{
				if (entry.isFolder ? find(entry.children) : toQString(entry.path) == path)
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
		row.path = toQString(path);
		row.name = QString::fromStdString(notes::NoteManager::displayName(path));
		row.plainText = notes::NoteManager::isPlainTextFile(path);
		row.pinned = m_pinned.contains(row.path);
		row.external = external;
		const QString folder = QFileInfo(row.path).path();
		if (external)
		{
			row.subtitle = displayFolder(folder);
		}
		else
		{
			const QString relative = QDir(m_root).relativeFilePath(folder);
			row.subtitle = relative == QLatin1String(".") ? QString() : relative;
		}
		return row;
	}

	std::vector<NoteTreeModel::Row> NoteTreeModel::buildRows() const
	{
		std::vector<Row> rows;
		const QString needle = m_filter.trimmed();

		if (!needle.isEmpty())
		{
			auto consider = [&](const std::filesystem::path &path, bool external)
			{
				const QString name = QString::fromStdString(notes::NoteManager::displayName(path));
				if (name.contains(needle, Qt::CaseInsensitive))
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
			for (const QString &path : m_external)
			{
				consider(toPath(path), true);
			}
			std::stable_sort(rows.begin(), rows.end(),
				[&](const Row &a, const Row &b)
				{
					const bool as = a.name.startsWith(needle, Qt::CaseInsensitive);
					const bool bs = b.name.startsWith(needle, Qt::CaseInsensitive);
					if (as != bs)
					{
						return as;
					}
					return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
				}
			);
			return rows;
		}

		for (const QString &path : m_pinned)
		{
			const bool external = m_external.contains(path);
			if (external || isTreeNote(path))
			{
				Row row = noteRow(toPath(path), external);
				row.section = kSectionPinned;
				rows.push_back(row);
			}
		}

		std::function<void(const std::vector<notes::NoteEntry> &, int)> walk = [&](const auto &entries, int depth)
		{
			for (const auto &entry : entries)
			{
				Row row;
				row.path = toQString(entry.path);
				if (!entry.isFolder && m_pinned.contains(row.path))
				{
					continue; // listed at the top
				}
				row.name = QString::fromStdString(entry.name);
				row.isFolder = entry.isFolder;
				row.depth = depth;
				row.hasChildren = !entry.children.empty();
				row.plainText = !entry.isFolder && notes::NoteManager::isPlainTextFile(entry.path);
				row.section = kSectionNotes;
				rows.push_back(row);
				if (entry.isFolder && m_expanded.contains(row.path))
				{
					walk(entry.children, depth + 1);
				}
			}
		};
		walk(m_tree, 0);

		for (const QString &path : m_external)
		{
			if (!m_pinned.contains(path))
			{
				Row row = noteRow(toPath(path), true);
				row.section = kSectionExternal;
				rows.push_back(row);
			}
		}
		return rows;
	}

	void NoteTreeModel::rebuild()
	{
		std::vector<Row> rows = buildRows();
		if (rows == m_rows)
		{
			if (!m_rows.empty())
			{
				emit dataChanged(index(0), index(rowCount() - 1), {kExpandedRole});
			}
			emit countChanged();
			return;
		}
		beginResetModel();
		m_rows = std::move(rows);
		endResetModel();
		emit countChanged();
	}

	void NoteTreeModel::toggleExpanded(int row)
	{
		if (row < 0 || row >= rowCount() || !m_rows[static_cast<std::size_t>(row)].isFolder)
		{
			return;
		}
		const Row folder = m_rows[static_cast<std::size_t>(row)];
		const bool expanding = !m_expanded.contains(folder.path);

		if (!m_filter.isEmpty())
		{
			setExpanded(folder.path, expanding);
			return;
		}

		if (expanding)
		{
			m_expanded.insert(folder.path);
			std::vector<Row> rows = buildRows();
			const int added = static_cast<int>(rows.size() - m_rows.size());
			if (added > 0)
			{
				beginInsertRows(QModelIndex(), row + 1, row + added);
				m_rows = std::move(rows);
				endInsertRows();
			}
			else
			{
				m_rows = std::move(rows);
			}
		}
		else
		{
			m_expanded.remove(folder.path);
			std::vector<Row> rows = buildRows();
			const int removed = static_cast<int>(m_rows.size() - rows.size());
			if (removed > 0)
			{
				beginRemoveRows(QModelIndex(), row + 1, row + removed);
				m_rows = std::move(rows);
				endRemoveRows();
			}
			else
			{
				m_rows = std::move(rows);
			}
		}
		const QModelIndex idx = index(row);
		emit dataChanged(idx, idx, {kExpandedRole});
		emit countChanged();
		emit expandedFoldersChanged();
	}

	void NoteTreeModel::setExpanded(const QString &folder, bool expanded)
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
			m_expanded.remove(folder);
		}
		rebuild();
		emit expandedFoldersChanged();
	}

	void NoteTreeModel::reveal(const QString &path)
	{
		if (m_root.isEmpty() || m_pinned.contains(path) || m_external.contains(path))
		{
			return;
		}
		bool changed = false;
		QString dir = QFileInfo(path).path();
		while (dir.startsWith(m_root) && dir.size() > m_root.size())
		{
			if (!m_expanded.contains(dir))
			{
				m_expanded.insert(dir);
				changed = true;
			}
			dir = QFileInfo(dir).path();
		}
		if (changed)
		{
			rebuild();
			emit expandedFoldersChanged();
		}
	}

	int NoteTreeModel::rowOf(const QString &path) const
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

	QString NoteTreeModel::firstNote() const
	{
		const std::vector<Row> rows = buildRows();
		for (const Row &row : rows)
		{
			if (row.section == kSectionPinned)
			{
				return row.path;
			}
		}
		std::function<QString(const std::vector<notes::NoteEntry> &)> find = [&](const auto &entries) -> QString
		{
			// notes at this level first, then folders
			for (const auto &entry : entries)
			{
				if (!entry.isFolder)
				{
					return toQString(entry.path);
				}
			}
			for (const auto &entry : entries)
			{
				if (entry.isFolder)
				{
					if (QString found = find(entry.children); !found.isEmpty())
					{
						return found;
					}
				}
			}
			return {};
		};
		if (QString found = find(m_tree); !found.isEmpty())
		{
			return found;
		}
		for (const Row &row : rows)
		{
			if (row.section == kSectionExternal)
			{
				return row.path; // only files from elsewhere are left
			}
		}
		return {};
	}
}
