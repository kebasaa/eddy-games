/***************************************************************************
  kinectskeleton.cpp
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

#include "kinectskeleton.h"

#include <algorithm>
#include <cmath>

namespace {

// a hand counts as up this far above the top of the head joint
const qreal ABOVE_HEAD_M = 0.05;

// the glitch filter: no joint moves faster than this, give or take a little
const qreal MAX_SPEED = 12.0;           // m/s
const qreal SPEED_SLACK = 0.05;         // m
// a joint that stays where it jumped to, or a limb that keeps its new
// length, is taken after this long
const qreal RESYNC_S = 0.25;
const qreal BONE_RESYNC_S = 0.5;
// a limb this much longer or shorter than learnt loses its far joint
const qreal BONE_TOLERANCE = 0.45;
const qreal BONE_SLACK = 0.08;          // m
// and a torso this much squashed or stretched loses the whole frame
const qreal TORSO_TOLERANCE = 0.4;
// the frames a bone is learnt from before it is checked, and how quickly
// it follows a player whose fit settles
const int LEARN_FRAMES = 15;
const qreal LEARN_RATE = 0.02;

// each joint's parent, by joint: the bones of the SDK's skeleton
const std::array<int, KinectSkeleton::JointCount> PARENT {
    -1, KinectSkeleton::HipCentre, KinectSkeleton::Spine, KinectSkeleton::ShoulderCentre,
    KinectSkeleton::ShoulderCentre, KinectSkeleton::ShoulderLeft, KinectSkeleton::ElbowLeft, KinectSkeleton::WristLeft,
    KinectSkeleton::ShoulderCentre, KinectSkeleton::ShoulderRight, KinectSkeleton::ElbowRight, KinectSkeleton::WristRight,
    KinectSkeleton::HipCentre, KinectSkeleton::HipLeft, KinectSkeleton::KneeLeft, KinectSkeleton::AnkleLeft,
    KinectSkeleton::HipCentre, KinectSkeleton::HipRight, KinectSkeleton::KneeRight, KinectSkeleton::AnkleRight
};

} // namespace

KinectHold::KinectHold(qreal seconds) :
    seconds_(seconds),
    since_(-1.0),
    progress_(0.0),
    armed_(false)
{
}

bool KinectHold::handsUp(const KinectSkeleton &skeleton)
{
    using J = KinectSkeleton;
    if (!skeleton.has(J::Head) || !skeleton.has(J::HandLeft) || !skeleton.has(J::HandRight))
        return false;
    const qreal head = skeleton.at(J::Head).y();
    return skeleton.at(J::HandLeft).y() > head + ABOVE_HEAD_M
        && skeleton.at(J::HandRight).y() > head + ABOVE_HEAD_M;
}

bool KinectHold::update(const KinectSkeleton &skeleton)
{
    if (!handsUp(skeleton))
    {
        armed_ = true;
        since_ = -1.0;
        progress_ = 0.0;
        return false;
    }
    if (!armed_)
        return false;

    if (since_ < 0.0)
        since_ = skeleton.time;
    progress_ = seconds_ > 0.0 ? std::clamp((skeleton.time - since_) / seconds_, 0.0, 1.0) : 1.0;
    if (progress_ < 1.0)
        return false;

    armed_ = false;
    since_ = -1.0;
    progress_ = 0.0;
    return true;
}

void KinectHold::reset()
{
    armed_ = false;
    since_ = -1.0;
    progress_ = 0.0;
}

KinectSkeletonFilter::KinectSkeletonFilter() :
    dropped_(0),
    held_(0)
{
}

void KinectSkeletonFilter::reset()
{
    joints_ = {};
    bones_ = {};
    dropped_ = 0;
    held_ = 0;
}

std::optional<KinectSkeleton> KinectSkeletonFilter::filter(const KinectSkeleton &skeleton)
{
    using S = KinectSkeleton;
    KinectSkeleton out = skeleton;

    // the torso: hips to shoulders, against what was learnt
    const Bone& spine = bones_[S::Spine];
    const Bone& upper = bones_[S::ShoulderCentre];
    if (spine.samples >= LEARN_FRAMES && upper.samples >= LEARN_FRAMES && skeleton.has(S::HipCentre)
        && skeleton.has(S::Spine) && skeleton.has(S::ShoulderCentre))
    {
        const qreal torso = (skeleton.at(S::Spine) - skeleton.at(S::HipCentre)).length()
                            + (skeleton.at(S::ShoulderCentre) - skeleton.at(S::Spine)).length();
        const qreal learnt = spine.length + upper.length;
        if (std::abs(torso - learnt) > TORSO_TOLERANCE * learnt)
        {
            ++dropped_;
            return std::nullopt;
        }
    }

    // a held joint stays where it was last taken
    auto hold = [&](int j)
    {
        if (!joints_[j].known)
            return false;
        out.joints[j] = joints_[j].at;
        ++held_;
        return true;
    };

    // each limb, from the trunk outwards: one much longer or shorter than
    // learnt holds its far joint, until it has kept that length a while
    for (int j = 1; j < S::JointCount; ++j)
    {
        const int parent = PARENT[j];
        if (!out.tracked[j] || !out.tracked[parent])
            continue;
        const qreal length = (out.joints[j] - out.joints[parent]).length();
        Bone& bone = bones_[j];
        if (bone.samples >= LEARN_FRAMES
            && std::abs(length - bone.length) > BONE_TOLERANCE * bone.length + BONE_SLACK)
        {
            if (bone.rejectedSince < 0.0)
                bone.rejectedSince = skeleton.time;
            if (skeleton.time - bone.rejectedSince < BONE_RESYNC_S && hold(j))
                continue;
            bone.length = length;   // it has kept that length: take it
        }
        bone.rejectedSince = -1.0;
        if (bone.samples < LEARN_FRAMES)
        {
            // the mean of the first frames, then a slow follow
            bone.length += (length - bone.length) / (bone.samples + 1);
            ++bone.samples;
        }
        else
        {
            bone.length += LEARN_RATE * (length - bone.length);
        }
    }

    // each joint: no faster than a body moves, unless it stays there
    for (int j = 0; j < S::JointCount; ++j)
    {
        Joint& joint = joints_[j];
        if (!out.tracked[j])
            continue;
        if (joint.known)
        {
            const qreal dt = std::max(skeleton.time - joint.time, 1.0 / 30.0);
            const qreal step = (out.joints[j] - joint.at).length();
            if (step > MAX_SPEED * dt + SPEED_SLACK)
            {
                if (joint.rejectedSince < 0.0)
                    joint.rejectedSince = skeleton.time;
                if (skeleton.time - joint.rejectedSince < RESYNC_S && hold(j))
                    continue;
            }
        }
        joint.known = true;
        joint.at = out.joints[j];
        joint.time = skeleton.time;
        joint.rejectedSince = -1.0;
    }
    return out;
}
