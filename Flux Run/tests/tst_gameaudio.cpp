/***************************************************************************
  tst_gameaudio.cpp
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

#include "gameaudio.h"

// Checks that the music comes back after it was stopped, paused or left without
// an output. Plays very quietly; skipped without a sound output.
class TestGameAudio : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        GameAudio& audio = GameAudio::instance();
        audio.setMusicVolume(0.02f);
        if (!audio.init(QStringLiteral(ASSETS_DIR)))
            QSKIP("no sound output");
    }

    void cleanup()
    {
        GameAudio::instance().shutdown();
    }

    // each level and each new game starts the music again
    void musicStartsAgainAfterAStop()
    {
        GameAudio& audio = GameAudio::instance();
        for (int round = 0; round < 3; ++round)
        {
            audio.startMusic();
            QTest::qWait(300);
            QVERIFY(audio.musicPlaying());
            audio.stopMusic();
            QTRY_VERIFY(!audio.musicPlaying());
        }
    }

    // the next level comes while the last one's music still fades out
    void musicStartsAgainDuringTheFade()
    {
        GameAudio& audio = GameAudio::instance();
        audio.startMusic();
        QTest::qWait(300);
        audio.stopMusic();
        QTest::qWait(100);
        audio.startMusic();
        QTest::qWait(1200);
        QVERIFY(audio.musicPlaying());
    }

    void musicPauses()
    {
        GameAudio& audio = GameAudio::instance();
        audio.startMusic();
        QTest::qWait(200);
        audio.pauseMusic();
        QTRY_VERIFY(!audio.musicPlaying());
        audio.resumeMusic();
        QTest::qWait(200);
        QVERIFY(audio.musicPlaying());
    }

    // asked for before there is an output, it plays once there is one
    void musicWaitsForAnOutput()
    {
        GameAudio& audio = GameAudio::instance();
        audio.shutdown();
        audio.startMusic();
        QVERIFY(!audio.musicPlaying());
        QVERIFY(audio.init(QStringLiteral(ASSETS_DIR)));
        QTRY_VERIFY(audio.musicPlaying());
    }
};

QTEST_GUILESS_MAIN(TestGameAudio)
#include "tst_gameaudio.moc"
