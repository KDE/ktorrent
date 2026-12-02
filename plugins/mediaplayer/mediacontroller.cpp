/*
    SPDX-FileCopyrightText: 2010 Joris Guisson <joris.guisson@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "mediacontroller.h"

#include <QAudioOutput>
#include <QBoxLayout>
#include <QFile>

#include <KLocalizedString>

#include "mediaplayer.h"
#include "volumeslider.h"
#include <taglib/fileref.h>
#include <taglib/tag.h>

namespace kt
{
static QString t2q(const TagLib::String &t)
{
    return QString::fromWCharArray((const wchar_t *)t.toCWString(), t.length());
}

MediaController::MediaController(kt::MediaPlayer *player, KActionCollection *ac, QWidget *parent)
    : QWidget(parent)
{
    setupUi(this);

    info_label->setText(i18n("Ready to play"));
    QMediaPlayer *media = player->mediaPlayer();
    seek_slider->setMediaPlayer(media);
    volume->setAudioOutput(media->audioOutput());
    volume->setOrientation(Qt::Horizontal);

    connect(player, &MediaPlayer::stopped, this, &MediaController::stopped);
    connect(player, &MediaPlayer::playing, this, &MediaController::playing);

    play->setDefaultAction(ac->action(QStringLiteral("media_play")));
    play->setAutoRaise(true);
    pause->setDefaultAction(ac->action(QStringLiteral("media_pause")));
    pause->setAutoRaise(true);
    stop->setDefaultAction(ac->action(QStringLiteral("media_stop")));
    stop->setAutoRaise(true);
    prev->setDefaultAction(ac->action(QStringLiteral("media_prev")));
    prev->setAutoRaise(true);
    next->setDefaultAction(ac->action(QStringLiteral("media_next")));
    next->setAutoRaise(true);

    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
}

MediaController::~MediaController()
{
}

void MediaController::playing(const MediaFileRef &file)
{
    if (file.path().isEmpty()) {
        stopped();
    } else {
        current_file = file;
        metaDataChanged();
    }
}

void MediaController::stopped()
{
    info_label->setText(i18n("Ready to play"));
    current_file = MediaFileRef(QString());
}

void MediaController::metaDataChanged()
{
    QString extra_data;
    QByteArray encoded = QFile::encodeName(current_file.path());
    const TagLib::FileRef ref(encoded.data(), true, TagLib::AudioProperties::Fast);
    if (ref.isNull()) {
        info_label->setText(i18n("Playing: <b>%1</b>", current_file.name()));
        return;
    }

    const TagLib::Tag *tag = ref.tag();
    if (!tag) {
        info_label->setText(i18n("Playing: <b>%1</b>", current_file.name()));
        return;
    }

    const QString artist = t2q(tag->artist());
    const QString title = t2q(tag->title());
    const QString album = t2q(tag->album());

    const bool has_artist = !artist.isEmpty();
    const bool has_title = !title.isEmpty();
    const bool has_album = !album.isEmpty();

    if (has_artist && has_title && has_album) {
        extra_data = i18n("<b>%2</b> - <b>%1</b> (Album: <b>%3</b>)", title, artist, album);
        info_label->setText(extra_data);
    } else if (has_title && has_artist) {
        extra_data = i18n("<b>%2</b> - <b>%1</b>", title, artist);
        info_label->setText(extra_data);
    } else if (has_title) {
        extra_data = i18n("<b>%1</b>", title);
        info_label->setText(extra_data);
    } else {
        info_label->setText(i18n("<b>%1</b>", current_file.name()));
    }
}

}

#include "moc_mediacontroller.cpp"
