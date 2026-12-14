/***************************************************************************
  updater.cpp
  -------------------
  Copyright © 2026,      ETH Zurich, Jonathan Muller

  This file is part of EddyFlow®.

  EddyFlow (TM) is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version. You should have received a copy
  of the GNU General Public License along with EddyFlow (R). If not,
  see <http://www.gnu.org/licenses/>.

  EddyFlow® is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.
****************************************************************************/

#include "updater.h"

#include <QApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QWidget>

namespace {

const char* const LATEST = "https://api.github.com/repos/kebasaa/eddy-games/releases/latest";

// no name or address of the player's goes with the request
QNetworkRequest request(const QUrl& url)
{
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("eddy-games-updater"));
    r.setRawHeader("Accept", "application/vnd.github+json");
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                   QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setTransferTimeout(15000);
    return r;
}

// "v1.2.0-rc1" as its numbers, 1 2 0, and what follows them, "rc1"
std::pair<QList<int>, QString> split(const QString& version)
{
    QString v = version.trimmed();
    if (v.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        v.remove(0, 1);
    const int dash = v.indexOf(QLatin1Char('-'));
    const QString pre = dash >= 0 ? v.mid(dash + 1) : QString();
    QList<int> numbers;
    for (const QString& part : (dash >= 0 ? v.left(dash) : v).split(QLatin1Char('.')))
        numbers.append(part.toInt());
    while (numbers.size() < 3)
        numbers.append(0);
    return { numbers, pre };
}

} // namespace

Updater::Updater(const QString &game, const QString &asset, QWidget *window) :
    QObject(window),
    game_(game),
    asset_(asset),
    window_(window),
    network_(new QNetworkAccessManager(this))
{
}

QUrl Updater::releasesUrl()
{
    const QString stand = qEnvironmentVariable("EDDY_GAMES_RELEASES_URL");
    return QUrl(stand.isEmpty() ? QString::fromLatin1(LATEST) : stand);
}

int Updater::compareVersions(const QString &a, const QString &b)
{
    const auto [na, pa] = split(a);
    const auto [nb, pb] = split(b);
    for (int i = 0; i < std::max(na.size(), nb.size()); ++i)
    {
        const int x = i < na.size() ? na.at(i) : 0;
        const int y = i < nb.size() ? nb.at(i) : 0;
        if (x != y)
            return x < y ? -1 : 1;
    }
    // a pre-release comes before its release
    if (pa.isEmpty() != pb.isEmpty())
        return pa.isEmpty() ? 1 : -1;
    return QString::compare(pa, pb, Qt::CaseInsensitive) < 0 ? -1
           : QString::compare(pa, pb, Qt::CaseInsensitive) > 0 ? 1 : 0;
}

std::optional<Updater::Release> Updater::parseRelease(const QByteArray &json, const QString &asset)
{
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
        return std::nullopt;
    const QJsonObject root = doc.object();
    QString tag = root.value(QStringLiteral("tag_name")).toString();
    static const QRegularExpression versionTag(QStringLiteral("^v?\\d+(\\.\\d+)*(-[0-9A-Za-z.]+)?$"));
    if (!versionTag.match(tag).hasMatch() || root.value(QStringLiteral("draft")).toBool())
        return std::nullopt;
    if (tag.startsWith(QLatin1Char('v'), Qt::CaseInsensitive))
        tag.remove(0, 1);

    Release release;
    release.version = tag;
    release.page = QUrl(root.value(QStringLiteral("html_url")).toString());
    if (!release.page.isValid() || release.page.scheme() != QStringLiteral("https"))
        return std::nullopt;

    // this game's installer: FluxRun-Setup-1.2.0.exe
    const QString wanted = asset + QStringLiteral("-Setup-") + tag + QStringLiteral(".exe");
    const QJsonArray assets = root.value(QStringLiteral("assets")).toArray();
    for (const QJsonValue& value : assets)
    {
        const QJsonObject a = value.toObject();
        if (a.value(QStringLiteral("name")).toString().compare(wanted, Qt::CaseInsensitive) != 0)
            continue;
        // https, or a test server on this machine
        const QUrl url(a.value(QStringLiteral("browser_download_url")).toString());
        const bool local = url.host() == QStringLiteral("127.0.0.1")
                           || url.host() == QStringLiteral("localhost");
        if (url.isValid() && (url.scheme() == QStringLiteral("https") || local))
        {
            release.installer = url;
            release.installerName = wanted;
        }
        break;
    }
    return release;
}

