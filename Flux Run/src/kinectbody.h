/***************************************************************************
  kinectbody.h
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

#ifndef KINECTBODY_H
#define KINECTBODY_H

#include <QList>

#include "kinectskeleton.h"

/// Flux Run played with the whole body, from skeleton frames: running in
/// place runs (to the left when standing left of the spot the player was
/// calibrated on), jumping jumps, squatting crouches, an overarm throw
/// throws the filter, and both hands held up are "OK" on the menus and
/// pause or carry on during a run.
///
/// It needs a standing baseline first: the player standing still for a
/// moment, which the title card before each level and life waits for. No
/// sensor or widget in here, so it can be fed made-up frames.
class KinectBody
{
public:
    struct Controls
    {
        bool left = false;
        bool right = false;
        bool jump = false;
        bool down = false;
    };

    enum class Event { Fire, Hold };

    KinectBody();

    void update(const KinectSkeleton& skeleton);
    /// the player has gone: everything let go
    void lost();
    /// take a new standing baseline from the next still moment
    void recalibrate();
    bool calibrated() const { return calibrated_; }
    /// the knees and ankles are in view, as the running and jumping need
    bool legsInView() const { return legsInView_; }

    Controls controls() const { return controls_; }
    /// the events since the last call
    QList<Event> takeEvents();
    /// how far a hands-up hold is, 0..1
    qreal holdProgress() const { return hold_.progress(); }
    /// a new screen: a hold needs the hands down first
    void resetHold() { hold_.reset(); }

private:
    struct Hand
    {
        bool hasPrevious = false;
        qreal previousZ = 0.0;
        bool forward = false;   // moving towards the sensor
        qreal startZ = 0.0;     // where the forward movement started
        qreal lastThrow = -1e9;
    };

    void calibrate(const KinectSkeleton& s, qreal hipSpeed);
    void updateRun(const KinectSkeleton& s);
    void updateThrow(const KinectSkeleton& s, Hand& hand, KinectSkeleton::Joint handJoint,
                     KinectSkeleton::Joint shoulderJoint, qreal dt);

    // the standing baseline
    bool calibrated_;
    qreal stillSince_;
    int stillCount_;
    qreal sumHipY_;
    qreal sumHipX_;
    qreal sumKneeLeft_;     // knee height below the hip, left
    qreal sumKneeRight_;
    qreal baseHipY_;
    qreal baseHipX_;
    qreal baseKneeLeft_;
    qreal baseKneeRight_;

    bool hasPrevious_;
    qreal previousTime_;
    qreal previousHipY_;

    bool legsInView_;
    qreal lastComplete_ = -1e9;     // the last frame with the hips and knees
    bool kneeLeftUp_;
    bool kneeRightUp_;
    qreal lastStepLeft_;
    qreal lastStepRight_;
    bool running_;

    Controls controls_;
    Hand leftHand_;
    Hand rightHand_;
    KinectHold hold_;
    QList<Event> events_;
};

#endif // KINECTBODY_H
