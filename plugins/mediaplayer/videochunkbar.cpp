/*
    SPDX-FileCopyrightText: 2010 Joris Guisson <joris.guisson@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "videochunkbar.h"

#include <QApplication>
#include <QIcon>
#include <QPainter>
#include <QStyle>
#include <QStyleOption>

namespace kt
{
VideoChunkBar::VideoChunkBar(const kt::MediaFileRef &mf, QWidget *parent)
    : ChunkBar(parent)
    , mfile(mf)
    , current_chunk(0)
{
    setMediaFile(mf);
}

VideoChunkBar::~VideoChunkBar()
{
}

void VideoChunkBar::setMediaFile(const kt::MediaFileRef &mf)
{
    mfile = mf;
    const MediaFile::Ptr file = mfile.mediaFile();
    if (file && !file->fullyAvailable()) {
        const bt::TorrentFileStream::Ptr stream = file->stream();
        if (stream) {
            connect(stream.data(), &bt::TorrentFileStream::readyRead, this, &VideoChunkBar::updateChunkBar);
        }

        updateBitSet();
        updateChunkBar();
    }
}

void VideoChunkBar::updateBitSet()
{
    const MediaFile::Ptr file = mfile.mediaFile();
    if (file) {
        const bt::TorrentFileStream::Ptr stream = file->stream();
        if (stream) {
            bitset = stream->chunksBitSet();
        } else {
            bitset.clear();
        }
    } else {
        bitset.clear();
    }
}

void VideoChunkBar::updateChunkBar()
{
    updateBitSet();
    updateBar(true);
    setVisible(!bitset.allOn());
}

void VideoChunkBar::timeElapsed(qint64 time)
{
    Q_UNUSED(time);
    const MediaFile::Ptr file = mfile.mediaFile();
    if (!file) {
        return;
    }

    const bt::TorrentFileStream::Ptr stream = file->stream();
    if (!stream) {
        return;
    }

    if (current_chunk != stream->currentChunk() || stream->chunksBitSet() != bitset) {
        updateChunkBar();
    }
}

void VideoChunkBar::drawBarContents(QPainter *p)
{
    ChunkBar::drawBarContents(p);

    const MediaFile::Ptr file = mfile.mediaFile();
    if (!file) {
        return;
    }

    const bt::TorrentFileStream::Ptr stream = file->stream();
    if (!stream) {
        return;
    }

    current_chunk = stream->currentChunk();
    const qreal f = (qreal)current_chunk / bitset.getNumBits();
    const int x = (int)(f * contentsRect().width());

    QStyleOptionSlider option;
    option.orientation = Qt::Horizontal;
    option.minimum = 0;
    option.maximum = bitset.getNumBits();
    option.tickPosition = QSlider::NoTicks;
    // option.sliderValue = current_chunk;
    option.sliderPosition = current_chunk;
    option.rect = QRect(x - 5, 0, 11, contentsRect().height());

    QApplication::style()->drawControl(QStyle::CE_ScrollBarSlider, &option, p, this);
}

const bt::BitSet &VideoChunkBar::getBitSet() const
{
    return bitset;
}
}

#include "moc_videochunkbar.cpp"