void Updater::check()
{
    if (asked_)
        return;
    asked_ = true;
    const QString mine = QCoreApplication::applicationVersion();
    if (mine.isEmpty() || compareVersions(mine, QStringLiteral("0.0.0")) <= 0)
        return;
    QNetworkReply* reply = network_->get(request(releasesUrl()));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() { replied(reply); });
}

void Updater::replied(QNetworkReply *reply)
{
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError)
        return;
    const auto release = parseRelease(reply->readAll(), asset_);
    if (!release || compareVersions(release->version, QCoreApplication::applicationVersion()) <= 0)
        return;
    offer(*release);
}

void Updater::offer(const Release &release)
{
    if (!window_)
        return;
#ifdef Q_OS_WIN
    const bool here = !release.installer.isEmpty();
#else
    const bool here = false;
#endif
    QMessageBox box(window_);
    box.setWindowTitle(tr("A new %1").arg(game_));
    box.setIcon(QMessageBox::Information);
    box.setText(tr("%1 %2 is out (you have %3). Update now?")
                    .arg(game_, release.version, QCoreApplication::applicationVersion()));
    box.setInformativeText(here ? tr("It downloads, installs, and starts again.")
                                : tr("Its page opens in your browser."));
    QPushButton* update = box.addButton(tr("Update"), QMessageBox::AcceptRole);
    box.addButton(tr("Not now"), QMessageBox::RejectRole);
    box.setDefaultButton(update);
    box.exec();
    if (box.clickedButton() != update)
        return;
    if (here)
        download(release);
    else
        QDesktopServices::openUrl(release.page);
}

void Updater::download(const Release &release)
{
    const QString path = QDir::temp().filePath(release.installerName);
    auto file = new QSaveFile(path, this);
    if (!file->open(QIODevice::WriteOnly))
    {
        delete file;
        QDesktopServices::openUrl(release.page);
        return;
    }

    auto progress = new QProgressDialog(tr("Downloading %1 %2…").arg(game_, release.version),
                                        tr("Cancel"), 0, 100, window_);
    progress->setWindowTitle(tr("Update"));
    progress->setWindowModality(Qt::WindowModal);
    progress->setMinimumDuration(0);
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    progress->setValue(0);

    QNetworkReply* reply = network_->get(request(release.installer));
    reply->setReadBufferSize(0);
    connect(reply, &QNetworkReply::readyRead, this, [reply, file]() { file->write(reply->readAll()); });
    connect(reply, &QNetworkReply::downloadProgress, progress, [progress](qint64 got, qint64 total)
    {
        if (total > 0)
            progress->setValue(static_cast<int>(100 * got / total));
    });
    connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::finished, this, [this, reply, file, progress, path, release]()
    {
        reply->deleteLater();
        progress->deleteLater();
        const bool ok = reply->error() == QNetworkReply::NoError;
        if (ok)
            file->write(reply->readAll());
        const bool saved = ok && file->commit();
        file->deleteLater();
        if (!saved)
        {
            if (reply->error() != QNetworkReply::OperationCanceledError && window_)
                QMessageBox::warning(window_, tr("Update"),
                                     tr("The download did not finish. The release's page has "
                                        "the installer too."));
            return;
        }
        // the installer closes nothing of ours: we are gone first, and it
        // starts the game again when it is done
        if (!QProcess::startDetached(path, { QStringLiteral("/SILENT"),
                                             QStringLiteral("/CLOSEAPPLICATIONS"),
                                             QStringLiteral("/NORESTART") }))
        {
            QDesktopServices::openUrl(release.page);
            return;
        }
        QApplication::quit();
    });
}
