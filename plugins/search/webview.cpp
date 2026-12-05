/*
    SPDX-FileCopyrightText: 2009 Joris Guisson <joris.guisson@gmail.com>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "webview.h"

#include <QAction>
#include <QApplication>
#include <QFileDialog>
#include <QStandardPaths>
#include <QTextStream>
#include <QUrl>
#include <QUrlQuery>
#include <QWebEngineProfile>
#include <QWebEngineView>

#include <KIO/CopyJob>
#include <KIO/Job>
#include <KIconLoader>
#include <KLocalizedString>
#include <KMainWindow>

#include "magneturlschemehandler.h"
#include <util/log.h>

using namespace Qt::StringLiterals;
using namespace bt;

namespace kt
{
WebView::WebView(kt::WebViewClient *client, ProxyHelper *proxy, QWidget *parentWidget)
    : QWebEngineView(parentWidget)
    , client(client)
    , m_proxy(proxy)
{
    MagnetUrlSchemeHandler *magneturlschemehandler = new MagnetUrlSchemeHandler(this);
    page()->profile()->installUrlSchemeHandler("magnet", magneturlschemehandler);

    connect(magneturlschemehandler, &MagnetUrlSchemeHandler::magnetUrlDetected, this, &WebView::magnetUrlDetected);
    connect(page()->profile(), &QWebEngineProfile::downloadRequested, this, &WebView::downloadRequested);
}

WebView::~WebView()
{
}

void WebView::handleMagnetUrl(const QUrl &magnet_url)
{
    if (client) {
        client->magnetUrl(magnet_url);
    }
}

void WebView::openUrl(const QUrl &url)
{
    if (url.host() == QStringLiteral("ktorrent.searchplugin")) {
        home();
    } else {
        load(url);
    }
}

void WebView::home()
{
    if (home_page_html.isEmpty()) {
        loadHomePage();
    }
    if (!home_page_html.isEmpty()) {
        const QString file =
            QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("ktorrent/search/home"), QStandardPaths::LocateOption::LocateDirectory);
        setHtml(home_page_html, QUrl::fromLocalFile(file + '/'_L1));
    }
}

QString WebView::homePageData()
{
    if (home_page_html.isEmpty()) {
        loadHomePage();
    }

    return home_page_html;
}

void WebView::loadHomePage()
{
    const QString file = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("ktorrent/search/home/home.html"));
    QFile fptr(file);

    if (fptr.open(QIODevice::ReadOnly)) {
        Out(SYS_SRC | LOG_DEBUG) << "Loading home page from " << file << endl;
        home_page_base_url = file.left(file.lastIndexOf(QLatin1Char('/')) + 1);
        home_page_html = QTextStream(&fptr).readAll();

        // %1
        home_page_html = home_page_html.arg(QStringLiteral("ktorrent_infopage.css"));
        // %2

        if (qApp->layoutDirection() == Qt::RightToLeft) {
            QString link = QStringLiteral("<link rel=\"stylesheet\" type=\"text/css\" href=\"%1\" />");
            link = link.arg(QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("kdeui/about/kde_infopage_rtl.css")));
            home_page_html = home_page_html.arg(link);
        } else {
            home_page_html = home_page_html.arg(QString());
        }

        const KIconLoader *iconloader = KIconLoader::global();

        const int icon_size = iconloader->currentSize(KIconLoader::Desktop);

        home_page_html = home_page_html
                             .arg(i18n("Home")) // %3 Title
                             .arg(i18n("KTorrent")) // %4
                             .arg(i18nc("KDE 4 tag line, see http://kde.org/img/kde40.png", "Be free.")) // %5
                             .arg(i18n("Search the web for torrents.")) // %6
                             .arg(i18n("Search")) // %7
                             .arg(QStringLiteral("search_text")) // %8
                             .arg(icon_size)
                             .arg(icon_size); // %9 and %10
    } else {
        Out(SYS_SRC | LOG_IMPORTANT) << "Failed to load " << file << " : " << fptr.errorString() << endl;
    }
}

QUrl WebView::searchUrl(const QString &search_text)
{
    if (client) {
        return client->searchUrl(search_text);
    } else {
        // client is broken -> browse to home
        return QUrl(QStringLiteral("http://ktorrent.searchplugin/"));
    }
}

QWebEngineView *WebView::createWindow(QWebEnginePage::WebWindowType type)
{
    Q_UNUSED(type)
    return client->newTab();
}

void WebView::downloadRequested(QWebEngineDownloadRequest *download)
{
    if (download->mimeType() == QStringLiteral("application/x-bittorrent") || download->url().path().endsWith(QLatin1String(".torrent"))) {
        Q_EMIT torrentFileDownloadRequested(download);
    } else {
        downloadFile(download);
    }
}

void WebView::downloadFile(QWebEngineDownloadRequest *download)
{
    const QString filename = QFileInfo(download->url().path()).fileName();
    const QString path = QFileDialog::getExistingDirectory(this, i18n("Save %1 to"), QStandardPaths::writableLocation(QStandardPaths::DownloadLocation));

    if (!path.isEmpty()) {
        download->setDownloadDirectory(path);
        download->accept();
    }
}

void WebView::magnetUrlDetected(const QUrl &url)
{
    client->magnetUrl(url);
}

}

#include "moc_webview.cpp"
