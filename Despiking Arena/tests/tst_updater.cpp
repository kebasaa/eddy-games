/***************************************************************************
  tst_updater.cpp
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

#include <QtTest>

#include "updater.h"

class TestUpdater : public QObject
{
    Q_OBJECT

private slots:
    void comparesVersions_data();
    void comparesVersions();
    void readsARelease();
    void picksOnlyItsOwnInstaller();
    void refusesWhatIsNotARelease_data();
    void refusesWhatIsNotARelease();
    void looksWhereItIsTold();
};

namespace {

QByteArray release(const QString& tag, const QStringList& assets,
                   const QString& page = QStringLiteral("https://github.com/kebasaa/eddy-games/releases/tag/"))
{
    QJsonArray list;
    for (const QString& name : assets)
    {
        list.append(QJsonObject {
            { QStringLiteral("name"), name },
            { QStringLiteral("browser_download_url"),
              QStringLiteral("https://github.com/kebasaa/eddy-games/releases/download/") + tag
                  + QLatin1Char('/') + name } });
    }
    const QJsonObject root {
        { QStringLiteral("tag_name"), tag },
        { QStringLiteral("html_url"), page + tag },
        { QStringLiteral("draft"), false },
        { QStringLiteral("assets"), list } };
    return QJsonDocument(root).toJson();
}

} // namespace

void TestUpdater::comparesVersions_data()
{
    QTest::addColumn<QString>("a");
    QTest::addColumn<QString>("b");
    QTest::addColumn<int>("order");
    QTest::newRow("same") << "1.2.0" << "1.2.0" << 0;
    QTest::newRow("with a v") << "v1.2.0" << "1.2.0" << 0;
    QTest::newRow("short") << "1.2" << "1.2.0" << 0;
    QTest::newRow("patch") << "1.2.1" << "1.2.0" << 1;
    QTest::newRow("minor") << "1.2.0" << "1.10.0" << -1;
    QTest::newRow("major") << "2.0.0" << "1.99.99" << 1;
    QTest::newRow("pre-release first") << "1.2.0-rc1" << "1.2.0" << -1;
    QTest::newRow("pre-releases") << "1.2.0-rc1" << "1.2.0-rc2" << -1;
    QTest::newRow("unversioned") << "0.0.0" << "0.1.0" << -1;
}

void TestUpdater::comparesVersions()
{
    QFETCH(QString, a);
    QFETCH(QString, b);
    QFETCH(int, order);
    const int got = Updater::compareVersions(a, b);
    QCOMPARE((got > 0) - (got < 0), order);
    QCOMPARE((Updater::compareVersions(b, a) > 0) - (Updater::compareVersions(b, a) < 0), -order);
}

void TestUpdater::readsARelease()
{
    const auto r = Updater::parseRelease(
        release(QStringLiteral("v1.3.0"),
                { QStringLiteral("FluxRun-Setup-1.3.0.exe"), QStringLiteral("FluxRun-1.3.0-macOS.dmg") }),
        QStringLiteral("FluxRun"));
    QVERIFY(r.has_value());
    QCOMPARE(r->version, QStringLiteral("1.3.0"));
    QCOMPARE(r->page, QUrl(QStringLiteral("https://github.com/kebasaa/eddy-games/releases/tag/v1.3.0")));
    QCOMPARE(r->installerName, QStringLiteral("FluxRun-Setup-1.3.0.exe"));
    QCOMPARE(r->installer.toString(),
             QStringLiteral("https://github.com/kebasaa/eddy-games/releases/download/v1.3.0/FluxRun-Setup-1.3.0.exe"));
}

void TestUpdater::picksOnlyItsOwnInstaller()
{
    const QByteArray json = release(QStringLiteral("v1.3.0"),
                                    { QStringLiteral("DespikingArena-Setup-1.3.0.exe"),
                                      QStringLiteral("FluxRun-Setup-1.2.0.exe") });
    const auto flux = Updater::parseRelease(json, QStringLiteral("FluxRun"));
    QVERIFY(flux.has_value());
    QVERIFY(flux->installer.isEmpty());     // only an older one of its own
    const auto arena = Updater::parseRelease(json, QStringLiteral("DespikingArena"));
    QVERIFY(arena.has_value());
    QCOMPARE(arena->installerName, QStringLiteral("DespikingArena-Setup-1.3.0.exe"));
}

void TestUpdater::refusesWhatIsNotARelease_data()
{
    QTest::addColumn<QByteArray>("json");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("not json") << QByteArray("<html>rate limited</html>");
    QTest::newRow("not found") << QByteArray(R"({"message":"Not Found","status":"404"})");
    QTest::newRow("a list") << QByteArray("[]");
    QTest::newRow("no version") << release(QStringLiteral("nightly"), {});
    QTest::newRow("not https") << release(QStringLiteral("v1.0.0"), {},
                                          QStringLiteral("http://example.com/"));
}

void TestUpdater::refusesWhatIsNotARelease()
{
    QFETCH(QByteArray, json);
    QVERIFY(!Updater::parseRelease(json, QStringLiteral("FluxRun")).has_value());
}

void TestUpdater::looksWhereItIsTold()
{
    qunsetenv("EDDY_GAMES_RELEASES_URL");
    QCOMPARE(Updater::releasesUrl().host(), QStringLiteral("api.github.com"));
    QCOMPARE(Updater::releasesUrl().path(), QStringLiteral("/repos/kebasaa/eddy-games/releases/latest"));
    qputenv("EDDY_GAMES_RELEASES_URL", "http://127.0.0.1:8765/latest.json");
    QCOMPARE(Updater::releasesUrl(), QUrl(QStringLiteral("http://127.0.0.1:8765/latest.json")));
    qunsetenv("EDDY_GAMES_RELEASES_URL");
}

QTEST_MAIN(TestUpdater)
#include "tst_updater.moc"
