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
#include <optional>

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

/// Keeps the tracker's glitches out of the games. A joint that jumps further
/// than a body can move in one frame, or the end of a limb that suddenly
/// grows or shrinks, is held where it last was for that frame; a frame whose
/// torso is badly squashed or stretched is dropped altogether. Real movement
/// passes: a joint that stays where it jumped to, or a limb that keeps its
/// new length, is taken after a moment, and the limb lengths are learnt as
/// the player plays.
class KinectSkeletonFilter
{
public:
    KinectSkeletonFilter();

    /// the frame as it may be used, or nothing when it is no skeleton at all
    std::optional<KinectSkeleton> filter(const KinectSkeleton& skeleton);
    /// a new player, or the same after a while away: learn afresh
    void reset();

    /// how many frames were dropped, and joints held, since the reset
    int droppedFrames() const { return dropped_; }
    int heldJoints() const { return held_; }

private:
    struct Joint
    {
        bool known = false;
        QVector3D at;           // where it was last taken
        qreal time = 0.0;
        qreal rejectedSince = -1.0;
    };
    struct Bone
    {
        int samples = 0;
        qreal length = 0.0;     // learnt
        qreal rejectedSince = -1.0;
    };

    std::array<Joint, KinectSkeleton::JointCount> joints_;
    std::array<Bone, KinectSkeleton::JointCount> bones_;   // by the far joint
    int dropped_;
    int held_;
};

#endif // KINECTSKELETON_H
