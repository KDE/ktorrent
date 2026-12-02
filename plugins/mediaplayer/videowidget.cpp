/*
    SPDX-FileCopyrightText: 2008 Joris Guisson <joris.guisson@gmail.com>
    SPDX-FileCopyrightText: 2008 Ivan Vasic <ivasic@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "videowidget.h"

#include <QAction>
#include <QAudioOutput>
#include <QHBoxLayout>
#include <QIcon>
#include <QMouseEvent>
#include <QSlider>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QVideoWidget>

#include <KActionCollection>
#include <KLocalizedString>
#include <KToggleFullScreenAction>
#include <KToolBar>

#include "mediaplayer.h"
#include "powermanagementinhibit_interface.h"
#include "screensaver_interface.h"
#include "seekslider.h"
#include "videochunkbar.h"
#include "volumeslider.h"
#include <torrent/chunkbar.h>
#include <util/log.h>

using namespace bt;

namespace kt
{
VideoWidget::VideoWidget(MediaPlayer *player, KActionCollection *ac, QWidget *parent)
    : QWidget(parent)
    , player(player)
    , chunk_bar(nullptr)
    , fullscreen(false)
    , screensaver_cookie(0)
    , powermanagement_cookie(0)
{
    QVBoxLayout *vlayout = new QVBoxLayout(this);
    vlayout->setContentsMargins(0, 0, 0, 0);
    vlayout->setSpacing(0);

    video = new QVideoWidget(this);
    player->mediaPlayer()->setVideoOutput(video);
    video->installEventFilter(this);

    // It's awful but all three of these need to be true to enable the mouse move event while hovered
    setMouseTracking(true);
    video->setMouseTracking(true);
    video->findChild<QWidget *>()->setMouseTracking(true);

    chunk_bar = new VideoChunkBar(player->getCurrentSource(), this);
    chunk_bar->setVisible(player->isTorrentSource());

    QHBoxLayout *hlayout = new QHBoxLayout(nullptr);

    play_action = new QAction(QIcon::fromTheme(QStringLiteral("media-playback-start")), i18n("Play"), this);
    connect(play_action, &QAction::triggered, this, &VideoWidget::play);

    stop_action = new QAction(QIcon::fromTheme(QStringLiteral("media-playback-stop")), i18n("Stop"), this);
    connect(stop_action, &QAction::triggered, this, &VideoWidget::stop);

    tb = new KToolBar(this);
    tb->setToolButtonStyle(Qt::ToolButtonIconOnly);
    tb->addAction(play_action);
    tb->addAction(ac->action(QStringLiteral("media_pause")));
    tb->addAction(stop_action);
    QAction *tfs = ac->action(QStringLiteral("video_fullscreen"));
    connect(tfs, &QAction::toggled, this, &VideoWidget::toggleFullScreen);
    tb->addAction(tfs);

    QMediaPlayer *media = player->mediaPlayer();
    slider = new SeekSlider(Qt::Horizontal, this);
    slider->setMediaPlayer(media);
    slider->setMaximumHeight(tb->iconSize().height());

    volume = new VolumeSlider(Qt::Horizontal, this);
    volume->setAudioOutput(media->audioOutput());
    volume->setMaximumHeight(tb->iconSize().height());
    volume->setMaximumWidth(5 * tb->iconSize().width());

    time_label = new QLabel(this);
    time_label->setText(formatTime(player->mediaPlayer()->position(), player->mediaPlayer()->duration()));
    time_label->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Maximum);

    hlayout->addWidget(tb);
    hlayout->addWidget(slider);
    hlayout->addWidget(volume);
    hlayout->addWidget(time_label);

    chunk_bar->setFixedHeight(hlayout->sizeHint().height() * 0.75);

    vlayout->addWidget(chunk_bar);
    vlayout->addWidget(video);
    vlayout->addLayout(hlayout);

    connect(player->mediaPlayer(), &QMediaPlayer::positionChanged, this, &VideoWidget::timerTick);
    connect(player, &MediaPlayer::playing, this, &VideoWidget::playing);
    connect(player, &MediaPlayer::enableActions, this, &VideoWidget::enableActions);

    inhibitScreenSaver(true);
}

VideoWidget::~VideoWidget()
{
    inhibitScreenSaver(false);
}

void VideoWidget::play()
{
    player->mediaPlayer()->play();
}

void VideoWidget::stop()
{
    QMediaPlayer *mo = player->mediaPlayer();
    if (mo->playbackState() == QMediaPlayer::PlaybackState::PausedState) {
        mo->setPosition(0);
        mo->stop();
    } else {
        mo->stop();
    }
}

void VideoWidget::setControlsVisible(bool on)
{
    slider->setVisible(on);
    volume->setVisible(on);
    tb->setVisible(on);
    chunk_bar->setVisible(player->isTorrentSource() && on);
    time_label->setVisible(on);
}

bool VideoWidget::eventFilter(QObject *dst, QEvent *event)
{
    if (fullscreen && event->type() == QEvent::MouseMove) {
        mouseMoveEvent((QMouseEvent *)event);
        return false;
    }

    return QWidget::eventFilter(dst, event);
}

void VideoWidget::mouseMoveEvent(QMouseEvent *event)
{
    if (!fullscreen) {
        return;
    }

    const bool streaming = player->isTorrentSource();
    if (slider->isVisible()) {
        const int bh = height() - slider->height();
        const int th = streaming ? chunk_bar->height() : 0;
        if (event->position().y() < bh - 10 && event->position().y() > th + 10) { // use a 10 pixel safety buffer to avoid fibrilation
            setControlsVisible(false);
        }
    } else {
        const int bh = height() - slider->height();
        const int th = streaming ? chunk_bar->height() : 0;
        if (event->position().y() >= bh || event->position().y() <= th) {
            setControlsVisible(true);
        }
    }
}

void VideoWidget::setFullScreen(bool on)
{
    if (on) {
        setWindowState(windowState() | Qt::WindowFullScreen);
        setControlsVisible(false);
    } else {
        setWindowState(windowState() & ~Qt::WindowFullScreen);
        setControlsVisible(true);
    }
    fullscreen = on;
    setMouseTracking(fullscreen);
}

void VideoWidget::inhibitScreenSaver(bool on)
{
    org::freedesktop::ScreenSaver screensaver(QStringLiteral("org.freedesktop.ScreenSaver"), QStringLiteral("/ScreenSaver"), QDBusConnection::sessionBus());
    org::freedesktop::PowerManagement::Inhibit powerManagement(QStringLiteral("org.freedesktop.PowerManagement.Inhibit"),
                                                               QStringLiteral("/org/freedesktop/PowerManagement/Inhibit"),
                                                               QDBusConnection::sessionBus());
    if (on) {
        const QString msg = i18n("KTorrent is playing a video.");
        const auto pendingReply = screensaver.Inhibit(QStringLiteral("ktorrent"), msg);
        auto pendingCallWatcher = new QDBusPendingCallWatcher(pendingReply, this);
        connect(pendingCallWatcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *callWatcher) {
            const QDBusPendingReply<quint32> reply = *callWatcher;
            if (reply.isValid()) {
                screensaver_cookie = reply.value();
                Out(SYS_MPL | LOG_NOTICE) << "Screensaver inhibited (cookie " << screensaver_cookie << ")" << endl;
            } else {
                Out(SYS_GEN | LOG_IMPORTANT) << "Failed to suppress screensaver" << endl;
            }
        });

        const auto pendingReply2 = powerManagement.Inhibit(QStringLiteral("ktorrent"), msg);
        auto pendingCallWatcher2 = new QDBusPendingCallWatcher(pendingReply2, this);
        connect(pendingCallWatcher2, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *callWatcher) {
            const QDBusPendingReply<quint32> reply = *callWatcher;
            if (reply.isValid()) {
                screensaver_cookie = reply.value();
                Out(SYS_MPL | LOG_NOTICE) << "PowerManagement inhibited (cookie " << powermanagement_cookie << ")" << endl;
            } else {
                Out(SYS_GEN | LOG_IMPORTANT) << "Failed to suppress sleeping" << endl;
            }
        });
    } else {
        const auto pendingReply = screensaver.UnInhibit(screensaver_cookie);
        auto pendingCallWatcher = new QDBusPendingCallWatcher(pendingReply, this);
        connect(pendingCallWatcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *callWatcher) {
            const QDBusPendingReply<void> reply = *callWatcher;
            if (reply.isValid()) {
                screensaver_cookie = 0;
                Out(SYS_MPL | LOG_NOTICE) << "Screensaver uninhibited" << endl;
            } else {
                Out(SYS_MPL | LOG_IMPORTANT) << "Failed uninhibit screensaver" << endl;
            }
        });

        const auto pendingReply2 = powerManagement.UnInhibit(powermanagement_cookie);
        auto pendingCallWatcher2 = new QDBusPendingCallWatcher(pendingReply2, this);
        connect(pendingCallWatcher2, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *callWatcher) {
            const QDBusPendingReply<void> reply = *callWatcher;
            if (reply.isValid()) {
                powermanagement_cookie = 0;
                Out(SYS_MPL | LOG_NOTICE) << "Power management uninhibited" << endl;
            } else {
                Out(SYS_MPL | LOG_IMPORTANT) << "Failed uninhibit power management" << endl;
            }
        });
    }
}

void VideoWidget::timerTick(qint64 time)
{
    time_label->setText(formatTime(time, player->mediaPlayer()->duration()));
    if (chunk_bar->isVisible()) {
        chunk_bar->timeElapsed(time);
    }
}

QString VideoWidget::formatTime(qint64 cur, qint64 total)
{
    const QTime ct(cur / (60 * 60 * 1000), (cur / (60 * 1000)) % 60, (cur / 1000) % 60, cur % 1000);
    const QTime tt(total / (60 * 60 * 1000), (total / (60 * 1000)) % 60, (total / 1000) % 60, total % 1000);
    return QStringLiteral(" %1 / %2 ").arg(ct.toString(QStringLiteral("hh:mm:ss")), tt.toString(QStringLiteral("hh:mm:ss")));
}

void VideoWidget::playing(const MediaFileRef &mfile)
{
    const bool stream = player->isTorrentSource();
    if (fullscreen && stream) {
        chunk_bar->setVisible(slider->isVisible());
    } else {
        chunk_bar->setVisible(stream);
    }

    chunk_bar->setMediaFile(mfile);
}

void VideoWidget::enableActions(unsigned int flags)
{
    play_action->setEnabled(flags & kt::MEDIA_PLAY);
    stop_action->setEnabled(flags & kt::MEDIA_STOP);
}

}

#include "moc_videowidget.cpp"
