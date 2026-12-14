/***************************************************************************
  updater.h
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

#ifndef UPDATER_H
#define UPDATER_H

#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>

#include <optional>

class QNetworkAccessManager;
class QNetworkReply;
class QWidget;

/// Looks once, at start, for a newer release of the game on GitHub, and
/// offers it. On Windows a yes downloads the release's installer, starts
/// it and quits, and the installer starts the game again; elsewhere a yes
/// opens the release's page. Any failure (no network, no release, a
/// private repository, a limit reached) is silent. A build without a
/// version (0.0.0) never looks.
class Updater : public QObject
{
    Q_OBJECT
public:
    struct Release
    {
        QString version;    // without the leading v
        QUrl page;          // the release on GitHub
        QUrl installer;     // the Windows installer of this game, if it has one
        QString installerName;
    };

    /// game: its name as shown ("Flux Run"); asset: the first part of its
    /// installer's name ("FluxRun", for FluxRun-Setup-1.2.0.exe)
    Updater(const QString& game, const QString& asset, QWidget* window);

    /// ask GitHub, and offer what is newer; at most once
    void check();

    /// the latest release, as GitHub's API describes it, or nothing if the
    /// reply is not one
    static std::optional<Release> parseRelease(const QByteArray& json, const QString& asset);
    /// < 0, 0, > 0 as a is older than, the same as, or newer than b;
    /// "v1.2.0", "1.2" and "1.2.0" are the same, and 1.2.0-rc1 comes before 1.2.0
    static int compareVersions(const QString& a, const QString& b);
    /// where the latest release is asked for; EDDY_GAMES_RELEASES_URL
    /// stands in for GitHub, for testing
    static QUrl releasesUrl();

private:
    void replied(QNetworkReply* reply);
    void offer(const Release& release);
    void download(const Release& release);

    QString game_;
    QString asset_;
    QPointer<QWidget> window_;
    QNetworkAccessManager* network_;
    bool asked_ = false;
};

#endif // UPDATER_H
