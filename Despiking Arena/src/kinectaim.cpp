/***************************************************************************
  kinectaim.cpp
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

#include "kinectaim.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace {

//> The numbers to tune on a real sensor. Distances in metres, speeds in
//> metres per second, times in seconds.

// the hand nearer the sensor aims, once it leads by this much
const qreal SWITCH_M = 0.05;

// the box the aiming hand moves in, around its own shoulder: from a little
// across the body to well outside it, and from above the shoulder to the
// lower chest
const qreal ACROSS_M = 0.15;
const qreal OUTWARD_M = 0.45;
const qreal ABOVE_M = 0.25;
const qreal BELOW_M = 0.35;

// the share of the way to the hand the cross moves each frame
const qreal SMOOTH_ALPHA = 0.5;

// a flick: fast and far enough upwards, soon enough after the hand set off
const qreal REST_SPEED = 0.3;
const qreal FLICK_SPEED = 1.2;
const int FLICK_FRAMES = 2;
const qreal FLICK_RISE_M = 0.08;
const qreal FLICK_WINDOW_S = 0.2;

// after a shot: the hand settles for this many frames, and shots are at
// least this far apart
const int SETTLE_FRAMES = 2;
const qreal MIN_GAP_S = 0.25;

// the other hand going up this fast is the BFG pose on its way, not a flick
const qreal OTHER_RISING_SPEED = 0.6;

const qreal BFG_HOLD_S = 0.25;
const qreal CONFIRM_HOLD_S = 1.0;

bool aimJointsTracked(const KinectSkeleton& s)
{
    using J = KinectSkeleton;
    for (auto joint : { J::ShoulderCentre, J::ShoulderLeft, J::ShoulderRight, J::HandLeft,
                        J::HandRight })
    {
        if (!s.has(joint))
            return false;
    }
    return true;
}

} // namespace

KinectAim::KinectAim() :
    rightHand_(true),
    hasAim_(false),
    hasPrevious_(false),
    previousTime_(0.0),
    previousY_(0.0),
    previousOtherY_(0.0),
    rising_(false),
    riseTime_(0.0),
    riseY_(0.0),
    fastFrames_(0),
    armed_(false),
    stillFrames_(0),
    lastShot_(-std::numeric_limits<qreal>::infinity()),
    bfg_(BFG_HOLD_S),
    confirm_(CONFIRM_HOLD_S)
{
}

void KinectAim::lost()
{
    hasAim_ = false;
    frozen_.reset();
    hasPrevious_ = false;
    rising_ = false;
    fastFrames_ = 0;
    stillFrames_ = 0;
    armed_ = false;
}

std::optional<QPointF> KinectAim::aim() const
{
    if (!hasAim_)
        return std::nullopt;
    return frozen_ ? *frozen_ : aim_;
}

QList<KinectAim::Event> KinectAim::takeEvents()
{
    return std::exchange(events_, {});
}

QPointF KinectAim::target(const KinectSkeleton &s) const
{
    using J = KinectSkeleton;
    const QVector3D shoulder = s.at(rightHand_ ? J::ShoulderRight : J::ShoulderLeft);
    const QVector3D hand = s.at(rightHand_ ? J::HandRight : J::HandLeft);

    // outward is away from the body's middle, whichever way the axes run
    const bool outwardIsPositive = shoulder.x() >= s.at(J::ShoulderCentre).x();
    const qreal left = shoulder.x() - (outwardIsPositive ? ACROSS_M : OUTWARD_M);
    const qreal x = (hand.x() - left) / (ACROSS_M + OUTWARD_M);
    const qreal y = (shoulder.y() + ABOVE_M - hand.y()) / (ABOVE_M + BELOW_M);
    return QPointF(std::clamp(x, 0.0, 1.0), std::clamp(y, 0.0, 1.0));
}

bool KinectAim::otherHandRaised(const KinectSkeleton &s) const
{
    using J = KinectSkeleton;
    const J::Joint hand = rightHand_ ? J::HandLeft : J::HandRight;
    const J::Joint shoulder = rightHand_ ? J::ShoulderLeft : J::ShoulderRight;
    return s.at(hand).y() > s.at(shoulder).y();
}

void KinectAim::update(const KinectSkeleton &s)
{
    using J = KinectSkeleton;

    // the holds only need the hands and the head
    if (confirm_.update(s))
        events_.append({ Event::Kind::Confirm, aim().value_or(QPointF(0.5, 0.5)) });
    const bool bfg = bfg_.update(s);

    if (!aimJointsTracked(s))
    {
        lost();
        return;
    }

    // the hand nearer the sensor aims, with some hysteresis
    const qreal leftZ = s.at(J::HandLeft).z();
    const qreal rightZ = s.at(J::HandRight).z();
    const bool wasRight = rightHand_;
    if (rightHand_ && leftZ < rightZ - SWITCH_M)
        rightHand_ = false;
    else if (!rightHand_ && rightZ < leftZ - SWITCH_M)
        rightHand_ = true;
    if (rightHand_ != wasRight)
    {
        // a different hand: no movement carries over
        hasPrevious_ = false;
        rising_ = false;
        fastFrames_ = 0;
    }

    const QPointF raw = target(s);
    aim_ = hasAim_ ? aim_ + (raw - aim_) * SMOOTH_ALPHA : raw;
    hasAim_ = true;

    const qreal handY = s.at(rightHand_ ? J::HandRight : J::HandLeft).y();
    const qreal otherY = s.at(rightHand_ ? J::HandLeft : J::HandRight).y();
    const qreal now = s.time;
    const bool timed = hasPrevious_ && now > previousTime_;

    //> The other hand going up, or up already, is the BFG pose: no flicks
    //> then, and the cross stays where it was before the hands went up,
    //> which is also where the BFG lands.
    const bool raised = otherHandRaised(s)
                        || (timed && (otherY - previousOtherY_) / (now - previousTime_)
                                         > OTHER_RISING_SPEED);
    if (raised && !frozen_)
        frozen_ = hasPrevious_ ? previousAim_ : aim_;

    if (timed)
    {
        const qreal vy = (handY - previousY_) / (now - previousTime_);

        if (vy > REST_SPEED)
        {
            if (!rising_)
            {
                rising_ = true;
                riseTime_ = previousTime_;
                riseY_ = previousY_;
                riseAim_ = previousAim_;
            }
        }
        else
        {
            rising_ = false;
        }
        if (vy > FLICK_SPEED && fastFrames_ == 0 && now - riseTime_ > FLICK_WINDOW_S)
        {
            // a flick at the end of a slow climb starts its own rise
            riseTime_ = previousTime_;
            riseY_ = previousY_;
            riseAim_ = previousAim_;
        }
        fastFrames_ = vy > FLICK_SPEED ? fastFrames_ + 1 : 0;
        stillFrames_ = std::abs(vy) < REST_SPEED ? stillFrames_ + 1 : 0;

        if (!armed_ && stillFrames_ >= SETTLE_FRAMES && now - lastShot_ >= MIN_GAP_S)
            armed_ = true;

        if (armed_ && !raised && rising_ && fastFrames_ >= FLICK_FRAMES
            && handY - riseY_ >= FLICK_RISE_M && now - riseTime_ <= FLICK_WINDOW_S)
        {
            // where the cross was before the hand set off upwards
            events_.append({ Event::Kind::Shot, riseAim_ });
            armed_ = false;
            stillFrames_ = 0;
            lastShot_ = now;
            frozen_ = riseAim_;
        }
    }

    if (bfg)
        events_.append({ Event::Kind::Bfg, *aim() });

    // the BFG pose over, and the hand settled: the cross follows again
    if (!raised && armed_)
        frozen_.reset();

    hasPrevious_ = true;
    previousTime_ = now;
    previousY_ = handY;
    previousOtherY_ = otherY;
    previousAim_ = frozen_ ? *frozen_ : aim_;
}
