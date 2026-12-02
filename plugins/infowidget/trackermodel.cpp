/*
    SPDX-FileCopyrightText: 2008 Joris Guisson <joris.guisson@gmail.com>
    SPDX-FileCopyrightText: 2008 Ivan Vasic <ivasic@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "trackermodel.h"

#include <QColor>
#include <QList>

#include <KLocalizedString>
#include <interfaces/torrentinterface.h>
#include <interfaces/trackerinterface.h>

namespace kt
{
TrackerModel::TrackerModel(QObject *parent)
    : QAbstractTableModel(parent)
    , tc(nullptr)
    , running(false)
{
}

TrackerModel::~TrackerModel()
{
    qDeleteAll(trackers);
}

void TrackerModel::changeTC(bt::TorrentInterface *tc)
{
    beginResetModel();
    qDeleteAll(trackers);
    trackers.clear();
    this->tc = tc;
    if (tc) {
        const QList<bt::TrackerInterface *> tracker_list = tc->getTrackersList()->getTrackers();
        for (bt::TrackerInterface *trk : tracker_list) {
            trackers.append(new Item(trk));
        }
    }
    endResetModel();
}

void TrackerModel::update()
{
    if (!tc) {
        return;
    }

    int idx = 0;
    for (Item *t : std::as_const(trackers)) {
        if (t->update()) {
            Q_EMIT dataChanged(index(idx, 1), index(idx, 5));
        }
        idx++;
    }

    running = tc->getStats().running;
}

int TrackerModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid() || !tc) {
        return 0;
    } else {
        return trackers.count();
    }
}

int TrackerModel::columnCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    } else {
        return NUM_COLUMNS;
    }
}

QVariant TrackerModel::data(const QModelIndex &index, int role) const
{
    if (!tc || !index.isValid() || index.row() < 0 || index.row() >= trackers.count()) {
        return QVariant();
    }

    const Item *item = (Item *)index.internalPointer();
    if (!item) {
        return QVariant();
    }

    const bt::TrackerInterface *trk = item->trk;

    const Column column{index.column()};
    if (role == Qt::CheckStateRole && column == Column::URL) {
        return trk->isEnabled() ? Qt::Checked : Qt::Unchecked;
    } else if (role == Qt::DisplayRole) {
        return item->displayData(column);
    } else if (role == Qt::UserRole) {
        return item->sortData(column);
    } else if (role == Qt::ForegroundRole && column == Column::STATUS && trk->trackerStatus() == bt::TRACKER_ERROR) {
        return QColor(Qt::red);
    }

    return QVariant();
}

bool TrackerModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!tc || !index.isValid() || index.row() < 0 || index.row() >= trackers.count()) {
        return false;
    }

    if (role == Qt::CheckStateRole) {
        const QUrl url = trackers.at(index.row())->trk->trackerURL();
        tc->getTrackersList()->setTrackerEnabled(url, (Qt::CheckState)value.toUInt() == Qt::Checked);
        return true;
    }
    return false;
}

QVariant TrackerModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal) {
        return QVariant();
    }

    if (role == Qt::DisplayRole) {
        switch (Column{section}) {
        case Column::URL:
            return i18n("URL");
        case Column::STATUS:
            return i18n("Status");
        case Column::SEEDERS:
            return i18n("Seeders");
        case Column::LEECHERS:
            return i18n("Leechers");
        case Column::TIMES_DOWNLOADED:
            return i18n("Times Downloaded");
        case Column::NEXT_UPDATE:
            return i18n("Next Update");
        default:
            break;
        }
    }
    return QVariant();
}

void TrackerModel::addTrackers(QList<bt::TrackerInterface *> &tracker_list)
{
    if (tracker_list.isEmpty()) {
        return;
    }

    const int row = trackers.count();
    for (bt::TrackerInterface *trk : std::as_const(tracker_list)) {
        trackers.append(new Item(trk));
    }

    insertRows(row, tracker_list.count(), QModelIndex());
}

bool TrackerModel::insertRows(int row, int count, const QModelIndex &parent)
{
    Q_UNUSED(parent);
    beginInsertRows(QModelIndex(), row, row + count - 1);
    endInsertRows();
    return true;
}

bool TrackerModel::removeRows(int row, int count, const QModelIndex &parent)
{
    Q_UNUSED(parent);
    beginRemoveRows(QModelIndex(), row, row + count - 1);
    if (tc) {
        for (int i = 0; i < count; i++) {
            const Item *item = trackers.takeAt(row);
            const QUrl url = item->trk->trackerURL();
            tc->getTrackersList()->removeTracker(url);
            delete item;
        }
    }
    endRemoveRows();
    return true;
}

Qt::ItemFlags TrackerModel::flags(const QModelIndex &index) const
{
    if (!tc || !index.isValid() || index.row() >= trackers.count() || index.row() < 0 || Column{index.column()} != Column::URL) {
        return QAbstractItemModel::flags(index);
    } else {
        return QAbstractItemModel::flags(index) | Qt::ItemIsUserCheckable;
    }
}

QModelIndex TrackerModel::index(int row, int column, const QModelIndex &parent) const
{
    if (parent.isValid() || row < 0 || row >= trackers.count() || column < 0 || column >= 6) {
        return QModelIndex();
    } else {
        return createIndex(row, column, trackers.at(row));
    }
}

QUrl TrackerModel::trackerUrl(const QModelIndex &index)
{
    if (!tc || !index.isValid() || index.row() < 0 || index.row() >= trackers.count()) {
        return QUrl();
    }

    return ((Item *)index.internalPointer())->trk->trackerURL();
}

bt::TrackerInterface *TrackerModel::tracker(const QModelIndex &index)
{
    if (!tc || !index.isValid() || index.row() < 0 || index.row() >= trackers.count()) {
        return nullptr;
    }

    return ((Item *)index.internalPointer())->trk;
}

//////////////////////////////////////////

TrackerModel::Item::Item(bt::TrackerInterface *tracker)
    : trk(tracker)
    , status(tracker->trackerStatus())
    , seeders(-1)
    , leechers(-1)
    , times_downloaded(-1)
    , time_to_next_update(0)
{
}

bool TrackerModel::Item::update()
{
    bool ret = false;
    if (status != trk->trackerStatus()) {
        status = trk->trackerStatus();
        ret = true;
    }

    if (seeders != trk->getNumSeeders()) {
        seeders = trk->getNumSeeders();
        ret = true;
    }

    if (leechers != trk->getNumLeechers()) {
        leechers = trk->getNumLeechers();
        ret = true;
    }

    if (times_downloaded != trk->getTotalTimesDownloaded()) {
        times_downloaded = trk->getTotalTimesDownloaded();
        ret = true;
    }

    if (time_to_next_update != trk->timeToNextUpdate()) {
        time_to_next_update = trk->timeToNextUpdate();
        ret = true;
    }

    return ret;
}

QVariant TrackerModel::Item::displayData(Column column) const
{
    switch (column) {
    case Column::URL:
        return trk->trackerURL().toString();
    case Column::STATUS:
        return trk->trackerStatusString();
    case Column::SEEDERS:
        return seeders >= 0 ? seeders : QVariant();
    case Column::LEECHERS:
        return leechers >= 0 ? leechers : QVariant();
    case Column::TIMES_DOWNLOADED:
        return times_downloaded >= 0 ? times_downloaded : QVariant();
    case Column::NEXT_UPDATE: {
        const int secs = time_to_next_update;
        if (secs) {
            return QTime(0, 0, 0, 0).addSecs(secs).toString(QStringLiteral("mm:ss"));
        } else {
            return QVariant();
        }
    }
    default:
        return QVariant();
    }
}

QVariant TrackerModel::Item::sortData(Column column) const
{
    switch (column) {
    case Column::URL:
        return trk->trackerURL().toString();
    case Column::STATUS:
        return status;
    case Column::SEEDERS:
        return seeders;
    case Column::LEECHERS:
        return leechers;
    case Column::TIMES_DOWNLOADED:
        return times_downloaded;
    case Column::NEXT_UPDATE:
        return time_to_next_update;
    default:
        return QVariant();
    }
}

}

#include "moc_trackermodel.cpp"
