/***************************************************************************
  tst_kinectbody.cpp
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

#include "kinectbody.h"

namespace {

using J = KinectSkeleton;
using Event = KinectBody::Event;

const qreal FRAME_S = 1.0 / 30.0;

// a player standing 2.5 m from the sensor, the hip at 0 m
struct Player
{
    qreal time = 0.0;
    float x = 0.0f;         // where they stand, sideways
    float lift = 0.0f;      // the whole body up (a jump) or down (a squat, hip only)
    bool squat = false;     // lift moves the hip and above only, the knees stay
    float kneeLeft = 0.0f;  // a knee raised by this much
    float kneeRight = 0.0f;
    QVector3D leftHand { -0.25f, 0.0f, 2.5f };
    QVector3D rightHand { 0.25f, 0.0f, 2.5f };

    KinectSkeleton frame() const
    {
        KinectSkeleton s;
        s.time = time;
        s.tracked.fill(true);
        const float upper = lift;
        const float legs = squat ? 0.0f : lift;
        s.joints[J::HipCentre] = { x, upper, 2.5f };
        s.joints[J::ShoulderCentre] = { x, 0.5f + upper, 2.5f };
        s.joints[J::Head] = { x, 0.75f + upper, 2.5f };
        s.joints[J::ShoulderLeft] = { x - 0.18f, 0.5f + upper, 2.5f };
        s.joints[J::ShoulderRight] = { x + 0.18f, 0.5f + upper, 2.5f };
        s.joints[J::KneeLeft] = { x - 0.1f, -0.45f + legs + kneeLeft, 2.5f };
        s.joints[J::KneeRight] = { x + 0.1f, -0.45f + legs + kneeRight, 2.5f };
        s.joints[J::AnkleLeft] = { x - 0.1f, -0.85f + legs, 2.5f };
        s.joints[J::AnkleRight] = { x + 0.1f, -0.85f + legs, 2.5f };
        s.joints[J::HandLeft] = leftHand + QVector3D(x, upper, 0.0f);
        s.joints[J::HandRight] = rightHand + QVector3D(x, upper, 0.0f);
        return s;
    }
};

void step(KinectBody& body, Player& player)
{
    player.time += FRAME_S;
    body.update(player.frame());
}

void hold(KinectBody& body, Player& player, int frames)
{
    for (int i = 0; i < frames; ++i)
        step(body, player);
}

void calibrated(KinectBody& body, Player& player)
{
    hold(body, player, 40);
    QVERIFY(body.calibrated());
}

// knee up, knee down, other knee up, other knee down; the hip bobs a little
void runInPlace(KinectBody& body, Player& player, int strides)
{
    for (int i = 0; i < strides; ++i)
    {
        for (float* knee : { &player.kneeLeft, &player.kneeRight })
        {
            *knee = 0.15f;
            player.lift = 0.03f;
            hold(body, player, 4);
            *knee = 0.0f;
            player.lift = 0.0f;
            hold(body, player, 4);
        }
    }
}

int count(const QList<Event>& events, Event kind)
{
    return static_cast<int>(std::count(events.cbegin(), events.cend(), kind));
}

} // namespace

class TestKinectBody : public QObject
{
    Q_OBJECT

private slots:
    void calibratesWhenStill();
    void runningInPlaceRuns();
    void runningLeftOfTheSpotRunsLeft();
    void jumpPressesAndHoldsJump();
    void squatCrouchesAndDoesNotRun();
    void overarmThrowFires();
    void armSwingDoesNotFire();
    void holdNeedsHandsDownBetween();
};

void TestKinectBody::calibratesWhenStill()
{
    KinectBody body;
    Player player;
    hold(body, player, 10);
    QVERIFY(!body.calibrated());
    hold(body, player, 30);
    QVERIFY(body.calibrated());
    QVERIFY(body.legsInView());

    // fidgeting restarts it
    body.recalibrate();
    for (int i = 0; i < 40; ++i)
    {
        player.lift = (i % 2) ? 0.04f : 0.0f;
        step(body, player);
    }
    QVERIFY(!body.calibrated());
}

void TestKinectBody::runningInPlaceRuns()
{
    KinectBody body;
    Player player;
    calibrated(body, player);

    runInPlace(body, player, 3);
    QVERIFY(body.controls().right);
    QVERIFY(!body.controls().left);
    QVERIFY(!body.controls().jump);

    // stopping lets go after a moment
    hold(body, player, 25);
    QVERIFY(!body.controls().right);
}

void TestKinectBody::runningLeftOfTheSpotRunsLeft()
{
    KinectBody body;
    Player player;
    calibrated(body, player);

    player.x = -0.30f;
    hold(body, player, 10);
    runInPlace(body, player, 3);
    QVERIFY(body.controls().left);
    QVERIFY(!body.controls().right);
}

void TestKinectBody::jumpPressesAndHoldsJump()
{
    KinectBody body;
    Player player;
    calibrated(body, player);

    for (int i = 0; i < 3; ++i)
    {
        player.lift += 0.05f;
        step(body, player);
    }
    QVERIFY(body.controls().jump);
    QVERIFY(!body.controls().right);

    // still up: still held; landed: let go
    step(body, player);
    QVERIFY(body.controls().jump);
    for (int i = 0; i < 3; ++i)
    {
        player.lift -= 0.05f;
        step(body, player);
    }
    QVERIFY(!body.controls().jump);
}

void TestKinectBody::squatCrouchesAndDoesNotRun()
{
    KinectBody body;
    Player player;
    calibrated(body, player);

    player.squat = true;
    for (int i = 0; i < 5; ++i)
    {
        player.lift -= 0.05f;
        step(body, player);
    }
    QVERIFY(body.controls().down);
    hold(body, player, 10);
    QVERIFY(body.controls().down);
    QVERIFY(!body.controls().right);

    // partway up is still down; nearly up again lets go
    player.lift = -0.15f;
    step(body, player);
    QVERIFY(body.controls().down);
    player.lift = -0.05f;
    step(body, player);
    QVERIFY(!body.controls().down);
}

void TestKinectBody::overarmThrowFires()
{
    KinectBody body;
    Player player;
    player.rightHand = { 0.25f, 0.70f, 2.6f };  // above the shoulder, drawn back
    calibrated(body, player);
    body.takeEvents();

    for (int i = 0; i < 4; ++i)
    {
        player.rightHand.setZ(player.rightHand.z() - 0.08f);
        step(body, player);
    }
    QCOMPARE(count(body.takeEvents(), Event::Fire), 1);
}

void TestKinectBody::armSwingDoesNotFire()
{
    KinectBody body;
    Player player;
    calibrated(body, player);
    body.takeEvents();

    // the same speed, below the shoulder: a running arm swing
    player.rightHand = { 0.25f, 0.10f, 2.6f };
    step(body, player);
    for (int i = 0; i < 4; ++i)
    {
        player.rightHand.setZ(player.rightHand.z() - 0.08f);
        step(body, player);
    }
    QCOMPARE(count(body.takeEvents(), Event::Fire), 0);
}

void TestKinectBody::holdNeedsHandsDownBetween()
{
    KinectBody body;
    Player player;
    calibrated(body, player);
    body.takeEvents();

    player.leftHand = { -0.25f, 1.0f, 2.5f };
    player.rightHand = { 0.25f, 1.0f, 2.5f };
    hold(body, player, 40);
    QCOMPARE(count(body.takeEvents(), Event::Hold), 1);

    // still up: nothing more
    hold(body, player, 40);
    QCOMPARE(count(body.takeEvents(), Event::Hold), 0);

    // down, then up again
    player.leftHand = { -0.25f, 0.0f, 2.5f };
    player.rightHand = { 0.25f, 0.0f, 2.5f };
    hold(body, player, 5);
    player.leftHand = { -0.25f, 1.0f, 2.5f };
    player.rightHand = { 0.25f, 1.0f, 2.5f };
    hold(body, player, 40);
    QCOMPARE(count(body.takeEvents(), Event::Hold), 1);
}

QTEST_APPLESS_MAIN(TestKinectBody)
#include "tst_kinectbody.moc"
