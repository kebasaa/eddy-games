/***************************************************************************
  tst_menu.cpp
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

#include <QLabel>
#include <QPushButton>

#include "gamecard.h"
#include "gamelauncher.h"
#include "menuwindow.h"

namespace {

QString folder(const QString& game)
{
    return QCoreApplication::applicationDirPath() + QLatin1Char('/') + game;
}

bool hasStarted(const QString& game)
{
    return QFile::exists(folder(game) + QStringLiteral("/started.txt"));
}

void endGame(const QString& game, int code)
{
    QFile file(folder(game) + QStringLiteral("/end.txt"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(QByteArray::number(code));
}

GameCard* card(const MenuWindow& menu, const QString& game)
{
    for (GameCard* c : menu.findChildren<GameCard*>())
    {
        if (c->name() == game)
            return c;
    }
    return nullptr;
}

bool says(const MenuWindow& menu, const QString& text)
{
    for (const QLabel* label : menu.findChildren<QLabel*>())
    {
        if (label->text().contains(text))
            return true;
    }
    return false;
}

} // namespace

class TestMenu : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        for (const QString& game : { QStringLiteral("FluxRun"), QStringLiteral("DespikingArena") })
        {
            QFile::remove(folder(game) + QStringLiteral("/started.txt"));
            QFile::remove(folder(game) + QStringLiteral("/end.txt"));
        }
    }

    void findsTheGames()
    {
        QCOMPARE(QFileInfo(GameLauncher::find(QStringLiteral("FluxRun"))).fileName(), QStringLiteral("FluxRun.exe"));
        QVERIFY(!GameLauncher::find(QStringLiteral("DespikingArena")).isEmpty());
        QVERIFY(GameLauncher::find(QStringLiteral("NoSuchGame")).isEmpty());
    }

    // one game, then the other, with the menu back in between
    void playsOneGameAfterAnother()
    {
        MenuWindow menu;
        menu.show();
        for (const QString& game : { QStringLiteral("FluxRun"), QStringLiteral("DespikingArena") })
        {
            card(menu, game)->click();
            QTRY_VERIFY(hasStarted(game));
            QTRY_VERIFY(says(menu, QStringLiteral("is running")));
            QVERIFY(!card(menu, game)->isEnabled());
            QFile started(folder(game) + QStringLiteral("/started.txt"));
            QVERIFY(started.open(QIODevice::ReadOnly));
            QCOMPARE(started.readAll(), QByteArray("--from-menu"));

            endGame(game, 0);
            QTRY_VERIFY(card(menu, game)->isEnabled());
            QVERIFY(menu.isVisible());
            QVERIFY(!says(menu, QStringLiteral("is running")));
            QVERIFY(!says(menu, QStringLiteral("unexpectedly")));
        }
    }

    void playsOnlyOneAtATime()
    {
        MenuWindow menu;
        menu.show();
        card(menu, QStringLiteral("FluxRun"))->click();
        card(menu, QStringLiteral("DespikingArena"))->click();
        QTRY_VERIFY(hasStarted(QStringLiteral("FluxRun")));
        QTest::qWait(300);
        QVERIFY(!hasStarted(QStringLiteral("DespikingArena")));
        endGame(QStringLiteral("FluxRun"), 0);
        QTRY_VERIFY(card(menu, QStringLiteral("FluxRun"))->isEnabled());
    }

    void saysWhenAGameCrashed()
    {
        MenuWindow menu;
        menu.show();
        card(menu, QStringLiteral("FluxRun"))->click();
        QTRY_VERIFY(hasStarted(QStringLiteral("FluxRun")));
        endGame(QStringLiteral("FluxRun"), 3);
        QTRY_VERIFY(says(menu, QStringLiteral("Flux Run stopped unexpectedly")));
        QVERIFY(card(menu, QStringLiteral("FluxRun"))->isEnabled());
    }

    // the keyboard alone: an arrow to the other card, Enter to play; Esc does nothing
    void playsFromTheKeyboard()
    {
        MenuWindow menu;
        menu.show();
        menu.activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(&menu));
        QTRY_COMPARE(menu.focusWidget(), card(menu, QStringLiteral("FluxRun")));
        QTest::keyClick(menu.focusWidget(), Qt::Key_Escape);
        QVERIFY(menu.isVisible());
        QTest::keyClick(menu.focusWidget(), Qt::Key_Right);
        QCOMPARE(menu.focusWidget(), card(menu, QStringLiteral("DespikingArena")));
        QTest::keyClick(menu.focusWidget(), Qt::Key_Return);
        QTRY_VERIFY(hasStarted(QStringLiteral("DespikingArena")));
        endGame(QStringLiteral("DespikingArena"), 0);
        QTRY_VERIFY(card(menu, QStringLiteral("DespikingArena"))->isEnabled());
        QCOMPARE(menu.focusWidget(), card(menu, QStringLiteral("DespikingArena")));
    }

    void exits()
    {
        MenuWindow menu;
        menu.show();
        menu.findChild<QPushButton*>()->click();
        QVERIFY(!menu.isVisible());
    }

    // closing the menu under a game leaves the game to its player
    void leavesARunningGameAlone()
    {
        MenuWindow menu;
        menu.show();
        card(menu, QStringLiteral("FluxRun"))->click();
        QTRY_VERIFY(hasStarted(QStringLiteral("FluxRun")));
        const auto launcher = menu.findChild<GameLauncher*>();
        menu.close();
        QVERIFY(!menu.isVisible());
        QTest::qWait(300);
        QVERIFY(launcher->isRunning());
        endGame(QStringLiteral("FluxRun"), 0);
        QTRY_VERIFY(!launcher->isRunning());
        QVERIFY(!menu.isVisible());
    }
};

QTEST_MAIN(TestMenu)
#include "tst_menu.moc"
