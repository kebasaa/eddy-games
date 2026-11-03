/***************************************************************************
  tst_kinectaim.cpp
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

#include "kinectaim.h"

namespace {

using J = KinectSkeleton;
using Kind = KinectAim::Event::Kind;

const qreal FRAME_S = 1.0 / 30.0;

// a player standing 2 m from the sensor, shoulders at 0.4 m, head at 0.65 m
struct Player
{
    qreal time = 0.0;
    QVector3D leftHand { -0.25f, -0.10f, 2.0f };    // hanging at the side
    QVector3D rightHand { 0.33f, 0.35f, 1.7f };     // held out towards the sensor

    KinectSkeleton frame() const
    {
        KinectSkeleton s;
        s.time = time;
        s.tracked.fill(true);
        s.joints[J::HipCentre] = { 0.0f, -0.10f, 2.0f };
        s.joints[J::ShoulderCentre] = { 0.0f, 0.40f, 2.0f };
        s.joints[J::Head] = { 0.0f, 0.65f, 2.0f };
        s.joints[J::ShoulderLeft] = { -0.18f, 0.40f, 2.0f };
        s.joints[J::ShoulderRight] = { 0.18f, 0.40f, 2.0f };
        s.joints[J::HandLeft] = leftHand;
        s.joints[J::HandRight] = rightHand;
        return s;
    }
};

// one frame later, through the gestures
void step(KinectAim& aim, Player& player)
{
    player.time += FRAME_S;
    aim.update(player.frame());
}

void hold(KinectAim& aim, Player& player, int frames)
{
    for (int i = 0; i < frames; ++i)
        step(aim, player);
}

int count(const QList<KinectAim::Event>& events, Kind kind)
{
    return static_cast<int>(std::count_if(events.cbegin(), events.cend(),
                                          [kind](const auto& e) { return e.kind == kind; }));
}

} // namespace

class TestKinectAim : public QObject
{
    Q_OBJECT

private slots:
    void steadyHandAims();
    void leftHandMirrors();
    void flickShootsWherePointed();
    void slowRaiseDoesNotShoot();
    void noSecondShotBeforeSettling();
    void bothHandsUpFiresBfgOnly();
    void confirmNeedsHandsDownFirst();
    void lostPlayerHasNoAim();
};

void TestKinectAim::steadyHandAims()
{
    KinectAim aim;
    Player player;
    // the middle of the right hand's box: 0.15 m outside the shoulder, 0.05 m below it
    player.rightHand = { 0.33f, 0.35f, 1.7f };
    hold(aim, player, 20);
    QVERIFY(aim.aim().has_value());
    QVERIFY(qAbs(aim.aim()->x() - 0.5) < 0.01);
    QVERIFY(qAbs(aim.aim()->y() - 0.5) < 0.01);

    // further out and higher: right and up on screen
    player.rightHand = { 0.48f, 0.53f, 1.7f };
    hold(aim, player, 20);
    QVERIFY(qAbs(aim.aim()->x() - 0.75) < 0.01);
    QVERIFY(qAbs(aim.aim()->y() - 0.2) < 0.01);
    QCOMPARE(aim.takeEvents().size(), 0);
}

void TestKinectAim::leftHandMirrors()
{
    KinectAim aim;
    Player player;
    // the left hand forward, the right one down: the left hand aims
    player.leftHand = { -0.48f, 0.35f, 1.7f };
    player.rightHand = { 0.25f, -0.10f, 2.0f };
    hold(aim, player, 20);
    QVERIFY(aim.aim().has_value());
    QVERIFY(qAbs(aim.aim()->x() - 0.25) < 0.01);
    QVERIFY(qAbs(aim.aim()->y() - 0.5) < 0.01);
}

void TestKinectAim::flickShootsWherePointed()
{
    KinectAim aim;
    Player player;
    hold(aim, player, 15);
    aim.takeEvents();

    // up by 6 cm a frame (1.8 m/s) for three frames
    for (int i = 0; i < 3; ++i)
    {
        player.rightHand.setY(player.rightHand.y() + 0.06f);
        step(aim, player);
    }
    hold(aim, player, 5);

    const auto events = aim.takeEvents();
    QCOMPARE(count(events, Kind::Shot), 1);
    // where the cross was before the flick, not where the hand ended up
    QVERIFY(qAbs(events.first().at.y() - 0.5) < 0.02);
}

void TestKinectAim::slowRaiseDoesNotShoot()
{
    KinectAim aim;
    Player player;
    hold(aim, player, 15);
    // 0.6 m/s: aiming upwards, not a flick
    for (int i = 0; i < 15; ++i)
    {
        player.rightHand.setY(player.rightHand.y() + 0.02f);
        step(aim, player);
    }
    QCOMPARE(count(aim.takeEvents(), Kind::Shot), 0);
}

void TestKinectAim::noSecondShotBeforeSettling()
{
    KinectAim aim;
    Player player;
    hold(aim, player, 15);

    auto flick = [&](float dy)
    {
        for (int i = 0; i < 3; ++i)
        {
            player.rightHand.setY(player.rightHand.y() + dy);
            step(aim, player);
        }
    };
    flick(0.06f);
    flick(-0.06f);  // straight back down, never still
    flick(0.06f);
    QCOMPARE(count(aim.takeEvents(), Kind::Shot), 1);

    // settled, then flicked again: a second shot
    hold(aim, player, 10);
    flick(0.06f);
    QCOMPARE(count(aim.takeEvents(), Kind::Shot), 1);
}

void TestKinectAim::bothHandsUpFiresBfgOnly()
{
    KinectAim aim;
    Player player;
    hold(aim, player, 15);
    const QPointF before = *aim.aim();
    aim.takeEvents();

    // both hands go up together, well above the head, and stay there
    for (int i = 0; i < 6; ++i)
    {
        player.leftHand.setY(player.leftHand.y() + 0.15f);
        player.rightHand.setY(player.rightHand.y() + 0.08f);
        step(aim, player);
    }
    hold(aim, player, 15);

    const auto events = aim.takeEvents();
    QCOMPARE(count(events, Kind::Shot), 0);
    QCOMPARE(count(events, Kind::Bfg), 1);
    // the BFG lands where the cross was before the hands went up
    const auto bfg = std::find_if(events.cbegin(), events.cend(),
                                  [](const auto& e) { return e.kind == Kind::Bfg; });
    QVERIFY(qAbs(bfg->at.y() - before.y()) < 0.05);
}

void TestKinectAim::confirmNeedsHandsDownFirst()
{
    KinectAim aim;
    Player player;
    // hands up from the very first frame, as if held over from a round
    player.leftHand = { -0.25f, 0.85f, 2.0f };
    player.rightHand = { 0.25f, 0.85f, 1.9f };
    hold(aim, player, 45);
    QCOMPARE(count(aim.takeEvents(), Kind::Confirm), 0);

    // down, then up for a little over a second
    player.leftHand = { -0.25f, -0.10f, 2.0f };
    player.rightHand = { 0.25f, -0.10f, 2.0f };
    hold(aim, player, 5);
    player.leftHand = { -0.25f, 0.85f, 2.0f };
    player.rightHand = { 0.25f, 0.85f, 1.9f };
    hold(aim, player, 20);
    QVERIFY(aim.confirmProgress() > 0.5);
    hold(aim, player, 20);
    QCOMPARE(count(aim.takeEvents(), Kind::Confirm), 1);
}

void TestKinectAim::lostPlayerHasNoAim()
{
    KinectAim aim;
    Player player;
    hold(aim, player, 5);
    QVERIFY(aim.aim().has_value());

    KinectSkeleton missing = player.frame();
    missing.tracked[J::HandRight] = false;
    missing.time += FRAME_S;
    aim.update(missing);
    QVERIFY(!aim.aim().has_value());
}

QTEST_APPLESS_MAIN(TestKinectAim)
#include "tst_kinectaim.moc"
