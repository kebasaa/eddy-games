/***************************************************************************
  kinectaim.h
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

#ifndef KINECTAIM_H
#define KINECTAIM_H

#include <QList>
#include <QPointF>

#include <optional>

#include "kinectskeleton.h"

/// The arena's Kinect controls, from skeleton frames: the hand nearer the
/// sensor aims, a quick upward flick of it shoots, both hands above the
/// head fire the BFG, and both hands held up a little longer is "OK" on
/// the menus. No sensor or widget in here, so it can be fed made-up frames.
class KinectAim
{
public:
    struct Event
    {
        enum class Kind { Shot, Bfg, Confirm };
        Kind kind;
        QPointF at;     // the aim, 0..1 across and down the plot
    };

    KinectAim();

    void update(const KinectSkeleton& skeleton);
    /// the player has gone: no aim until they are back
    void lost();

    /// where the cross is, 0..1 across and down the plot; none while no
    /// hand is tracked
    std::optional<QPointF> aim() const;
    /// the events since the last call
    QList<Event> takeEvents();
    /// how far a menu "OK" hold is, 0..1
    qreal confirmProgress() const { return confirm_.progress(); }
    /// a new screen: an "OK" needs the hands down first
    void resetConfirm() { confirm_.reset(); }

private:
    QPointF target(const KinectSkeleton& skeleton) const;
    bool otherHandRaised(const KinectSkeleton& skeleton) const;

    bool rightHand_;            // the aiming hand
    bool hasAim_;
    QPointF aim_;               // smoothed
    std::optional<QPointF> frozen_;     // shown instead of aim_ after a shot or in the BFG pose

    // the previous frame
    bool hasPrevious_;
    qreal previousTime_;
    qreal previousY_;
    qreal previousOtherY_;
    QPointF previousAim_;

    // the upward movement in progress, and where it started from
    bool rising_;
    qreal riseTime_;
    qreal riseY_;
    QPointF riseAim_;
    int fastFrames_;
    bool armed_;
    int stillFrames_;
    qreal lastShot_;

    KinectHold bfg_;
    KinectHold confirm_;
    QList<Event> events_;
};

#endif // KINECTAIM_H
