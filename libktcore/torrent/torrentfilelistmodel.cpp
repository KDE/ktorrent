/*
    SPDX-FileCopyrightText: 2007 Joris Guisson <joris.guisson@gmail.com>
    SPDX-FileCopyrightText: 2007 Ivan Vasic <ivasic@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "torrentfilelistmodel.h"

#include <KLocalizedString>

#include <QIcon>
#include <QMimeDatabase>
#include <QMimeType>
#include <QTreeView>

#include <interfaces/torrentfileinterface.h>
#include <interfaces/torrentinterface.h>
#include <util/functions.h>

using namespace bt;

namespace kt
{
TorrentFileListModel::TorrentFileListModel(bt::TorrentInterface *tc, DeselectMode mode, QObject *parent)
    : TorrentFileModel(tc, mode, parent)
{
}

TorrentFileListModel::~TorrentFileListModel()
{
}

void TorrentFileListModel::changeTorrent(bt::TorrentInterface *tc)
{
    beginResetModel();
    this->tc = tc;
    endResetModel();
}

int TorrentFileListModel::rowCount(const QModelIndex &parent) const
{
    if (tc && !parent.isValid()) {
        return tc->getStats().multi_file_torrent ? tc->getNumFiles() : 1;
    } else {
        return 0;
    }
}

int TorrentFileListModel::columnCount(const QModelIndex &parent) const
{
    if (!parent.isValid()) {
        return NUM_COLUMNS;
    } else {
        return 0;
    }
}

QVariant TorrentFileListModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (role != Qt::DisplayRole || orientation != Qt::Horizontal) {
        return QVariant();
    }

    switch (Column{section}) {
    case Column::FILE:
        return i18n("File");
    case Column::SIZE:
        return i18n("Size");
    default:
        return QVariant();
    }
}

QVariant TorrentFileListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || !tc) {
        return QVariant();
    }

    const int r = index.row();
    const int nfiles = rowCount(QModelIndex());
    const bool multi = tc->getStats().multi_file_torrent;
    if (r >= nfiles) {
        return QVariant();
    }

    const Column column{index.column()};
    const TorrentStats &s = tc->getStats();
    if (role == Qt::DisplayRole || role == Qt::EditRole) {
        switch (column) {
        case Column::FILE:
            if (multi) {
                return tc->getTorrentFile(r).getUserModifiedPath();
            } else {
                return tc->getUserModifiedFileName();
            }
        case Column::SIZE:
            if (multi) {
                return BytesToString(tc->getTorrentFile(r).getSize());
            } else {
                return BytesToString(s.total_bytes);
            }
        default:
            return QVariant();
        }
    } else if (role == Qt::UserRole) { // sorting
        switch (column) {
        case Column::FILE:
            if (multi) {
                return tc->getTorrentFile(r).getUserModifiedPath();
            } else {
                return tc->getUserModifiedFileName();
            }
        case Column::SIZE:
            if (multi) {
                return tc->getTorrentFile(r).getSize();
            } else {
                return s.total_bytes;
            }
        default:
            return QVariant();
        }
    } else if (role == Qt::DecorationRole && column == Column::FILE) {
        // if this is an empty folder then we are in the single file case
        return QIcon::fromTheme(QMimeDatabase().mimeTypeForFile(multi ? tc->getTorrentFile(r).getPath() : s.torrent_name).iconName());
    } else if (role == Qt::CheckStateRole && column == Column::FILE && multi) {
        const TorrentFileInterface &file = tc->getTorrentFile(r);
        return file.doNotDownload() || file.getPriority() == ONLY_SEED_PRIORITY ? Qt::Unchecked : Qt::Checked;
    }

    return QVariant();
}

QModelIndex TorrentFileListModel::parent(const QModelIndex &index) const
{
    Q_UNUSED(index);
    return QModelIndex();
}

QModelIndex TorrentFileListModel::index(int row, int column, const QModelIndex &parent) const
{
    if (!tc || !hasIndex(row, column, parent)) {
        return QModelIndex();
    } else {
        const bt::TorrentFileInterface *f = &tc->getTorrentFile(row);
        return createIndex(row, column, f);
    }
}

bool TorrentFileListModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!tc || !index.isValid()) {
        return false;
    }

    if (role == Qt::CheckStateRole) {
        const Qt::CheckState newState = static_cast<Qt::CheckState>(value.toInt());
        bt::TorrentFileInterface &file = tc->getTorrentFile(index.row());
        if (newState == Qt::Checked) {
            if (file.getPriority() == ONLY_SEED_PRIORITY) {
                file.setPriority(NORMAL_PRIORITY);
            } else {
                file.setDoNotDownload(false);
            }
        } else {
            if (mode == KEEP_FILES) {
                file.setPriority(ONLY_SEED_PRIORITY);
            } else {
                file.setDoNotDownload(true);
            }
        }
        Q_EMIT dataChanged(createIndex(index.row(), 0), createIndex(index.row(), columnCount(index) - 1));
        Q_EMIT checkStateChanged();
        return true;
    } else if (role == Qt::EditRole) {
        const QString path = value.toString();
        if (path.isEmpty()) {
            return false;
        }

        if (tc->getStats().multi_file_torrent) {
            bt::TorrentFileInterface &file = tc->getTorrentFile(index.row());

            // Check if we are not changing into somebody else's path
            const bt::Uint32 num_files = tc->getNumFiles();
            for (bt::Uint32 i = 0; i < num_files; i++) {
                if ((int)i == index.row()) {
                    continue;
                }

                if (path == tc->getTorrentFile(i).getUserModifiedPath()) {
                    return false;
                }
            }

            // keep track of modified paths
            file.setUserModifiedPath(path);
        } else {
            // change the name of the file or toplevel directory
            tc->setUserModifiedFileName(path);
        }
        Q_EMIT dataChanged(createIndex(index.row(), 0), createIndex(index.row(), columnCount(index) - 1));
        return true;
    }

    return false;
}

void TorrentFileListModel::checkAll()
{
    if (tc && tc->getStats().multi_file_torrent) {
        for (Uint32 i = 0; i < tc->getNumFiles(); i++) {
            setData(index(i, 0, QModelIndex()), Qt::Checked, Qt::CheckStateRole);
        }
    }
}

void TorrentFileListModel::uncheckAll()
{
    if (tc && tc->getStats().multi_file_torrent) {
        for (Uint32 i = 0; i < tc->getNumFiles(); i++) {
            setData(index(i, 0, QModelIndex()), Qt::Unchecked, Qt::CheckStateRole);
        }
    }
}

void TorrentFileListModel::invertCheck()
{
    if (!tc || !tc->getStats().multi_file_torrent) {
        return;
    }

    for (Uint32 i = 0; i < tc->getNumFiles(); i++) {
        invertCheck(index(i, 0, QModelIndex()));
    }
}

void TorrentFileListModel::invertCheck(const QModelIndex &idx)
{
    if (!tc) {
        return;
    }

    if (tc->getTorrentFile(idx.row()).doNotDownload()) {
        setData(idx, Qt::Checked, Qt::CheckStateRole);
    } else {
        setData(idx, Qt::Unchecked, Qt::CheckStateRole);
    }
}

bt::Uint64 TorrentFileListModel::bytesToDownload()
{
    if (!tc) {
        return 0;
    }

    if (tc->getStats().multi_file_torrent) {
        bt::Uint64 ret = 0;
        for (Uint32 i = 0; i < tc->getNumFiles(); i++) {
            const bt::TorrentFileInterface &file = tc->getTorrentFile(i);
            if (!file.doNotDownload()) {
                ret += file.getSize();
            }
        }
        return ret;
    } else {
        return tc->getStats().total_bytes;
    }
}

bt::TorrentFileInterface *TorrentFileListModel::indexToFile(const QModelIndex &idx)
{
    if (!tc || !idx.isValid()) {
        return nullptr;
    }

    const int r = idx.row();
    if (r >= rowCount(QModelIndex())) {
        return nullptr;
    } else {
        return &tc->getTorrentFile(r);
    }
}

QString TorrentFileListModel::dirPath(const QModelIndex &idx)
{
    if (!tc || !idx.isValid()) {
        return QString();
    }

    const int r = idx.row();
    if (r >= rowCount(QModelIndex())) {
        return QString();
    } else {
        return tc->getTorrentFile(r).getPath();
    }
}

void TorrentFileListModel::changePriority(const QModelIndexList &indexes, bt::Priority newpriority)
{
    for (const QModelIndex &idx : indexes) {
        setData(idx, newpriority, Qt::UserRole);
    }
}
}

#include "moc_torrentfilelistmodel.cpp"
