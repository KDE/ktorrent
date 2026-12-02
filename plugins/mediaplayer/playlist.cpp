/*
    SPDX-FileCopyrightText: 2009 Joris Guisson <joris.guisson@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "playlist.h"

#include <algorithm>

#include <QFile>
#include <QFileInfo>
#include <QIcon>
#include <QMimeData>
#include <QStringList>
#include <QTextStream>
#include <QTime>
#include <QUrl>

#include <KLocalizedString>

#include "mediaplayer.h"
#include <taglib/tag.h>
#include <util/log.h>

using namespace bt;

namespace kt
{
PlayList::PlayList(kt::MediaFileCollection *collection, kt::MediaPlayer *player, QObject *parent)
    : QAbstractItemModel(parent)
    , collection(collection)
    , player(player)
{
    connect(player, &MediaPlayer::playing, this, &PlayList::onPlaying);
}

PlayList::~PlayList()
{
}

void PlayList::addFile(const MediaFileRef &file)
{
    QByteArray name = QFile::encodeName(file.path());
    auto ref = std::make_unique<TagLib::FileRef>(name.data(), true, TagLib::AudioProperties::Fast);

    beginInsertRows({}, rowCount(), rowCount());
    files.emplace_back(file, std::move(ref));
    endInsertRows();
}

void PlayList::removeFile(const MediaFileRef &file)
{
    int row = 0;
    bool found = false;
    for (const PlayListItem &item : std::as_const(files)) {
        if (item.file_ref == file) {
            found = true;
            break;
        }
        row++;
    }

    if (found) {
        removeRow(row);
    }
}

MediaFileRef PlayList::fileForIndex(const QModelIndex &index) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return MediaFileRef(QString());
    } else {
        return files.at(index.row()).file_ref;
    }
}

void PlayList::clear()
{
    beginResetModel();
    files.clear();
    endResetModel();
}

QVariant PlayList::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Vertical || role != Qt::DisplayRole) {
        return QVariant();
    }

    switch (Column{section}) {
    case Column::TITLE:
        return i18n("Title");
    case Column::ARTIST:
        return i18n("Artist");
    case Column::ALBUM:
        return i18n("Album");
    case Column::LENGTH:
        return i18n("Length");
    case Column::YEAR:
        return i18n("Year");
    default:
        return QVariant();
    }
}

QVariant PlayList::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return QVariant{};
    }

    if (role != Qt::DisplayRole && role != Qt::UserRole && role != Qt::DecorationRole) {
        return QVariant();
    }

    const PlayListItem &item = files.at(index.row());
    const MediaFileRef &file = item.file_ref;
    const TagLib::FileRef *ref = item.tag_lib_ref.get();
    if (!ref) {
        QByteArray name = QFile::encodeName(file.path());
        files[index.row()].tag_lib_ref = std::make_unique<TagLib::FileRef>(name.data(), true, TagLib::AudioProperties::Fast);
        ref = item.tag_lib_ref.get();
    }

    const Column column{index.column()};
    if (!ref || ref->isNull()) {
        if (column == Column::TITLE) {
            return QFileInfo(file.path()).fileName();
        } else {
            return QVariant();
        }
    }

    const TagLib::Tag *tag = ref->tag();
    if (!tag) {
        if (column == Column::TITLE) {
            return QFileInfo(file.path()).fileName();
        } else {
            return QVariant();
        }
    }

    if (role == Qt::DisplayRole || role == Qt::UserRole) {
        switch (column) {
        case Column::TITLE: {
            const QString title = TStringToQString(tag->title());
            return title.isEmpty() ? QFileInfo(file.path()).fileName() : title;
        }
        case Column::ARTIST:
            return TStringToQString(tag->artist());
        case Column::ALBUM:
            return TStringToQString(tag->album());
        case Column::LENGTH:
            if (role == Qt::UserRole) {
                return ref->audioProperties()->lengthInSeconds();
            } else {
                QTime t(0, 0);
                t = t.addSecs(ref->audioProperties()->lengthInSeconds());
                return t.toString(QStringLiteral("m:ss"));
            }
        case Column::YEAR:
            return tag->year() == 0 ? QVariant() : tag->year();
        default:
            return QVariant();
        }
    }

    if (role == Qt::DecorationRole && column == Column::TITLE) {
        if (file == player->getCurrentSource()) {
            return QIcon::fromTheme(QStringLiteral("arrow-right"));
        }
    }

    return QVariant();
}

int PlayList::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    } else {
        return NUM_COLUMNS;
    }
}

int PlayList::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : files.size();
}

QModelIndex PlayList::parent(const QModelIndex &child) const
{
    Q_UNUSED(child);
    return QModelIndex();
}

QModelIndex PlayList::index(int row, int column, const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return QModelIndex();
    } else {
        return createIndex(row, column);
    }
}

Qt::DropActions PlayList::supportedDropActions() const
{
    return Qt::CopyAction | Qt::MoveAction;
}

Qt::ItemFlags PlayList::flags(const QModelIndex &index) const
{
    const Qt::ItemFlags defaultFlags = QAbstractItemModel::flags(index);

    if (index.isValid()) {
        return Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled | defaultFlags;
    } else {
        return Qt::ItemIsDropEnabled | defaultFlags;
    }
}

QStringList PlayList::mimeTypes() const
{
    QStringList types;
    types << QStringLiteral("text/uri-list");
    return types;
}

QMimeData *PlayList::mimeData(const QModelIndexList &indexes) const
{
    dragged_rows.clear();
    QMimeData *data = new QMimeData();
    QList<QUrl> urls;
    for (const QModelIndex &index : indexes) {
        if (index.isValid() && Column{index.column()} == Column::TITLE) {
            urls << QUrl::fromLocalFile(files.at(index.row()).file_ref.path());
            dragged_rows.append(index.row());
        }
    }

    data->setUrls(urls);
    return data;
}

bool PlayList::dropMimeData(const QMimeData *data, Qt::DropAction action, int row, int column, const QModelIndex &parent)
{
    if (action == Qt::IgnoreAction) {
        return true;
    }

    const QList<QUrl> urls = data->urls();
    if (urls.count() == 0 || column > 0) {
        return false;
    }

    if (row == -1) {
        row = parent.row();
    }

    if (row == -1) {
        row = rowCount(QModelIndex());
    }

    // Remove dragged rows if there are any
    std::sort(dragged_rows.begin(), dragged_rows.end());
    int nr = 0;
    for (int r : std::as_const(dragged_rows)) {
        r -= nr;
        removeRow(r);
        nr++;
    }

    row -= nr;

    beginInsertRows({}, row, row + urls.size() - 1);
    for (const QUrl &url : urls) {
        PlayListItem item{
            .file_ref = collection->find(url.toLocalFile()),
            .tag_lib_ref = nullptr,
        };
        files.insert(files.cbegin() + row, std::move(item));
        ++row;
    }
    endInsertRows();

    dragged_rows.clear();
    Q_EMIT itemsDropped();
    return true;
}

bool PlayList::removeRows(int row, int count, const QModelIndex &parent)
{
    Q_UNUSED(parent);
    beginRemoveRows(QModelIndex(), row, row + count - 1);
    files.erase(files.cbegin() + row, files.cbegin() + row + count - 1);
    endRemoveRows();
    return true;
}

void PlayList::save(const QString &file)
{
    QFile fptr(file);
    if (!fptr.open(QIODevice::WriteOnly)) {
        Out(SYS_GEN | LOG_NOTICE) << "Failed to open file " << file << endl;
        return;
    }

    QTextStream out(&fptr);
    for (const PlayListItem &f : std::as_const(files)) {
        out << f.file_ref.path() << Qt::endl;
    }
}

void PlayList::load(const QString &file)
{
    QFile fptr(file);
    if (!fptr.open(QIODevice::ReadOnly)) {
        Out(SYS_GEN | LOG_NOTICE) << "Failed to open file " << file << endl;
        return;
    }

    QTextStream in(&fptr);
    std::vector<PlayListItem> new_files;
    while (!in.atEnd()) {
        const QString file = in.readLine();
        auto ref = std::make_unique<TagLib::FileRef>(QFile::encodeName(file).data(), true, TagLib::AudioProperties::Fast);
        new_files.emplace_back(collection->find(file), std::move(ref));
    }

    if (!new_files.empty()) {
        files.reserve(files.size() + new_files.size());
        beginInsertRows({}, rowCount(), rowCount() + new_files.size() - 1);
        for (auto &file : new_files) {
            files.push_back(std::move(file));
        }
        endInsertRows();
    }
}

void PlayList::onPlaying(const kt::MediaFileRef &file)
{
    Q_UNUSED(file);
    Q_EMIT dataChanged(index(0, 0), index(files.size() - 1, 0));
}

}

#include "moc_playlist.cpp"
