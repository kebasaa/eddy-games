/***************************************************************************
  tst_playerpicker.cpp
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

#include <QComboBox>
#include <QLabel>
#include <QLineEdit>

#include "playerpicker.h"

class TestPlayerPicker : public QObject
{
    Q_OBJECT

private slots:
    void choosingAPreviousPlayerFillsTheName()
    {
        PlayerPicker picker;
        picker.setPlayers({ QStringLiteral("Anna"), QStringLiteral("Ben") });
        QSignalSpy changed(&picker, &PlayerPicker::nameChanged);
        auto list = picker.findChild<QComboBox*>();
        QCOMPARE(list->currentIndex(), -1);
        emit list->activated(1);
        QCOMPARE(picker.name(), QStringLiteral("Ben"));
        QCOMPARE(changed.count(), 1);
        QCOMPARE(changed.first().first().toString(), QStringLiteral("Ben"));
    }

    void typingAKnownNamePicksItInTheList()
    {
        PlayerPicker picker;
        picker.setPlayers({ QStringLiteral("Anna"), QStringLiteral("Ben") });
        auto list = picker.findChild<QComboBox*>();
        picker.setName(QStringLiteral("  anna "));
        QCOMPARE(list->currentIndex(), 0);
        picker.setName(QStringLiteral("Annabel"));
        QCOMPARE(list->currentIndex(), -1);
    }

    void newPlayersKeepTheNameTyped()
    {
        PlayerPicker picker;
        picker.setName(QStringLiteral("Cleo"));
        QSignalSpy changed(&picker, &PlayerPicker::nameChanged);
        picker.setPlayers({ QStringLiteral("Cleo"), QStringLiteral("Anna") });
        QCOMPARE(picker.name(), QStringLiteral("Cleo"));
        QCOMPARE(changed.count(), 0);
        QCOMPARE(picker.findChild<QComboBox*>()->currentIndex(), 0);
        QCOMPARE(picker.players(), QStringList({ QStringLiteral("Cleo"), QStringLiteral("Anna") }));
    }

    void noPreviousPlayersNoList()
    {
        PlayerPicker picker;
        picker.show();
        QVERIFY(picker.findChild<QComboBox*>()->isHidden());
        picker.setPlayers({ QStringLiteral("Anna") });
        QVERIFY(!picker.findChild<QComboBox*>()->isHidden());
    }

    void namesAreKeptShort()
    {
        PlayerPicker picker;
        picker.setName(QString(40, QLatin1Char('x')));
        QCOMPARE(picker.name().size(), 20);
    }

    void enterSubmits()
    {
        PlayerPicker picker;
        QSignalSpy submitted(&picker, &PlayerPicker::submitted);
        QTest::keyClick(picker.findChild<QLineEdit*>(), Qt::Key_Return);
        QCOMPARE(submitted.count(), 1);
    }
};

QTEST_MAIN(TestPlayerPicker)
#include "tst_playerpicker.moc"
