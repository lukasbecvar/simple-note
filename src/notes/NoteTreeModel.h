#pragma once
#include "notes/NoteManager.h"
#include <QAbstractListModel>
#include <QSet>
#include <QString>
#include <QStringList>

namespace sn
{
	class NoteTreeModel : public QAbstractListModel
	{
			Q_OBJECT
			Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY filterChanged)
			Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
			Q_PROPERTY(int noteCount READ noteCount NOTIFY countChanged)
			Q_PROPERTY(bool hasSections READ hasSections NOTIFY countChanged)
			Q_PROPERTY(int pinnedCount READ pinnedCount NOTIFY countChanged)

		public:
			static constexpr int kNameRole = Qt::UserRole + 1;
			static constexpr int kPathRole = Qt::UserRole + 2;
			static constexpr int kIsFolderRole = Qt::UserRole + 3;
			static constexpr int kDepthRole = Qt::UserRole + 4;
			static constexpr int kExpandedRole = Qt::UserRole + 5;
			static constexpr int kHasChildrenRole = Qt::UserRole + 6;
			static constexpr int kSubtitleRole = Qt::UserRole + 7;
			static constexpr int kPlainTextRole = Qt::UserRole + 8;
			static constexpr int kPinnedRole = Qt::UserRole + 9;
			static constexpr int kExternalRole = Qt::UserRole + 10;
			static constexpr int kSectionRole = Qt::UserRole + 11;
			explicit NoteTreeModel(QObject *parent = nullptr);
			int rowCount(const QModelIndex &parent = QModelIndex()) const override;
			QVariant data(const QModelIndex &index, int role) const override;
			QHash<int, QByteArray> roleNames() const override;
			void setTree(const QString &root, std::vector<notes::NoteEntry> tree);
			void clear();
			QString filter() const { return m_filter; }
			void setFilter(const QString &filter);
			QStringList expandedFolders() const;
			void setExpandedFolders(const QStringList &folders);
			int noteCount() const { return m_noteCount; }
			void setExternal(const QStringList &paths);
			QStringList external() const { return m_external; }
			void setPinned(const QStringList &paths);
			QStringList pinned() const { return m_pinned; }
			bool hasSections() const;
			QStringList visiblePinned() const;
			int pinnedCount() const { return static_cast<int>(visiblePinned().size()); }
			Q_INVOKABLE void toggleExpanded(int row);
			Q_INVOKABLE void setExpanded(const QString &folder, bool expanded);
			Q_INVOKABLE void reveal(const QString &path);
			Q_INVOKABLE int rowOf(const QString &path) const;
			Q_INVOKABLE QString firstNote() const;

		signals:
			void filterChanged();
			void countChanged();
			void expandedFoldersChanged();

		private:
			struct Row
			{
				QString path;
				QString name;
				QString subtitle;
				bool isFolder = false;
				int depth = 0;
				bool hasChildren = false;
				bool plainText = false;
				bool pinned = false;
				bool external = false;
				QString section;
				bool operator==(const Row &) const = default;
			};

		private:
			std::vector<Row> buildRows() const;
			Row noteRow(const std::filesystem::path &path, bool external) const;
			bool isTreeNote(const QString &path) const;
			void rebuild();
			QString m_root;
			std::vector<notes::NoteEntry> m_tree;
			std::vector<Row> m_rows;
			QSet<QString> m_expanded;
			QStringList m_external;
			QStringList m_pinned;
			QString m_filter;
			int m_noteCount = 0;
	};
}
