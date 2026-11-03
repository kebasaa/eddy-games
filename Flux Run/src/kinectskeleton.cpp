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

namespace {

// a hand counts as up this far above the top of the head joint
const qreal ABOVE_HEAD_M = 0.05;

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
