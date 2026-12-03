/***************************************************************************
  kinectbody.cpp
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

#include "kinectbody.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

using J = KinectSkeleton;

//> The numbers to tune on a real sensor. Distances in metres, speeds in
//> metres per second, times in seconds.

// the baseline: the hip this still, for this long
const qreal STILL_SPEED = 0.15;
const qreal CALIBRATE_S = 1.0;
const int CALIBRATE_MIN_FRAMES = 10;
// and afterwards, while standing quietly near it, it follows the player
const qreal DRIFT_SPEED = 0.10;
const qreal DRIFT_NEAR_M = 0.05;
const qreal DRIFT_SIDE_M = 0.10;
const qreal DRIFT_ALPHA = 0.02;

// running in place: a knee up this far towards the hip is a step, down
// again below the lower mark; two alternating steps start the run, and a
// pause without one stops it
const qreal STEP_M = 0.08;
const qreal STEP_DOWN_M = 0.04;
const qreal RUN_START_S = 0.8;
const qreal RUN_STOP_S = 0.6;
// standing this far to the left of the calibrated spot runs left
const qreal SIDE_M = 0.25;

// a jump: the hip up and fast, then held while it is still up; the bob
// of running in place stays below both
const qreal JUMP_RISE_M = 0.07;
const qreal JUMP_SPEED = 0.8;
const qreal JUMP_HOLD_M = 0.03;

// a squat, with hysteresis; knees do not count as steps this low
const qreal SQUAT_M = 0.20;
const qreal SQUAT_RELEASE_M = 0.10;
const qreal SQUAT_GUARD_M = 0.10;

// an overarm throw: a hand above its shoulder going towards the sensor
const qreal THROW_START_SPEED = 0.5;
const qreal THROW_SPEED = 1.5;
const qreal THROW_M = 0.20;
const qreal THROW_GAP_S = 0.4;

const qreal HOLD_S = 1.0;

// without the hips or knees this long, the player has gone; shorter gaps
// are the tracker's, and the frame is passed over
const qreal GONE_S = 0.5;

} // namespace

KinectBody::KinectBody() :
    calibrated_(false),
    stillSince_(0.0),
    stillCount_(0),
    sumHipY_(0.0),
    sumHipX_(0.0),
    sumKneeLeft_(0.0),
    sumKneeRight_(0.0),
    baseHipY_(0.0),
    baseHipX_(0.0),
    baseKneeLeft_(0.0),
    baseKneeRight_(0.0),
    hasPrevious_(false),
    previousTime_(0.0),
    previousHipY_(0.0),
    legsInView_(false),
    kneeLeftUp_(false),
    kneeRightUp_(false),
    lastStepLeft_(-1e9),
    lastStepRight_(-1e9),
    running_(false),
    hold_(HOLD_S)
{
}

QList<KinectBody::Event> KinectBody::takeEvents()
{
    return std::exchange(events_, {});
}

void KinectBody::lost()
{
    controls_ = Controls();
    running_ = false;
    kneeLeftUp_ = false;
    kneeRightUp_ = false;
    hasPrevious_ = false;
    leftHand_ = Hand();
    rightHand_ = Hand();
    legsInView_ = false;
    // back in view, the player may well stand somewhere else
    recalibrate();
}

void KinectBody::recalibrate()
{
    calibrated_ = false;
    stillCount_ = 0;
    controls_ = Controls();
    running_ = false;
}

void KinectBody::update(const KinectSkeleton &s)
{
    if (hold_.update(s))
        events_.append(Event::Hold);

    if (!s.has(J::HipCentre) || !s.has(J::KneeLeft) || !s.has(J::KneeRight))
    {
        if (s.time - lastComplete_ > GONE_S)
            lost();
        return;
    }
    lastComplete_ = s.time;
    legsInView_ = s.has(J::AnkleLeft) && s.has(J::AnkleRight);

    const qreal now = s.time;
    const qreal hipY = s.at(J::HipCentre).y();
    const bool timed = hasPrevious_ && now > previousTime_;
    const qreal dt = timed ? now - previousTime_ : 0.0;
    const qreal vy = timed ? (hipY - previousHipY_) / dt : 0.0;

    if (!calibrated_)
    {
        if (timed)
            calibrate(s, std::abs(vy));
        controls_ = Controls();
    }
    else
    {
        const qreal rise = hipY - baseHipY_;

        if (!controls_.jump && rise > JUMP_RISE_M && vy > JUMP_SPEED)
            controls_.jump = true;
        else if (controls_.jump && rise < JUMP_HOLD_M)
            controls_.jump = false;

        if (!controls_.down && rise < -SQUAT_M)
            controls_.down = true;
        else if (controls_.down && rise > -SQUAT_RELEASE_M)
            controls_.down = false;

        updateRun(s);
        updateThrow(s, leftHand_, J::HandLeft, J::ShoulderLeft, dt);
        updateThrow(s, rightHand_, J::HandRight, J::ShoulderRight, dt);

        // standing quietly near the baseline: let it follow the player
        const qreal hipX = s.at(J::HipCentre).x();
        if (!running_ && !controls_.jump && !controls_.down && timed && std::abs(vy) < DRIFT_SPEED
            && std::abs(rise) < DRIFT_NEAR_M && std::abs(hipX - baseHipX_) < DRIFT_SIDE_M)
        {
            baseHipY_ += (hipY - baseHipY_) * DRIFT_ALPHA;
            baseHipX_ += (hipX - baseHipX_) * DRIFT_ALPHA;
            baseKneeLeft_ += (hipY - s.at(J::KneeLeft).y() - baseKneeLeft_) * DRIFT_ALPHA;
            baseKneeRight_ += (hipY - s.at(J::KneeRight).y() - baseKneeRight_) * DRIFT_ALPHA;
        }
    }

    hasPrevious_ = true;
    previousTime_ = now;
    previousHipY_ = hipY;
}

void KinectBody::calibrate(const KinectSkeleton &s, qreal hipSpeed)
{
    if (hipSpeed > STILL_SPEED)
    {
        stillCount_ = 0;
        return;
    }
    const qreal hipY = s.at(J::HipCentre).y();
    if (stillCount_ == 0)
    {
        stillSince_ = s.time;
        sumHipY_ = sumHipX_ = sumKneeLeft_ = sumKneeRight_ = 0.0;
    }
    ++stillCount_;
    sumHipY_ += hipY;
    sumHipX_ += s.at(J::HipCentre).x();
    sumKneeLeft_ += hipY - s.at(J::KneeLeft).y();
    sumKneeRight_ += hipY - s.at(J::KneeRight).y();

    if (s.time - stillSince_ >= CALIBRATE_S && stillCount_ >= CALIBRATE_MIN_FRAMES)
    {
        baseHipY_ = sumHipY_ / stillCount_;
        baseHipX_ = sumHipX_ / stillCount_;
        baseKneeLeft_ = sumKneeLeft_ / stillCount_;
        baseKneeRight_ = sumKneeRight_ / stillCount_;
        calibrated_ = true;
        kneeLeftUp_ = kneeRightUp_ = false;
        lastStepLeft_ = lastStepRight_ = -1e9;
    }
}

void KinectBody::updateRun(const KinectSkeleton &s)
{
    const qreal now = s.time;
    const qreal hipY = s.at(J::HipCentre).y();
    // how far each knee has come up towards the hip
    const qreal liftLeft = baseKneeLeft_ - (hipY - s.at(J::KneeLeft).y());
    const qreal liftRight = baseKneeRight_ - (hipY - s.at(J::KneeRight).y());
    // in a squat both knees come up towards the hip; that is not running
    const bool squatting = controls_.down || hipY - baseHipY_ < -SQUAT_GUARD_M;

    if (!kneeLeftUp_ && liftLeft > STEP_M && liftRight < STEP_DOWN_M && !squatting)
    {
        kneeLeftUp_ = true;
        lastStepLeft_ = now;
    }
    else if (kneeLeftUp_ && liftLeft < STEP_DOWN_M)
    {
        kneeLeftUp_ = false;
    }
    if (!kneeRightUp_ && liftRight > STEP_M && liftLeft < STEP_DOWN_M && !squatting)
    {
        kneeRightUp_ = true;
        lastStepRight_ = now;
    }
    else if (kneeRightUp_ && liftRight < STEP_DOWN_M)
    {
        kneeRightUp_ = false;
    }

    const qreal lastStep = std::max(lastStepLeft_, lastStepRight_);
    if (!running_ && std::abs(lastStepLeft_ - lastStepRight_) <= RUN_START_S
        && now - lastStep <= RUN_START_S)
        running_ = true;
    else if (running_ && now - lastStep > RUN_STOP_S)
        running_ = false;

    // x grows to the player's right, so the left of the spot is below it
    const bool leftOfSpot = s.at(J::HipCentre).x() - baseHipX_ < -SIDE_M;
    controls_.left = running_ && leftOfSpot;
    controls_.right = running_ && !leftOfSpot;
}

void KinectBody::updateThrow(const KinectSkeleton &s, Hand &hand, KinectSkeleton::Joint handJoint,
                             KinectSkeleton::Joint shoulderJoint, qreal dt)
{
    if (!s.has(handJoint) || !s.has(shoulderJoint))
    {
        hand.hasPrevious = false;
        hand.forward = false;
        return;
    }

    const qreal z = s.at(handJoint).z();
    if (hand.hasPrevious && dt > 0.0)
    {
        // z falls as the hand goes towards the sensor
        const qreal vz = (z - hand.previousZ) / dt;
        if (vz < -THROW_START_SPEED)
        {
            if (!hand.forward)
            {
                hand.forward = true;
                hand.startZ = hand.previousZ;
            }
        }
        else
        {
            hand.forward = false;
        }

        const bool overarm = s.at(handJoint).y() > s.at(shoulderJoint).y();
        if (hand.forward && overarm && vz < -THROW_SPEED && hand.startZ - z >= THROW_M
            && s.time - hand.lastThrow >= THROW_GAP_S)
        {
            events_.append(Event::Fire);
            hand.lastThrow = s.time;
            hand.forward = false;
        }
    }
    hand.previousZ = z;
    hand.hasPrevious = true;
}
