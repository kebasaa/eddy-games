/***************************************************************************
  kinectskeleton.h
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

#ifndef KINECTSKELETON_H
#define KINECTSKELETON_H

#include <QVector3D>
#include <QtGlobal>

#include <array>

/// One frame of one tracked player, in the Kinect's skeleton space: metres,
/// the sensor at the origin, y up, z away from the sensor, and x towards
/// the player's right (the sensor's left), so a mirror image on screen.
struct KinectSkeleton
{
    // the order of the Kinect for Windows SDK 1.x (NUI_SKELETON_POSITION_INDEX)
    enum Joint
    {
        HipCentre, Spine, ShoulderCentre, Head,
        ShoulderLeft, ElbowLeft, WristLeft, HandLeft,
        ShoulderRight, ElbowRight, WristRight, HandRight,
        HipLeft, KneeLeft, AnkleLeft, FootLeft,
        HipRight, KneeRight, AnkleRight, FootRight,
        JointCount
    };

    qreal time = 0.0;                               // seconds, any origin
    std::array<QVector3D, JointCount> joints {};
    std::array<bool, JointCount> tracked {};        // tracked or inferred

    QVector3D at(Joint joint) const { return joints[joint]; }
    bool has(Joint joint) const { return tracked[joint]; }
};

/// Both hands held above the head for a while: the hands-free "OK" both
/// games use, and the BFG's trigger. It fires once per hold and needs the
/// hands down again before it can fire a second time, so a pose held from
/// one screen into the next does not press anything there.
class KinectHold
{
public:
    explicit KinectHold(qreal seconds);

    /// true on the frame the hold completes
    bool update(const KinectSkeleton& skeleton);
    /// how far the current hold is, 0..1
    qreal progress() const { return progress_; }
    /// forget any hold in progress and wait for hands down first
    void reset();

    static bool handsUp(const KinectSkeleton& skeleton);

private:
    qreal seconds_;
    qreal since_;
    qreal progress_;
    bool armed_;
};

#endif // KINECTSKELETON_H
