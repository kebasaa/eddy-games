/***************************************************************************
  fluxrunner.cpp
  -------------------
  Copyright © 2026,      ETH Zurich, Jonathan Muller

  This file is part of EddyFlow®.

  EddyFlow (TM) is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version. You should have received a copy
  of the GNU General Public License along with EddyFlow (R). If not,
  see <http://www.gnu.org/licenses/>.

  EddyFlow® contains additional Open Source Components. The licenses
  and/or notices these Components can be found in the file LIBRARIES.txt.

  EddyFlow® is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.
****************************************************************************/

#include "fluxrunner.h"

#include "eastereggwidgets.h"
#include "gameaudio.h"
#include "gamedata.h"
#include "settingsdialog.h"
#include "howtobox.h"
#include "scorebox.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFocusEvent>
#include <QJsonObject>
#include <QLineEdit>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTimer>
#include <QTransform>
#include <QtMath>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <utility>
#include <vector>

using namespace EggUi;

namespace {

////////////////////////////////////////////////////////////////////////////////
// numbers

// world and screen; y points down, the floor is the bottom of the playfield
const int PLAY_HEIGHT = 388;
const int HUD_HEIGHT = 32;
const int VIEW_HEIGHT = PLAY_HEIGHT + HUD_HEIGHT;   // the logical height the widget is scaled to
const qreal FLOOR = 388.0;
const qreal BAR_W = 24.0;           // one half-hour of the level
const qreal SAMPLE_W = 4.0;         // one point of the raw trace, and of the ground
const int SAMPLES_PER_SLOT = 6;
const int TICK_MS = 16;
const qreal STEP_S = 1.0 / 120.0;   // fixed physics step: jumps come out the same at any frame rate
const qreal INF = std::numeric_limits<qreal>::infinity();
const qreal EPS = 0.001;
const qreal PI = 3.14159265358979323846;

// level layout, in columns: a flat lead-in, the level's half-hours, the tower
const int LEAD = 12;
const int TAIL = 24;
const int TOWER_OFFSET = 4;
const int HUT_OFFSET = 12;

// feel
constexpr qreal MAX_RUN = 240.0;
const qreal GROUND_ACCEL = 1400.0;
const qreal GROUND_FRICTION = 1800.0;
const qreal TURN_DECEL = 2600.0;
const qreal AIR_ACCEL = 900.0;
const qreal AIR_DRAG = 300.0;
constexpr qreal JUMP_V = 760.0;
constexpr qreal G_RISE = 1900.0;    // while rising with jump held
constexpr qreal G_FALL = 2600.0;
const qreal JUMP_CUT_V = 380.0;     // releasing early cuts the jump
const qreal FALL_MAX = 900.0;
const qreal COYOTE_S = 0.10;
const qreal JUMP_BUFFER_S = 0.12;
const qreal STOMP_V = 480.0;
const qreal STOMP_HELD_V = 700.0;
const qreal STEP_UP = 10.0;
const qreal AIR_STEP_UP = 3.0;
const qreal SNAP_DOWN = 10.0;
const qreal PLAYER_HALF_W = 11.0;

// the rover: twice the runner's figure, wheels to mast tip; it turns up in
// about one level in three and drives at a quarter of a run
const qreal ROVER_HEIGHT = 128.0;
const qreal ROVER_SPEED = 60.0;
const qreal ROVER_CHANCE = 1.0 / 3.0;
// where its deck is, from the picture: the top of the chassis bar, as a
// share of the visible height above the wheels, and of the visible width
const qreal ROVER_DECK_SHARE = 0.41;
const qreal ROVER_DECK_HALF_SHARE = 0.44;
const qreal ROVER_KEY_LIFT = 24.0;          // the key rides this far above the deck
const qreal ROVER_KEY_REACH = 22.0;         // and is taken passing this close over the deck
// its three wheels, from the middle of the picture as shares of its width
const qreal ROVER_WHEELS[3] { -0.394, -0.06, 0.385 };
// it tilts with the ground, but no further than this
const qreal ROVER_MAX_SLOPE = 0.47;     // 25 degrees
// driven: a little faster than running; a step up taller than a wheel is a
// wall that stops it
const qreal DRIVE_SPEED = 1.1 * 240.0;
const qreal DRIVE_ACCEL = 600.0;
const qreal WHEEL_CLIMB = 16.0;
// left after a drive, it goes its own way, very slowly
const qreal ROVER_AWAY_SPEED = 18.0;
// where the driver stands, from the middle, as a share of its width
const qreal ROVER_SEAT = 0.12;
const qreal PLAYER_HEIGHT = 56.0;
const qreal CROUCH_HEIGHT = 36.0;
const qreal DEATH_DEPTH = 70.0;

// what the generator keeps to whatever the level: a run-up before every
// jump, and ground no steeper than can be walked (the caps are with the
// levels, further down)
const int RUN_UP = 3;
const qreal SLOPE = 8.0;

// the raw trace: turbulence on top of the half-hourly level, never more
// of a step between two points than can be walked
// (small: the figure stands on the highest point under its feet, and the
// drawn trace adds a finer wiggle of its own)
const qreal TURBULENCE_DAY = 2.0;
const qreal TURBULENCE_NIGHT = 0.8;
const qreal TURBULENCE_BURST = 2.4;  // intermittent turbulence on a stable night
const qreal TURBULENCE_MAX = 5.0;
const qreal SAMPLE_STEP = 5.0;
// the y-axis: CO2 mole fraction at a height above the floor
const qreal CO2_AT_FLOOR = 360.0;
const qreal CO2_PER_PX = 0.4;

// the boundary layer
const qreal THERMAL_LIFT = 600.0;
const qreal THERMAL_MAX_RISE = 420.0;
const int THERMAL_WIDTH = 3;
const qreal RAIN_GRIP = 0.35;
const qreal ICE_GRIP = 0.2;         // still stops within the room kept around a pit
const qreal TUBE_HEIGHT = 40.0;

// things
const qreal BUBBLE_G = 1400.0;
const qreal SHOT_SPEED = 400.0;
const qreal SHOT_G = 2200.0;
const qreal HAT_SPEED = 80.0;
const qreal COW_SPEED = 25.0;
const qreal FALL_WARNING_S = 0.8;       // the shadow before a cone or a rock lets go
const qreal FALL_WAKE = 14.0 * BAR_W;   // lets go so as to land as a runner arrives
const qreal COFFEE_SPEED = 100.0;
const qreal COFFEE_S = 8.0;
const qreal HURT_INVULNERABLE_S = 1.5;
const qreal BLOCK = 24.0;
const qreal BLOCK_HEIGHT = 104.0;   // a block's bottom above the ground
const int START_LIVES = 3;
const qreal CARD_S = 1.6;
const qreal NEW_LEVEL_CARD_S = 2.4;
const qreal OVER_S = 1.2;
const qreal POP_S = 0.9;
const qreal BANNER_S = 2.4;
const int COIN_POINTS = 10;
const int KILL_POINTS = 100;
const int POWER_POINTS = 1000;

const QColor UPTAKE(118, 189, 29);
const QColor RELEASE(200, 110, 50);
const QColor SPIKE_RED(210, 60, 50);
const QColor AMBER(232, 163, 23);
const QColor DANGER(230, 50, 40);
const QColor COIN_GREEN(150, 220, 90);
const QColor ICE(170, 210, 255);
const QColor HAT_YELLOW(245, 200, 40);
const QColor FILTER_ORANGE(250, 140, 40);
const QColor COFFEE_BROWN(150, 95, 55);
const QColor HUD_BG(45, 40, 35);
const QColor NIGHT_SKY(12, 16, 42);
const QColor DAY_SKY(120, 180, 240);
const QColor DAWN_SKY(240, 150, 90);

qreal uniform(qreal lo, qreal hi)
{
    return lo + (hi - lo) * QRandomGenerator::global()->generateDouble();
}

// inclusive at both ends
int between(int lo, int hi)
{
    return lo + QRandomGenerator::global()->bounded(hi - lo + 1);
}

bool chance(qreal probability)
{
    return uniform(0.0, 1.0) < probability;
}

QColor mix(const QColor& a, const QColor& b, qreal t)
{
    t = std::clamp(t, 0.0, 1.0);
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                            a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t,
                            a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

// a fixed number in [0, 1) for each k: what is drawn from it is drawn the
// same way every frame, with nothing stored
qreal hash01(qreal k)
{
    const qreal v = std::sin(k * 12.9898 + 78.233) * 43758.5453;
    return v - std::floor(v);
}

// a hat's crown is drawn this wide at the brim, and on a runner it is fitted
// to the head there; drawn this much lower than wide, it sits as a hat
// does rather than towering over the head
constexpr qreal HAT_CROWN_WIDTH = 22.0;
constexpr qreal HAT_HEIGHT = 0.85;

// the forest the run goes through, and Globi in it: nearer than the rest of
// the backdrop, so it moves more than half as fast as the runner
constexpr qreal FOREST_PARALLAX = 0.6;
constexpr qreal GLOBI_HEIGHT = 54.0;

////////////////////////////////////////////////////////////////////////////////
// the levels

// Caps on every knob of a level. The jump peaks at 152 px and carries 178 px
// at a full run (less when it lands higher or runs into a headwind); no
// hazard ever asks for more than three quarters of that, at any level.
constexpr int CAP_PIT = 5;                      // 120 px: 75 % of the reach landing 56 px higher
constexpr int CAP_ZONE_PIT = 4;                 // 96 px: 74 % of it in a 48 px/s headwind
constexpr qreal CAP_LANDING_RISE = 56.0;
constexpr qreal CAP_RISE = 112.0;               // 74 % of the apex
constexpr qreal CAP_GUST = 48.0;                // a fifth of the run speed
constexpr qreal EDDY_SPEED_FACTOR = 2.2;        // how fast an eddy may throw the runner sideways
constexpr qreal CAP_KICK = 840.0;               // the hardest shove; upwards it never beats a jump
constexpr qreal CAP_MOVING_AMPLITUDE = 48.0;
constexpr qreal CAP_MOVING_PERIOD = 2.4;        // the shortest
constexpr int CAP_PAD = 4;                      // a run-up and somewhere to land
constexpr qreal CAP_REVIEWER_SPEED = 70.0;      // never as fast as a running player
constexpr qreal CAP_PUFF_SPEED = 170.0;         // still 0.75 s to react on the narrowest view
constexpr qreal CAP_BUBBLE_PAUSE = 1.6;         // the shortest: twice the time in the air
constexpr qreal CAP_DEADLINE_PER_SLOT = 0.625;  // the shortest: over six times a flat-out run
constexpr int CAP_SLOTS = 432;                  // nine days
constexpr qreal CAP_TRACTOR_SPEED = 120.0;      // half a run: time to see it coming
constexpr qreal CAP_SWARM_SPEED = 110.0;        // a swarm can always be outrun
constexpr qreal REACH_SHARE = 0.75;
static_assert(CAP_RISE <= REACH_SHARE * JUMP_V * JUMP_V / (2.0 * G_RISE),
              "a wall the jump cannot clear with room to spare");
static_assert(CAP_GUST <= 0.2 * MAX_RUN, "a headwind stronger than the caps allow for");
static_assert(CAP_KICK <= 1.5 * JUMP_V, "an eddy that throws the runner further than a jump and a half");
static_assert(CAP_SWARM_SPEED < 0.5 * MAX_RUN, "a swarm the player cannot outrun");
static_assert(CAP_TRACTOR_SPEED <= 0.5 * MAX_RUN, "a tractor too fast to react to");

// how far a full-speed jump carries, landing rise px higher, into a headwind
qreal reach(qreal rise, qreal headwind)
{
    const qreal apex = JUMP_V * JUMP_V / (2.0 * G_RISE);
    const qreal fall = std::sqrt(std::max(2.0 * (apex - rise) / G_FALL, 0.0));
    return (MAX_RUN - headwind) * (JUMP_V / G_RISE + fall);
}

int wrapDoy(int doy)
{
    return ((doy - 1) % 365 + 365) % 365 + 1;
}

// the Swiss FluxNet sites, as on swissfluxnet.ethz.ch
enum SiteKind { Laegeren, Davos, Hoenggerberg, AlpWeissenstein, Chamau, Fruebuel, Oensingen, Forel, SiteCount };
enum Season { Spring, Summer, Autumn, Winter, SeasonCount };
const std::array<const char*, SeasonCount> SEASON_NAMES { "spring", "summer", "autumn", "winter" };
const std::array<const char*, 3> WEATHER_NAMES { "clear", "mixed", "overcast" };
enum Rhythm { Ramp, Waves, Clusters, HardFirst };
constexpr qreal DAY_AMPLITUDE = 4.2;    // hours the day lengthens from the equinox to midsummer, at 47 N

// a site: its fluxes, its season, its hazards and its colours
struct Site
{
    const char* code;       // the network's own
    const char* name;
    const char* cover;      // the land cover, in a few words
    int altitude;           // m a.s.l.
    const char* underCode;  // its sub-canopy station, if it has one
    qreal uptake;           // the strongest daily uptake, umol m-2 s-1
    qreal respiration;
    int seasonPeak;         // day of the year
    int seasonWidth;        // days either side
    qreal seasonFloor;      // uptake out of season, as a share
    qreal pits;             // how many of each, against an ordinary site;
    qreal walls;            // counts only, never widths or heights, so the
    qreal zones;            // site cannot make a level impossible
    qreal reviewers;
    qreal puffs;
    qreal bubbles;          // added to the share of pits with a bubble
    qreal moving;
    qreal showers;
    qreal dangers;          // its own danger, against the level's count
    QColor fillTop;
    QColor fillBottom;
    QColor hills;           // the far horizon
    QColor scenery;         // what stands on the near one
};

const std::array<Site, SiteCount>& sites()
{
    static const std::array<Site, SiteCount> list { {
        { "CH-LAE", "L\u00e4geren", "mixed forest", 689, "CH-LAS", 28.0, 5.0, 190, 70, 0.15,
          1.0, 1.25, 0.8, 1.0, 0.8, 0.0, 1.0, 1.0, 1.0,
          QColor(34, 70, 40, 240), QColor(12, 24, 16, 250), QColor(52, 96, 62), QColor(26, 58, 36) },
        { "CH-DAV", "Davos", "subalpine spruce forest", 1639, "CH-DAS", 22.0, 4.0, 200, 55, 0.1,
          1.0, 1.3, 1.0, 1.0, 1.2, 0.0, 1.0, 1.0, 1.1,
          QColor(30, 60, 44, 240), QColor(10, 20, 16, 250), QColor(125, 135, 155), QColor(22, 48, 34) },
        { "CH-HON", "H\u00f6nggerberg", "young forest", 527, nullptr, 15.0, 3.5, 185, 65, 0.12,
          1.0, 1.0, 1.0, 1.1, 0.9, 0.0, 1.0, 1.0, 0.9,
          QColor(50, 85, 42, 240), QColor(18, 30, 15, 250), QColor(70, 110, 78), QColor(52, 90, 46) },
        { "CH-AWS", "Alp Weissenstein", "alpine grassland", 1978, nullptr, 14.0, 3.0, 200, 40, 0.02,
          1.0, 1.3, 1.2, 1.0, 1.6, 0.0, 1.0, 1.0, 1.2,
          QColor(75, 100, 55, 240), QColor(28, 34, 26, 250), QColor(125, 135, 155), QColor(82, 116, 58) },
        { "CH-CHA", "Chamau", "intensive grassland", 393, nullptr, 30.0, 5.0, 160, 90, 0.2,
          1.0, 0.8, 1.2, 1.3, 1.0, 0.1, 1.0, 1.2, 0.8,
          QColor(70, 105, 45, 240), QColor(25, 35, 18, 250), QColor(95, 130, 110), QColor(72, 110, 52) },
        { "CH-FRU", "Fr\u00fceb\u00fcel", "grassland", 982, nullptr, 22.0, 4.0, 170, 80, 0.12,
          1.0, 0.9, 1.2, 1.2, 1.1, 0.0, 1.0, 1.1, 0.8,
          QColor(66, 98, 44, 240), QColor(24, 33, 17, 250), QColor(100, 140, 95), QColor(64, 100, 48) },
        { "CH-OE2", "Oensingen", "cropland", 452, nullptr, 38.0, 4.0, 190, 35, 0.03,
          1.0, 1.0, 1.0, 1.0, 1.0, 0.0, 1.0, 1.0, 0.5,
          QColor(110, 95, 40, 240), QColor(40, 32, 14, 250), QColor(95, 115, 140), QColor(104, 112, 52) },
        { "CH-FOR", "Forel", "cropland", 752, nullptr, 35.0, 4.0, 195, 40, 0.05,
          1.0, 1.0, 1.1, 1.0, 1.0, 0.0, 1.1, 1.0, 0.6,
          QColor(100, 95, 45, 240), QColor(38, 32, 15, 250), QColor(140, 152, 172), QColor(96, 110, 54) }
    } };
    return list;
}

// a site under the Hochnebel's fog lid, now and then, in winter
bool lowland(const Site& site)
{
    return site.altitude < 800;
}

// a site high enough for ice on the ground when it snows
bool alpine(const Site& site)
{
    return site.altitude > 1500;
}

// what a level from the seventh on may add, within the caps
enum Modifier : unsigned
{
    StormWeek = 1, MethaneWeek = 2, ReviewerConference = 4, NightShift = 8,
    PowerCut = 16, Hochnebel = 32, DataRich = 64, DeadlineCrunch = 128
};
const std::array<std::pair<unsigned, const char*>, 8> MODIFIERS { {
    { StormWeek, "storm week" },
    { MethaneWeek, "methane week" },
    { ReviewerConference, "Reviewer 2 conference" },
    { NightShift, "night shift" },
    { PowerCut, "power cut" },
    { Hochnebel, "Hochnebel" },
    { DataRich, "data-rich week" },
    { DeadlineCrunch, "deadline crunch" }
} };

////////////////////////////////////////////////////////////////////////////////
// the figure

enum Frame { Stand, Run1, Run2, Run3, Jump, Crouch, Hurt, Cheer, FrameCount };

// what stands in for a frame the strip does not have
const std::array<int, FrameCount> FALLBACK { Stand, Stand, Run1, Run2, Stand, Stand, Stand, Jump };

// where the hard hat sits on each frame, from the feet, facing right
struct HatSpot
{
    qreal dx;
    qreal top;
};
const std::array<HatSpot, FrameCount> HAT_SPOTS { {
    { 0, -60 }, { 0, -60 }, { 0, -60 }, { 0, -60 },
    { -4, -53 }, { 0, -46 }, { 0, 0 }, { 0, -57 }
} };

// The rover picture (img/ethz_rover.png), cropped to what is visible and
// rescaled once per device pixel ratio to ROVER_HEIGHT. It is never mirrored,
// so the ETHZ on its side stays readable: going left, it reverses.
class RoverSprite
{
public:
    static RoverSprite& instance()
    {
        static RoverSprite sprite;
        return sprite;
    }

    bool valid() const { return !source_.isNull(); }
    // visible width over height
    qreal aspect() const { return valid() ? qreal(source_.width()) / source_.height() : 1.33; }

    const QPixmap& pixmap(qreal dpr)
    {
        if (dpr != dpr_)
        {
            dpr_ = dpr;
            pixmap_ = QPixmap::fromImage(source_.scaledToHeight(qRound(ROVER_HEIGHT * dpr),
                                                                Qt::SmoothTransformation));
            pixmap_.setDevicePixelRatio(dpr);
        }
        return pixmap_;
    }

private:
    RoverSprite()
    {
        const QImage image = QImage(QStringLiteral(":/icons/rover"))
                                 .convertToFormat(QImage::Format_ARGB32_Premultiplied);
        if (image.isNull())
            return;
        // what is not transparent, so that the wheels stand on the ground
        int left = image.width(), right = -1, top = image.height(), bottom = -1;
        for (int y = 0; y < image.height(); ++y)
        {
            const auto* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
            for (int x = 0; x < image.width(); ++x)
            {
                if (qAlpha(line[x]) > 40)
                {
                    left = std::min(left, x);
                    right = std::max(right, x);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y);
                }
            }
        }
        if (right >= left && bottom >= top)
            source_ = image.copy(left, top, right - left + 1, bottom - top + 1);
    }

    QImage source_;
    qreal dpr_ = 0.0;
    QPixmap pixmap_;
};

// A figure strip: square cells side by side, 2x of the game's 64 x 64
// cell, feet on the bottom row. It is rescaled once per device pixel ratio,
// smoothly - it is a drawing, not pixel art at its own size - and then drawn
// 1:1. A strip that is missing or malformed leaves the game to draw its own
// figure; an empty cell borrows its neighbour's frame.
class SpriteSheet
{
public:
    // the strip of one of the figures, or the first that works if it is broken
    static SpriteSheet& sheet(int figure)
    {
        static SpriteSheet first(QStringLiteral(":/icons/figure"));
        static SpriteSheet second(QStringLiteral(":/icons/figure2"));
        static SpriteSheet third(QStringLiteral(":/icons/figure3"));
        static SpriteSheet fourth(QStringLiteral(":/icons/figure4"));
        static SpriteSheet fifth(QStringLiteral(":/icons/figure5"));
        const std::array<SpriteSheet*, FluxRunner::FIGURE_COUNT> all { &first, &second, &third, &fourth, &fifth };
        SpriteSheet& wanted = *all[std::clamp(figure, 0, FluxRunner::FIGURE_COUNT - 1)];
        if (wanted.valid())
            return wanted;
        for (SpriteSheet* other : all)
        {
            if (other->valid())
                return *other;
        }
        return wanted;
    }

    bool valid() const { return valid_; }

    // where the head is in a frame, facing right: its top and the middle of
    // it from the feet, its widest, how far below the top a brim sits clear
    // of the eyes, and how wide the head is there, in game pixels; found in
    // the picture
    struct Head
    {
        qreal dx = 0.0;
        qreal top = 0.0;
        qreal width = 0.0;
        qreal brim = 0.0;
        qreal brimWidth = 0.0;
        bool found = false;
    };
    Head head(int index) const
    {
        while (!present_[index] && index != Stand)
            index = FALLBACK[index];
        return heads_[index];
    }

    int runFrames() const
    {
        return present_[Run3] ? 3 : present_[Run2] ? 2 : 1;
    }

    const QPixmap& frame(int index, bool left, qreal dpr)
    {
        if (!qFuzzyCompare(dpr, dpr_))
            rebuild(dpr);
        while (!present_[index] && index != Stand)
            index = FALLBACK[index];
        return left ? left_[index] : right_[index];
    }

private:
    explicit SpriteSheet(const QString& path)
    {
        QImage strip(path);
        if (strip.isNull() || !strip.hasAlphaChannel() || strip.height() < 32)
            return;
        // a strip drawn at another size, or with roomier cells, is brought
        // to the game's own: square cells, the figure standing as tall
        if (strip.width() != FrameCount * strip.height() && strip.width() != 5 * strip.height())
            strip = normalised(strip, FrameCount);
        if (strip.isNull())
            return;

        const int cell = strip.height();
        const int count = strip.width() / cell;
        if (count < 5 || count > FrameCount)
            return;

        // five cells are the minimum set: stand, two runs, jump, crouch
        const std::array<int, 5> five { Stand, Run1, Run2, Jump, Crouch };
        const QImage image = strip.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        for (int i = 0; i < count; ++i)
        {
            const int slot = (count == 5) ? five[i] : i;
            source_[slot] = image.copy(i * cell, 0, cell, cell);
            present_[slot] = !isEmpty(source_[slot]);
        }
        valid_ = present_[Stand];
        if (valid_)
            findHeads();
    }

    // Square cells from a strip of count frames side by side, whatever their
    // shape: each frame scaled so the standing figure is as tall as the
    // game's own (120 of 128), feet on the same row, in the middle of its cell.
    static QImage normalised(const QImage& strip, int count)
    {
        const QImage image = strip.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        const qreal cellWidth = qreal(image.width()) / count;
        auto opaque = [&image](int x, int y) { return qAlpha(image.pixel(x, y)) > 40; };

        // the standing frame's top, and the lowest feet of any frame
        int standTop = -1;
        int feet = -1;
        for (int i = 0; i < count; ++i)
        {
            const int x0 = qRound(i * cellWidth);
            const int x1 = qRound((i + 1) * cellWidth);
            for (int y = 0; y < image.height(); ++y)
            {
                for (int x = x0; x < x1; x += 2)
                {
                    if (opaque(x, y))
                    {
                        if (i == 0 && standTop < 0)
                            standTop = y;
                        feet = std::max(feet, y);
                        break;
                    }
                }
            }
        }
        if (standTop < 0 || feet <= standTop)
            return QImage();

        const qreal scale = 120.0 / (feet - standTop + 1);
        QImage out(128 * count, 128, QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        QPainter p(&out);
        p.setRenderHint(QPainter::SmoothPixmapTransform);
        for (int i = 0; i < count; ++i)
        {
            const int x0 = qRound(i * cellWidth);
            const int x1 = qRound((i + 1) * cellWidth);
            p.save();
            p.setClipRect(QRect(i * 128, 0, 128, 128));
            p.translate(i * 128 + 64.0, 125.0);
            p.scale(scale, scale);
            p.translate(-(x0 + x1) / 2.0, -feet);
            p.drawImage(QPoint(x0, 0), withoutStrays(image.copy(x0, 0, x1 - x0, image.height())));
            p.restore();
        }
        return out;
    }

    // A cell without the bits of its neighbours that reach over its sides
    // (small shapes touching the left or right edge, not joined to the
    // figure), without scraps anywhere, and without the faint haze a
    // background remover can leave behind.
    static QImage withoutStrays(QImage cell)
    {
        const int w = cell.width();
        const int h = cell.height();
        std::vector<int> label(size_t(w) * h, -1);
        std::vector<int> sizes;
        std::vector<bool> touchesSide;
        auto opaque = [&cell](int x, int y) { return qAlpha(cell.pixel(x, y)) > 40; };
        std::vector<QPoint> stack;
        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                if (label[size_t(y) * w + x] >= 0 || !opaque(x, y))
                    continue;
                const int id = static_cast<int>(sizes.size());
                sizes.push_back(0);
                touchesSide.push_back(false);
                stack.push_back(QPoint(x, y));
                label[size_t(y) * w + x] = id;
                while (!stack.empty())
                {
                    const QPoint q = stack.back();
                    stack.pop_back();
                    ++sizes[id];
                    if (q.x() == 0 || q.x() == w - 1)
                        touchesSide[id] = true;
                    for (const QPoint d : { QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1) })
                    {
                        const QPoint n = q + d;
                        if (n.x() < 0 || n.y() < 0 || n.x() >= w || n.y() >= h)
                            continue;
                        int& l = label[size_t(n.y()) * w + n.x()];
                        if (l < 0 && opaque(n.x(), n.y()))
                        {
                            l = id;
                            stack.push_back(n);
                        }
                    }
                }
            }
        }
        if (sizes.empty())
            return cell;
        const int largest = *std::max_element(sizes.begin(), sizes.end());
        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                const int id = label[size_t(y) * w + x];
                if (id < 0
                    || (touchesSide[id] && sizes[id] < largest / 20)
                    || sizes[id] < largest / 200)
                    cell.setPixel(x, y, 0);
            }
        }
        return cell;
    }

    //> The head, in each frame. Standing, it is the top of the figure, and
    //> its width there is the head's width in every frame. In the others it
    //> is wherever the standing head, from its top down past the eyes, fits
    //> best: a fist raised beside the head or above it does not look like a
    //> face, so it is never taken for one.
    void findHeads()
    {
        const int cell = source_[Stand].height();
        const qreal toGame = 64.0 / cell;
        auto runAt = [](const QImage& img, int y, int x, int& left, int& right)
        {
            if (y < 0 || y >= img.height() || x < 0 || x >= img.width()
                || qAlpha(img.pixel(x, y)) <= 40)
                return false;
            left = right = x;
            while (left > 0 && qAlpha(img.pixel(left - 1, y)) > 40)
                --left;
            while (right < img.width() - 1 && qAlpha(img.pixel(right + 1, y)) > 40)
                ++right;
            return true;
        };
        const int below = std::max(cell * 12 / 128, 2);     // a little way into the head

        // standing: the top of the figure, and the widest the head gets just below
        const QImage& stand = source_[Stand];
        int standTop = -1, standCentre = 0, standWidth = 0;
        for (int y = 0; y < stand.height() && standTop < 0; ++y)
        {
            for (int x = 0; x < stand.width(); ++x)
            {
                int l = 0, r = 0;
                if (!runAt(stand, y, x, l, r))
                    continue;
                standTop = y;
                standCentre = (l + r) / 2;
                break;
            }
        }
        if (standTop < 0)
            return;
        for (int y = standTop + below / 2; y <= standTop + cell / 4; ++y)
        {
            int l = 0, r = 0;
            if (runAt(stand, y, standCentre, l, r))
            {
                standWidth = std::max(standWidth, r - l + 1);
                standCentre = (l + r) / 2;
            }
        }
        if (standWidth <= 0)
            return;
        // the hat is as wide as the head where its brim sits, not as the
        // hair or the ears further down
        const qreal brim = brimBelowTop(stand, standTop, standWidth);
        int brimWidth = standWidth;
        int bl = 0, br = 0;
        if (runAt(stand, standTop + qRound(brim), standCentre, bl, br))
            brimWidth = std::clamp(br - bl + 1, qRound(0.7 * standWidth), standWidth);
        auto spot = [&](int centre, int top)
        {
            return Head { (centre - cell / 2.0) * toGame, (top - (cell - 3)) * toGame,
                          standWidth * toGame, brim * toGame, brimWidth * toGame, true };
        };
        heads_[Stand] = spot(standCentre, standTop);

        // how unlike the standing head a frame is with the head moved by
        // (dx, dy), colour and coverage both, sampled every step pixels
        const int half = std::max(standWidth / 2, 2);
        const int tall = std::min(qRound(brim) + standWidth / 3, stand.height() - standTop);
        auto unlike = [&](const QImage& img, int dx, int dy, int step)
        {
            qint64 sum = 0;
            for (int y = 0; y < tall; y += step)
            {
                const int sy = standTop + y;
                const int ty = sy + dy;
                const auto* from = reinterpret_cast<const QRgb*>(stand.constScanLine(sy));
                const auto* to = (ty >= 0 && ty < img.height())
                                     ? reinterpret_cast<const QRgb*>(img.constScanLine(ty)) : nullptr;
                for (int x = -half; x <= half; x += step)
                {
                    const int sx = standCentre + x;
                    const int tx = sx + dx;
                    if (sx < 0 || sx >= stand.width())
                        continue;
                    const QRgb a = from[sx];
                    const QRgb b = (to && tx >= 0 && tx < img.width()) ? to[tx] : 0;
                    sum += std::abs(qRed(a) - qRed(b)) + std::abs(qGreen(a) - qGreen(b))
                           + std::abs(qBlue(a) - qBlue(b)) + std::abs(qAlpha(a) - qAlpha(b));
                }
            }
            return sum;
        };
        for (int i = 0; i < FrameCount; ++i)
        {
            if (i == Stand || !present_[i])
                continue;
            const QImage& img = source_[i];
            // coarsely over where a head can be, then finely round the best
            int bestX = 0;
            int bestY = 0;
            qint64 best = std::numeric_limits<qint64>::max();
            for (int dy = -cell / 6; dy <= cell / 2; dy += 2)
            {
                for (int dx = -cell / 4; dx <= cell / 4; dx += 2)
                {
                    const qint64 score = unlike(img, dx, dy, 2);
                    if (score < best)
                    {
                        best = score;
                        bestX = dx;
                        bestY = dy;
                    }
                }
            }
            const int coarseX = bestX;
            const int coarseY = bestY;
            best = std::numeric_limits<qint64>::max();
            for (int dy = coarseY - 2; dy <= coarseY + 2; ++dy)
            {
                for (int dx = coarseX - 2; dx <= coarseX + 2; ++dx)
                {
                    const qint64 score = unlike(img, dx, dy, 1);
                    if (score < best)
                    {
                        best = score;
                        bestX = dx;
                        bestY = dy;
                    }
                }
            }
            heads_[i] = spot(standCentre + bestX, standTop + bestY);
        }
    }

    //> Where a brim goes, below the top of the head: a little above the
    //> eyes. The face starts at the first row of the head that is about a
    //> third skin; the eyes (or glasses) are the first row below that
    //> darkens again. A face it cannot read gets the brim at 0.45 of the
    //> head's width, which suits most.
    static qreal brimBelowTop(const QImage& stand, int top, int width)
    {
        auto shares = [&stand](int y, qreal& skin, qreal& dark)
        {
            int left = stand.width();
            int right = -1;
            for (int x = 0; x < stand.width(); ++x)
            {
                if (qAlpha(stand.pixel(x, y)) > 40)
                {
                    left = std::min(left, x);
                    right = std::max(right, x);
                }
            }
            skin = dark = 0.0;
            const int edge = std::max(2, (right - left) / 12);
            int count = 0;
            for (int x = left + edge; x < right - edge; ++x)
            {
                const QColor c = QColor::fromRgba(stand.pixel(x, y));
                const int r = c.red(), g = c.green(), b = c.blue();
                skin += (r > 170 && g > 110 && b > 70 && r - b > 45 && r >= g && g >= b) ? 1.0 : 0.0;
                dark += (r + g + b < 150) ? 1.0 : 0.0;
                ++count;
            }
            skin /= std::max(count, 1);
            dark /= std::max(count, 1);
        };
        const qreal fallback = 0.45 * width;
        const int last = std::min(stand.height(), top + 2 * width);
        int forehead = -1;
        qreal lowest = 1.0;
        for (int y = top; y < last; ++y)
        {
            qreal skin = 0.0;
            qreal dark = 0.0;
            shares(y, skin, dark);
            if (forehead < 0)
            {
                if (skin > 0.3)
                {
                    forehead = y;
                    lowest = dark;
                }
                continue;
            }
            lowest = std::min(lowest, dark);
            if (dark - lowest > 0.15)
                return std::clamp(y - top - 0.11 * width, 0.2 * width, 0.6 * width);
        }
        return fallback;
    }

    static bool isEmpty(const QImage& image)
    {
        for (int y = 0; y < image.height(); ++y)
        {
            const auto line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
            for (int x = 0; x < image.width(); ++x)
            {
                if (qAlpha(line[x]) > 0)
                    return false;
            }
        }
        return true;
    }

    void rebuild(qreal dpr)
    {
        dpr_ = dpr;
        const int size = std::max(qRound(64 * dpr), 1);
        for (int i = 0; i < FrameCount; ++i)
        {
            if (!present_[i])
                continue;
            const QImage scaled = source_[i].scaled(size, size, Qt::IgnoreAspectRatio,
                                                    Qt::SmoothTransformation);
            right_[i] = QPixmap::fromImage(scaled);
            right_[i].setDevicePixelRatio(dpr);
            left_[i] = QPixmap::fromImage(scaled.transformed(QTransform::fromScale(-1, 1)));
            left_[i].setDevicePixelRatio(dpr);
        }
    }

    bool valid_ = false;
    std::array<QImage, FrameCount> source_;
    std::array<bool, FrameCount> present_ {};
    std::array<Head, FrameCount> heads_ {};
    std::array<QPixmap, FrameCount> right_;
    std::array<QPixmap, FrameCount> left_;
    qreal dpr_ = 0.0;
};

////////////////////////////////////////////////////////////////////////////////
// words

// the loading sequence before the run
const QStringList& loadingSteps()
{
    static const QStringList list {
        QStringLiteral("Unpacking a week of half-hourly fluxes..."),
        QStringLiteral("Recording a week of CO2 at ten hertz..."),
        QStringLiteral("Digging pits where the data went missing..."),
        QStringLiteral("Raising the spikes into proper walls..."),
        QStringLiteral("Teaching Reviewer 2 to walk..."),
        QStringLiteral("Bubbling methane under the gaps..."),
        QStringLiteral("Mixing the convective boundary layer..."),
        QStringLiteral("Spinning up the eddies..."),
        QStringLiteral("Laying the sampling tubes..."),
        QStringLiteral("Measuring the time lag of every tube..."),
        QStringLiteral("Hiding coffee in the loggers..."),
        QStringLiteral("Polishing the hard hats..."),
        QStringLiteral("Charging the despiking filter..."),
        QStringLiteral("Scheduling the afternoon thunderstorm..."),
        QStringLiteral("Letting the night-time air settle..."),
        QStringLiteral("Climbing the flux tower to hang the flag..."),
        QStringLiteral("Calibrating the gas analyser, again..."),
        QStringLiteral("Rotating the coordinates until the wind behaves..."),
        QStringLiteral("Advecting a few stray puffs of CO2..."),
        QStringLiteral("Checking the stationarity of the platforms (they fail)..."),
        QStringLiteral("Booking the backup station halfway along..."),
        QStringLiteral("Setting the deadline to something unreasonable..."),
        QStringLiteral("Warming up the sonic heaters..."),
        QStringLiteral("Emptying the rain gauge..."),
        QStringLiteral("Asking the cows to stay off the cables..."),
        QStringLiteral("Filling the gaps... no, wait, those are the level..."),
        QStringLiteral("Generating a diurnal cycle with feeling..."),
        QStringLiteral("Placing the good half-hours where you can reach them..."),
        QStringLiteral("Applying the WPL correction to the scenery..."),
        QStringLiteral("Lacing up the field boots...")
    };
    return list;
}

// above the Start button, a new one each time
const QStringList& introLines()
{
    static const QStringList list {
        QStringLiteral("A week of raw data stands between you and the flux tower. Run along the trace, jump the gaps, and get the data submitted."),
        QStringLiteral("The data are the ground. The missing data are the holes in it. Mind the holes."),
        QStringLiteral("Somewhere at the end of this week sits a flux tower with a flag on it. Go and get it."),
        QStringLiteral("Seven days of half-hourly NEE, one technician, and a deadline. What could go wrong?"),
        QStringLiteral("Every wiggle is a tenth of a second. Every gap is a power cut. Every spike is somebody else's problem, until now."),
        QStringLiteral("Reviewer 2 is loose in the time series. Jump on them. It is the only language they understand."),
        QStringLiteral("Collect the good half-hours, dodge the advected CO2, and stay out of the methane."),
        QStringLiteral("The daytime fluxes go down, the night-time fluxes come up, and you go across."),
        QStringLiteral("A run across the carbon balance of one long, gappy week."),
        QStringLiteral("The convective boundary layer is in a mood today. Expect gusts."),
        QStringLiteral("The sampling tubes go somewhere. Press down on one and find out where, after a short time lag."),
        QStringLiteral("Hard hat on. Coffee optional. Coverage mandatory."),
        QStringLiteral("You are the last line of defence between a perfectly good dataset and the -9999s."),
        QStringLiteral("Navigate the fluxes. Literally."),
        QStringLiteral("The CO2 piles up at night and is drawn down by day, and the gaps go all the way down to -9999."),
        QStringLiteral("The eddies will throw you around. Learn which side lifts and which side drops."),
        QStringLiteral("A thermal will carry you if you hold jump. A gap will not."),
        QStringLiteral("The rain makes the trace slippery. The night makes it dark. The deadline makes it all worse."),
        QStringLiteral("Find the backup station halfway along, or start the whole week again."),
        QStringLiteral("Somewhere in this week is the half-hour that will make your annual sum. Probably."),
        QStringLiteral("Stomp, jump, collect, submit. The scientific method, roughly."),
        QStringLiteral("The flux tower is waiting. So is the funding agency."),
        QStringLiteral("The platforms that bob up and down failed the stationarity test. Ride them anyway."),
        QStringLiteral("Bonk the loggers from below; some of them still have something useful inside."),
        QStringLiteral("A hard hat gives you one more mistake. A despiking filter gives you something to throw."),
        QStringLiteral("The coffee makes you invincible for eight seconds. Science has confirmed this."),
        QStringLiteral("The pits are u*-filtered nights. Nobody comes back from a u*-filtered night."),
        QStringLiteral("Seven days, one tower, three lives, and six million samples."),
        QStringLiteral("The field season starts now. Try not to fall into it."),
        QStringLiteral("Your mission: maximise data coverage. Your obstacles: everything else.")
    };
    return list;
}

// the level card under the days; {place} is filled in
const QStringList& cardLines()
{
    static const QStringList list {
        QStringLiteral("A week at {place}"),
        QStringLiteral("Fluxes from {place}"),
        QStringLiteral("Field campaign: {place}"),
        QStringLiteral("Site visit to {place}"),
        QStringLiteral("Seven days in {place}"),
        QStringLiteral("{place}, half-hourly"),
        QStringLiteral("Raw data from {place}"),
        QStringLiteral("The {place} flux tower"),
        QStringLiteral("Somewhere near {place}"),
        QStringLiteral("{place}: level 2 data"),
        QStringLiteral("Uploading from {place}"),
        QStringLiteral("The long week at {place}"),
        QStringLiteral("{place}, gaps and all"),
        QStringLiteral("Night shift at {place}"),
        QStringLiteral("The carbon balance of {place}"),
        QStringLiteral("{place}, unprocessed"),
        QStringLiteral("Maintenance trip: {place}"),
        QStringLiteral("{place}, before quality control"),
        QStringLiteral("A windy week at {place}"),
        QStringLiteral("{place} and its many spikes"),
        QStringLiteral("Fieldwork at {place}"),
        QStringLiteral("{place}, straight off the logger"),
        QStringLiteral("The {place} footprint"),
        QStringLiteral("Seven nights of advection at {place}"),
        QStringLiteral("{place}: the missing week"),
        QStringLiteral("Live from {place}"),
        QStringLiteral("{place}, in 10 Hz"),
        QStringLiteral("Data rescue at {place}"),
        QStringLiteral("The {place} time series"),
        QStringLiteral("{place}, with feeling")
    };
    return list;
}

// every tenth good half-hour; %1 is the count
const QStringList& streakPops()
{
    static const QStringList list {
        QStringLiteral("%1 GOOD HALF-HOURS!"),
        QStringLiteral("%1 AND COUNTING!"),
        QStringLiteral("COVERAGE: %1!"),
        QStringLiteral("%1 FLAG-0 PERIODS!"),
        QStringLiteral("%1 IN THE BAG!"),
        QStringLiteral("%1 USABLE HALF-HOURS!"),
        QStringLiteral("%1! THE ANNUAL SUM SMILES!"),
        QStringLiteral("%1 CLEAN AVERAGES!"),
        QStringLiteral("%1, ALL STATIONARY!"),
        QStringLiteral("%1 PASSED QC!"),
        QStringLiteral("%1 FOR THE ARCHIVE!"),
        QStringLiteral("%1! NO GAP-FILLING NEEDED!"),
        QStringLiteral("%1 WELL-MIXED HALF-HOURS!"),
        QStringLiteral("%1 OF THE GOOD STUFF!"),
        QStringLiteral("%1 HALF-HOURS SAVED!"),
        QStringLiteral("%1! THE PI WILL BE PLEASED!"),
        QStringLiteral("%1 WORTH PUBLISHING!"),
        QStringLiteral("%1 SOLID FLUXES!"),
        QStringLiteral("%1! THE DATA PAPER WRITES ITSELF!"),
        QStringLiteral("%1 GOOD ONES!"),
        QStringLiteral("%1, ZERO SPIKES!"),
        QStringLiteral("%1 IN THE FOOTPRINT!"),
        QStringLiteral("%1! FLUXNET-READY!"),
        QStringLiteral("%1 HIGH-QUALITY PERIODS!"),
        QStringLiteral("%1 AVERAGING PERIODS!"),
        QStringLiteral("%1! KEEP GOING!"),
        QStringLiteral("%1 DATA POINTS RESCUED!"),
        QStringLiteral("%1! THE OGIVE CONVERGES!"),
        QStringLiteral("%1 WITHOUT A -9999!"),
        QStringLiteral("%1 COVERAGE CREDITS!")
    };
    return list;
}

// Reviewer 2, stomped
const QStringList& reviewerPops()
{
    static const QStringList list {
        QStringLiteral("COMMENT ADDRESSED!"),
        QStringLiteral("REBUTTED!"),
        QStringLiteral("MAJOR REVISION: DONE!"),
        QStringLiteral("REVIEWER 2: FLATTENED!"),
        QStringLiteral("POINT TAKEN!"),
        QStringLiteral("WE THANK THE REVIEWER!"),
        QStringLiteral("CITATION ADDED!"),
        QStringLiteral("CLARIFIED!"),
        QStringLiteral("RESPONSE LETTER SENT!"),
        QStringLiteral("ACCEPTED WITH MINOR!"),
        QStringLiteral("OBJECTION OVERRULED!"),
        QStringLiteral("STOMPED INTO ACCEPTANCE!"),
        QStringLiteral("THE REVIEWER IS NOW SATISFIED!"),
        QStringLiteral("SEE LINE 245!"),
        QStringLiteral("AS SUGGESTED, WE JUMPED!"),
        QStringLiteral("DONE, PLEASE SEE TRACKED CHANGES!"),
        QStringLiteral("REVIEW: SQUASHED!"),
        QStringLiteral("NO FURTHER COMMENTS!"),
        QStringLiteral("THE EDITOR AGREES!"),
        QStringLiteral("FIGURE 3 IMPROVED!"),
        QStringLiteral("UNCERTAINTY QUANTIFIED!"),
        QStringLiteral("WE RESPECTFULLY DISAGREE!"),
        QStringLiteral("SUPPLEMENT EXPANDED!"),
        QStringLiteral("ONE LESS REVIEWER!"),
        QStringLiteral("PEER-REVIEWED, PEER-STOMPED!"),
        QStringLiteral("COMMENT 47: RESOLVED!"),
        QStringLiteral("THE MANUSCRIPT LIVES!"),
        QStringLiteral("RESUBMITTED!"),
        QStringLiteral("FLATTENED, AS REQUESTED!"),
        QStringLiteral("REVIEWER 3 IS NEXT!")
    };
    return list;
}

// an ebullition bubble, popped from above
const QStringList& bubblePops()
{
    static const QStringList list {
        QStringLiteral("BUBBLE POPPED!"),
        QStringLiteral("EBULLITION ENDED!"),
        QStringLiteral("CH4 VENTED!"),
        QStringLiteral("NO MORE BURPS!"),
        QStringLiteral("METHANE MANAGED!"),
        QStringLiteral("POP!"),
        QStringLiteral("WETLAND SILENCED!"),
        QStringLiteral("BUBBLE FLUX: ZERO!"),
        QStringLiteral("THE PEAT SIGHS!"),
        QStringLiteral("STOMPED THE STORAGE!"),
        QStringLiteral("METHANOGENS DISAPPOINTED!"),
        QStringLiteral("SPLASH!"),
        QStringLiteral("GLUG!"),
        QStringLiteral("THE SEDIMENT CALMS DOWN!"),
        QStringLiteral("A FLUX EVENT, CANCELLED!"),
        QStringLiteral("HOT SPOT COOLED!"),
        QStringLiteral("HOT MOMENT OVER!"),
        QStringLiteral("THE LGR IS RELIEVED!"),
        QStringLiteral("NO SPIKE IN THE CH4!"),
        QStringLiteral("PLOP!"),
        QStringLiteral("DE-GASSED!"),
        QStringLiteral("BUBBLE BURST!"),
        QStringLiteral("THE CHAMBER PEOPLE ARE JEALOUS!"),
        QStringLiteral("ONE LESS OUTLIER!"),
        QStringLiteral("METHANE: CONTAINED!"),
        QStringLiteral("THE POND IS QUIET!"),
        QStringLiteral("NO EBULLITION ON MY WATCH!"),
        QStringLiteral("SQUISH!"),
        QStringLiteral("BUBBLE DESPIKED!"),
        QStringLiteral("THE SWAMP LOSES ONE!")
    };
    return list;
}

// an advection puff, stomped
const QStringList& advectionPops()
{
    static const QStringList list {
        QStringLiteral("ADVECTION CANCELLED!"),
        QStringLiteral("HORIZONTAL FLUX: ZERO!"),
        QStringLiteral("PUFF DISPERSED!"),
        QStringLiteral("DRAINAGE FLOW DRAINED!"),
        QStringLiteral("THE CO2 GOES HOME!"),
        QStringLiteral("STORAGE TERM HANDLED!"),
        QStringLiteral("NO MORE LATERAL TRANSPORT!"),
        QStringLiteral("COLD POOL BROKEN!"),
        QStringLiteral("PLUME POPPED!"),
        QStringLiteral("THE CLOSURE IMPROVES!"),
        QStringLiteral("ADVECTED INTO OBLIVION!"),
        QStringLiteral("THE NIGHT IS SAFE!"),
        QStringLiteral("PUFF!"),
        QStringLiteral("NEIGHBOUR'S CO2 RETURNED!"),
        QStringLiteral("THE FOOTPRINT IS CLEAN!"),
        QStringLiteral("A KATABATIC CLEAN-UP!"),
        QStringLiteral("MASS BALANCE RESTORED!"),
        QStringLiteral("NO VERTICAL ADVECTION EITHER!"),
        QStringLiteral("THE PLANAR FIT APPROVES!"),
        QStringLiteral("DISSIPATED!"),
        QStringLiteral("CONCENTRATION NORMALISED!"),
        QStringLiteral("THE PROFILE SYSTEM CHEERS!"),
        QStringLiteral("ONE LESS NIGHT-TIME PROBLEM!"),
        QStringLiteral("SCATTERED!"),
        QStringLiteral("MIXED OUT!"),
        QStringLiteral("THE BIAS SHRINKS!"),
        QStringLiteral("FLATTENED THE CLOUD!"),
        QStringLiteral("AWAY WITH THE DRAINAGE!"),
        QStringLiteral("THE TOWER BREATHES AGAIN!"),
        QStringLiteral("WHOOSH... GONE!")
    };
    return list;
}

// anything taken out by the filter or by coffee
const QStringList& despikePops()
{
    static const QStringList list {
        QStringLiteral("DESPIKED!"),
        QStringLiteral("FILTERED!"),
        QStringLiteral("FLAGGED!"),
        QStringLiteral("REMOVED!"),
        QStringLiteral("MEDIAN'D!"),
        QStringLiteral("3.5 SIGMA!"),
        QStringLiteral("OUTLIER DOWN!"),
        QStringLiteral("HAMPEL'D!"),
        QStringLiteral("CLEANED!"),
        QStringLiteral("QC'D!"),
        QStringLiteral("REJECTED!"),
        QStringLiteral("BLASTED!"),
        QStringLiteral("NOISE REDUCED!"),
        QStringLiteral("ZAPPED!"),
        QStringLiteral("HIGH-PASSED!"),
        QStringLiteral("DETRENDED!"),
        QStringLiteral("GONE!"),
        QStringLiteral("SENT TO THE RAW ARCHIVE!"),
        QStringLiteral("FLAG 2!"),
        QStringLiteral("EXCLUDED!"),
        QStringLiteral("SMOOTHED!"),
        QStringLiteral("TAKEN OUT!"),
        QStringLiteral("PURGED!"),
        QStringLiteral("CORRECTED!"),
        QStringLiteral("DROPPED!"),
        QStringLiteral("MASKED!"),
        QStringLiteral("BINNED!"),
        QStringLiteral("SPIKE-FREE!"),
        QStringLiteral("DELETED!"),
        QStringLiteral("NO LONGER SIGNIFICANT!")
    };
    return list;
}

// a half-hour out of a logger block
const QStringList& blockPops()
{
    static const QStringList list {
        QStringLiteral("DATA RECOVERED!"),
        QStringLiteral("FROM THE BUFFER!"),
        QStringLiteral("CARD READ!"),
        QStringLiteral("ONE MORE HALF-HOUR!"),
        QStringLiteral("THE LOGGER HAD IT!"),
        QStringLiteral("DOWNLOADED!"),
        QStringLiteral("RETRIEVED!"),
        QStringLiteral("FOUND IN THE BACKUP!"),
        QStringLiteral("CRC OK!"),
        QStringLiteral("FILE INTACT!"),
        QStringLiteral("STILL ON THE CARD!"),
        QStringLiteral("RESCUED!"),
        QStringLiteral("BINARY DECODED!"),
        QStringLiteral("GHG FILE OPENED!"),
        QStringLiteral("THE MODEM WORKED!"),
        QStringLiteral("CHECKSUM PASSED!"),
        QStringLiteral("TIMESTAMP CORRECT!"),
        QStringLiteral("NOT CORRUPT AFTER ALL!"),
        QStringLiteral("ARCHIVED!"),
        QStringLiteral("SYNCHRONISED!"),
        QStringLiteral("UNZIPPED!"),
        QStringLiteral("METADATA INCLUDED!"),
        QStringLiteral("10 Hz ALL THE WAY!"),
        QStringLiteral("THE LOGGER COUGHS UP DATA!"),
        QStringLiteral("SALVAGED!"),
        QStringLiteral("MEMORY DUMP!"),
        QStringLiteral("COPIED!"),
        QStringLiteral("THE FTP ANSWERED!"),
        QStringLiteral("BYTES RECOVERED!"),
        QStringLiteral("+1 HALF-HOUR!")
    };
    return list;
}

// the hard hat
// a line for each hat, said when it goes on
QString hatLine(int style)
{
    static const QStringList lines {
        QStringLiteral("BASEBALL CAP ON! BRIM TO THE FRONT!"),
        QStringLiteral("YEE-HAW! A COWBOY HAT IN THE ALPS!"),
        QStringLiteral("¡SOMBRERO! SHADE FOR THE SWISS SUN!"),
        QStringLiteral("PITH HELMET ON! THE PLATEAU IS BASICALLY A SAVANNA!"),
        QStringLiteral("WOOLLY HAT ON! THE EARS STAY WARM!"),
        QStringLiteral("TYROLEAN HAT! FEATHER AND ALL!"),
        QStringLiteral("RANGER HAT ON! THE FOREST IS IN GOOD HANDS!"),
        QStringLiteral("SOU'WESTER ON! LET IT RAIN!")
    };
    return lines.value(style, lines.first());
}

const QStringList& hatPops()
{
    static const QStringList list {
        QStringLiteral("HARD HAT ON!"),
        QStringLiteral("SAFETY FIRST!"),
        QStringLiteral("RISK ASSESSMENT PASSED!"),
        QStringLiteral("HEAD PROTECTED!"),
        QStringLiteral("PPE ACQUIRED!"),
        QStringLiteral("TOWER-CLIMBING READY!"),
        QStringLiteral("ONE MORE MISTAKE ALLOWED!"),
        QStringLiteral("THE SAFETY OFFICER APPROVES!"),
        QStringLiteral("HELMET EQUIPPED!"),
        QStringLiteral("FIELD-READY!"),
        QStringLiteral("CERTIFIED FOR HEIGHTS!"),
        QStringLiteral("SAFETY BRIEFING DONE!"),
        QStringLiteral("NO MORE BUMPED HEADS!"),
        QStringLiteral("THE HAT FITS!"),
        QStringLiteral("REGULATION HEADWEAR!"),
        QStringLiteral("ARMOURED!"),
        QStringLiteral("HEALTH AND SAFETY: SATISFIED!"),
        QStringLiteral("NOW WITH CHIN STRAP!"),
        QStringLiteral("HI-VIS NOT INCLUDED!"),
        QStringLiteral("STYLE AND SAFETY!"),
        QStringLiteral("PROTECTED FROM FALLING SENSORS!"),
        QStringLiteral("THE TOWER CREW SALUTES!"),
        QStringLiteral("HELMET HAIR INCOMING!"),
        QStringLiteral("ONE HIT SPARED!"),
        QStringLiteral("SAFETY: LEVEL UP!"),
        QStringLiteral("HARNESS NEXT!"),
        QStringLiteral("DROP-TESTED!"),
        QStringLiteral("THE HAT OF RESPONSIBILITY!"),
        QStringLiteral("SAFE AND SOUND!"),
        QStringLiteral("BUMP CAP UPGRADED!")
    };
    return list;
}

// the despiking filter
const QStringList& filterPops()
{
    static const QStringList list {
        QStringLiteral("DESPIKING FILTER ARMED!"),
        QStringLiteral("PRESS X TO DESPIKE!"),
        QStringLiteral("FILTER LOADED!"),
        QStringLiteral("QC ON DEMAND!"),
        QStringLiteral("MEDIAN FILTER READY!"),
        QStringLiteral("VICKERS AND MAHRT, ENGAGED!"),
        QStringLiteral("SIGMA THRESHOLD SET!"),
        QStringLiteral("SPIKES BEWARE!"),
        QStringLiteral("THE FILTER IS HOT!"),
        QStringLiteral("NOW THROWING QC!"),
        QStringLiteral("OUTLIER LAUNCHER!"),
        QStringLiteral("HIGH-PASS MODE!"),
        QStringLiteral("REMOVE ON SIGHT!"),
        QStringLiteral("THE SCRIPT IS RUNNING!"),
        QStringLiteral("FILTER CALIBRATED!"),
        QStringLiteral("FIRE AT WILL (X)!"),
        QStringLiteral("DESPIKE MODE!"),
        QStringLiteral("PULSES CHARGED!"),
        QStringLiteral("THE HAMPEL FILTER AWAKENS!"),
        QStringLiteral("DATA CLEANING, MOBILE!"),
        QStringLiteral("PORTABLE QUALITY CONTROL!"),
        QStringLiteral("FLAGGING GUN!"),
        QStringLiteral("SPIKE REMOVAL, HANDHELD!"),
        QStringLiteral("THE FILTER IS YOURS!"),
        QStringLiteral("ARMED AND DESPIKY!"),
        QStringLiteral("QC BOLTS READY!"),
        QStringLiteral("REVIEWERS, TAKE COVER!"),
        QStringLiteral("SPECTRAL WEAPON!"),
        QStringLiteral("LOW-PASS, HIGH-DAMAGE!"),
        QStringLiteral("THE OUTLIERS TREMBLE!")
    };
    return list;
}

// the coffee
const QStringList& coffeePops()
{
    static const QStringList list {
        QStringLiteral("COFFEE!"),
        QStringLiteral("CAFFEINATED!"),
        QStringLiteral("INVINCIBLE FOR 8 SECONDS!"),
        QStringLiteral("FIELD COFFEE: STRONG!"),
        QStringLiteral("THERMOS FOUND!"),
        QStringLiteral("DOUBLE ESPRESSO!"),
        QStringLiteral("BREW-POWERED!"),
        QStringLiteral("THE HUT COFFEE!"),
        QStringLiteral("JITTERS ENGAGED!"),
        QStringLiteral("NOTHING CAN STOP YOU NOW!"),
        QStringLiteral("CAFFEINE FLUX: MAXIMUM!"),
        QStringLiteral("8 SECONDS OF GLORY!"),
        QStringLiteral("THE MAGIC BEANS!"),
        QStringLiteral("INSTANT, BUT WORKS!"),
        QStringLiteral("COFFEE BREAK... NOT!"),
        QStringLiteral("HYPERCAFFEINATED!"),
        QStringLiteral("THE TECHNICIAN'S SECRET!"),
        QStringLiteral("FUEL FOR FIELDWORK!"),
        QStringLiteral("STILL WARM!"),
        QStringLiteral("BLACK, NO SUGAR!"),
        QStringLiteral("SPEED BOOST!"),
        QStringLiteral("THE MORNING BREW!"),
        QStringLiteral("COFFEE BEFORE QC!"),
        QStringLiteral("THE GRAD STUDENT SPECIAL!"),
        QStringLiteral("CAFFEINE SPIKE (THE GOOD KIND)!"),
        QStringLiteral("UNSTOPPABLE!"),
        QStringLiteral("JAVA ACQUIRED!"),
        QStringLiteral("PERCOLATED POWER!"),
        QStringLiteral("THE CUP OF INVINCIBILITY!"),
        QStringLiteral("REFILL!")
    };
    return list;
}

// a hard hat or filter knocked off
const QStringList& hurtPops()
{
    static const QStringList list {
        QStringLiteral("OUCH!"),
        QStringLiteral("HAT LOST!"),
        QStringLiteral("THAT HURT!"),
        QStringLiteral("SAFETY INCIDENT!"),
        QStringLiteral("INCIDENT REPORT REQUIRED!"),
        QStringLiteral("PPE DAMAGED!"),
        QStringLiteral("CAREFUL!"),
        QStringLiteral("DOWNGRADED!"),
        QStringLiteral("NEAR MISS!"),
        QStringLiteral("CLOSE ONE!"),
        QStringLiteral("THE HAT TOOK IT!"),
        QStringLiteral("FILTER DROPPED!"),
        QStringLiteral("BACK TO BASICS!"),
        QStringLiteral("THAT'LL BRUISE!"),
        QStringLiteral("STILL STANDING!"),
        QStringLiteral("ONE MORE AND YOU'RE OUT!"),
        QStringLiteral("LESSON LEARNED!"),
        QStringLiteral("THE SAFETY OFFICER SIGHS!"),
        QStringLiteral("WATCH OUT!"),
        QStringLiteral("HELMET SACRIFICED!"),
        QStringLiteral("SHAKEN, NOT STIRRED!"),
        QStringLiteral("SCRATCHED!"),
        QStringLiteral("BUMPED!"),
        QStringLiteral("THAT WAS A WARNING!"),
        QStringLiteral("STRIKE ONE!"),
        QStringLiteral("ARMOUR GONE!"),
        QStringLiteral("SMALL AGAIN!"),
        QStringLiteral("DEMOTED!"),
        QStringLiteral("FIRST AID KIT, PLEASE!"),
        QStringLiteral("DUCK NEXT TIME!")
    };
    return list;
}

// a hundred good half-hours: one more life
const QStringList& oneUpPops()
{
    static const QStringList list {
        QStringLiteral("1UP!"),
        QStringLiteral("EXTRA LIFE!"),
        QStringLiteral("CONTRACT EXTENDED!"),
        QStringLiteral("FUNDING RENEWED!"),
        QStringLiteral("ANOTHER FIELD SEASON!"),
        QStringLiteral("ONE MORE TRY!"),
        QStringLiteral("POSTDOC GRANTED!"),
        QStringLiteral("BACKUP TECHNICIAN!"),
        QStringLiteral("SPARE SONIC!"),
        QStringLiteral("THE GRANT CAME THROUGH!"),
        QStringLiteral("REPLACEMENT DEPLOYED!"),
        QStringLiteral("A SECOND CHANCE!"),
        QStringLiteral("NO-COST EXTENSION!"),
        QStringLiteral("LIFE +1!"),
        QStringLiteral("THE PI BELIEVES IN YOU!"),
        QStringLiteral("SABBATICAL EARNED!"),
        QStringLiteral("REDUNDANCY ACHIEVED!"),
        QStringLiteral("100 HALF-HOURS: REWARDED!"),
        QStringLiteral("THE ARCHIVE THANKS YOU!"),
        QStringLiteral("BONUS LIFE!"),
        QStringLiteral("TENURE TRACK!"),
        QStringLiteral("A NEW MAST!"),
        QStringLiteral("RESPAWN TOKEN!"),
        QStringLiteral("HIRED AGAIN!"),
        QStringLiteral("STILL IN THE PROJECT!"),
        QStringLiteral("COVERAGE PAYS OFF!"),
        QStringLiteral("THE PROJECT LIVES ON!"),
        QStringLiteral("EXTRA CONTINUE!"),
        QStringLiteral("THE REVIEW PANEL APPROVED!"),
        QStringLiteral("ONE MORE LIFE, NO PAPERWORK!")
    };
    return list;
}

// the backup station halfway along
const QStringList& checkpointPops()
{
    static const QStringList list {
        QStringLiteral("BACKUP SAVED!"),
        QStringLiteral("CHECKPOINT!"),
        QStringLiteral("HALFWAY THERE!"),
        QStringLiteral("DATA BACKED UP!"),
        QStringLiteral("PROGRESS SYNCHRONISED!"),
        QStringLiteral("SAVED TO THE SERVER!"),
        QStringLiteral("MIRRORED!"),
        QStringLiteral("SNAPSHOT TAKEN!"),
        QStringLiteral("FIRST HALF ARCHIVED!"),
        QStringLiteral("RESTORE POINT CREATED!"),
        QStringLiteral("THE BACKUP STATION WAVES!"),
        QStringLiteral("COPIED TO THE CLOUD!"),
        QStringLiteral("SAFE COPY!"),
        QStringLiteral("MID-WEEK UPLOAD!"),
        QStringLiteral("REDUNDANT STORAGE!"),
        QStringLiteral("HALF A WEEK SECURED!"),
        QStringLiteral("NO GOING BACK NOW!"),
        QStringLiteral("THE LAPTOP SURVIVED!"),
        QStringLiteral("USB STICK FILLED!"),
        QStringLiteral("DAY 4: SAVED!"),
        QStringLiteral("SECOND COPY MADE!"),
        QStringLiteral("THE RAID ARRAY HUMS!"),
        QStringLiteral("BACKED UP, FOR ONCE!"),
        QStringLiteral("THE IT DEPARTMENT IS PROUD!"),
        QStringLiteral("SAVE GAME!"),
        QStringLiteral("HALF THE FLUXES ARE SAFE!"),
        QStringLiteral("CHECKSUM WRITTEN!"),
        QStringLiteral("THE BACKUP TAPE SPINS!"),
        QStringLiteral("RESPAWN POINT SET!"),
        QStringLiteral("ONWARDS!")
    };
    return list;
}

// at the foot of the tower
const QStringList& flagPops()
{
    static const QStringList list {
        QStringLiteral("DATA SUBMITTED!"),
        QStringLiteral("UPLOADED TO THE ARCHIVE!"),
        QStringLiteral("THE WEEK IS IN!"),
        QStringLiteral("FLUXNET RECEIVED IT!"),
        QStringLiteral("ICOS CLASS 1!"),
        QStringLiteral("SUBMISSION CONFIRMED!"),
        QStringLiteral("THE FLAG IS DOWN!"),
        QStringLiteral("QC 0 ACHIEVED!"),
        QStringLiteral("DEADLINE MET!"),
        QStringLiteral("THE TOWER IS YOURS!"),
        QStringLiteral("DATA PAPER: READY!"),
        QStringLiteral("SENT TO THE PI!"),
        QStringLiteral("ARCHIVED FOREVER!"),
        QStringLiteral("THE WEEK IS PROCESSED!"),
        QStringLiteral("LEVEL 2 COMPLETE!"),
        QStringLiteral("THE FTP SAYS 226!"),
        QStringLiteral("CARBON BALANCE CLOSED!"),
        QStringLiteral("THE LOGGER HUT WELCOMES YOU!"),
        QStringLiteral("MISSION ACCOMPLISHED!"),
        QStringLiteral("THE FUNDER IS HAPPY!"),
        QStringLiteral("DOI MINTED!"),
        QStringLiteral("THE FLUXES ARE HOME!"),
        QStringLiteral("TIME FOR A FIELD BEER!"),
        QStringLiteral("WEEK COMPLETE!"),
        QStringLiteral("THE TOWER CLIMB WAS WORTH IT!"),
        QStringLiteral("ALL HALF-HOURS ACCOUNTED FOR!"),
        QStringLiteral("THE PRINCESS IS IN ANOTHER TOWER!"),
        QStringLiteral("CHECK THE INBOX: ACCEPTED!"),
        QStringLiteral("PROCESSING DONE!"),
        QStringLiteral("SUBMITTED, AT LAST!")
    };
    return list;
}

// the level card after falling into a pit
const QStringList& pitDeathLines()
{
    static const QStringList list {
        QStringLiteral("Lost in a gap. The gap-filler will invent you."),
        QStringLiteral("You fell into the missing data. It does not give anything back."),
        QStringLiteral("u*-filtered."),
        QStringLiteral("You are now -9999."),
        QStringLiteral("The power cut took you with it."),
        QStringLiteral("That gap was longer than it looked. They always are."),
        QStringLiteral("Into the void where the modem's data go."),
        QStringLiteral("You became a NaN."),
        QStringLiteral("The logger was full, and so was the pit."),
        QStringLiteral("Marginal distribution sampling could not save you."),
        QStringLiteral("You fell through the night-time filter."),
        QStringLiteral("Missing, presumed gap-filled."),
        QStringLiteral("The data went missing, and so did you."),
        QStringLiteral("A drop-out. A literal one."),
        QStringLiteral("The SD card is blank, and so is your record."),
        QStringLiteral("You jumped short. The time series did not."),
        QStringLiteral("Somewhere below, a stack of missing half-hours welcomes you."),
        QStringLiteral("The gap was u*-filtered. You were not u*-proof."),
        QStringLiteral("Down the hole with the battery that died."),
        QStringLiteral("You are now part of the coverage statistics."),
        QStringLiteral("The look-up table has no entry for you."),
        QStringLiteral("Your half-hour has been flagged as unrecoverable."),
        QStringLiteral("Even the neural network cannot interpolate you."),
        QStringLiteral("The mice ate the cable. Then you fell in."),
        QStringLiteral("Gap length: one technician."),
        QStringLiteral("You have been excluded from the annual sum."),
        QStringLiteral("That is not how gap-filling works."),
        QStringLiteral("Fell into July. July has a lot of gaps."),
        QStringLiteral("A hole in the record, and now a hole in your lives."),
        QStringLiteral("The pit was missing data. Now so is your character.")
    };
    return list;
}

// the level card after meeting a foe without a hat
const QStringList& foeDeathLines()
{
    static const QStringList list {
        QStringLiteral("Reviewer 2 recommended rejection."),
        QStringLiteral("Advected away by a puff of somebody else's CO2."),
        QStringLiteral("The methane got you. It always does, eventually."),
        QStringLiteral("Rejected without review."),
        QStringLiteral("You were flagged as an outlier."),
        QStringLiteral("Desk-rejected."),
        QStringLiteral("The reviewer wanted more data. You were the data."),
        QStringLiteral("Ebullition: 1, technician: 0."),
        QStringLiteral("Lateral advection carried you out of the footprint."),
        QStringLiteral("You should have jumped on it. That is the whole game."),
        QStringLiteral("Major revisions. Start again."),
        QStringLiteral("The storage term stored you."),
        QStringLiteral("The comments were too many. You were too few."),
        QStringLiteral("Bubbled."),
        QStringLiteral("A hard hat would have helped. Just saying."),
        QStringLiteral("Out of scope for this journal."),
        QStringLiteral("The cold pool swallowed you whole."),
        QStringLiteral("You failed the stationarity test."),
        QStringLiteral("Reviewer 2 has no further questions."),
        QStringLiteral("Sent back for resubmission."),
        QStringLiteral("You met the drainage flow. The drainage flow won."),
        QStringLiteral("Methane: one more reason to fear wetlands."),
        QStringLiteral("The reviewer said your jump was not novel."),
        QStringLiteral("Respawning with major corrections."),
        QStringLiteral("You were despiked."),
        QStringLiteral("That puff was 800 ppm of bad news."),
        QStringLiteral("Rejected: insufficient jumping."),
        QStringLiteral("The bubble burst. On you."),
        QStringLiteral("Reviewer 2 is still walking. You are not."),
        QStringLiteral("Advection: the night-time menace, now with your name on it.")
    };
    return list;
}

// on the pause overlay
const QStringList& pauseLines()
{
    static const QStringList list {
        QStringLiteral("Coffee break."),
        QStringLiteral("The logger is buffering."),
        QStringLiteral("The fluxes will wait. The deadline will not."),
        QStringLiteral("Time out for a quick calibration."),
        QStringLiteral("Paused, like a modem waiting for signal."),
        QStringLiteral("Even eddies need a rest."),
        QStringLiteral("The data are not going anywhere. Probably."),
        QStringLiteral("Lunch in the field hut."),
        QStringLiteral("Somebody unplugged the logger."),
        QStringLiteral("Stretch your legs. The tower is still there."),
        QStringLiteral("A moment of stationarity."),
        QStringLiteral("Paused for the safety briefing."),
        QStringLiteral("The averaging period is on hold."),
        QStringLiteral("Checking emails, briefly. Very briefly."),
        QStringLiteral("Hold on, the battery is changing."),
        QStringLiteral("Time stands still. The flux does not."),
        QStringLiteral("Waiting for the rain to stop."),
        QStringLiteral("The boundary layer holds its breath."),
        QStringLiteral("A short break for quality control."),
        QStringLiteral("Paused. The cows are crossing."),
        QStringLiteral("The flux tower is patient."),
        QStringLiteral("Taking a reading by hand."),
        QStringLiteral("Re-zeroing the analyser."),
        QStringLiteral("Downloading the card, please wait."),
        QStringLiteral("The deadline clock has stopped, for now."),
        QStringLiteral("Even Reviewer 2 takes weekends."),
        QStringLiteral("Paused for a firmware update."),
        QStringLiteral("Catching your breath at the backup station."),
        QStringLiteral("The wind has stopped. So have you."),
        QStringLiteral("Out of office.")
    };
    return list;
}

// the italic line under the result
const QStringList& resultTags()
{
    static const QStringList list {
        QStringLiteral("Somewhere, a flux tower is quietly proud of you."),
        QStringLiteral("The week is over. Next week starts on Monday, with new gaps."),
        QStringLiteral("Your annual sum is a little more certain now."),
        QStringLiteral("The eddies have been navigated. Mostly."),
        QStringLiteral("No technicians were permanently harmed in this run."),
        QStringLiteral("The data are submitted. The paper is not. Back to work."),
        QStringLiteral("Every gap you jumped is one less for the gap-filler."),
        QStringLiteral("Reviewer 2 will be back for the revised version."),
        QStringLiteral("The boundary layer is calm again, until tomorrow afternoon."),
        QStringLiteral("Remember: the CO2 is high at night, low by day, and the gaps are everywhere."),
        QStringLiteral("The flag is down, the hut is warm, and the coffee is cold."),
        QStringLiteral("Another week of fluxes, another week of field boots."),
        QStringLiteral("The time lag of the sampling tubes was within specification."),
        QStringLiteral("The methane bubbles will keep bubbling. That is what they do."),
        QStringLiteral("Data coverage is a state of mind."),
        QStringLiteral("Somewhere a postdoc is plotting your run as a cumulative sum."),
        QStringLiteral("Your footprint was 100 % inside the target ecosystem."),
        QStringLiteral("The night-time advection remains an open research question."),
        QStringLiteral("Navigating the fluxes: harder than it looks in the methods section."),
        QStringLiteral("The tower crew is buying the first round."),
        QStringLiteral("This run has been archived with DOI 10.0000/please-go-back-to-work."),
        QStringLiteral("The fluxes are processed. Your inbox is not."),
        QStringLiteral("All good things come in half-hourly averages."),
        QStringLiteral("The energy balance still does not close. It never will."),
        QStringLiteral("Your despiking filter has been returned to the equipment room."),
        QStringLiteral("The eddy covariance method thanks you for your service."),
        QStringLiteral("The u* threshold remains unimpressed."),
        QStringLiteral("You have been added to the acknowledgements."),
        QStringLiteral("The next week of data has already started arriving."),
        QStringLiteral("Back to the real fluxes, which are less forgiving.")
    };
    return list;
}

// added when the run had full coverage or no lives lost
const QStringList& flawlessTemplates()
{
    static const QStringList list {
        QStringLiteral("Not a single life lost. {who} wants to know your secret."),
        QStringLiteral("A flawless week. {place} has never had data this complete."),
        QStringLiteral("Full marks. {tool} could not have done it better."),
        QStringLiteral("Perfect. Reviewer 2 has nothing left to say, which has never happened before."),
        QStringLiteral("Flawless. The data paper practically writes itself."),
        QStringLiteral("No mistakes at all. {who} is framing the cumulative sum."),
        QStringLiteral("A clean run. Even the u* filter is impressed."),
        QStringLiteral("Immaculate. The gap-filler had nothing to do and went home early."),
        QStringLiteral("Perfect coverage, or near enough to fool the reviewers."),
        QStringLiteral("Not a scratch on the hard hat. The safety officer is in tears."),
        QStringLiteral("Flawless. {place} is naming a half-hour after you."),
        QStringLiteral("All lives intact. The field insurance premium just went down."),
        QStringLiteral("A textbook run. It will be in the next edition of the textbook."),
        QStringLiteral("Perfect. {who} has asked you to run the next field campaign."),
        QStringLiteral("Unblemished. The quality flags are all zero, and so are your losses."),
        QStringLiteral("No losses. The PI is drafting a nomination letter."),
        QStringLiteral("Clean. Like a sonic after the rain."),
        QStringLiteral("Flawless. The archive curators wept."),
        QStringLiteral("Not one life lost. {tool} wants your autograph."),
        QStringLiteral("A perfect week. The eddies are filing a complaint."),
        QStringLiteral("Zero lives lost. Statistically improbable. Scientifically delightful."),
        QStringLiteral("Immaculate. {place} will remember this week."),
        QStringLiteral("Perfect. Your annual sum has the smallest error bar in history."),
        QStringLiteral("Flawless. The methods section can be one sentence long."),
        QStringLiteral("No mistakes. Reviewer 2 is reconsidering their career."),
        QStringLiteral("A clean sweep. The time series looks better than the real one."),
        QStringLiteral("Flawless. {who} has stopped checking your work."),
        QStringLiteral("Perfect coverage. The FLUXNET team sent a fruit basket."),
        QStringLiteral("No losses. The tower crew has written a song about you."),
        QStringLiteral("Immaculate. Even the advection behaved.")
    };
    return list;
}

// added when the deadline ran out
const QStringList& deadlineTemplates()
{
    static const QStringList list {
        QStringLiteral("The deadline passed somewhere around {place}."),
        QStringLiteral("Out of time. {who} has already emailed twice."),
        QStringLiteral("The deadline won. It usually does."),
        QStringLiteral("Time is up. The data will be submitted next year, with apologies."),
        QStringLiteral("The submission window closed while you were admiring the eddies."),
        QStringLiteral("Too slow. The funding agency has moved on."),
        QStringLiteral("The clock ran out. {tool} would have been quicker, but only just."),
        QStringLiteral("Deadline missed. The extension request is already drafted."),
        QStringLiteral("You ran out of time, which is the most realistic part of this game."),
        QStringLiteral("The deadline was unreasonable. You were also slow."),
        QStringLiteral("Time over. The flux tower is still waiting, patiently."),
        QStringLiteral("Late again. {who} is not surprised."),
        QStringLiteral("The report was due yesterday. So was the run."),
        QStringLiteral("Out of time. Next time, fewer coffee breaks."),
        QStringLiteral("The deadline came and went, like a cold front."),
        QStringLiteral("Time is up. The tower's flag remains stubbornly up."),
        QStringLiteral("Deadline exceeded. {place} has started without you."),
        QStringLiteral("The clock beat you. The clock always beats you."),
        QStringLiteral("You missed the deadline by a week of fluxes."),
        QStringLiteral("Time out. The reviewers have gone on holiday."),
        QStringLiteral("The deadline was a suggestion. A firm one."),
        QStringLiteral("Out of time, but with excellent coverage of the first few days."),
        QStringLiteral("The submission portal closed with a polite but final error."),
        QStringLiteral("Late. {who} has rescheduled the meeting to discuss it."),
        QStringLiteral("Time ran out somewhere between the eddies and the rain."),
        QStringLiteral("Deadline missed. At least the data are safe on the backup station."),
        QStringLiteral("The deadline has been extended. Just kidding."),
        QStringLiteral("You took the scenic route. The deadline did not."),
        QStringLiteral("Too late for this year's synthesis paper."),
        QStringLiteral("The clock says no. The tower says maybe next time.")
    };
    return list;
}

// across the top on entering a turbulence zone
const QStringList& turbulenceBanners()
{
    static const QStringList list {
        QStringLiteral("CONVECTIVE BOUNDARY LAYER AHEAD"),
        QStringLiteral("HIGH TURBULENCE: HOLD ON"),
        QStringLiteral("GUSTS! u* RISING"),
        QStringLiteral("THE EDDIES ARE AWAKE"),
        QStringLiteral("WELL-MIXED AND UNSTABLE"),
        QStringLiteral("TKE WARNING"),
        QStringLiteral("THERMALS DETECTED"),
        QStringLiteral("STRONG MIXING ZONE"),
        QStringLiteral("NEGATIVE OBUKHOV LENGTH AHEAD"),
        QStringLiteral("FREE CONVECTION: BRACE YOURSELF"),
        QStringLiteral("TURBULENT FLUXES INCOMING"),
        QStringLiteral("GUSTY, WITH A CHANCE OF EDDIES"),
        QStringLiteral("THE SONIC IS EXCITED"),
        QStringLiteral("INTEGRAL TURBULENCE CHARACTERISTICS: WILD"),
        QStringLiteral("MIDDAY MIXING"),
        QStringLiteral("z/L < 0, HANG ON"),
        QStringLiteral("COHERENT STRUCTURES AHEAD"),
        QStringLiteral("WIND SHEAR ZONE"),
        QStringLiteral("RIDE THE EDDIES"),
        QStringLiteral("BUOYANCY PRODUCTION: HIGH"),
        QStringLiteral("THE BOUNDARY LAYER BOILS"),
        QStringLiteral("SWEEPS AND EJECTIONS"),
        QStringLiteral("TURBULENCE: FULLY DEVELOPED"),
        QStringLiteral("THERMALS: HOLD JUMP TO RISE"),
        QStringLiteral("FRICTION VELOCITY UP"),
        QStringLiteral("GOOD FOR FLUXES, BAD FOR JUMPING"),
        QStringLiteral("INERTIAL SUBRANGE AHEAD"),
        QStringLiteral("THE WINDSOCK IS HORIZONTAL"),
        QStringLiteral("EDDY COVARIANCE AT WORK"),
        QStringLiteral("UNSTABLE CONDITIONS")
    };
    return list;
}

// thrown upward by an eddy
const QStringList& eddyPops()
{
    static const QStringList list {
        QStringLiteral("WHOOSH!"),
        QStringLiteral("UPDRAFT!"),
        QStringLiteral("EJECTION!"),
        QStringLiteral("CAUGHT AN EDDY!"),
        QStringLiteral("w' > 0!"),
        QStringLiteral("LIFTED!"),
        QStringLiteral("RIDING THE VORTEX!"),
        QStringLiteral("COHERENT STRUCTURE!"),
        QStringLiteral("SPUN UP!"),
        QStringLiteral("TURBULENT TRANSPORT!"),
        QStringLiteral("UP WITH THE SENSIBLE HEAT!"),
        QStringLiteral("CARRIED ALOFT!"),
        QStringLiteral("EDDY-POWERED!"),
        QStringLiteral("VERTICAL FLUX: YOU!"),
        QStringLiteral("SWIRL!"),
        QStringLiteral("FLUNG!"),
        QStringLiteral("THE EDDY LIKES YOU!"),
        QStringLiteral("POSITIVE COVARIANCE!"),
        QStringLiteral("WHEEE!"),
        QStringLiteral("CONVECTED!"),
        QStringLiteral("BUOYANT!"),
        QStringLiteral("SHEAR BOOST!"),
        QStringLiteral("UPWARD TRANSPORT!"),
        QStringLiteral("THE BIG EDDY!"),
        QStringLiteral("RECIRCULATED!"),
        QStringLiteral("CORRELATED WITH w'!"),
        QStringLiteral("AIRBORNE!"),
        QStringLiteral("THERMALLY ASSISTED!"),
        QStringLiteral("TOSSED!"),
        QStringLiteral("SPINNING!")
    };
    return list;
}

// through a sampling tube; %1 is the time lag in seconds
const QStringList& tubePops()
{
    static const QStringList list {
        QStringLiteral("TIME LAG: %1 s"),
        QStringLiteral("τ = %1 s"),
        QStringLiteral("THROUGH THE INTAKE! (%1 s)"),
        QStringLiteral("SAMPLED! LAG %1 s"),
        QStringLiteral("%1 s THROUGH THE TUBE!"),
        QStringLiteral("CLOSED-PATH TRAVEL: %1 s"),
        QStringLiteral("CROSS-CORRELATION PEAK: %1 s"),
        QStringLiteral("PUMPED THROUGH IN %1 s!"),
        QStringLiteral("LAG COMPENSATED: %1 s"),
        QStringLiteral("DELIVERED! τ = %1 s"),
        QStringLiteral("TUBE FLOW OK, %1 s"),
        QStringLiteral("NOMINAL LAG %1 s"),
        QStringLiteral("ARRIVED AFTER %1 s"),
        QStringLiteral("THE PUMP WORKS! (%1 s)"),
        QStringLiteral("%1 s OF TUBE ATTENUATION"),
        QStringLiteral("SHORTCUT! LAG %1 s"),
        QStringLiteral("SPECTRAL LOSS ACCEPTED, %1 s"),
        QStringLiteral("THROUGH THE RAIN CAP! %1 s"),
        QStringLiteral("COVARIANCE MAXIMISED AT %1 s"),
        QStringLiteral("SAMPLE LINE: %1 s"),
        QStringLiteral("FLUSHED THROUGH IN %1 s!"),
        QStringLiteral("THE LAG WINDOW SAYS %1 s"),
        QStringLiteral("TUBE TRANSIT %1 s"),
        QStringLiteral("WARP! (LAG %1 s)"),
        QStringLiteral("SYNCHRONISED: %1 s"),
        QStringLiteral("FROM INLET TO CELL: %1 s"),
        QStringLiteral("%1 s, WITHIN SPEC!"),
        QStringLiteral("LAG DETECTED: %1 s"),
        QStringLiteral("DELAYED BUT DELIVERED: %1 s"),
        QStringLiteral("PIPED! τ = %1 s")
    };
    return list;
}

// above the player on walking into a shower
const QStringList& rainPops()
{
    static const QStringList list {
        QStringLiteral("RAIN! MIND THE SLIPPERY TRACE!"),
        QStringLiteral("WET SONIC!"),
        QStringLiteral("PRECIPITATION FLAG!"),
        QStringLiteral("THE OPEN PATH IS WET!"),
        QStringLiteral("SLIPPERY WHEN WET!"),
        QStringLiteral("SHOWER INCOMING!"),
        QStringLiteral("RAIN CAP ON!"),
        QStringLiteral("THE TRANSDUCERS ARE DRIPPING!"),
        QStringLiteral("SIGNAL STRENGTH DROPPING!"),
        QStringLiteral("AFTERNOON THUNDERSTORM!"),
        QStringLiteral("THE RAIN GAUGE TIPS!"),
        QStringLiteral("NO GRIP!"),
        QStringLiteral("CAREFUL, IT'S WET!"),
        QStringLiteral("WIPERS ON!"),
        QStringLiteral("THE IRGA HATES THIS!"),
        QStringLiteral("DATA FLAGGED: RAIN!"),
        QStringLiteral("PUDDLES!"),
        QStringLiteral("CONVECTIVE SHOWER!"),
        QStringLiteral("SLIDING!"),
        QStringLiteral("LATENT HEAT, LITERALLY!"),
        QStringLiteral("SOAKED!"),
        QStringLiteral("SPLASH ZONE!"),
        QStringLiteral("RAINY HALF-HOURS!"),
        QStringLiteral("THE MIRRORS FOG UP!"),
        QStringLiteral("LOW AGC, HIGH DRAMA!"),
        QStringLiteral("STOP EARLY: IT'S SLIPPERY!"),
        QStringLiteral("WET BULB, WET BOOTS!"),
        QStringLiteral("THE HUT ROOF LEAKS!"),
        QStringLiteral("DRIZZLE ALERT!"),
        QStringLiteral("THE SKY OPENS!")
    };
    return list;
}

// across the top when the night sets in
const QStringList& nightLines()
{
    static const QStringList list {
        QStringLiteral("NIGHT: THE STABLE LAYER SETTLES"),
        QStringLiteral("NIGHTFALL: u* BELOW THRESHOLD"),
        QStringLiteral("STABLE CONDITIONS: VISIBILITY DOWN"),
        QStringLiteral("THE BOUNDARY LAYER COLLAPSES"),
        QStringLiteral("NIGHT-TIME ADVECTION WARNING"),
        QStringLiteral("COLD AIR POOLING"),
        QStringLiteral("THE MIST ROLLS IN"),
        QStringLiteral("DECOUPLED FROM THE SURFACE"),
        QStringLiteral("z/L > 0: QUIET AND DARK"),
        QStringLiteral("RESPIRATION HOURS"),
        QStringLiteral("THE PITS ARE DARKER AT NIGHT"),
        QStringLiteral("INTERMITTENT TURBULENCE, MOSTLY NOT"),
        QStringLiteral("NOCTURNAL JET OVERHEAD"),
        QStringLiteral("THE NIGHT SHIFT BEGINS"),
        QStringLiteral("STRATIFIED AND SPOOKY"),
        QStringLiteral("LOW TURBULENCE, LOW VISIBILITY"),
        QStringLiteral("THE u* FILTER IS HUNGRY TONIGHT"),
        QStringLiteral("DRAINAGE FLOWS AHEAD"),
        QStringLiteral("RADIATIVE COOLING IN PROGRESS"),
        QStringLiteral("THE STARS ARE OUT, THE DATA ARE NOT"),
        QStringLiteral("NIGHT: WATCH FOR ADVECTED CO2"),
        QStringLiteral("THE INVERSION TIGHTENS"),
        QStringLiteral("DEW ON THE SENSORS"),
        QStringLiteral("CALM, COLD AND GAPPY"),
        QStringLiteral("THE ECOSYSTEM EXHALES"),
        QStringLiteral("GRAVITY WAVES, PROBABLY"),
        QStringLiteral("STORAGE BUILDS UNDER THE CANOPY"),
        QStringLiteral("NIGHT-TIME: HERE BE GAPS"),
        QStringLiteral("THE STABLE BOUNDARY LAYER"),
        QStringLiteral("DARKNESS AND RESPIRATION")
    };
    return list;
}

// under a cleared level; {level}, {site}, {coverage} and {lives} are filled in
const QStringList& levelClearedLines()
{
    static const QStringList list {
        QStringLiteral("Level {level} is in the archive. {site} will be in the next synthesis paper."),
        QStringLiteral("{site} submitted with {coverage} coverage. The next tower is already waiting."),
        QStringLiteral("The data from {site} are in. The data from the next site are not. Yet."),
        QStringLiteral("Level {level} done. Somewhere, a postdoc is plotting your cumulative sum."),
        QStringLiteral("{site}: processed, quality-controlled, submitted. Next."),
        QStringLiteral("The tower at {site} lowers its flag. Another one raises its own."),
        QStringLiteral("Level {level} cleared with {lives} lost. The field season goes on."),
        QStringLiteral("One site down. FLUXNET has many more."),
        QStringLiteral("The {site} week is safe on the server. Pack the van."),
        QStringLiteral("{coverage} coverage at {site}. The next site has heard about you."),
        QStringLiteral("Level {level} is archived with a DOI. The next one has a deadline."),
        QStringLiteral("You leave {site} with muddy boots and a complete week."),
        QStringLiteral("The data logger at {site} waves goodbye."),
        QStringLiteral("Level {level}: done. The funding agency asks what is next. This is next."),
        QStringLiteral("{site} is filed. The next tower is taller, the gaps are wider."),
        QStringLiteral("Another week, another tower, another flag down."),
        QStringLiteral("The reviewers at {site} have been dealt with. New ones await."),
        QStringLiteral("You conquered level {level}. Level {level} would like to apologise."),
        QStringLiteral("{site} is in the bag, with {coverage} of its half-hours."),
        QStringLiteral("The PI is pleased with {site}. The PI has another site in mind."),
        QStringLiteral("Level {level} cleared. The van is fuelled for the next site."),
        QStringLiteral("{site}: done. The eddies there will tell stories about you."),
        QStringLiteral("The cumulative sum of {site} looks respectable. On to the next."),
        QStringLiteral("You handed in {site} on time. That never happens."),
        QStringLiteral("Level {level} is behind you, and so is its weather."),
        QStringLiteral("The data from {site} survived. So did you, mostly."),
        QStringLiteral("The {site} tower crew is buying the first round. You have no time to drink it."),
        QStringLiteral("Level {level} cleared. Your inbox has a new field campaign in it."),
        QStringLiteral("{site} is complete. The network map just got one dot greener."),
        QStringLiteral("Onwards: {site} was only the beginning.")
    };
    return list;
}

// while the next level loads: a taste of what is coming
const QStringList& nextLevelLines()
{
    static const QStringList list {
        QStringLiteral("Loading the next site's raw data..."),
        QStringLiteral("Reviewer 2 has been promoted to editor..."),
        QStringLiteral("Widening the gaps a little..."),
        QStringLiteral("Raising the spikes a little more..."),
        QStringLiteral("Stirring up the boundary layer..."),
        QStringLiteral("Booking flights to a new field site..."),
        QStringLiteral("Packing the van with spare sonics..."),
        QStringLiteral("Asking the methane to bubble faster..."),
        QStringLiteral("Shortening the deadline, as is tradition..."),
        QStringLiteral("Calibrating a fresh gas analyser..."),
        QStringLiteral("Unrolling a longer week of data..."),
        QStringLiteral("Teaching the puffs of CO2 to fly faster..."),
        QStringLiteral("Making the platforms less stationary..."),
        QStringLiteral("Finding a site with worse weather..."),
        QStringLiteral("Sharpening the outliers..."),
        QStringLiteral("Hiding the coffee more carefully..."),
        QStringLiteral("Briefing the next tower crew..."),
        QStringLiteral("Increasing the friction velocity..."),
        QStringLiteral("Scheduling more power cuts..."),
        QStringLiteral("Recruiting Reviewer 3..."),
        QStringLiteral("Tilting the sonic slightly..."),
        QStringLiteral("Lengthening the sampling tubes..."),
        QStringLiteral("Warning the logger about you..."),
        QStringLiteral("Rolling a new season..."),
        QStringLiteral("Choosing a new time zone..."),
        QStringLiteral("Downloading another week, slowly..."),
        QStringLiteral("Re-zeroing the analyser for the next site..."),
        QStringLiteral("Drawing up the next risk assessment..."),
        QStringLiteral("Feeding the eddies..."),
        QStringLiteral("Mixing a fresh boundary layer...")
    };
    return list;
}

// added to the rank for a run that cleared levels; {levels}, {level},
// {site} and {firstsite} are filled in
const QStringList& levelsTemplates()
{
    static const QStringList list {
        QStringLiteral("{levels} cleared, from {firstsite} to {site}."),
        QStringLiteral("The run took in {levels}, starting at {firstsite}."),
        QStringLiteral("{levels} behind you; {site} was the last to see you."),
        QStringLiteral("From {firstsite} to {site}: {levels} in one field season."),
        QStringLiteral("You made it through {levels} before {site} had the last word."),
        QStringLiteral("{levels} cleared. {firstsite} seems a long time ago."),
        QStringLiteral("A tour of {levels}, from {firstsite} onwards."),
        QStringLiteral("{levels} cleared. The network map remembers your route."),
        QStringLiteral("You reached level {level}, by way of {levels}."),
        QStringLiteral("{levels} archived, {firstsite} first and {site} last."),
        QStringLiteral("{levels} in the bag. The van is now mostly mud."),
        QStringLiteral("The {levels} you cleared are going into a synthesis paper."),
        QStringLiteral("{firstsite}, then onwards: {levels} in all."),
        QStringLiteral("The run stopped at level {level}, after {levels}."),
        QStringLiteral("{levels} cleared, and {site} still talks about you."),
        QStringLiteral("{levels} done: a field season to remember."),
        QStringLiteral("Your road ran from {firstsite} to {site}, {levels} long."),
        QStringLiteral("{levels} cleared. The funding agency would like a progress report."),
        QStringLiteral("You saw {levels} through, then {site} saw you off."),
        QStringLiteral("{levels} in the archive, all with your name on them."),
        QStringLiteral("{levels} cleared. Each tower has a story about you."),
        QStringLiteral("From {firstsite} to level {level}: {levels}."),
        QStringLiteral("{levels} completed. The network coordinator is impressed."),
        QStringLiteral("The run covered {levels}, and quite a few time zones."),
        QStringLiteral("{levels} cleared: more sites than most PhD theses."),
        QStringLiteral("{levels} behind you, from {firstsite} to wherever {site} is."),
        QStringLiteral("The field season ran for {levels}. {site} was its last stop."),
        QStringLiteral("{levels} cleared, which is {levels} more than Reviewer 2 has visited."),
        QStringLiteral("A run of {levels}, starting where the sun rose over {firstsite}."),
        QStringLiteral("{levels} cleared. The towers will miss you.")
    };
    return list;
}

// the site's own dangers, each named the first time it shows in a level
enum Danger { DangerCones, DangerRocks, DangerIce, DangerMidges, DangerCows, DangerTractor, DangerCount };

const QStringList& cowPops()
{
    static const QStringList list {
        QStringLiteral("MOO-VED!"),
        QStringLiteral("UDDERLY SPRINGY!"),
        QStringLiteral("THE HERD APPROVES!"),
        QStringLiteral("FOOTPRINT: TRAMPLED!"),
        QStringLiteral("METHANE SOURCE: VAULTED!"),
        QStringLiteral("ENTERIC EMISSIONS: AVOIDED!"),
        QStringLiteral("BOVINE BOOST!"),
        QStringLiteral("OVER THE COW!"),
        QStringLiteral("GRAZING INTERRUPTED!"),
        QStringLiteral("MOOVING ON!"),
        QStringLiteral("RUMINANT RECOIL!"),
        QStringLiteral("COW-ABUNGA!"),
        QStringLiteral("THE FARMER WILL HEAR OF THIS!"),
        QStringLiteral("FETCH: NOW A PASTURE!"),
        QStringLiteral("BELL RUNG!"),
        QStringLiteral("HOOVES CLEARED!"),
        QStringLiteral("STEAK-HOLDER ENGAGED!"),
        QStringLiteral("THE COW IS UNIMPRESSED!"),
        QStringLiteral("SPRUNG FROM THE SPOTS!"),
        QStringLiteral("THE TOWER FENCE WAS THERE FOR A REASON!")
    };
    return list;
}

const QStringList& tractorPops()
{
    static const QStringList list {
        QStringLiteral("TRACTOR BEAM!"),
        QStringLiteral("HITCHED A RIDE!"),
        QStringLiteral("OVER THE BONNET!"),
        QStringLiteral("DIESEL DODGED!"),
        QStringLiteral("SOIL COMPACTION: AVOIDED!"),
        QStringLiteral("TRAMLINES CROSSED!"),
        QStringLiteral("HAY THERE!"),
        QStringLiteral("MANAGEMENT EVENT: SURVIVED!"),
        QStringLiteral("FLAGGED IN THE SITE LOG!"),
        QStringLiteral("PLOUGHED THROUGH!"),
        QStringLiteral("TREAD: VAULTED!"),
        QStringLiteral("THE FOOTPRINT IS NOT A ROAD!"),
        QStringLiteral("CAB CLEARED!"),
        QStringLiteral("HARVEST DELAYED!"),
        QStringLiteral("CROP ROTATION!"),
        QStringLiteral("THE FARMER WAVES!"),
        QStringLiteral("EXHAUST PLUME: NOTED!"),
        QStringLiteral("RIGHT OF WAY: CONTESTED!"),
        QStringLiteral("THE TOWER STAYS WHERE IT IS!"),
        QStringLiteral("MOWING CANCELLED!")
    };
    return list;
}

const QStringList& midgePops()
{
    static const QStringList list {
        QStringLiteral("SWATTED!"),
        QStringLiteral("BZZZT!"),
        QStringLiteral("BITE AVOIDED!"),
        QStringLiteral("ONE LESS ITCH!"),
        QStringLiteral("THE SWARM THINS!"),
        QStringLiteral("SPLAT!"),
        QStringLiteral("NO BLOOD SAMPLE TODAY!"),
        QStringLiteral("INSECT IN THE PATH: REMOVED!"),
        QStringLiteral("THE OPEN PATH THANKS YOU!"),
        QStringLiteral("WHINE SILENCED!"),
        QStringLiteral("A FIELD SEASON CLASSIC!"),
        QStringLiteral("MIDGE: DESPIKED!"),
        QStringLiteral("SIGNAL STRENGTH: RESTORED!"),
        QStringLiteral("FLY-BY CANCELLED!"),
        QStringLiteral("UNDERSTOREY RULES!"),
        QStringLiteral("NETTED!"),
        QStringLiteral("ONE DOWN, TEN THOUSAND TO GO!"),
        QStringLiteral("SCRATCH THAT!"),
        QStringLiteral("REPELLED!"),
        QStringLiteral("THE CANOPY WILL SEND MORE!")
    };
    return list;
}

const QStringList& fallPops()
{
    static const QStringList list {
        QStringLiteral("LITTERFALL!"),
        QStringLiteral("MISSED!"),
        QStringLiteral("HEADS UP!"),
        QStringLiteral("THAT WAS CLOSE!"),
        QStringLiteral("GRAVITY: CONFIRMED!"),
        QStringLiteral("NEWTON WAS RIGHT!"),
        QStringLiteral("INCOMING!"),
        QStringLiteral("DUCK!"),
        QStringLiteral("SOMETHING FELL!"),
        QStringLiteral("CHECK THE HARD HAT!"),
        QStringLiteral("NEAR MISS LOGGED!"),
        QStringLiteral("THE SLOPE IS RESTLESS!"),
        QStringLiteral("THUD!"),
        QStringLiteral("FIR ENOUGH!"),
        QStringLiteral("ROCK BOTTOM!"),
        QStringLiteral("LOOK UP!"),
        QStringLiteral("THE CANOPY LETS GO!"),
        QStringLiteral("DOWNWARD FLUX!"),
        QStringLiteral("NOT ON THE SONIC, PLEASE!"),
        QStringLiteral("THE MOUNTAIN SENDS ITS REGARDS!")
    };
    return list;
}

const QStringList& icePops()
{
    static const QStringList list {
        QStringLiteral("ICE!"),
        QStringLiteral("SLIPPERY!"),
        QStringLiteral("FRICTION: LOW!"),
        QStringLiteral("WHEEE!"),
        QStringLiteral("SKATING!"),
        QStringLiteral("ICE PATCH!"),
        QStringLiteral("CAREFUL NOW!"),
        QStringLiteral("ZERO GRIP!"),
        QStringLiteral("FROZEN SOLID!"),
        QStringLiteral("THAW PENDING!"),
        QStringLiteral("SLIDING!"),
        QStringLiteral("HIGH ALBEDO, LOW GRIP!"),
        QStringLiteral("MIND YOUR STEP!"),
        QStringLiteral("COLD FEET!"),
        QStringLiteral("GLIDE PATH!"),
        QStringLiteral("BRAKES: OPTIONAL!"),
        QStringLiteral("FROST HEAVE!"),
        QStringLiteral("THE PISTE IS THAT WAY!"),
        QStringLiteral("SWISS SKATING CHAMPIONSHIPS!"),
        QStringLiteral("STOPPING DISTANCE: GENEROUS!")
    };
    return list;
}

// the first sight of a danger in a level, four for each
const QStringList& dangerBanners(int danger)
{
    static const std::array<QStringList, DangerCount> lines { {
        {   // cones and beechnuts
            QStringLiteral("THE CANOPY IS SHEDDING"),
            QStringLiteral("CONES INCOMING: WATCH FOR SHADOWS"),
            QStringLiteral("BEECHNUT SEASON"),
            QStringLiteral("MIND THE SHADOWS UNDER THE TREES")
        },
        {   // rockfall
            QStringLiteral("ROCKFALL"),
            QStringLiteral("LOOSE ROCK ABOVE: WATCH FOR SHADOWS"),
            QStringLiteral("THE SCREE IS MOVING"),
            QStringLiteral("FALLING ROCKS AHEAD")
        },
        {   // ice
            QStringLiteral("ICE ON THE TRACE"),
            QStringLiteral("SLIPPERY GROUND AHEAD"),
            QStringLiteral("THE MELTWATER HAS FROZEN"),
            QStringLiteral("ICE PATCHES: LOW GRIP")
        },
        {   // midges
            QStringLiteral("MIDGES UNDER THE CANOPY"),
            QStringLiteral("THE UNDERSTOREY IS BUZZING"),
            QStringLiteral("SWARMS AT DUSK"),
            QStringLiteral("BRING THE NET")
        },
        {   // cows
            QStringLiteral("COWS IN THE FOOTPRINT"),
            QStringLiteral("THE HERD IS GRAZING THE FETCH"),
            QStringLiteral("LIVESTOCK ON THE PLOT"),
            QStringLiteral("MIND THE COWS")
        },
        {   // tractors and mowers
            QStringLiteral("TRACTOR IN THE FOOTPRINT"),
            QStringLiteral("MANAGEMENT EVENT IN PROGRESS"),
            QStringLiteral("THE FARMER IS MOWING TODAY"),
            QStringLiteral("HEAVY MACHINERY AHEAD")
        }
    } };
    return lines.at(std::clamp(danger, 0, DangerCount - 1));
}

// a line on the level card for each site, eight each
const QStringList& siteLines(int kind)
{
    static const std::array<QStringList, SiteCount> lines { {
        {   // Laegeren
            QStringLiteral("A 47 m tower above beech and fir on the L\u00e4geren ridge. Up you go."),
            QStringLiteral("Mixed forest on a steep Jura slope: beech, fir, ash, and a lot of storage."),
            QStringLiteral("The fog sits in the valley below. The fluxes are above it, and so are you."),
            QStringLiteral("Measured since 2004, and every half-hour of it wanted back."),
            QStringLiteral("The beeches breathe in by day and out by night. Mind the walls."),
            QStringLiteral("Somebody from the WSL is counting trees. You are counting half-hours."),
            QStringLiteral("Roughness length: considerable. Spikes: plentiful."),
            QStringLiteral("Steep ridge, deep valleys of uptake, tall needles.")
        },
        {   // Davos
            QStringLiteral("Spruce at 1639 m, and one of the longest flux records anywhere: since 1997."),
            QStringLiteral("An ICOS Class 1 station. The standards are high, and so is the tower."),
            QStringLiteral("Snow for half the year, spruce all year round."),
            QStringLiteral("The spruce keeps its needles. It drops its cones instead."),
            QStringLiteral("Cold nights, thin air, and the cold air draining down the valley."),
            QStringLiteral("The cable car is running. The data should be too."),
            QStringLiteral("A quarter of a century of CO2 fluxes, and this week still has gaps."),
            QStringLiteral("Subalpine forest: big swings, tall needles, few gusts.")
        },
        {   // Hoenggerberg
            QStringLiteral("Young trees from near and far, planted to see what tomorrow's forest looks like."),
            QStringLiteral("The Waldlabor's test plantation: four conifers, four broadleaves, one tower."),
            QStringLiteral("The newest forest on the network. Everything is still being calibrated."),
            QStringLiteral("The ETH campus is just over the hill. So is the coffee."),
            QStringLiteral("Saplings in tree guards, and fluxes that grow every year."),
            QStringLiteral("A forest still deciding what it wants to be."),
            QStringLiteral("Close to the city, close to the lab, close to the deadline."),
            QStringLiteral("The trees are short. The needles in the data are not.")
        },
        {   // Alp Weissenstein
            QStringLiteral("Alpine pasture at 1978 m, by the ETH research station."),
            QStringLiteral("The cows come up for the summer. The sonic stays all year."),
            QStringLiteral("Limestone peaks all round, and loose rock on the slopes."),
            QStringLiteral("A short growing season, so every half-hour counts."),
            QStringLiteral("Gusts off the ridge, snow on the peaks, puffs in the valley."),
            QStringLiteral("Measured in summer campaigns from 2006, all year round since 2014."),
            QStringLiteral("Complex terrain: the planar fit gave up."),
            QStringLiteral("Thin air, steep slopes, and drainage flows every night.")
        },
        {   // Chamau
            QStringLiteral("Intensive grassland on the valley floor: six cuts a year, and a tower in the middle."),
            QStringLiteral("Mowing day changed everything. Watch the gaps."),
            QStringLiteral("Flat ground, lush grass, and the Rigi on the horizon."),
            QStringLiteral("The silage is in. The data are not."),
            QStringLiteral("Measured since 2005, cut since long before."),
            QStringLiteral("A grassland week: gusty afternoons and walking reviewers."),
            QStringLiteral("The mower drove through the footprint again."),
            QStringLiteral("Slurry week. The nitrous oxide is excited.")
        },
        {   // Frueebuel
            QStringLiteral("A pre-alpine meadow at 982 m, cut twice a year and grazed in the autumn."),
            QStringLiteral("The cows have been told to stay away from the tower. They have not listened."),
            QStringLiteral("Rolling hills, patches of forest, and an ETH research station."),
            QStringLiteral("Short canopy, long fetch, lively turbulence."),
            QStringLiteral("The fence is for the cows. The cows have other plans."),
            QStringLiteral("Two cuts, one herd, and a lot of Reviewer 2s grazing."),
            QStringLiteral("Rain from the west, fluxes from below."),
            QStringLiteral("The hay is cut, the fluxes are not.")
        },
        {   // Oensingen
            QStringLiteral("Arable land at the foot of the Jura, measured since 2003."),
            QStringLiteral("Winter wheat, then something else: the crop rotation never stops."),
            QStringLiteral("Huge uptake in the growing season, bare soil after the harvest."),
            QStringLiteral("The tractor drove through the footprint again."),
            QStringLiteral("Integrated production, integrated gaps."),
            QStringLiteral("The harvest is in. The data are not."),
            QStringLiteral("The field was ploughed the day after the tower went up."),
            QStringLiteral("A cropland week: management events and very deep valleys.")
        },
        {   // Forel
            QStringLiteral("A dairy farm's fields in Vaud: two years of grass, then maize and wheat."),
            QStringLiteral("The cows eat what grows here. Some come to check on the tower."),
            QStringLiteral("Rows of maize to the horizon, and the Alps behind them."),
            QStringLiteral("The DONA project wants every half-hour. So do you."),
            QStringLiteral("The newest cropland on the network. The farmer is still getting used to it."),
            QStringLiteral("Fertiliser week. The fluxes are excited."),
            QStringLiteral("Grass, maize, wheat, repeat."),
            QStringLiteral("Silage today, data tomorrow.")
        }
    } };
    return lines.at(std::clamp(kind, 0, SiteCount - 1));
}

// the first banner of a level, eight for each season
const QStringList& seasonLines(int season)
{
    static const QList<QStringList> lines {
        {   // spring
            QStringLiteral("SPRING: GREEN-UP IN PROGRESS"),
            QStringLiteral("SPRING: THE UPTAKE IS WAKING UP"),
            QStringLiteral("SPRING: BUDBURST AND BIG GUSTS"),
            QStringLiteral("SPRING: LONGER DAYS, DEEPER VALLEYS"),
            QStringLiteral("SPRING: THE SNOW IS MELTING INTO THE GAPS"),
            QStringLiteral("SPRING: THE CARBON SINK IS OPEN"),
            QStringLiteral("SPRING: FRESH LEAVES, FRESH SPIKES"),
            QStringLiteral("SPRING: THE GROWING SEASON BEGINS")
        },
        {   // summer
            QStringLiteral("SUMMER: PEAK UPTAKE"),
            QStringLiteral("SUMMER: SHORT NIGHTS, DEEP VALLEYS"),
            QStringLiteral("SUMMER: THUNDERSTORMS IN THE AFTERNOON"),
            QStringLiteral("SUMMER: THE CONVECTIVE BOUNDARY LAYER IS HUGE"),
            QStringLiteral("SUMMER: THE ECOSYSTEM IS HUNGRY"),
            QStringLiteral("SUMMER: HEATWAVE WARNING"),
            QStringLiteral("SUMMER: THE LONGEST DAYS OF THE YEAR"),
            QStringLiteral("SUMMER: FULL CANOPY, FULL FLUXES")
        },
        {   // autumn
            QStringLiteral("AUTUMN: SENESCENCE IN PROGRESS"),
            QStringLiteral("AUTUMN: THE UPTAKE IS FADING"),
            QStringLiteral("AUTUMN: FALLING LEAVES, FALLING FLUXES"),
            QStringLiteral("AUTUMN: LONGER NIGHTS, MORE ADVECTION"),
            QStringLiteral("AUTUMN: THE FOG SETTLES IN"),
            QStringLiteral("AUTUMN: HARVEST TIME"),
            QStringLiteral("AUTUMN: THE SOURCE IS WINNING"),
            QStringLiteral("AUTUMN: THE GROWING SEASON ENDS")
        },
        {   // winter
            QStringLiteral("WINTER: LONG NIGHTS, SHALLOW VALLEYS"),
            QStringLiteral("WINTER: THE SONIC HEATERS ARE ON"),
            QStringLiteral("WINTER: RESPIRATION ONLY"),
            QStringLiteral("WINTER: THE BATTERIES DO NOT LIKE THIS"),
            QStringLiteral("WINTER: SNOW ON THE TRANSDUCERS"),
            QStringLiteral("WINTER: THE STABLE LAYER NEVER LEAVES"),
            QStringLiteral("WINTER: THE SHORTEST DAYS OF THE YEAR"),
            QStringLiteral("WINTER: DORMANT, BUT STILL GAPPY")
        }
    };
    return lines.at(std::clamp(season, 0, static_cast<int>(lines.size()) - 1));
}

// above the player on walking into a shower that falls as snow
const QStringList& snowPops()
{
    static const QStringList list {
        QStringLiteral("SNOW! MIND THE ICY TRACE!"),
        QStringLiteral("SNOW ON THE SONIC!"),
        QStringLiteral("ICE ON THE TRANSDUCERS!"),
        QStringLiteral("HEATERS ON!"),
        QStringLiteral("WHITE-OUT!"),
        QStringLiteral("THE IRGA IS FREEZING!"),
        QStringLiteral("SLIPPERY AND COLD!"),
        QStringLiteral("SNOWFALL FLAG!"),
        QStringLiteral("THE SOLAR PANEL IS BURIED!"),
        QStringLiteral("FROST ON THE MIRRORS!"),
        QStringLiteral("SNOWFLAKES IN THE PATH!"),
        QStringLiteral("BLIZZARD HALF-HOURS!"),
        QStringLiteral("THE TOWER IS ICING UP!"),
        QStringLiteral("COLD HANDS, WARM DATA!"),
        QStringLiteral("SKI SEASON!"),
        QStringLiteral("THE BATTERY HATES THIS!"),
        QStringLiteral("SUBLIMATION IN PROGRESS!"),
        QStringLiteral("SNOW DEPTH: RISING!"),
        QStringLiteral("STOP EARLY: IT'S ICY!"),
        QStringLiteral("THE PATH LENGTH IS FROZEN!"),
        QStringLiteral("DRIFTING SNOW!"),
        QStringLiteral("HOAR FROST EVERYWHERE!"),
        QStringLiteral("THE LOGGER HUT IS AN IGLOO!"),
        QStringLiteral("ALBEDO: MAXIMUM!"),
        QStringLiteral("SNOW AT TEN HERTZ!"),
        QStringLiteral("BRRR!"),
        QStringLiteral("WINTER WONDERLAND, POOR DATA!"),
        QStringLiteral("NO GRIP ON THE SNOW!"),
        QStringLiteral("FLAKES ON THE CAMERA!"),
        QStringLiteral("THE SKY IS FALLING, IN FLAKES!")
    };
    return list;
}

// the card after the deadline took a life
const QStringList& deadlineDeathLines()
{
    static const QStringList list {
        QStringLiteral("The deadline passed. You have been given an extension, and one life fewer."),
        QStringLiteral("Out of time. The editor grants two more weeks, of game time."),
        QStringLiteral("The clock ran out. The PI sighed and reset it."),
        QStringLiteral("Deadline missed. Your extension request was approved, at a cost."),
        QStringLiteral("Too slow. The funding agency took a life as a late fee."),
        QStringLiteral("The submission portal closed. It reopened, but it remembers."),
        QStringLiteral("You missed the deadline. Everyone does. Some pay with a life."),
        QStringLiteral("Time is up. The tower waits, a little impatiently."),
        QStringLiteral("The deadline was yesterday. You are now running on the extension."),
        QStringLiteral("The clock beat you. The clock always beats you."),
        QStringLiteral("Late again. The report is due, now with less time."),
        QStringLiteral("Deadline exceeded. A new, shorter one has been set."),
        QStringLiteral("The data were due at noon. It is not noon any more."),
        QStringLiteral("You ran out of time admiring the eddies."),
        QStringLiteral("The deadline won this round. There is a next round."),
        QStringLiteral("Extension granted. Do not ask for another."),
        QStringLiteral("The editor has noted the delay in your file."),
        QStringLiteral("The clock struck zero. So did one of your lives."),
        QStringLiteral("Overdue. The tower crew has started a betting pool."),
        QStringLiteral("You took the scenic route. The deadline did not."),
        QStringLiteral("Time over. The second deadline is shorter than the first."),
        QStringLiteral("The deadline came and went, like a cold front."),
        QStringLiteral("The report is late. The fluxes are patient. The PI is not."),
        QStringLiteral("You missed it by a week of half-hours."),
        QStringLiteral("The submission window shut. A smaller one has opened."),
        QStringLiteral("Late submission accepted, with penalties."),
        QStringLiteral("Out of time, but still in the game."),
        QStringLiteral("The calendar won. Try running faster."),
        QStringLiteral("The deadline was a suggestion. A firm one."),
        QStringLiteral("The clock is reset. Your lives are not.")
    };
    return list;
}

// A rank tier holds titles and sentence templates. The templates take
// {coverage}, {coins}, {time}, {stomps}, {gaps}, {lives} and {doy} from the
// run, and {tool}, {place} and {who}, which are filled in at random.
struct RankTier
{
    int maxRating;
    QStringList titles;
    QStringList templates;
};

// out of lives, or out of time
const RankTier& gameOverTier()
{
    static const RankTier tier
    { 0,
      {
        QStringLiteral("Lost in the Gaps"),
        QStringLiteral("Missing Data Point"),
        QStringLiteral("Honorary -9999"),
        QStringLiteral("Gap-Filled Technician"),
        QStringLiteral("u*-Filtered"),
        QStringLiteral("Reviewer 2's Case Study"),
        QStringLiteral("Unrecoverable Half-Hour"),
        QStringLiteral("Corrupted SD Card"),
        QStringLiteral("Dead Battery"),
        QStringLiteral("Night-Time Outlier"),
        QStringLiteral("Desk-Rejected Field Assistant"),
        QStringLiteral("Unpublished Dataset"),
        QStringLiteral("The Week That Wasn't"),
        QStringLiteral("Advected Away"),
        QStringLiteral("Methane Casualty"),
        QStringLiteral("Lapsed Logger"),
        QStringLiteral("Flatlined Sensor"),
        QStringLiteral("Broken Sampling Tube"),
        QStringLiteral("Power-Cut Survivor (Almost)"),
        QStringLiteral("Data Gap, Personified"),
        QStringLiteral("Flagged and Forgotten"),
        QStringLiteral("Seasonal Help, Not Renewed"),
        QStringLiteral("Lost Field Notebook"),
        QStringLiteral("Uncalibrated Analyser"),
        QStringLiteral("Wet Sonic"),
        QStringLiteral("Wind-Blown Intern"),
        QStringLiteral("Expired Field Permit"),
        QStringLiteral("Failed Stationarity Test"),
        QStringLiteral("NaN Enthusiast"),
        QStringLiteral("Missing, Presumed Interpolated")
      },
      {
        QStringLiteral("The run ended with {coverage} coverage and {gaps} jumped. The rest of the week is now a gap."),
        QStringLiteral("{who} found your hard hat near {doy}. The data were never recovered."),
        QStringLiteral("You made it as far as {doy}. The flux tower is still waiting at the end of the week."),
        QStringLiteral("{coins} collected before the week collected you."),
        QStringLiteral("The field season is over, and so is your contract. {place} sends its regards."),
        QStringLiteral("You stomped {stomps}, but the time series stomped back."),
        QStringLiteral("Somewhere around {doy}, the -9999s took over."),
        QStringLiteral("{coverage} coverage. The gap-filler will have to make up the rest, and it will be inventive."),
        QStringLiteral("You lost {lives} to the fluxes. {tool} would have lost fewer, but not many."),
        QStringLiteral("The week of {place} was too much for one technician."),
        QStringLiteral("{who} has filed your run under \"lessons learned\"."),
        QStringLiteral("You jumped {gaps} and fell into the one that mattered."),
        QStringLiteral("Reviewer 2 is still out there, along with {coins} you never collected."),
        QStringLiteral("The data from {place} will be submitted next year. Maybe."),
        QStringLiteral("You ran out of lives at {doy}. The logger kept recording without you."),
        QStringLiteral("Game over in {time}. The flux tower flag stays up for another week."),
        QStringLiteral("{coverage} coverage and a lot of character building."),
        QStringLiteral("The boundary layer won this round. {who} has seen it happen before."),
        QStringLiteral("You were last seen heading into a gap near {doy}."),
        QStringLiteral("The week ended early for you, and late for the data."),
        QStringLiteral("{stomps} defeated, {lives} lost. The annual sum is not impressed."),
        QStringLiteral("The methane, the advection and Reviewer 2 send their condolences."),
        QStringLiteral("Your run has been flagged as incomplete. So has the week."),
        QStringLiteral("You got {coins}. The tower wanted all of them."),
        QStringLiteral("{place} lost a technician and gained a gap."),
        QStringLiteral("The deadline, the gaps and the gusts: you met all of them, briefly."),
        QStringLiteral("{who} is updating the risk assessment because of you."),
        QStringLiteral("You made {doy}. That is further than the last intern got."),
        QStringLiteral("A brave run of {time}. The fluxes are unmoved."),
        QStringLiteral("The data coverage plot from your week will be shown as a warning to students.")
      } };
    return tier;
}

const QList<RankTier>& rankTiers()
{
    static const QList<RankTier> tiers {
        { 20,
          {
            QStringLiteral("Summer Intern"),
            QStringLiteral("Cable Carrier"),
            QStringLiteral("Bucket Holder"),
            QStringLiteral("Assistant to the Assistant"),
            QStringLiteral("Probationary Technician"),
            QStringLiteral("Visitor With a Lanyard"),
            QStringLiteral("Battery Fetcher"),
            QStringLiteral("Field Trip Participant"),
            QStringLiteral("Clipboard Holder"),
            QStringLiteral("First-Week PhD Student"),
            QStringLiteral("Trainee Gap Jumper"),
            QStringLiteral("Hut Sweeper"),
            QStringLiteral("Junior Rain Gauge Emptier"),
            QStringLiteral("Tourist at the Tower"),
            QStringLiteral("Zip-Tie Specialist"),
            QStringLiteral("Mud Inspector"),
            QStringLiteral("Assistant Cow Herder"),
            QStringLiteral("Backup Backup Technician"),
            QStringLiteral("Volunteer Ladder Holder"),
            QStringLiteral("Logger Watcher"),
            QStringLiteral("Novice Flux Runner"),
            QStringLiteral("Field Boot Breaker-In"),
            QStringLiteral("Data Gap Explorer"),
            QStringLiteral("Unpaid Helper"),
            QStringLiteral("Tower Base Camper"),
            QStringLiteral("Cable Tangler"),
            QStringLiteral("Sandwich Courier"),
            QStringLiteral("Midge Bait"),
            QStringLiteral("Apprentice of the Fluxes"),
            QStringLiteral("Hard Hat Model")
          },
          {
            QStringLiteral("You made it to the tower with {coverage} coverage. {who} is being kind about it."),
            QStringLiteral("Submitted, technically. {coins} out of a week is a start."),
            QStringLiteral("The flag is down, but the gaps outnumber the data. {place} will need another week."),
            QStringLiteral("You finished in {time}. {tool} would have finished in less, but {tool} is not here."),
            QStringLiteral("The data are in. Most of them are -9999, but they are in."),
            QStringLiteral("A run of {time} with {coverage} coverage. Everyone starts somewhere."),
            QStringLiteral("You reached the tower. The tower is surprised."),
            QStringLiteral("{coins} collected and {lives} lost. {who} has seen worse. Not much worse."),
            QStringLiteral("The week of {place} is submitted, in the loosest sense of the word."),
            QStringLiteral("You jumped {gaps}. The rest of the gaps jumped you."),
            QStringLiteral("You stomped {stomps}. The rest are still walking around {place}."),
            QStringLiteral("Submitted with a lot of help from the gap-filler."),
            QStringLiteral("Coverage {coverage}. The cumulative sum looks like a staircase."),
            QStringLiteral("You finished. {who} is already preparing the training slides."),
            QStringLiteral("The flux tower accepts your data with visible reluctance."),
            QStringLiteral("A week of fluxes, roughly a third of it present. Good effort."),
            QStringLiteral("You made it. The data paper will need a long limitations section."),
            QStringLiteral("{time} of running for {coins}. Every half-hour counts, apparently."),
            QStringLiteral("You arrived at the hut. The hut asks where the rest of the data are."),
            QStringLiteral("Submitted. {place} has filed it under \"preliminary\"."),
            QStringLiteral("The tower flag came down, and so did the quality flags."),
            QStringLiteral("A modest run. {tool} sends its encouragement."),
            QStringLiteral("You reached {doy} and kept going. That counts for something."),
            QStringLiteral("Coverage {coverage}: enough for a poster, not for a paper."),
            QStringLiteral("You finished the week. The week finished you a little too."),
            QStringLiteral("The data are in the archive, mostly as gaps."),
            QStringLiteral("{who} says the next run will be better. {who} says that every time."),
            QStringLiteral("Submitted in {time}. The reviewers will have questions."),
            QStringLiteral("You made the tower. The eddies made you work for it."),
            QStringLiteral("A start. Every flux researcher was once a summer intern.")
          } },
        { 40,
          {
            QStringLiteral("Field Assistant"),
            QStringLiteral("Junior Technician"),
            QStringLiteral("Logger Whisperer in Training"),
            QStringLiteral("Second-Year PhD Student"),
            QStringLiteral("Data Wrangler"),
            QStringLiteral("Tube Cleaner"),
            QStringLiteral("Rain Cap Specialist"),
            QStringLiteral("Calibration Assistant"),
            QStringLiteral("Mast Climber, Lower Half"),
            QStringLiteral("Half-Hour Collector"),
            QStringLiteral("Gap Hopper"),
            QStringLiteral("Assistant Station Manager"),
            QStringLiteral("Hut Keeper"),
            QStringLiteral("Seasonal Technician"),
            QStringLiteral("Cable Router"),
            QStringLiteral("Reviewer 2 Dodger"),
            QStringLiteral("Bubble Avoider"),
            QStringLiteral("Night-Shift Runner"),
            QStringLiteral("Junior Despiker"),
            QStringLiteral("Field Season Regular"),
            QStringLiteral("Sonic Wiper"),
            QStringLiteral("Analyser Babysitter"),
            QStringLiteral("Promising Student"),
            QStringLiteral("Weekend Flux Runner"),
            QStringLiteral("Data Courier"),
            QStringLiteral("Coverage Apprentice"),
            QStringLiteral("Upper Ladder Holder"),
            QStringLiteral("Time Lag Estimator"),
            QStringLiteral("Assistant Eddy Tamer"),
            QStringLiteral("Hard Hat Wearer, Certified")
          },
          {
            QStringLiteral("Coverage {coverage} in {time}. {who} nods, slowly."),
            QStringLiteral("A decent week at {place}: {coins} collected and {gaps} jumped."),
            QStringLiteral("You submitted the data with a respectable {coverage}. The gap-filler has less to invent."),
            QStringLiteral("You stomped {stomps} on the way. Reviewer 2 is regrouping."),
            QStringLiteral("Not bad. {tool} would like a word about your jumping technique."),
            QStringLiteral("{time} from the first sample to the hut. The tower crew clocked you."),
            QStringLiteral("You lost {lives}, but the week is in. That is what counts."),
            QStringLiteral("The flux tower accepts your data and suggests a refresher course."),
            QStringLiteral("Coverage {coverage}: enough for a conference talk."),
            QStringLiteral("You jumped {gaps} without falling into most of them. Progress."),
            QStringLiteral("A solid run. {place} will use it in the annual report, with caveats."),
            QStringLiteral("{coins} collected. The cumulative sum has fewer steps now."),
            QStringLiteral("The data from {doy} onwards look particularly good. Well done."),
            QStringLiteral("{who} has upgraded you from \"helper\" to \"useful\"."),
            QStringLiteral("You handled the eddies reasonably. The eddies handled you sometimes."),
            QStringLiteral("A week of fluxes, about half of it rescued. The PI is cautiously optimistic."),
            QStringLiteral("Submitted in {time}, with {coverage} coverage. Next year, the full week."),
            QStringLiteral("Your run shows promise and a certain enthusiasm for falling."),
            QStringLiteral("The tower flag came down for you. It does not do that for everyone."),
            QStringLiteral("{stomps} defeated. The rest have filed a complaint with the editor."),
            QStringLiteral("You navigated the fluxes with moderate success, which is all anyone can ask."),
            QStringLiteral("The gap-filler and you share the credit for this week roughly equally."),
            QStringLiteral("A respectable showing. {tool} is mildly impressed."),
            QStringLiteral("Coverage {coverage}: the reviewers will accept it after one round."),
            QStringLiteral("You ran {place}'s week in {time}. The logger approves."),
            QStringLiteral("{coins} good half-hours. The data paper now has a results section."),
            QStringLiteral("You made it with {lives} to spare. The tower crew is taking bets on next time."),
            QStringLiteral("The week is submitted. The quality flags are mostly green."),
            QStringLiteral("You found {coins} in a week of gaps. That is fieldwork."),
            QStringLiteral("A good run. {who} wants you back for the next campaign.")
          } },
        { 60,
          {
            QStringLiteral("Field Technician"),
            QStringLiteral("Station Manager"),
            QStringLiteral("Senior PhD Student"),
            QStringLiteral("Logger Whisperer"),
            QStringLiteral("Gap Jumper"),
            QStringLiteral("Eddy Rider"),
            QStringLiteral("Tower Climber"),
            QStringLiteral("Thermal Surfer"),
            QStringLiteral("Calibration Expert"),
            QStringLiteral("Despiking Specialist"),
            QStringLiteral("Coverage Champion (Regional)"),
            QStringLiteral("Reviewer 2 Hunter"),
            QStringLiteral("Night-Shift Veteran"),
            QStringLiteral("Tube Navigator"),
            QStringLiteral("Postdoc in Waiting"),
            QStringLiteral("Experienced Flux Runner"),
            QStringLiteral("Advection Wrangler"),
            QStringLiteral("Methane Dodger"),
            QStringLiteral("Data Rescuer"),
            QStringLiteral("Senior Technician"),
            QStringLiteral("Boundary Layer Navigator"),
            QStringLiteral("Quality Controller"),
            QStringLiteral("Hard Hat Veteran"),
            QStringLiteral("Field Campaign Lead"),
            QStringLiteral("Friend of the Tower"),
            QStringLiteral("Covariance Practitioner"),
            QStringLiteral("Master of the Raw Data"),
            QStringLiteral("Keeper of the Half-Hours"),
            QStringLiteral("Trusted With the Car Keys"),
            QStringLiteral("Rain-Proof Runner")
          },
          {
            QStringLiteral("A strong week: {coverage} coverage in {time}. {who} is impressed."),
            QStringLiteral("You rescued {coins} and stomped {stomps}. {place} is in good hands."),
            QStringLiteral("The flux tower lowers its flag with respect. {coverage} coverage is serious work."),
            QStringLiteral("{tool} would have struggled to match that. Well run."),
            QStringLiteral("You jumped {gaps} and rode the eddies like a professional."),
            QStringLiteral("Submitted in {time}. The reviewers will ask for minor revisions only."),
            QStringLiteral("Coverage {coverage}: the annual sum can finally be trusted."),
            QStringLiteral("You lost {lives} along the way, but the data are excellent."),
            QStringLiteral("A fine run. {who} has started copying your technique."),
            QStringLiteral("The gap-filler barely had to work. It sent a thank-you note."),
            QStringLiteral("{coins} good half-hours from {place}. That is a publishable week."),
            QStringLiteral("You navigated the fluxes like someone who has read the manual. Twice."),
            QStringLiteral("The data paper is half written already. The other half is your run."),
            QStringLiteral("You handled the turbulence, the rain and the night. The tower salutes you."),
            QStringLiteral("{stomps} defeated. Reviewer 2 now sends polite emails."),
            QStringLiteral("A professional run of {time}. The funding agency is renewing."),
            QStringLiteral("Coverage {coverage} with {lives} lost. The safety officer and the PI are both happy."),
            QStringLiteral("You took the shortcuts and the long way, and both worked."),
            QStringLiteral("Excellent work at {place}. The data will be in next year's synthesis."),
            QStringLiteral("The tower crew applauded as you slid down the mast."),
            QStringLiteral("{who} says you are ready to run your own site."),
            QStringLiteral("You found {coins} and lost very little. That is the job."),
            QStringLiteral("A clean, quick week. {tool} has asked for your settings."),
            QStringLiteral("The cumulative sum is smooth, the coverage is {coverage}, and the flag is down."),
            QStringLiteral("The eddies tried. You rode them anyway."),
            QStringLiteral("A strong week from {doy} to the end. Very nicely done."),
            QStringLiteral("You submitted in {time}. The deadline never stood a chance."),
            QStringLiteral("Respectable coverage, excellent stomping, decent hat management."),
            QStringLiteral("The flux tower has requested you by name."),
            QStringLiteral("Well navigated. The fluxes were in good hands.")
          } },
        { 80,
          {
            QStringLiteral("Postdoc"),
            QStringLiteral("Principal Technician"),
            QStringLiteral("Site PI"),
            QStringLiteral("Lead Flux Runner"),
            QStringLiteral("Eddy Tamer"),
            QStringLiteral("Master of Thermals"),
            QStringLiteral("Senior Tower Climber"),
            QStringLiteral("Coverage Champion (National)"),
            QStringLiteral("Gap Annihilator"),
            QStringLiteral("Reviewer 2's Nemesis"),
            QStringLiteral("Lord of the Loggers"),
            QStringLiteral("Covariance Virtuoso"),
            QStringLiteral("The Technician They Call"),
            QStringLiteral("Boundary Layer Expert"),
            QStringLiteral("Keeper of the Tower"),
            QStringLiteral("Data Coverage Hero"),
            QStringLiteral("Night-Time Specialist"),
            QStringLiteral("Advection Slayer"),
            QStringLiteral("Methane Master"),
            QStringLiteral("Senior Scientist (Field)"),
            QStringLiteral("Tenure-Track Runner"),
            QStringLiteral("Network Coordinator"),
            QStringLiteral("Calibration Guru"),
            QStringLiteral("The Despiker"),
            QStringLiteral("Flux Tower Legend (Local)"),
            QStringLiteral("Grant Winner"),
            QStringLiteral("Thermal Glider"),
            QStringLiteral("Hard Hat of Honour"),
            QStringLiteral("Unflappable in the Rain"),
            QStringLiteral("Master of the Half-Hour")
          },
          {
            QStringLiteral("Outstanding: {coverage} coverage in {time}. {who} is speechless."),
            QStringLiteral("You ran {place}'s week like it was your own backyard. {coins} rescued."),
            QStringLiteral("The flux tower flies its flag at half-mast in your honour. Wait, that is the wrong way round."),
            QStringLiteral("{tool} has been retired. You are the method now."),
            QStringLiteral("{stomps} defeated and {gaps} jumped. Reviewer 2 has changed career."),
            QStringLiteral("Coverage {coverage}. The annual sum has the smallest error bar {place} has ever seen."),
            QStringLiteral("You navigated the fluxes in {time}. The tower crew is still clapping."),
            QStringLiteral("The gap-filler has filed for unemployment. Well done."),
            QStringLiteral("A superb week, lost {lives} and submitted early. The PI wants to co-author."),
            QStringLiteral("You rode every eddy and surfed every thermal. The boundary layer respects you."),
            QStringLiteral("Excellent. {who} is citing your run in the next proposal."),
            QStringLiteral("The data from this week will be used to validate satellites."),
            QStringLiteral("{coins} good half-hours. FLUXNET wants to talk to you."),
            QStringLiteral("You made a hard week look easy, which is how you know it was hard."),
            QStringLiteral("Masterful. The safety officer only flinched twice."),
            QStringLiteral("The reviewers accepted it without comments. That has never happened before."),
            QStringLiteral("{time} from {doy} to the hut. The deadline is jealous."),
            QStringLiteral("You took the tubes, ducked the advection and popped the methane. Textbook."),
            QStringLiteral("A brilliant run. {tool} is updating its default settings to match."),
            QStringLiteral("Coverage {coverage}. The data paper is now a Nature paper."),
            QStringLiteral("The eddy covariance community would like you to give a keynote."),
            QStringLiteral("You lost almost nothing and found almost everything."),
            QStringLiteral("A top-tier week. The network is naming a site after you."),
            QStringLiteral("You stomped {stomps} and collected {coins}. The tower is in awe."),
            QStringLiteral("Excellent work at {place}. Next year, they want you for the whole season."),
            QStringLiteral("You handled the night, the rain and Reviewer 2. Nothing frightens you now."),
            QStringLiteral("Submitted early with {coverage} coverage. The funding is renewed for ten years."),
            QStringLiteral("{who} has started calling you \"the flux runner\"."),
            QStringLiteral("A beautiful run. The cumulative sum is a work of art."),
            QStringLiteral("The flag came down, the data went up, and everyone is happy.")
          } },
        { std::numeric_limits<int>::max(),
          {
            QStringLiteral("Senior Scientist"),
            QStringLiteral("Flux Tower Legend"),
            QStringLiteral("Grand Master of the Fluxes"),
            QStringLiteral("Supreme Eddy Covariant"),
            QStringLiteral("The Ultimate Technician"),
            QStringLiteral("Lord of the Boundary Layer"),
            QStringLiteral("Keeper of All the Half-Hours"),
            QStringLiteral("Emperor of Coverage"),
            QStringLiteral("Gap-Free Visionary"),
            QStringLiteral("Reviewer 2's Final Boss"),
            QStringLiteral("Thermal Royalty"),
            QStringLiteral("Archmage of the Analysers"),
            QStringLiteral("Covariance Incarnate"),
            QStringLiteral("The One Who Closed the Energy Balance"),
            QStringLiteral("Legend of the Long Week"),
            QStringLiteral("Head of the Network"),
            QStringLiteral("Director of the Institute"),
            QStringLiteral("Nobel Laureate (Fieldwork)"),
            QStringLiteral("The Data Whisperer"),
            QStringLiteral("Master of Time Lags"),
            QStringLiteral("Grand Despiker"),
            QStringLiteral("Saviour of the Annual Sum"),
            QStringLiteral("The Flux Runner"),
            QStringLiteral("Champion of the Tower"),
            QStringLiteral("Wielder of the Hard Hat"),
            QStringLiteral("Tamer of All Eddies"),
            QStringLiteral("The Uninterrupted"),
            QStringLiteral("Emeritus Field Hero"),
            QStringLiteral("Guardian of the Footprint"),
            QStringLiteral("The Technician of Legend")
          },
          {
            QStringLiteral("Legendary: {coverage} coverage in {time}. {who} has framed your run."),
            QStringLiteral("You ran {place}'s week to perfection. {coins} rescued, {stomps} defeated, the tower in awe."),
            QStringLiteral("The flux tower lowered its flag and then bowed. Towers do not usually bow."),
            QStringLiteral("{tool} wants to be you when it grows up."),
            QStringLiteral("Coverage {coverage}. The energy balance closed out of respect."),
            QStringLiteral("You navigated the fluxes in {time}, and the fluxes thanked you for it."),
            QStringLiteral("Reviewer 2 has retired. Reviewer 3 is considering it."),
            QStringLiteral("The gap-filler has nothing left to fill. It is writing a memoir."),
            QStringLiteral("A perfect week at {place}. They are building a statue at the foot of the tower."),
            QStringLiteral("You surfed the boundary layer like it was designed for you. Perhaps it was."),
            QStringLiteral("{who} has rewritten the field manual. It now just says \"do what they did\"."),
            QStringLiteral("The data from this week are the new gold standard for {place}."),
            QStringLiteral("{coins} good half-hours, {gaps} jumped, {lives} lost. Mythical."),
            QStringLiteral("Your run has been submitted, accepted, cited and taught in one afternoon."),
            QStringLiteral("The eddies line up to carry you now."),
            QStringLiteral("The deadline asked for an extension, from you."),
            QStringLiteral("Masterful from {doy} to the hut. The tower crew wept openly."),
            QStringLiteral("You are what the eddy covariance method dreams of at night."),
            QStringLiteral("FLUXNET, ICOS and AmeriFlux are fighting over your data."),
            QStringLiteral("The annual sum has no error bar any more. It no longer needs one."),
            QStringLiteral("{tool} has been renamed in your honour."),
            QStringLiteral("You took every shortcut and none of the falls. Incredible."),
            QStringLiteral("A run for the history books, and the history books are being updated."),
            QStringLiteral("The cumulative sum from your week now hangs in a museum."),
            QStringLiteral("You have achieved the impossible: a gap-free week."),
            QStringLiteral("The boundary layer will tell stories about you to its children."),
            QStringLiteral("The flux tower has asked to be your assistant."),
            QStringLiteral("Rip and tear? No: run and submit. {who} is in awe."),
            QStringLiteral("Even the methane bubbles applauded."),
            QStringLiteral("There is no higher rank. There is only more data.")
          } }
    };
    return tiers;
}

struct Rank
{
    QString title;
    QString sentence;
};

QString counted(int count, const char* one, const char* many)
{
    return count == 1 ? QStringLiteral("1 %1").arg(QLatin1String(one))
                      : QStringLiteral("%1 %2").arg(count).arg(QLatin1String(many));
}

QString minutes(qreal seconds)
{
    const int total = std::max(qRound(seconds), 0);
    return QStringLiteral("%1:%2").arg(total / 60).arg(total % 60, 2, 10, QLatin1Char('0'));
}

// the run's totals in the rank sentences; levelOnly for a level's summary
QString fillRunTemplate(const QString& sentence, const FluxRunner::Result& r, bool levelOnly = false)
{
    const int coins = levelOnly ? r.coins : r.runCoins;
    const int total = levelOnly ? r.totalCoins : r.runTotalCoins;
    const int coverage = qRound(100.0 * coins / std::max(total, 1));
    return fillFlavour(sentence, {
        { QStringLiteral("coverage"), QStringLiteral("%1%").arg(coverage) },
        { QStringLiteral("coins"), counted(coins, "good half-hour", "good half-hours") },
        { QStringLiteral("time"), minutes(levelOnly ? r.seconds : r.runSeconds) },
        { QStringLiteral("stomps"), counted(levelOnly ? r.defeated : r.runDefeated, "foe", "foes") },
        { QStringLiteral("gaps"), counted(levelOnly ? r.gapsBridged : r.runGaps, "gap", "gaps") },
        { QStringLiteral("lives"), counted(levelOnly ? r.livesLost : r.runLivesLost, "life", "lives") },
        { QStringLiteral("doy"), QStringLiteral("DOY %1").arg(r.firstDoy) },
        { QStringLiteral("levels"), counted(r.levelsCleared, "level", "levels") },
        { QStringLiteral("level"), QString::number(r.level) },
        { QStringLiteral("site"), r.site },
        { QStringLiteral("firstsite"), r.firstSite.isEmpty() ? r.site : r.firstSite }
    });
}

// the rank of the whole run: nothing cleared is a game over, otherwise
// the tiers follow the run's rating
Rank runRank(const FluxRunner::Result& r)
{
    const RankTier* tier = &gameOverTier();
    if (r.levelsCleared > 0)
    {
        for (const auto& candidate : rankTiers())
        {
            if (r.rating <= candidate.maxRating)
            {
                tier = &candidate;
                break;
            }
        }
    }

    QString sentence = fillRunTemplate(pickFresh(tier->templates), r);
    if (r.levelsCleared > 0)
        sentence += QLatin1Char(' ') + fillRunTemplate(pickFresh(levelsTemplates()), r);
    if (r.timedOut)
        sentence += QLatin1Char(' ') + fillRunTemplate(pickFresh(deadlineTemplates()), r);

    return { pickFresh(tier->titles), sentence };
}

} // namespace

////////////////////////////////////////////////////////////////////////////////
// FluxRunner: setting up

FluxRunner::FluxRunner(QWidget* parent) :
    QWidget(parent),
    state_(State::Idle),
    timer_(nullptr),
    accumulator_(0.0),
    stateTime_(0.0),
    clockTime_(0.0),
    held_(0),
    jumpBuffer_(0.0),
    coyote_(0.0),
    invulnerable_(0.0),
    coffee_(0.0),
    fireCooldown_(0.0),
    runDistance_(0.0),
    facingLeft_(false),
    crouching_(false),
    power_(Power::Small),
    hatStyle_(HatStyle::Cap),
    player_({ QPointF(), QPointF(), PLAYER_HALF_W, PLAYER_HEIGHT, false }),
    cameraX_(0.0),
    stompChain_(0),
    figure_(0),
    blockCoins_(0),
    spec_(specFor(1)),
    level_(1),
    site_(Laegeren),
    seasonIndex_(Summer),
    modifiers_(0),
    seasonFactor_(1.0),
    sunrise_(6.0),
    sunset_(18.0),
    startSlot_(12),
    dataSlots_(264),
    weather_(1),
    frontDay_(-1),
    rhythm_(Ramp),
    rhythmPhase_(0.0),
    rhythmPeriod_(120.0),
    cloudCount_(6),
    snowy_(false),
    cardDuration_(CARD_S),
    checkpointColumn_(0),
    towerColumn_(0),
    hutColumn_(0),
    respawnColumn_(0),
    checkpointTaken_(false),
    nextGap_(0),
    firstDoy_(180),
    tubeIndex_(-1),
    clearStage_(0),
    flagY_(0.0),
    nextEddy_(0.0),
    diedInPit_(false),
    diedOfDeadline_(false),
    nightAnnounced_(false),
    dangerAnnounced_(false),
    sky_(DAY_SKY),
    bannerColor_(AMBER),
    bannerAge_(BANNER_S),
    lives_(START_LIVES),
    livesLost_(0),
    coinCount_(0),
    defeated_(0),
    gapsBridged_(0),
    deadline_(0.0),
    levelDeadline_(0.0),
    runTime_(0.0),
    cleared_(false),
    timedOut_(false),
    score_(0),
    levelsCleared_(0),
    runCoins_(0),
    runTotalCoins_(0),
    runDefeated_(0),
    runGaps_(0),
    runLivesLost_(0),
    runSeconds_(0.0),
    qualitySum_(0.0),
    qualityWeight_(0.0)
{
    // the arrows and Space belong to the game while it runs
    setFocusPolicy(Qt::StrongFocus);
    pauseHint_ = tr("P, Esc or a click to carry on · Q to give up the run");
    cardHeld_ = false;
    keyboardMovement_ = true;

    hasRover_ = false;
    rover_ = Rover { 0.0, 0.0, 0.0, 1, 0.0, 0.0 };
    onRover_ = false;
    roverKeyOn_ = false;
    roverAnnounced_ = false;
    hasRoverKey_ = false;
    driving_ = false;
    roverAway_ = false;
    roverVel_ = 0.0;

    // any size: the view is scaled to the height, and as wide as that allows
    setMinimumSize(320, 240);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    // the scaled painter does the growing, so not the menu's screen-sized font
    setFont(QFontDatabase::systemFont(QFontDatabase::GeneralFont));
    setAttribute(Qt::WA_OpaquePaintEvent);

    timer_ = new QTimer(this);
    timer_->setInterval(TICK_MS);
    timer_->setTimerType(Qt::PreciseTimer);
    connect(timer_, &QTimer::timeout, this, &FluxRunner::tick);
}

QSize FluxRunner::sizeHint() const
{
    return QSize(720, VIEW_HEIGHT);
}

qreal FluxRunner::scale() const
{
    return std::max(height(), 1) / static_cast<qreal>(VIEW_HEIGHT);
}

qreal FluxRunner::viewWidth() const
{
    return width() / scale();
}

bool FluxRunner::isPaused() const
{
    return state_ == State::Paused;
}

bool FluxRunner::isRunning() const
{
    return state_ == State::Running;
}

bool FluxRunner::onCard() const
{
    return state_ == State::Card;
}

void FluxRunner::setControl(Control control, bool down)
{
    if (state_ == State::Idle)
        return;
    switch (control)
    {
        case Control::Fire:
        case Control::Pause:
            if (down)
                press(control);
            return;
        default:
            break;
    }

    const unsigned bit = control == Control::Left    ? KeyLeft
                         : control == Control::Right ? KeyRight
                         : control == Control::Jump  ? KeyJump
                                                     : KeyDown;
    if (down && !(held_ & bit))
        press(control);
    else if (!down && (held_ & bit))
        release(control);
}

void FluxRunner::setKeyboardMovement(bool enabled)
{
    keyboardMovement_ = enabled;
    if (!enabled)
        held_ = 0;
}

void FluxRunner::setCardHold(bool hold, const QString &note)
{
    if (cardHeld_ == hold && cardNote_ == note)
        return;
    cardHeld_ = hold;
    cardNote_ = note;
    update();
}

void FluxRunner::pause(const QString &why)
{
    if (state_ != State::Running)
        return;
    togglePause();
    if (!why.isEmpty())
        pauseLine_ = why;
    update();
}

void FluxRunner::setPauseHint(const QString &hint)
{
    pauseHint_ = hint;
    update();
}

void FluxRunner::startRun(int figure)
{
    figure_ = std::clamp(figure, 0, FIGURE_COUNT - 1);
    lives_ = START_LIVES;
    score_ = 0;
    levelsCleared_ = 0;
    runCoins_ = 0;
    runTotalCoins_ = 0;
    runDefeated_ = 0;
    runGaps_ = 0;
    runLivesLost_ = 0;
    runSeconds_ = 0.0;
    qualitySum_ = 0.0;
    qualityWeight_ = 0.0;
    firstSite_.clear();
    power_ = Power::Small;
    timedOut_ = false;
    startLevel(1);
}

void FluxRunner::setSiteChoice(int site)
{
    siteChoice_ = (site >= 0 && site < SiteCount) ? site : -1;
}

int FluxRunner::siteCount()
{
    return SiteCount;
}

QString FluxRunner::siteName(int site)
{
    return (site >= 0 && site < SiteCount) ? QString::fromUtf8(sites().at(site).name) : QString();
}

QString FluxRunner::siteLabel(int site)
{
    if (site < 0 || site >= SiteCount)
        return QString();
    const Site& s = sites().at(site);
    return QStringLiteral("%1 \u00b7 %2 \u00b7 %3").arg(QString::fromUtf8(s.name), QString::fromLatin1(s.code),
                                                      QString::fromLatin1(s.cover));
}

void FluxRunner::nextLevel()
{
    startLevel(level_ + 1);
}

void FluxRunner::resumeRun(const RunCheckpoint &cp)
{
    figure_ = std::clamp(cp.figure, 0, FIGURE_COUNT - 1);
    setSiteChoice(cp.site);
    lives_ = START_LIVES;
    score_ = cp.score;
    levelsCleared_ = cp.levelsCleared;
    runCoins_ = cp.runCoins;
    runTotalCoins_ = cp.runTotalCoins;
    runDefeated_ = cp.runDefeated;
    runGaps_ = cp.runGaps;
    runLivesLost_ = cp.runLivesLost;
    runSeconds_ = cp.runSeconds;
    qualitySum_ = cp.qualitySum;
    qualityWeight_ = cp.qualityWeight;
    firstSite_ = cp.firstSite;
    power_ = Power::Small;
    timedOut_ = false;
    startLevel(std::max(cp.level, 1));
}

void FluxRunner::startLevel(int level)
{
    level_ = std::max(level, 1);
    spec_ = specFor(level_);
    drawSetting();

    // every level is checked before it is played; one that will not pass
    // after twenty tries takes the previous level's hazards, then none
    bool built = false;
    for (int attempt = 0; attempt < 20 && !built; ++attempt)
        built = generateLevel(true) && verifyLevel();
    if (!built && level_ > 1)
    {
        const LevelSpec own = spec_;
        spec_ = specFor(level_ - 1);
        spec_.pointsFactor = own.pointsFactor;
        for (int attempt = 0; attempt < 20 && !built; ++attempt)
            built = generateLevel(true) && verifyLevel();
    }
    if (!built)
        generateLevel(false);
    buildSamples();
    placeThings();
    placeRover();
    if (firstSite_.isEmpty())
        firstSite_ = siteName_;

    stars_.clear();
    for (int i = 0; i < 70; ++i)
        stars_.append(QPointF(uniform(0.0, 1.0), uniform(0.0, 0.55)));

    livesLost_ = 0;
    coinCount_ = 0;
    defeated_ = 0;
    gapsBridged_ = 0;
    levelDeadline_ = spec_.deadlinePerSlot * dataSlots_;
    deadline_ = levelDeadline_;
    runTime_ = 0.0;
    clockTime_ = 0.0;
    cleared_ = false;
    timedOut_ = false;
    diedOfDeadline_ = false;
    checkpointTaken_ = false;
    respawnColumn_ = 3;
    nextGap_ = 0;
    clearStage_ = 0;
    nightAnnounced_ = false;
    dangerAnnounced_ = false;
    tubeIndex_ = -1;
    flagY_ = bars_.at(towerColumn_).top - 250.0;
    nextEddy_ = 0.0;
    pops_.clear();
    eddies_.clear();
    held_ = 0;
    accumulator_ = 0.0;

    cameraX_ = 0.0;
    sky_ = mix(DAY_SKY, NIGHT_SKY, nightAt(LEAD * BAR_W));
    cardLine_ = fillFlavour(pickFresh(siteLines(site_)), { { QStringLiteral("place"), siteName_ } });

    // the power-up carries over from the level before, as in the original
    const Power carried = power_;
    respawn();
    power_ = carried;
    cardDuration_ = NEW_LEVEL_CARD_S;
    announce(pickFresh(seasonLines(seasonIndex_)), ICE);
    bannerAge_ = -cardDuration_;    // shown once the card has gone

    // the trace's usual height: the backdrop's forest floor stands there, and
    // the ETH building above it
    std::vector<qreal> tops;
    for (const auto& bar : bars_)
    {
        if (!bar.gap && std::isfinite(bar.top))
            tops.push_back(bar.top);
    }
    if (!tops.empty())
    {
        std::nth_element(tops.begin(), tops.begin() + tops.size() / 2, tops.end());
        groundLine_ = tops[tops.size() / 2];
    }

    // where this level began, to carry on from later
    checkpoint_ = { level_, score_, levelsCleared_, runCoins_, runTotalCoins_, runDefeated_,
                    runGaps_, runLivesLost_, runSeconds_, qualitySum_, qualityWeight_,
                    firstSite_, figure_, siteChoice_ };
    emit levelStarted();

    setFocus(Qt::OtherFocusReason);
    clock_.start();
    timer_->start();
    update();
}

void FluxRunner::stop()
{
    timer_->stop();
    state_ = State::Idle;
    GameAudio::instance().setLoop(QStringLiteral("rover_hum"), false);
    held_ = 0;
    foes_.clear();
    pickups_.clear();
    shots_.clear();
    pops_.clear();
    eddies_.clear();
    update();
}

FluxRunner::LevelSpec FluxRunner::specFor(int level)
{
    // level 1 is gentle, level 6 is everything at its cap, and the points
    // keep climbing after that
    const qreal t = std::clamp((level - 1) / 5.0, 0.0, 1.0);
    auto at = [t](qreal a, qreal b) { return a + (b - a) * t; };
    auto atInt = [t](int a, int b) { return static_cast<int>(std::round(a + (b - a) * t)); };

    LevelSpec s;
    s.level = level;
    s.minSlots = std::min(atInt(240, 336), CAP_SLOTS);
    s.maxSlots = std::min(atInt(288, 432), CAP_SLOTS);
    s.pitsPer100 = at(3.5, 4.5);
    s.wallsPer100 = at(2.75, 3.75);
    s.earlyPitMin = 2;
    s.earlyPitMax = std::min(atInt(2, 4), CAP_PIT);
    s.latePitMin = std::min(atInt(2, 4), CAP_PIT);
    s.latePitMax = std::min(atInt(3, 5), CAP_PIT);
    s.maxPit = std::min(atInt(3, 5), CAP_PIT);
    s.maxZonePit = std::min(atInt(2, 4), CAP_ZONE_PIT);
    s.maxLandingRise = std::min(at(40.0, 56.0), CAP_LANDING_RISE);
    s.earlyRiseMin = at(32.0, 64.0);
    s.earlyRiseMax = at(48.0, 88.0);
    s.lateRiseMin = at(48.0, 88.0);
    s.lateRiseMax = std::min(at(64.0, 112.0), CAP_RISE);
    s.doubleWallChance = at(0.25, 0.45);
    s.pad = std::max(atInt(5, 4), CAP_PAD);
    s.movingMin = atInt(2, 3);
    s.movingMax = atInt(3, 5);
    s.movingAmplitude = std::min(at(28.0, 48.0), CAP_MOVING_AMPLITUDE);
    s.movingPeriod = std::max(at(3.4, 2.4), CAP_MOVING_PERIOD);
    s.tubesMin = 2;
    s.tubesMax = 3;
    s.showersMin = atInt(1, 3);
    s.showersMax = atInt(2, 4);
    s.zoneShare = at(0.5, 1.0);
    s.zoneStrengthMin = at(0.4, 0.7);
    s.zoneStrengthMax = at(0.7, 1.0);
    s.gustMax = std::min(at(30.0, 48.0), CAP_GUST);
    s.eddyKick = std::min(at(630.0, 840.0), CAP_KICK);
    s.eddyIntervalMin = at(1.6, 1.0);
    s.eddyIntervalMax = at(2.8, 2.0);
    s.maxEddies = atInt(4, 5);
    s.reviewerGapMin = atInt(12, 7);
    s.reviewerGapMax = atInt(18, 11);
    s.reviewerSpeed = std::min(at(40.0, 70.0), CAP_REVIEWER_SPEED);
    s.puffsPer100 = at(2.0, 5.0);
    s.puffSpeed = std::min(at(115.0, 170.0), CAP_PUFF_SPEED);
    s.bubbleChance = at(0.35, 0.8);
    s.bubblePauseMin = std::max(at(2.4, 1.6), CAP_BUBBLE_PAUSE);
    s.bubblePauseMax = std::max(at(3.4, 2.4), s.bubblePauseMin + 0.4);
    s.dangersPer100 = at(1.0, 2.5);
    s.hats = std::max(atInt(4, 2), 2);
    s.filters = std::max(atInt(2, 1), 1);
    s.coffees = std::max(atInt(2, 1), 1);
    s.maxBlocks = atInt(18, 12);
    s.coinRowChance = at(0.6, 0.45);
    s.deadlinePerSlot = std::max(at(0.95, 0.65), CAP_DEADLINE_PER_SLOT);
    s.pointsFactor = 1.0 + 0.25 * (level - 1);

    //> From level 6 to 16 a second ramp: what is already at its cap (pit
    //> width, rises, gusts) stays there, so every level can still be
    //> cleared; what climbs is how much there is of everything, and how
    //> little help.
    const qreal u = laterShare(level);
    if (u > 0.0)
    {
        auto later = [u](qreal a, qreal b) { return a + (b - a) * u; };
        auto laterInt = [u](int a, int b) { return static_cast<int>(std::round(a + (b - a) * u)); };
        s.pitsPer100 = later(4.5, 6.0);
        s.wallsPer100 = later(3.75, 5.0);
        s.dangersPer100 = later(2.5, 4.0);
        s.puffsPer100 = later(5.0, 8.0);
        s.reviewerGapMin = laterInt(7, 5);
        s.reviewerGapMax = laterInt(11, 8);
        s.bubbleChance = later(0.8, 0.95);
        s.movingMin = laterInt(3, 4);
        s.movingMax = laterInt(5, 7);
        s.eddyIntervalMin = later(1.0, 0.7);
        s.eddyIntervalMax = later(2.0, 1.4);
        s.maxEddies = laterInt(5, 7);
        s.zoneStrengthMin = later(0.7, 1.0);
        s.showersMin = laterInt(3, 4);
        s.showersMax = laterInt(4, 5);
        s.hats = laterInt(2, 1);
        // past halfway a filter, and a coffee, only every other level
        s.filters = (u > 0.5 && level % 2 == 1) ? 0 : 1;
        s.coffees = (u > 0.5 && level % 2 == 0) ? 0 : 1;
        s.maxBlocks = laterInt(12, 8);
        s.coinRowChance = later(0.45, 0.35);
        s.deadlinePerSlot = std::max(later(0.65, 0.625), CAP_DEADLINE_PER_SLOT);
    }
    return s;
}

// how far along the second ramp a level is: 0 up to level 6, 1 from level 16
qreal FluxRunner::laterShare(int level)
{
    return std::clamp((level - 6) / 10.0, 0.0, 1.0);
}

void FluxRunner::drawSetting()
{
    // modifiers first, from the seventh level on: some choose the site or the hour
    modifiers_ = 0;
    modifierNames_.clear();
    const int wanted = level_ >= 10 ? 2 : (level_ >= 7 ? 1 : 0);
    const bool foggable = siteChoice_ < 0 || lowland(sites().at(siteChoice_));
    while (static_cast<int>(modifierNames_.size()) < wanted)
    {
        const auto& modifier = MODIFIERS.at(QRandomGenerator::global()->bounded(
            static_cast<int>(MODIFIERS.size())));
        if ((modifiers_ & modifier.first) || (modifier.first == Hochnebel && !foggable))
            continue;
        modifiers_ |= modifier.first;
        modifierNames_ << QString::fromLatin1(modifier.second);
    }

    // the site, the player's or on the tour any, and under the Hochnebel a
    // lowland one in winter; at Laegeren and Davos now and then the
    // sub-canopy station
    if (siteChoice_ >= 0)
        site_ = siteChoice_;
    else
        do
            site_ = QRandomGenerator::global()->bounded(static_cast<int>(SiteCount));
        while ((modifiers_ & Hochnebel) && !lowland(sites().at(site_)));
    const Site& site = sites().at(site_);
    subCanopy_ = site.underCode != nullptr && chance(1.0 / 3.0);
    firstDoy_ = (modifiers_ & Hochnebel) ? wrapDoy(between(335, 410)) : between(1, 365);
    const int fromPeak = std::abs(firstDoy_ - site.seasonPeak);
    const int distance = std::min(fromPeak, 365 - fromPeak);
    seasonFactor_ = site.seasonFloor + (1.0 - site.seasonFloor)
                    * std::exp(-std::pow(distance / static_cast<qreal>(site.seasonWidth), 2));
    if (firstDoy_ >= 60 && firstDoy_ < 152)
        seasonIndex_ = Spring;
    else if (firstDoy_ >= 152 && firstDoy_ < 244)
        seasonIndex_ = Summer;
    else if (firstDoy_ >= 244 && firstDoy_ < 335)
        seasonIndex_ = Autumn;
    else
        seasonIndex_ = Winter;
    season_ = QString::fromLatin1(SEASON_NAMES.at(seasonIndex_));
    const qreal dayLength = std::clamp(
        12.0 + DAY_AMPLITUDE * std::cos(2.0 * PI * (firstDoy_ - 172) / 365.0), 5.0, 20.0);
    sunrise_ = 12.0 - dayLength / 2.0;
    sunset_ = 12.0 + dayLength / 2.0;
    // snow: high up in winter and at either end of it, lower down in some winters
    if (site.altitude > 900)
        snowy_ = seasonIndex_ == Winter || (alpine(site) && seasonFactor_ < 0.35);
    else
        snowy_ = seasonIndex_ == Winter && ((modifiers_ & Hochnebel) || chance(0.5));

    // its name and code, as on the network's map
    siteName_ = QString::fromUtf8(site.name);
    siteCode_ = QString::fromLatin1(subCanopy_ ? site.underCode : site.code);
    if (subCanopy_)
        siteName_ += QStringLiteral(", sub-canopy");

    // how long, and from what time of day: the first level in daylight
    dataSlots_ = between(spec_.minSlots, spec_.maxSlots);

    // the ETH main building on the horizon about once a level, and in the
    // forest now and then Globi: each passed somewhere in the middle
    const qreal levelWidth = (LEAD + dataSlots_) * BAR_W;
    ethX_ = chance(0.85) ? 0.15 * uniform(0.2, 0.8) * levelWidth + 0.5 * viewWidth() : -1.0;
    const bool forest = site_ == Laegeren || site_ == Davos || site_ == Hoenggerberg;
    globiX_ = forest && chance(0.7) ? FOREST_PARALLAX * uniform(0.15, 0.85) * levelWidth + 0.6 * viewWidth() : -1.0;
    const int sunriseSlot = qRound(sunrise_ * 2.0);
    const int sunsetSlot = qRound(sunset_ * 2.0);
    if (modifiers_ & NightShift)
        startSlot_ = (sunsetSlot - 2 + 48) % 48;
    else if (level_ == 1)
        startSlot_ = between(sunriseSlot, sunriseSlot + 12) % 48;
    else if (chance(0.6))
        startSlot_ = between(0, 47);
    else
        startSlot_ = ((chance(0.5) ? sunriseSlot : sunsetSlot) + between(-4, 4) + 48) % 48;

    // the weather of the week
    const qreal draw = uniform(0.0, 1.0);
    weather_ = (modifiers_ & Hochnebel) ? 2 : (draw < 0.3 ? 0 : (draw < 0.75 ? 1 : 2));
    weatherName_ = QString::fromLatin1(WEATHER_NAMES.at(weather_));
    const int days = (dataSlots_ + startSlot_ + 47) / 48;
    frontDay_ = chance(0.3) ? between(0, days - 1) : -1;
    cloudCount_ = weather_ == 0 ? between(1, 3) : (weather_ == 1 ? between(4, 7) : between(8, 11));

    // the rhythm of its hazards
    rhythm_ = between(Ramp, HardFirst);
    rhythmPhase_ = uniform(0.0, 2.0 * PI);
    rhythmPeriod_ = uniform(96.0, 144.0);
    clusters_.clear();
    const int centres = between(3, 5);
    for (int i = 0; i < centres; ++i)
        clusters_.append(between(16, std::max(dataSlots_ - 12, 17)));

    // and what the modifiers change, within the caps
    if (modifiers_ & StormWeek)
        spec_.zoneStrengthMin = spec_.zoneStrengthMax = 1.0;
    if (modifiers_ & MethaneWeek)
        spec_.bubbleChance = 1.0;
    if (modifiers_ & ReviewerConference)
    {
        spec_.reviewerGapMin = std::max(spec_.reviewerGapMin * 2 / 3, 5);
        spec_.reviewerGapMax = std::max(spec_.reviewerGapMax * 2 / 3, spec_.reviewerGapMin + 1);
    }
    if (modifiers_ & NightShift)
        spec_.puffsPer100 *= 2.0;
    if (modifiers_ & PowerCut)
    {
        spec_.tubesMin = spec_.tubesMax = 0;
        spec_.coffees += 1;
    }
    if (modifiers_ & DataRich)
        spec_.coinRowChance = std::min(spec_.coinRowChance * 1.5, 0.9);
    if (modifiers_ & DeadlineCrunch)
        spec_.deadlinePerSlot = CAP_DEADLINE_PER_SLOT;
}

////////////////////////////////////////////////////////////////////////////////
// the level

int FluxRunner::columnOf(qreal x) const
{
    return static_cast<int>(std::floor(x / BAR_W));
}

int FluxRunner::sampleOf(qreal x) const
{
    return static_cast<int>(std::floor(x / SAMPLE_W));
}

qreal FluxRunner::surfaceAt(int sample) const
{
    // the start of the level is a wall; past its end the last point carries on
    if (sample < 0)
        return -INF;
    if (samples_.isEmpty())
        return FLOOR;
    sample = std::min(sample, static_cast<int>(samples_.size()) - 1);
    const Sample& s = samples_.at(sample);
    if (s.gap)
        return INF;
    qreal top = s.top;
    if (s.moving >= 0)
    {
        const auto& run = moving_.at(s.moving);
        top -= run.amplitude * std::sin(2.0 * PI * clockTime_ / run.period + run.phase);
    }
    return top;
}

qreal FluxRunner::groundTop(qreal x) const
{
    return surfaceAt(sampleOf(x));
}

qreal FluxRunner::standTop(qreal x, qreal halfW) const
{
    // the highest point of the trace under a body standing at x
    qreal best = INF;
    for (int i = sampleOf(x - halfW + EPS); i <= sampleOf(x + halfW - EPS); ++i)
        best = std::min(best, surfaceAt(i));
    return best;
}

qreal FluxRunner::supportTop(qreal left, qreal right, qreal feet) const
{
    // the highest surface under the body that is not above its knees
    qreal best = INF;
    for (int i = sampleOf(left + EPS); i <= sampleOf(right - EPS); ++i)
    {
        const qreal top = surfaceAt(i);
        if (top >= feet - STEP_UP - EPS && top < best)
            best = top;
    }
    for (const auto& block : blocks_)
    {
        const qreal x0 = block.column * BAR_W;
        if (right > x0 + EPS && left < x0 + BLOCK - EPS)
        {
            const qreal top = block.bottom - BLOCK;
            if (top >= feet - STEP_UP - EPS && top < best)
                best = top;
        }
    }
    return best;
}

bool FluxRunner::nearGap(int column, int reach) const
{
    for (int c = std::max(column - reach, 0); c <= std::min(column + reach, columnCount() - 1); ++c)
    {
        if (bars_.at(c).gap)
            return true;
    }
    return false;
}

qreal FluxRunner::hourOfSlot(int t) const
{
    return ((std::max(t, 0) + startSlot_) % 48) * 0.5;
}

qreal FluxRunner::sunElevation(qreal hour) const
{
    // up from sunrise to sunset, and a night branch of its own, so that a
    // winter midnight is as dark as it should be rather than reading as dawn
    const qreal day = sunset_ - sunrise_;
    if (hour >= sunrise_ && hour <= sunset_)
        return std::sin(PI * (hour - sunrise_) / day);
    const qreal sinceSunset = std::fmod(hour - sunset_ + 24.0, 24.0);
    return -std::sin(PI * sinceSunset / (24.0 - day));
}

qreal FluxRunner::hourAt(qreal x) const
{
    return hourOfSlot(columnOf(x) - LEAD);
}

qreal FluxRunner::nightAt(qreal x) const
{
    return std::clamp(0.4 - 3.0 * sunElevation(hourAt(x)), 0.0, 1.0);
}

int FluxRunner::doyAt(qreal x) const
{
    return wrapDoy(firstDoy_ + (std::max(columnOf(x) - LEAD, 0) + startSlot_) / 48);
}

int FluxRunner::zoneAt(qreal x) const
{
    const int c = columnOf(x);
    for (int i = 0; i < zones_.size(); ++i)
    {
        if (c >= zones_.at(i).start && c <= zones_.at(i).end)
            return i;
    }
    return -1;
}

bool FluxRunner::inThermal(qreal x) const
{
    const int c = columnOf(x);
    for (const auto& zone : zones_)
    {
        if (zone.thermal >= 0 && c >= zone.thermal && c < zone.thermal + THERMAL_WIDTH)
            return true;
    }
    return false;
}

bool FluxRunner::raining(qreal x) const
{
    const int c = columnOf(x);
    for (const auto& shower : showers_)
    {
        if (c >= shower.start && c <= shower.end)
            return true;
    }
    return false;
}

// ice on the ground: high up, when it snows
bool FluxRunner::icyGround() const
{
    return snowy_ && alpine(sites().at(site_));
}

int FluxRunner::patchAt(qreal x) const
{
    const int c = columnOf(x);
    return (c >= 0 && c < columnCount()) ? bars_.at(c).patch : -1;
}

qreal FluxRunner::gust(int zone) const
{
    // surges and lulls around a mean wind, never a jitter
    const Zone& z = zones_.at(zone);
    const qreal t = clockTime_;
    const qreal swing = 0.55 * std::sin(0.9 * t + z.phase)
                        + 0.30 * std::sin(2.3 * t + 1.7 * z.phase)
                        + 0.15 * z.noise;
    return spec_.gustMax * z.strength * std::clamp(0.35 * z.direction + 0.65 * swing, -1.0, 1.0);
}

qreal FluxRunner::rhythmDensity(int t) const
{
    // how likely a hazard is kept at half-hour t
    switch (rhythm_)
    {
        case Waves:
            return 0.6 + 0.4 * std::sin(2.0 * PI * t / rhythmPeriod_ + rhythmPhase_);
        case Clusters:
            for (int centre : clusters_)
            {
                if (std::abs(t - centre) <= 12)
                    return 1.0;
            }
            return 0.3;
        default:
            return 1.0;
    }
}

qreal FluxRunner::rhythmLateness(int t) const
{
    // how likely a hazard at half-hour t takes the harder of its ranges
    const qreal p = t / static_cast<qreal>(std::max(dataSlots_, 1));
    switch (rhythm_)
    {
        case Waves:
            return rhythmDensity(t);
        case Clusters:
            return rhythmDensity(t) > 0.5 ? 0.8 : 0.2;
        case HardFirst:
            return 1.0 - p;
        default:
            return p;
    }
}

int FluxRunner::points(int base) const
{
    return qRound(base * spec_.pointsFactor);
}

bool FluxRunner::generateLevel(bool hazards)
{
    bars_.clear();
    zones_.clear();
    tubes_.clear();
    moving_.clear();
    showers_.clear();
    patches_.clear();
    gapEnds_.clear();

    const Site& site = sites().at(site_);
    const int data = dataSlots_;

    // half-hourly NEE through the site's season: daytime uptake under the
    // week's cloud, respiration that follows the time of year, noisier nights
    const qreal warmth = 0.5 + 0.5 * std::cos(2.0 * PI * (firstDoy_ - 200) / 365.0);
    const qreal respirationBase = site.respiration * (0.4 + 0.6 * warmth);
    const qreal cloudLow = weather_ == 0 ? 0.85 : (weather_ == 1 ? 0.4 : 0.3);
    const qreal cloudHigh = weather_ == 2 ? 0.6 : 1.0;
    const qreal cloudStep = weather_ == 0 ? 0.03 : (weather_ == 1 ? 0.06 : 0.08);
    const qreal offset = uniform(-15.0, 15.0);
    QList<qreal> flux;
    qreal cloud = uniform(cloudLow, cloudHigh);
    qreal uptake = uniform(0.6, 1.0) * site.uptake * seasonFactor_;
    for (int t = 0; t < data; ++t)
    {
        if ((t + startSlot_) % 48 == 0)
            uptake = uniform(0.6, 1.0) * site.uptake * seasonFactor_;
        const qreal hour = hourOfSlot(t);
        const int day = (t + startSlot_) / 48;
        cloud = std::clamp(cloud + uniform(-cloudStep, cloudStep), cloudLow, cloudHigh);
        const qreal shade = (day == frontDay_) ? 0.2 : cloud;
        const qreal daylight = std::max(0.0, sunElevation(hour));
        const qreal respiration = respirationBase + 1.5 * std::sin(2.0 * PI * (hour - 9.0) / 24.0);
        // Box-Muller
        const qreal u1 = std::max(uniform(0.0, 1.0), 1e-9);
        const qreal gauss = std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * PI * uniform(0.0, 1.0));
        const qreal noise = (daylight > 0.0 ? 1.5 : 2.5) * gauss;
        flux.append(respiration - uptake * daylight * shade + noise);
    }

    // heights: zero flux near 150 px, 4 px per unit, never steeper than one
    // step-up per half-hour so that ordinary ground can always be walked
    QList<qreal> height;
    for (int t = 0; t < data; ++t)
    {
        qreal h = std::clamp(150.0 + offset + 4.0 * flux.at(t), 32.0, 200.0);
        h = std::round(h / 4.0) * 4.0;
        if (t > 0)
            h = std::clamp(h, height.last() - SLOPE, height.last() + SLOPE);
        height.append(h);
    }

    const int n = LEAD + data + TAIL;
    for (int c = 0; c < n; ++c)
    {
        const int t = std::clamp(c - LEAD, 0, data - 1);
        bars_.append({ FLOOR - height.at(t), flux.at(t), false, false, false, -1, -1 });
    }

    checkpointColumn_ = LEAD + data / 2;
    towerColumn_ = LEAD + data + TOWER_OFFSET;
    hutColumn_ = towerColumn_ + HUT_OFFSET;

    // nothing in the first sixteen half-hours, around the backup station or
    // close to the tower
    QList<bool> reserved(n, false);
    for (int c = 0; c < LEAD + 16; ++c)
        reserved[c] = true;
    for (int c = checkpointColumn_ - 10; c <= checkpointColumn_ + 10; ++c)
        reserved[c] = true;
    for (int c = LEAD + data - 10; c < n; ++c)
        reserved[c] = true;

    auto isFree = [&](int from, int to)
    {
        if (from < 0 || to >= n)
            return false;
        for (int c = from; c <= to; ++c)
        {
            if (reserved.at(c))
                return false;
        }
        return true;
    };
    auto reserve = [&](int from, int to)
    {
        for (int c = std::max(from, 0); c <= std::min(to, n - 1); ++c)
            reserved[c] = true;
    };
    auto heightOf = [&](int c) { return FLOOR - bars_.at(c).top; };
    auto setHeight = [&](int c, qreal h) { bars_[c].top = FLOOR - h; };
    auto count = [&](qreal per100, qreal multiplier)
    {
        return std::max(qRound(per100 * data / 100.0 * multiplier), 0);
    };
    auto isNight = [&](int t) { return sunElevation(hourOfSlot(t)) < 0.0; };

    // turbulence: by day, from the morning on, on a share of the days (never
    // around the backup station), each with a strength of its own
    const int days = (data + startSlot_ + 47) / 48;
    const qreal morning = std::max(8.0, sunrise_ + 1.0);
    const qreal share = std::clamp(spec_.zoneShare * site.zones, 0.0, 1.0);
    QList<QPair<int, int>> candidates;
    for (int day = 0; day < days; ++day)
    {
        const int start = day * 48 - startSlot_ + qRound(morning * 2.0) + between(0, 2);
        const int length = std::min(between(18, 24), static_cast<int>(2.0 * (sunset_ - morning)));
        const int end = std::min(start + length, data - 12);
        if (start < 16 || end - start < 10)
            continue;
        if (LEAD + end >= checkpointColumn_ - 10 && LEAD + start <= checkpointColumn_ + 10)
            continue;
        candidates.append({ start, end });
    }
    for (int i = 0; i < candidates.size(); ++i)
    {
        const bool last = i + 1 == candidates.size() && zones_.isEmpty();
        if (!chance(share) && !last)
            continue;
        zones_.append({ LEAD + candidates.at(i).first, LEAD + candidates.at(i).second,
                        uniform(spec_.zoneStrengthMin, spec_.zoneStrengthMax),
                        uniform(0.0, 2.0 * PI), 0.0, chance(0.65) ? 1 : -1, -1, false });
    }
    auto inZone = [&](int c)
    {
        for (const auto& zone : zones_)
        {
            if (c >= zone.start && c <= zone.end)
                return true;
        }
        return false;
    };

    // sampling tubes first, or the hazards leave them no room: a pair of
    // raised half-hours in, another pair out further on
    const int tubeCount = between(spec_.tubesMin, spec_.tubesMax);
    for (int attempt = 0; attempt < 400 && tubes_.size() < tubeCount; ++attempt)
    {
        const int entry = LEAD + between(24, std::max(data - 80, 25));
        const int exit = entry + between(30, 60);
        if (!isFree(entry - 4, entry + 1 + 4) || !isFree(exit - 4, exit + 1 + 4))
            continue;
        // never past the backup station or the tower in one go
        if (entry < checkpointColumn_ && exit > checkpointColumn_ - 10)
            continue;
        if (exit > towerColumn_ - 12)
            continue;
        for (int column : { entry, exit })
        {
            const qreal h = heightOf(column - 1) + TUBE_HEIGHT;
            for (int c = column; c <= column + 1; ++c)
            {
                setHeight(c, h);
                bars_[c].tube = true;
            }
            reserve(column, column + 1);
        }
        tubes_.append({ entry, exit, std::round(uniform(0.5, 1.5) * 10.0) / 10.0 });
    }

    if (hazards)
    {
        // missing data: pits, mostly at night (u*-filtered), in the level's rhythm
        const int pits = count(spec_.pitsPer100, site.pits);
        int placed = 0;
        for (int attempt = 0; attempt < 1000 && placed < pits; ++attempt)
        {
            const int t = between(16, data - 12);
            if (!isNight(t) && chance(0.6))
                continue;
            if (!chance(rhythmDensity(t)))
                continue;
            const bool late = chance(rhythmLateness(t));
            int width = late ? between(spec_.latePitMin, spec_.latePitMax)
                             : between(spec_.earlyPitMin, spec_.earlyPitMax);
            width = std::min(width, spec_.maxPit);
            const int c0 = LEAD + t;
            if (inZone(c0) || inZone(c0 + width - 1))
                width = std::min(width, spec_.maxZonePit);
            if (!isFree(c0 - spec_.pad, c0 + width - 1 + spec_.pad))
                continue;
            // the landing may be at most a little higher than the take-off
            if (bars_.at(c0 - 1).top - bars_.at(c0 + width).top > spec_.maxLandingRise)
                continue;
            for (int c = c0; c < c0 + width; ++c)
                bars_[c].gap = true;
            reserve(c0, c0 + width - 1);
            gapEnds_.append(c0 + width);
            ++placed;
        }

        // spikes: walls of one or two half-hours, always a jumpable rise
        // above the half-hour you jump from
        const int walls = count(spec_.wallsPer100, site.walls);
        placed = 0;
        for (int attempt = 0; attempt < 1000 && placed < walls; ++attempt)
        {
            const int t = between(16, data - 12);
            if (!chance(rhythmDensity(t)))
                continue;
            const int c0 = LEAD + t;
            const int width = chance(spec_.doubleWallChance) ? 2 : 1;
            if (!isFree(c0 - spec_.pad, c0 + width - 1 + spec_.pad))
                continue;
            const bool late = chance(rhythmLateness(t));
            qreal rise = late ? uniform(spec_.lateRiseMin, spec_.lateRiseMax)
                              : uniform(spec_.earlyRiseMin, spec_.earlyRiseMax);
            rise = std::floor(std::min(rise, CAP_RISE) / 4.0) * 4.0;
            const qreal h = std::min(heightOf(c0 - 1) + rise, 300.0);
            for (int c = c0; c < c0 + width; ++c)
            {
                setHeight(c, h);
                bars_[c].spike = true;
            }
            reserve(c0, c0 + width - 1);
            ++placed;
        }
    }

    // non-stationary stretches last, in what room is left: they bob as one,
    // level with the half-hour before
    const int runs = std::max(qRound(between(spec_.movingMin, spec_.movingMax) * site.moving), 0);
    for (int attempt = 0; attempt < 300 && moving_.size() < runs; ++attempt)
    {
        const int c0 = LEAD + between(20, data - 20);
        const int length = between(3, 6);
        if (!isFree(c0 - 4, c0 + length - 1 + 4))
            continue;
        const qreal h = heightOf(c0 - 1);
        const int index = static_cast<int>(moving_.size());
        for (int c = c0; c < c0 + length; ++c)
        {
            setHeight(c, h);
            bars_[c].moving = index;
        }
        moving_.append({ c0, c0 + length - 1, spec_.movingAmplitude, spec_.movingPeriod,
                         uniform(0.0, 2.0 * PI) });
        reserve(c0, c0 + length - 1);
    }

    // ice high up when it snows: on free ground only, a pad clear of every
    // pit and wall, so that no take-off is ever made from it
    if (hazards && icyGround())
    {
        const int wanted = count(spec_.dangersPer100, site.dangers);
        for (int attempt = 0; attempt < 400 && patches_.size() < wanted; ++attempt)
        {
            const int c0 = LEAD + between(20, data - 16);
            const int width = between(2, 6);
            if (!isFree(c0 - spec_.pad, c0 + width - 1 + spec_.pad))
                continue;
            const int index = static_cast<int>(patches_.size());
            for (int c = c0; c < c0 + width; ++c)
                bars_[c].patch = index;
            patches_.append({ c0, c0 + width - 1, false });
            reserve(c0, c0 + width - 1);
        }
    }

    // showers, out of the turbulence zones: the site and the week's weather
    // decide how many
    qreal showerScale = site.showers * (weather_ == 2 ? 1.3 : (weather_ == 0 ? 0.7 : 1.0));
    if (modifiers_ & StormWeek)
        showerScale *= 2.0;
    const int showerCount = std::min(qRound(between(spec_.showersMin, spec_.showersMax) * showerScale), 6);
    if (frontDay_ >= 0)
    {
        // the front's own shower, in its daytime
        const int start = frontDay_ * 48 - startSlot_ + 22;
        const int end = start + 16;
        if (start >= 20 && end < data - 12)
            showers_.append({ LEAD + start, LEAD + end, false });
    }
    for (int attempt = 0; attempt < 200 && showers_.size() < showerCount; ++attempt)
    {
        const int start = LEAD + between(20, std::max(data - 40, 21));
        const int end = start + between(15, 25);
        bool clear = true;
        for (int c = start; c <= end && clear; ++c)
            clear = !inZone(c);
        for (const auto& other : showers_)
        {
            if (start <= other.end + 10 && end >= other.start - 10)
                clear = false;
        }
        if (clear)
            showers_.append({ start, end, false });
    }

    // an updraft in the middle of each zone, where there is ground to stand on
    for (auto& zone : zones_)
    {
        const int middle = (zone.start + zone.end) / 2 - 1;
        bool solid = true;
        for (int c = middle - 2; c <= middle + THERMAL_WIDTH + 1; ++c)
            solid = solid && !bars_.at(c).gap;
        zone.thermal = solid ? middle : -1;
    }

    std::sort(gapEnds_.begin(), gapEnds_.end());
    return true;
}

bool FluxRunner::verifyLevel() const
{
    const int n = columnCount();

    // the highest and lowest a surface ever gets
    auto highest = [this](int c)
    {
        const Bar& bar = bars_.at(c);
        return bar.moving >= 0 ? bar.top - moving_.at(bar.moving).amplitude : bar.top;
    };
    auto lowest = [this](int c)
    {
        const Bar& bar = bars_.at(c);
        return bar.moving >= 0 ? bar.top + moving_.at(bar.moving).amplitude : bar.top;
    };
    // how far apart two surfaces can be; half-hours of one run move together
    auto spread = [&](int a, int b)
    {
        const Bar& first = bars_.at(a);
        const Bar& second = bars_.at(b);
        if (first.moving >= 0 && first.moving == second.moving)
            return std::abs(first.top - second.top);
        return std::max(std::abs(highest(a) - lowest(b)), std::abs(lowest(a) - highest(b)));
    };
    auto runUp = [&](int before)
    {
        // RUN_UP solid, level-enough half-hours ending at column before
        if (before - RUN_UP + 1 < 0)
            return false;
        for (int c = before - RUN_UP + 1; c <= before; ++c)
        {
            if (bars_.at(c).gap)
                return false;
            if (c > before - RUN_UP + 1 && spread(c - 1, c) > STEP_UP)
                return false;
        }
        return true;
    };
    auto zoned = [this](int c)
    {
        for (const auto& zone : zones_)
        {
            if (c >= zone.start && c <= zone.end)
                return true;
        }
        return false;
    };

    // the caps, whatever the level asked for, and the jump itself as the
    // final judge: no pit may need more than three quarters of its reach
    for (const auto& run : moving_)
    {
        if (run.amplitude > CAP_MOVING_AMPLITUDE || run.period < CAP_MOVING_PERIOD)
            return false;
    }
    for (int c = 1; c < n; ++c)
    {
        if (bars_.at(c).gap)
        {
            if (bars_.at(c - 1).gap)
                continue;
            int end = c;
            while (end < n && bars_.at(end).gap)
                ++end;
            const int width = end - c;
            bool inZone = false;
            for (int g = c; g < end; ++g)
                inZone = inZone || zoned(g);
            if (end >= n || width > (inZone ? CAP_ZONE_PIT : CAP_PIT))
                return false;
            const qreal landing = lowest(c - 1) - highest(end);
            if (landing > CAP_LANDING_RISE)
                return false;
            if (width * BAR_W > REACH_SHARE * reach(landing, inZone ? spec_.gustMax : 0.0))
                return false;
            if (!runUp(c - 1))
                return false;
            continue;
        }
        if (bars_.at(c - 1).gap)
            continue;
        const qreal rise = lowest(c - 1) - highest(c);
        if (bars_.at(c - 1).moving >= 0 && bars_.at(c - 1).moving == bars_.at(c).moving)
            continue;
        if (rise > STEP_UP && (rise > CAP_RISE || !runUp(c - 1)))
            return false;
    }
    return true;
}

void FluxRunner::buildSamples()
{
    // The raw trace through the half-hourly levels: joined smoothly from
    // one half-hour's centre to the next, with turbulence on top - ragged by
    // day, quiet at night apart from the odd burst. Spikes are what they are
    // in raw data, single-sample outliers standing out of the trace; tubes
    // stay flat for their pipe; the tower and the hut stand on level ground.
    samples_.clear();
    const int n = columnCount();
    auto gauss = []()
    {
        const qreal u1 = std::max(uniform(0.0, 1.0), 1e-9);
        return std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * PI * uniform(0.0, 1.0));
    };
    auto smooth = [&](int c)
    {
        const Bar& bar = bars_.at(c);
        return !bar.gap && !bar.spike && !bar.tube;
    };

    //> On the player's own data, the wiggles are the column's, read in
    //> order from a random place: real turbulence on the level's layout,
    //> at the size the made-up kind has, so every level stays clearable.
    const GameData& data = GameData::instance();
    size_t cursor = data.active() ? size_t(data.randomStart(n * SAMPLES_PER_SLOT + 10)) : 0;
    auto noise = [&]()
    {
        if (!data.active())
            return gauss();
        const auto& values = data.values();
        for (int tries = 0; tries < 50; ++tries)
        {
            const float z = values[cursor % values.size()];
            ++cursor;
            if (!std::isnan(z))
                return qreal(z);
        }
        return 0.0;
    };

    qreal turbulence = 0.0;
    int burst = 0;
    for (int c = 0; c < n; ++c)
    {
        const Bar& bar = bars_.at(c);

        if (bar.spike)
        {
            if (c > 0 && bars_.at(c - 1).spike)
                continue;
            int end = c;
            while (end < n && bars_.at(end).spike)
                ++end;
            // the trace carries on from the ground before to the ground after;
            // the outliers stand out of it, a lone needle for one half-hour and
            // a jagged cluster for two, the tallest at the half-hour's level
            const qreal before = bars_.at(std::max(c - 1, 0)).top;
            const qreal after = bars_.at(std::min(end, n - 1)).top;
            const QList<QPair<int, qreal>> needles = (end - c == 1)
                ? QList<QPair<int, qreal>> { { 2, 1.0 } }
                : QList<QPair<int, qreal>> { { 3, 0.8 }, { 5, 1.0 }, { 8, 0.65 } };
            const int count = (end - c) * SAMPLES_PER_SLOT;
            for (int i = 0; i < count; ++i)
            {
                turbulence = std::clamp(0.55 * turbulence + TURBULENCE_DAY * noise(),
                                        -TURBULENCE_MAX, TURBULENCE_MAX);
                qreal ground = before + (after - before) * (i + 0.5) / count + turbulence;
                if (!samples_.isEmpty() && !samples_.last().gap && !samples_.last().tube)
                    ground = std::clamp(ground, samples_.last().base - SAMPLE_STEP,
                                        samples_.last().base + SAMPLE_STEP);
                Sample sample { ground, ground, -1, false, false, false };
                for (const auto& needle : needles)
                {
                    if (needle.first == i)
                    {
                        sample.top = ground - needle.second * (ground - bar.top);
                        sample.spike = true;
                    }
                }
                samples_.append(sample);
            }
            continue;
        }

        const bool night = sunElevation(hourOfSlot(c - LEAD)) < 0.0;
        const bool level = bar.tube || c >= towerColumn_ - 3;
        for (int k = 0; k < SAMPLES_PER_SLOT; ++k)
        {
            Sample sample { bar.top, bar.top, bar.moving, bar.gap, false, bar.tube };
            if (bar.gap)
            {
                samples_.append(sample);
                continue;
            }

            // towards the neighbouring half-hour's centre, if it is ordinary ground
            const qreal f = (k + 0.5) / SAMPLES_PER_SLOT - 0.5;
            const int neighbour = f < 0.0 ? c - 1 : c + 1;
            if (!level && smooth(c) && neighbour >= 0 && neighbour < n && smooth(neighbour)
                && bars_.at(neighbour).moving == bar.moving)
                sample.top += (bars_.at(neighbour).top - bar.top) * std::abs(f);

            if (!level)
            {
                if (night && burst == 0 && chance(0.004))
                    burst = between(10, 20);
                const qreal sigma = burst > 0 ? TURBULENCE_BURST
                                              : (night ? TURBULENCE_NIGHT : TURBULENCE_DAY);
                burst = std::max(burst - 1, 0);
                turbulence = std::clamp(0.55 * turbulence + sigma * noise(),
                                        -TURBULENCE_MAX, TURBULENCE_MAX);
                sample.top += turbulence;
                // never a step between two points that cannot be walked
                if (!samples_.isEmpty())
                {
                    const Sample& previous = samples_.last();
                    if (!previous.gap && !previous.tube && previous.moving == sample.moving)
                        sample.top = std::clamp(sample.top, previous.base - SAMPLE_STEP,
                                                previous.base + SAMPLE_STEP);
                }
            }
            sample.base = sample.top;
            samples_.append(sample);
        }
    }
}

void FluxRunner::placeThings()
{
    foes_.clear();
    blocks_.clear();
    coins_.clear();
    pickups_.clear();
    shots_.clear();

    const int n = columnCount();
    auto plain = [this](int c)
    {
        const Bar& bar = bars_.at(c);
        return !bar.gap && !bar.spike && !bar.tube && bar.moving < 0 && bar.patch < 0;
    };
    // a flat, plain stretch from c of the given length
    auto flat = [&](int c, int length)
    {
        if (c < 0 || c + length > n)
            return false;
        for (int i = c; i < c + length; ++i)
        {
            if (!plain(i) || std::abs(bars_.at(i).top - bars_.at(c).top) > 8.0)
                return false;
        }
        return true;
    };
    // no hazard starting within reach columns after c
    auto clearAhead = [&](int c, int reach)
    {
        for (int i = c; i <= std::min(c + reach, n - 1); ++i)
        {
            if (!plain(i))
                return false;
        }
        return true;
    };

    // good half-hours: arcs along the jump over every pit and wall, which
    // also show the way
    for (int c = 1; c < n - 1; ++c)
    {
        const Bar& bar = bars_.at(c);
        const bool pitStart = bar.gap && !bars_.at(c - 1).gap;
        const bool wallStart = bar.spike && !bars_.at(c - 1).spike;
        if (!pitStart && !wallStart)
            continue;
        int end = c;
        while (end < n && (pitStart ? bars_.at(end).gap : bars_.at(end).spike))
            ++end;
        const qreal base = bars_.at(c - 1).top - 36.0;
        const qreal x0 = (c - 1) * BAR_W;
        const qreal x1 = (end + 1) * BAR_W;
        const qreal apex = pitStart ? 80.0 : (bars_.at(c - 1).top - bar.top) + 50.0;
        for (int k = 1; k <= 5; ++k)
        {
            const qreal f = k / 6.0;
            coins_.append({ QPointF(x0 + f * (x1 - x0), base - 4.0 * apex * f * (1.0 - f)), false });
        }
    }

    // rows on the ground, and logger blocks above it
    const int data = dataSlots_;
    const Site& site = sites().at(site_);
    QList<int> blockColumns;
    for (int c = LEAD + 6; c < LEAD + data - 8; c += between(9, 15))
    {
        if (flat(c, 6) && clearAhead(c, 10) && chance(spec_.coinRowChance))
        {
            const int count = between(3, 5);
            for (int i = 0; i < count; ++i)
                coins_.append({ QPointF((c + i) * BAR_W + BAR_W / 2, bars_.at(c).top - 36.0), false });
        }
        else if (flat(c - 1, 6) && clearAhead(c, 6) && blockColumns.size() < spec_.maxBlocks
                 && chance(0.6))
        {
            const int group = between(1, 3);
            for (int i = 0; i < group; ++i)
                blockColumns.append(c + i);
        }
    }

    // what is in the blocks: a hat early and one after the backup station,
    // filters around 40 % and 75 %, coffee, as many as the level allows; the
    // rest hold half-hours
    QList<Item> items(blockColumns.size(), Item::Coin);
    auto nearestTo = [&](int column, Item item)
    {
        int best = -1;
        for (int i = 0; i < blockColumns.size(); ++i)
        {
            if (items.at(i) != Item::Coin)
                continue;
            if (best < 0 || std::abs(blockColumns.at(i) - column) < std::abs(blockColumns.at(best) - column))
                best = i;
        }
        if (best >= 0)
            items[best] = item;
    };
    if (spec_.hats > 0)
        nearestTo(LEAD + data / 8, Item::Hat);
    if (spec_.hats > 1)
        nearestTo(checkpointColumn_ + 24, Item::Hat);
    if (spec_.filters > 0)
        nearestTo(LEAD + data * 2 / 5, Item::Filter);
    for (int i = 1; i < spec_.filters; ++i)
        nearestTo(LEAD + data * 3 / 4, Item::Filter);
    for (int i = 0; i < spec_.coffees; ++i)
        nearestTo(LEAD + between(data / 5, data - 30), Item::Coffee);
    for (int i = 2; i < spec_.hats; ++i)
        nearestTo(LEAD + between(data / 4, data - 20), Item::Hat);
    blockCoins_ = 0;
    for (int i = 0; i < blockColumns.size(); ++i)
    {
        const int c = blockColumns.at(i);
        const bool many = items.at(i) == Item::Coin && chance(0.3);
        const int coins = items.at(i) == Item::Coin ? (many ? 5 : 1) : 0;
        blockCoins_ += coins;
        blocks_.append({ c, bars_.at(c).top - BLOCK_HEIGHT, items.at(i), std::max(coins, 1), 0.0, false });
    }

    auto farFromRespawn = [&](int c, int distance)
    {
        return std::abs(c - 3) > distance && std::abs(c - checkpointColumn_) > distance;
    };

    // Reviewer 2: on flat ground, clear of take-offs and respawn points
    const int gapMin = std::max(qRound(spec_.reviewerGapMin / site.reviewers), 4);
    const int gapMax = std::max(qRound(spec_.reviewerGapMax / site.reviewers), gapMin + 1);
    for (int c = LEAD + 20; c < LEAD + data - 6; c += between(gapMin, gapMax))
    {
        if (!flat(c - 2, 6) || !clearAhead(c - 4, 8) || !farFromRespawn(c, 6))
            continue;
        Foe foe { FoeKind::Reviewer,
                  { QPointF(c * BAR_W + BAR_W / 2, bars_.at(c).top), QPointF(), 11.0, 24.0, true },
                  {}, 0.0, 0.0, -1, true, false, false };
        foe.spawn = foe.body;
        foes_.append(foe);
    }

    // ebullition bubbles in a share of the pits
    const qreal bubbles = std::min(spec_.bubbleChance + site.bubbles, 1.0);
    for (int c = 1; c < n; ++c)
    {
        if (!bars_.at(c).gap || bars_.at(c - 1).gap || !chance(bubbles))
            continue;
        int end = c;
        while (end < n && bars_.at(end).gap)
            ++end;
        const qreal x = (c + end) * BAR_W / 2.0;
        Foe foe { FoeKind::Bubble,
                  { QPointF(x, FLOOR + 30.0), QPointF(), 9.0, 18.0, false },
                  {}, uniform(0.5, 2.5), 0.0, 1, true, false, false };
        foe.spawn = foe.body;
        foes_.append(foe);
    }

    // advection puffs, mostly at night
    const int puffCount = std::max(qRound(spec_.puffsPer100 * data / 100.0 * site.puffs), 0);
    int puffs = 0;
    for (int attempt = 0; attempt < 400 && puffs < puffCount; ++attempt)
    {
        const int c = LEAD + between(30, data - 10);
        const bool night = sunElevation(hourOfSlot(c - LEAD)) < 0.0;
        if ((!night && chance(0.75)) || !farFromRespawn(c, 10))
            continue;
        Foe foe { FoeKind::Puff,
                  { QPointF(c * BAR_W, bars_.at(c).top - 41.0), QPointF(), 13.0, 14.0, false },
                  {}, 0.0, 0.0, -1, true, false, false };
        foe.spawn = foe.body;
        foes_.append(foe);
        ++puffs;
    }

    // the site's own danger: a cone, a beechnut or a rock above plain
    // ground, a cow or a tractor on a stretch of its own, under the canopy a
    // swarm of midges from dusk to dawn; ice is already part of the ground
    if (icyGround())
        return;
    const int dangerCount = std::max(qRound(spec_.dangersPer100 * data / 100.0 * site.dangers), 0);
    auto add = [this](FoeKind kind, const QPointF& feet, qreal halfW, qreal height, bool grounded,
                      qreal timer)
    {
        Foe foe { kind, { feet, QPointF(), halfW, height, grounded }, {}, timer, 0.0, -1, true, false, false };
        foe.spawn = foe.body;
        foes_.append(foe);
    };
    QList<int> taken;
    for (int attempt = 0; attempt < 400 && taken.size() < dangerCount; ++attempt)
    {
        const int c = LEAD + between(24, data - 12);
        if (!farFromRespawn(c, 8))
            continue;
        bool crowded = false;
        for (int other : taken)
            crowded = crowded || std::abs(other - c) < 8;
        if (crowded)
            continue;
        const qreal x = c * BAR_W + BAR_W / 2;
        const qreal top = bars_.at(c).top;
        const qreal sun = sunElevation(hourOfSlot(c - LEAD));
        const SiteKind kind = static_cast<SiteKind>(site_);
        switch (kind)
        {
            case Laegeren:
            case Davos:
            case Hoenggerberg:
            case AlpWeissenstein:
            {
                if (subCanopy_ && sun <= 0.15)
                {
                    for (int i = 0; i < 3; ++i)
                        add(FoeKind::Midge, QPointF(x + 16.0 * i, top - 70.0 - 14.0 * i), 6.0, 10.0, false,
                            uniform(0.0, 2.0 * PI));
                    break;
                }
                if (!flat(c - 2, 5))
                    continue;
                const bool rock = kind == AlpWeissenstein;
                add(FoeKind::Faller, QPointF(x, top), rock ? 9.0 : 6.0, rock ? 18.0 : 14.0, false, FALL_WARNING_S);
                break;
            }
            case Chamau:
            case Fruebuel:
            case Oensingen:
            case Forel:
                if (!flat(c - 2, 6) || !clearAhead(c - 4, 8))
                    continue;
                if (kind == Fruebuel || kind == Forel)
                    add(FoeKind::Cow, QPointF(x, top), 16.0, 26.0, true, 0.0);
                else
                    add(FoeKind::Tractor, QPointF(x, top), 20.0, 30.0, true, 0.0);
                break;
            case SiteCount:
                break;
        }
        taken.append(c);
    }
}

////////////////////////////////////////////////////////////////////////////////
// FluxRunner: the run

namespace {

bool isGameKey(int key)
{
    switch (key)
    {
        case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down:
        case Qt::Key_A: case Qt::Key_D: case Qt::Key_W: case Qt::Key_S:
        case Qt::Key_Space: case Qt::Key_X: case Qt::Key_Shift:
        case Qt::Key_P: case Qt::Key_Escape:
            return true;
        default:
            return false;
    }
}

void sound(const char* name)
{
    GameAudio::instance().play(QString::fromLatin1(name));
}

// the control a game key stands for; only asked of game keys
FluxRunner::Control keyControl(int key)
{
    switch (key)
    {
        case Qt::Key_Left: case Qt::Key_A:
            return FluxRunner::Control::Left;
        case Qt::Key_Right: case Qt::Key_D:
            return FluxRunner::Control::Right;
        case Qt::Key_Space: case Qt::Key_Up: case Qt::Key_W:
            return FluxRunner::Control::Jump;
        case Qt::Key_Down: case Qt::Key_S:
            return FluxRunner::Control::Down;
        case Qt::Key_X: case Qt::Key_Shift:
            return FluxRunner::Control::Fire;
        default:
            return FluxRunner::Control::Pause;
    }
}

// Ctrl is never a game key: Ctrl+A runs the processing
bool commandModifiers(const QKeyEvent* event)
{
    return event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
}

} // namespace

void FluxRunner::tick()
{
    const qreal dt = std::min(clock_.restart() / 1000.0, 0.1);

    if (state_ != State::Paused && state_ != State::Idle)
    {
        for (int i = pops_.size() - 1; i >= 0; --i)
        {
            pops_[i].age += dt;
            if (pops_[i].age > POP_S)
                pops_.removeAt(i);
        }
        bannerAge_ += dt;

        // the sky follows the time of day under the camera, without jumps
        const qreal centre = cameraX_ + viewWidth() / 2.0;
        const qreal night = nightAt(centre);
        const qreal elevation = std::sin(PI * (hourAt(centre) - 5.5) / 15.0);
        QColor target = mix(DAY_SKY, NIGHT_SKY, night);
        target = mix(target, DAWN_SKY, 0.65 * std::exp(-std::pow(elevation / 0.15, 2)));
        sky_ = mix(sky_, target, std::min(1.0, dt / 0.6));
    }

    // the rover hums only while the level runs
    if (state_ != State::Running)
        GameAudio::instance().setLoop(QStringLiteral("rover_hum"), false);

    switch (state_)
    {
        case State::Card:
            stateTime_ += dt;
            if (stateTime_ >= cardDuration_ && !cardHeld_)
            {
                state_ = State::Running;
                accumulator_ = 0.0;
            }
            break;

        case State::Running:
            accumulator_ += dt;
            while (accumulator_ >= STEP_S && state_ == State::Running)
            {
                step(STEP_S);
                accumulator_ -= STEP_S;
            }
            break;

        case State::Dying:
        {
            const qreal before = stateTime_;
            stateTime_ += dt;
            // a moment's stillness, then the hop off the screen; a pit
            // has already taken care of the leaving
            if (!diedInPit_)
            {
                if (before < 0.4 && stateTime_ >= 0.4)
                    player_.vel = QPointF(0.0, -600.0);
                if (stateTime_ >= 0.4)
                {
                    player_.vel.setY(std::min(player_.vel.y() + G_FALL * dt, FALL_MAX));
                    player_.feet.ry() += player_.vel.y() * dt;
                }
            }
            if (stateTime_ >= 1.6)
            {
                --lives_;
                ++livesLost_;
                if (lives_ <= 0)
                {
                    timedOut_ = diedOfDeadline_;
                    finishLevel(false);
                }
                else
                {
                    cardLine_ = pickFresh(diedOfDeadline_ ? deadlineDeathLines()
                                          : diedInPit_ ? pitDeathLines() : foeDeathLines());
                    // a missed deadline is extended, shorter
                    if (diedOfDeadline_)
                        deadline_ = std::max(60.0, 0.4 * levelDeadline_);
                    diedOfDeadline_ = false;
                    respawn();
                }
            }
            break;
        }

        case State::Piping:
        {
            stateTime_ += dt;
            const Tube& tube = tubes_.at(tubeIndex_);
            if (clearStage_ == 0)
            {
                // drawn in
                player_.feet.ry() += 140.0 * dt;
                if (stateTime_ >= 0.45)
                {
                    clearStage_ = 1;
                    stateTime_ = 0.0;
                    player_.feet = QPointF(tube.exitColumn * BAR_W + BAR_W,
                                           bars_.at(tube.exitColumn).top + PLAYER_HEIGHT);
                    const qreal view = viewWidth();
                    cameraX_ = std::clamp(std::max(cameraX_, player_.feet.x() - 0.45 * view), 0.0,
                                          std::max(columnCount() * BAR_W - view, 0.0));
                    addPop(QPointF(player_.feet.x(), bars_.at(tube.exitColumn).top - 20.0),
                           pickFresh(tubePops()).arg(tube.lag, 0, 'f', 1), ICE);
                }
            }
            else if (clearStage_ == 1)
            {
                // the time lag of this tube
                if (stateTime_ >= tube.lag)
                {
                    clearStage_ = 2;
                    stateTime_ = 0.0;
                }
            }
            else
            {
                player_.feet.ry() -= 140.0 * dt;
                const qreal top = bars_.at(tube.exitColumn).top;
                if (player_.feet.y() <= top)
                {
                    player_.feet.setY(top);
                    player_.vel = QPointF();
                    player_.grounded = true;
                    clearStage_ = 0;
                    state_ = State::Running;
                    accumulator_ = 0.0;
                    // pits skipped through the tube were not jumped
                    while (nextGap_ < gapEnds_.size()
                           && gapEnds_.at(nextGap_) * BAR_W <= player_.feet.x())
                        ++nextGap_;
                }
            }
            break;
        }

        case State::Cleared:
        {
            stateTime_ += dt;
            const qreal ground = bars_.at(towerColumn_).top;
            if (clearStage_ == 0)
            {
                // down the mast, with the flag
                flagY_ = std::min(flagY_ + 300.0 * dt, ground - 30.0);
                player_.feet.setY(std::min(player_.feet.y() + 300.0 * dt, ground));
                if (player_.feet.y() >= ground && flagY_ >= ground - 30.0)
                {
                    clearStage_ = 1;
                    stateTime_ = 0.0;
                }
            }
            else if (clearStage_ == 1)
            {
                // and into the logger hut
                facingLeft_ = false;
                player_.feet.rx() += 120.0 * dt;
                runDistance_ += 120.0 * dt;
                player_.feet.setY(groundTop(player_.feet.x()));
                const qreal view = viewWidth();
                cameraX_ = std::clamp(std::max(cameraX_, player_.feet.x() - 0.45 * view), 0.0,
                                      std::max(columnCount() * BAR_W - view, 0.0));
                if (player_.feet.x() >= hutColumn_ * BAR_W + BAR_W / 2)
                {
                    clearStage_ = 2;
                    stateTime_ = 0.0;
                    addPop(QPointF(player_.feet.x(), player_.feet.y() - 70.0),
                           pickFresh(flagPops()), COIN_GREEN);
                }
            }
            else if (stateTime_ >= 0.8)
            {
                finishLevel(true);
            }
            break;
        }

        case State::Over:
            stateTime_ += dt;
            if (stateTime_ >= OVER_S)
            {
                timer_->stop();
                state_ = State::Idle;
                held_ = 0;
                if (cleared_)
                    emit levelCleared(result());
                else
                    emit runOver(result());
                return;
            }
            break;

        case State::Idle:
        case State::Paused:
            break;
    }

    update();
}

void FluxRunner::step(qreal dt)
{
    runTime_ += dt;
    clockTime_ += dt;
    deadline_ -= dt;
    invulnerable_ = std::max(invulnerable_ - dt, 0.0);
    coffee_ = std::max(coffee_ - dt, 0.0);
    fireCooldown_ = std::max(fireCooldown_ - dt, 0.0);
    for (auto& block : blocks_)
        block.bump = std::max(block.bump - 40.0 * dt, 0.0);

    updateAtmosphere(dt);
    updateRover(dt);

    const qreal previousFeet = player_.feet.y();
    updatePlayer(dt);
    if (state_ != State::Running)
        return;

    // the camera only goes forward, as in the original
    const qreal view = viewWidth();
    cameraX_ = std::clamp(std::max(cameraX_, player_.feet.x() - 0.45 * view), 0.0,
                          std::max(columnCount() * BAR_W - view, 0.0));

    updateFoes(dt);
    updatePickups(dt);
    updateShots(dt);
    collectCoins();
    touchFoes(previousFeet);
    if (state_ != State::Running)
        return;

    const qreal x = player_.feet.x();

    while (nextGap_ < gapEnds_.size() && x - player_.halfW > gapEnds_.at(nextGap_) * BAR_W)
    {
        ++nextGap_;
        ++gapsBridged_;
    }

    if (!checkpointTaken_ && x > checkpointColumn_ * BAR_W + BAR_W / 2)
    {
        checkpointTaken_ = true;
        respawnColumn_ = checkpointColumn_;
        sound("checkpoint");
        addPop(QPointF(checkpointColumn_ * BAR_W + BAR_W / 2,
                       groundTop(checkpointColumn_ * BAR_W + BAR_W / 2) - 70.0),
               pickFresh(checkpointPops()), COIN_GREEN);
    }

    const int zone = zoneAt(x);
    if (zone >= 0 && !zones_.at(zone).announced)
    {
        zones_[zone].announced = true;
        announce(pickFresh(turbulenceBanners()), AMBER);
    }
    for (auto& shower : showers_)
    {
        const int c = columnOf(x);
        if (!shower.announced && c >= shower.start && c <= shower.end)
        {
            shower.announced = true;
            addPop(QPointF(x, player_.feet.y() - 80.0),
                   pickFresh(snowy_ ? snowPops() : rainPops()), ICE);
        }
    }

    // ice to slide on, named as it comes into view
    for (int i = 0; i < patches_.size() && !dangerAnnounced_; ++i)
    {
        if (patches_.at(i).start * BAR_W < cameraX_ + 0.8 * viewWidth())
            noticeDanger(DangerIce);
    }
    const int patch = patchAt(x);
    if (patch >= 0 && player_.grounded)
    {
        Patch& here = patches_[patch];
        if (!here.announced)
        {
            here.announced = true;
            addPop(QPointF(x, player_.feet.y() - 80.0), pickFresh(icePops()), ICE);
        }
    }
    const qreal night = nightAt(x);
    if (night > 0.8 && !nightAnnounced_ && runTime_ > 2.0)
    {
        nightAnnounced_ = true;
        announce(pickFresh(nightLines()), ICE);
    }
    else if (night < 0.2)
    {
        nightAnnounced_ = false;
    }

    if (x + player_.halfW >= towerColumn_ * BAR_W + BAR_W / 2 - 2.0)
    {
        reachTower();
        return;
    }
    if (player_.feet.y() > FLOOR + DEATH_DEPTH)
    {
        die(true);
        return;
    }
    if (deadline_ <= 0.0)
    {
        // the deadline costs a life rather than the run, as in the original
        deadline_ = 0.0;
        diedOfDeadline_ = true;
        sound("deadline");
        die(false);
    }
}

FluxRunner::Move FluxRunner::moveBody(Body &body, qreal dt, qreal stepUp)
{
    Move move { false, false, -1 };

    // across first: walk the columns the leading edge enters this step
    const qreal vx = body.vel.x();
    if (vx != 0.0)
    {
        const int dir = vx > 0.0 ? 1 : -1;
        const qreal x = body.feet.x();
        const qreal nx = x + vx * dt;
        const int from = sampleOf(x + dir * body.halfW - dir * EPS);
        const int to = sampleOf(nx + dir * body.halfW - dir * EPS);
        qreal resolved = nx;
        qreal feet = body.feet.y();
        for (int c = from + dir; dir > 0 ? c <= to : c >= to; c += dir)
        {
            // the trace is solid down to the floor; blocks only where they are
            qreal obstacle = surfaceAt(c);
            const qreal sampleLeft = c * SAMPLE_W;
            for (const auto& block : blocks_)
            {
                const qreal x0 = block.column * BAR_W;
                if (sampleLeft + SAMPLE_W <= x0 + EPS || sampleLeft >= x0 + BLOCK - EPS)
                    continue;
                const qreal top = block.bottom - BLOCK;
                if (top < feet - EPS && block.bottom > feet - body.height + EPS)
                    obstacle = std::min(obstacle, top);
            }
            if (obstacle < feet - stepUp - EPS)
            {
                resolved = dir > 0 ? c * SAMPLE_W - body.halfW - EPS
                                   : (c + 1) * SAMPLE_W + body.halfW + EPS;
                move.hitWall = true;
                break;
            }
            if (body.grounded && obstacle < feet)
                feet = obstacle;    // a step up, walked rather than jumped
        }
        body.feet = QPointF(resolved, feet);
        if (move.hitWall)
            body.vel.setX(0.0);
    }

    // then down or up
    const qreal left = body.feet.x() - body.halfW;
    const qreal right = body.feet.x() + body.halfW;
    const qreal feet = body.feet.y();
    const qreal next = feet + body.vel.y() * dt;
    if (body.vel.y() >= 0.0)
    {
        // a sweep from where the feet were, so nothing falls through a top
        qreal land = INF;
        for (int c = sampleOf(left + EPS); c <= sampleOf(right - EPS); ++c)
        {
            const qreal top = surfaceAt(c);
            if (feet <= top + 0.5 && next >= top)
                land = std::min(land, top);
        }
        for (const auto& block : blocks_)
        {
            const qreal x0 = block.column * BAR_W;
            if (right <= x0 + EPS || left >= x0 + BLOCK - EPS)
                continue;
            const qreal top = block.bottom - BLOCK;
            if (feet <= top + 0.5 && next >= top)
                land = std::min(land, top);
        }

        if (land < INF)
        {
            body.feet.setY(land);
            body.vel.setY(0.0);
            move.landed = !body.grounded;
            body.grounded = true;
        }
        else if (body.grounded)
        {
            // follow the ground down a gentle slope, or up a rising
            // platform, or leave it
            const qreal support = supportTop(left, right, feet);
            if (support < INF && support - feet <= SNAP_DOWN)
            {
                body.feet.setY(support);
                body.vel.setY(0.0);
            }
            else
            {
                body.grounded = false;
                body.feet.setY(next);
            }
        }
        else
        {
            body.feet.setY(next);
        }
    }
    else
    {
        // rising: only blocks have ceilings
        body.grounded = false;
        qreal resolved = next;
        const qreal head = feet - body.height;
        const qreal nextHead = next - body.height;
        for (int i = 0; i < blocks_.size(); ++i)
        {
            const auto& block = blocks_.at(i);
            const qreal x0 = block.column * BAR_W;
            const qreal x1 = x0 + BLOCK;
            const qreal overlap = std::min(right, x1) - std::max(left, x0);
            if (overlap <= 0.0 || head < block.bottom - 0.5 || nextHead >= block.bottom)
                continue;
            if (overlap <= 6.0)
            {
                // a corner: slip past it, as in the original
                body.feet.setX(body.feet.x() < (x0 + x1) / 2 ? x0 - body.halfW - EPS
                                                             : x1 + body.halfW + EPS);
                continue;
            }
            resolved = block.bottom + body.height;
            body.vel.setY(0.0);
            move.bumpedBlock = i;
            break;
        }
        body.feet.setY(resolved);
    }

    return move;
}

void FluxRunner::updatePlayer(qreal dt)
{
    if (driving_ && hasRover_)
    {
        drive(dt);
        jumpBuffer_ = std::max(jumpBuffer_ - dt, 0.0);
        return;
    }

    Body& b = player_;
    const int dir = ((held_ & KeyRight) ? 1 : 0) - ((held_ & KeyLeft) ? 1 : 0);
    crouching_ = (held_ & KeyDown) && b.grounded;
    b.height = crouching_ ? CROUCH_HEIGHT : PLAYER_HEIGHT;

    // wet bars: less grip to start, turn and stop; ice, still less
    const int patch = b.grounded ? patchAt(b.feet.x()) : -1;
    const bool icy = patch >= 0;
    const bool wet = icy || (b.grounded && raining(b.feet.x()));
    const qreal grip = icy ? ICE_GRIP : (wet ? RAIN_GRIP : 1.0);
    const qreal maxRun = MAX_RUN * (coffee_ > 0.0 ? 1.2 : 1.0);

    qreal vx = b.vel.x();
    if (dir != 0 && !crouching_)
    {
        facingLeft_ = dir < 0;
        qreal accel = AIR_ACCEL;
        if (b.grounded)
            accel = (dir * vx < 0.0) ? TURN_DECEL * grip : GROUND_ACCEL * (wet ? 0.6 : 1.0);
        vx = std::clamp(vx + dir * accel * dt, -maxRun, maxRun);
    }
    else
    {
        const qreal decel = (b.grounded ? GROUND_FRICTION * grip : AIR_DRAG) * dt;
        vx = (std::abs(vx) <= decel) ? 0.0 : vx - std::copysign(decel, vx);
    }

    qreal vy = b.vel.y();
    // a buffered press jumps the moment it can, including just after an edge
    if (jumpBuffer_ > 0.0 && (b.grounded || coyote_ > 0.0))
    {
        vy = -JUMP_V;
        b.grounded = false;
        jumpBuffer_ = 0.0;
        sound("jump");
        coyote_ = 0.0;
        crouching_ = false;
        b.height = PLAYER_HEIGHT;
    }

    const bool jumpHeld = held_ & KeyJump;
    const bool lifted = !b.grounded && jumpHeld && inThermal(b.feet.x()) && b.feet.y() > 90.0;
    if (lifted)
    {
        vy = std::max(vy - THERMAL_LIFT * dt, -THERMAL_MAX_RISE);
    }
    else
    {
        if (vy < 0.0 && !jumpHeld)
            vy = std::max(vy, -JUMP_CUT_V);   // let go early, jump lower
        const qreal gravity = (vy < 0.0 && jumpHeld) ? G_RISE : G_FALL;
        vy = std::min(vy + gravity * dt, FALL_MAX);
    }

    // eddies: a kick along the swirl where the player meets it - up on its
    // rising side, down on its sinking one, with the flow across its top and
    // against it across its bottom; a shove, never a hurt
    for (auto& eddy : eddies_)
    {
        if (eddy.cooldown > 0.0)
            continue;
        const QPointF centre(b.feet.x(), b.feet.y() - b.height / 2);
        const QPointF d = centre - eddy.pos;
        const qreal distance = std::hypot(d.x(), d.y());
        if (distance > eddy.radius + 10.0 || distance < 1.0)
            continue;
        QPointF kick(-d.y() / distance * eddy.spin, d.x() / distance * eddy.spin);
        kick *= spec_.eddyKick * (0.6 + 0.4 * zones_.at(eddy.zone).strength);
        // over missing data an eddy only lifts: never down into it, and never
        // sideways out of a jump across it
        if (nearGap(columnOf(b.feet.x()), 2))
        {
            kick.setX(0.0);
            kick.setY(std::min(kick.y(), 0.0));
        }
        // the whole kick sideways, enough to throw a runner back against
        // the run for a moment rather than only slow them; upwards it is
        // capped at a jump below
        vx = std::clamp(vx + kick.x(), -EDDY_SPEED_FACTOR * maxRun, EDDY_SPEED_FACTOR * maxRun);
        vy = std::max(vy + kick.y(), -JUMP_V);
        if (kick.y() < -150.0)
        {
            b.grounded = false;
            addPop(centre, pickFresh(eddyPops()), ICE);
        }
        eddy.cooldown = 0.6;
        sound("eddy");
    }

    // the gust carries whatever is in the zone, on top of its own speed
    const int zone = zoneAt(b.feet.x());
    const qreal drift = zone >= 0 ? gust(zone) : 0.0;
    b.vel = QPointF(vx + drift, vy);
    // riding the rover, the runner goes where it goes
    if (onRover_ && hasRover_)
        b.feet.setX(b.feet.x() + roverMoved_);
    const qreal feetBefore = b.feet.y();
    const Move move = moveBody(b, dt, b.grounded ? STEP_UP : AIR_STEP_UP);
    b.vel.setX(move.hitWall ? 0.0 : b.vel.x() - drift);

    //> The rover's deck is solid from above and nothing else: falling onto
    //> it, or standing on it, the runner stays on top; from the side or
    //> from below they pass through, so it never blocks the way.
    bool riding = false;
    if (hasRover_ && b.vel.y() >= 0.0)
    {
        const qreal width = ROVER_HEIGHT * RoverSprite::instance().aspect();
        // the deck tilts with the rover
        const qreal deck = rover_.ground + rover_.slope * (b.feet.x() - rover_.x)
                           - ROVER_DECK_SHARE * ROVER_HEIGHT;
        const qreal half = ROVER_DECK_HALF_SHARE * width;
        if (std::abs(b.feet.x() - rover_.x) <= half && feetBefore <= deck + 1.0
            && b.feet.y() >= deck)
        {
            b.feet.setY(deck);
            b.vel.setY(0.0);
            b.grounded = true;
            riding = true;
            if (!onRover_)
                sound("rover_beep");
        }
    }
    //> The key on the deck: anywhere over the middle of the rover, on the
    //> deck or jumping over it however high, the runner has it and is at
    //> the wheel at once. Walking under the rover does not take it.
    if (roverKeyOn_ && hasRover_)
    {
        const QPointF key = roverKeyAt();
        if (std::abs(key.x() - b.feet.x()) <= b.halfW + ROVER_KEY_REACH
            && b.feet.y() <= key.y() + ROVER_KEY_LIFT + 6.0)
        {
            roverKeyOn_ = false;
            hasRoverKey_ = true;
            score_ += points(POWER_POINTS);
            sound("item_appears");
            startDriving();
            return;
        }
    }
    onRover_ = riding;
    if (riding && hasRoverKey_)
        startDriving();

    if (b.grounded)
    {
        coyote_ = COYOTE_S;
        if (move.landed)
            stompChain_ = 0;
        runDistance_ += std::abs(b.vel.x()) * dt;
    }
    else
    {
        coyote_ = std::max(coyote_ - dt, 0.0);
    }
    jumpBuffer_ = std::max(jumpBuffer_ - dt, 0.0);

    if (move.bumpedBlock >= 0)
        bumpBlock(move.bumpedBlock);

    // nobody goes back past the camera, or off the end
    const qreal leftEdge = cameraX_ + b.halfW;
    if (b.feet.x() < leftEdge)
    {
        b.feet.setX(leftEdge);
        b.vel.setX(std::max(b.vel.x(), 0.0));
    }
    b.feet.setX(std::min(b.feet.x(), columnCount() * BAR_W - b.halfW));
}

void FluxRunner::updateAtmosphere(qreal dt)
{
    for (auto& zone : zones_)
        zone.noise = std::clamp(0.97 * zone.noise + uniform(-0.15, 0.15), -1.0, 1.0);

    // the eddies ride the mean wind and wander, and leave their zone
    for (int i = eddies_.size() - 1; i >= 0; --i)
    {
        auto& eddy = eddies_[i];
        eddy.age += dt;
        eddy.cooldown = std::max(eddy.cooldown - dt, 0.0);
        const Zone& zone = zones_.at(eddy.zone);
        eddy.pos.rx() += (zone.direction * 45.0 + 0.6 * gust(eddy.zone)) * dt;
        eddy.pos.ry() += 12.0 * std::sin(eddy.age * 1.7) * dt;
        const int c = columnOf(eddy.pos.x());
        if (eddy.age > 7.0 || c < zone.start - 2 || c > zone.end + 2)
            eddies_.removeAt(i);
    }

    nextEddy_ -= dt;
    if (nextEddy_ > 0.0 || eddies_.size() >= spec_.maxEddies)
        return;
    nextEddy_ = uniform(spec_.eddyIntervalMin, spec_.eddyIntervalMax);
    const qreal viewLeft = cameraX_;
    const qreal viewRight = cameraX_ + viewWidth();
    for (int z = 0; z < zones_.size(); ++z)
    {
        const qreal from = std::max(zones_.at(z).start * BAR_W, viewLeft);
        const qreal to = std::min((zones_.at(z).end + 1) * BAR_W, viewRight + 200.0);
        if (to - from < 60.0)
            continue;
        // born upwind, and turning as the shear turns it: the wind is
        // stronger aloft, so its top moves downwind and its bottom upwind
        const qreal x = zones_.at(z).direction > 0 ? from + uniform(0.0, 80.0)
                                                   : to - uniform(0.0, 80.0);
        qreal ground = groundTop(x);
        if (!std::isfinite(ground))
            ground = FLOOR - 150.0;
        eddies_.append({ QPointF(x, ground - uniform(50.0, 130.0)), uniform(15.0, 35.0),
                         zones_.at(z).direction, 0.0, 0.0, z });
        break;
    }
}

void FluxRunner::updateFoes(qreal dt)
{
    const qreal viewRight = cameraX_ + viewWidth();
    for (auto& foe : foes_)
    {
        if (!foe.alive)
            continue;
        foe.squash = std::max(foe.squash - dt, 0.0);
        if (foe.defeated)
        {
            // the flattened sheet lingers a moment
            if (foe.squash <= 0.0)
                foe.alive = false;
            continue;
        }
        if (!foe.active)
        {
            if (foe.kind == FoeKind::Faller)
            {
                // it lets go while the player is far enough back to arrive
                // under it as it lands, or to stop short of its shadow
                const qreal ahead = foe.spawn.feet.x() - player_.feet.x();
                if (ahead <= 0.0 || ahead > std::min(FALL_WAKE, 0.5 * viewWidth()))
                    continue;
                foe.body.feet.setY(-8.0);
                foe.body.vel = QPointF();
                foe.timer = FALL_WARNING_S;
            }
            else if (foe.spawn.feet.x() - foe.spawn.halfW > viewRight + 48.0)
            {
                continue;
            }
            foe.active = true;
            if (foe.kind == FoeKind::Faller)
                noticeDanger(site_ == AlpWeissenstein ? DangerRocks : DangerCones);
            else if (foe.kind == FoeKind::Midge)
                noticeDanger(DangerMidges);
            else if (foe.kind == FoeKind::Cow)
                noticeDanger(DangerCows);
            else if (foe.kind == FoeKind::Tractor)
                noticeDanger(DangerTractor);
            if (foe.kind == FoeKind::Tractor)
                addPop(QPointF(std::min(foe.body.feet.x(), viewRight - 40.0), foe.body.feet.y() - 44.0),
                       QStringLiteral("HONK!"), AMBER);
        }

        Body& b = foe.body;
        switch (foe.kind)
        {
            case FoeKind::Reviewer:
            case FoeKind::Cow:
            case FoeKind::Tractor:
            {
                const qreal speed = foe.kind == FoeKind::Cow     ? COW_SPEED
                                  : foe.kind == FoeKind::Tractor ? std::min(1.7 * spec_.reviewerSpeed, CAP_TRACTOR_SPEED)
                                                                 : spec_.reviewerSpeed;
                b.vel.setX(foe.facing * speed);
                b.vel.setY(std::min(b.vel.y() + G_FALL * dt, FALL_MAX));
                const Move move = moveBody(b, dt, STEP_UP);
                if (move.hitWall)
                {
                    foe.facing = -foe.facing;
                }
                else if (b.grounded)
                {
                    // it keeps to its own stretch: back at a pit or a drop
                    const qreal ahead = b.feet.x() + foe.facing * (b.halfW + 2.0);
                    if (groundTop(ahead) > b.feet.y() + STEP_UP)
                        foe.facing = -foe.facing;
                }
                if (b.feet.y() > FLOOR + DEATH_DEPTH)
                    foe.alive = false;
                break;
            }
            case FoeKind::Bubble:
            {
                const qreal rest = foe.spawn.feet.y();
                if (b.feet.y() >= rest && b.vel.y() >= 0.0)
                {
                    b.feet.setY(rest);
                    b.vel.setY(0.0);
                    foe.timer -= dt;
                    if (foe.timer <= 0.0)
                    {
                        // a leap to between 60 and 120 px above the rim
                        int rim = columnOf(b.feet.x());
                        while (rim > 0 && bars_.at(rim).gap)
                            --rim;
                        const qreal apex = bars_.at(rim).top - uniform(60.0, 120.0);
                        b.vel.setY(-std::sqrt(2.0 * BUBBLE_G * std::max(rest - apex, 10.0)));
                        foe.timer = uniform(spec_.bubblePauseMin, spec_.bubblePauseMax);
                    }
                }
                else
                {
                    b.vel.setY(b.vel.y() + BUBBLE_G * dt);
                    b.feet.ry() += b.vel.y() * dt;
                }
                break;
            }
            case FoeKind::Puff:
            {
                b.feet.rx() -= spec_.puffSpeed * dt;
                // at head height over the ground; over a pit it holds its height
                const qreal ground = groundTop(b.feet.x());
                if (std::isfinite(ground))
                    b.feet.ry() += (ground - 41.0 - b.feet.y()) * std::min(1.0, 3.0 * dt);
                break;
            }
            case FoeKind::Midge:
            {
                // after the player, never faster than half a run, each of the
                // swarm wobbling round a point of its own
                foe.timer += dt;
                const qreal own = foe.spawn.feet.x();
                const QPointF target(player_.feet.x() + 14.0 * std::sin(2.0 * foe.timer + own),
                                     player_.feet.y() - 0.6 * player_.height + 10.0 * std::cos(2.6 * foe.timer + own));
                const QPointF to = target - QPointF(b.feet.x(), b.feet.y() - b.height / 2);
                const qreal distance = std::max(std::hypot(to.x(), to.y()), 1.0);
                const qreal speed = std::min(1.6 * spec_.reviewerSpeed, CAP_SWARM_SPEED);
                b.feet += to / distance * speed * dt + QPointF(0.0, 50.0 * std::cos(9.0 * foe.timer) * dt);
                b.feet.setY(std::clamp(b.feet.y(), 30.0, FLOOR));
                foe.facing = to.x() < 0.0 ? -1 : 1;
                break;
            }
            case FoeKind::Faller:
            {
                // the shadow first, then the fall
                if (foe.timer > 0.0)
                {
                    foe.timer -= dt;
                    break;
                }
                b.vel.setY(std::min(b.vel.y() + G_FALL * dt, FALL_MAX));
                b.feet.ry() += b.vel.y() * dt;
                const qreal ground = groundTop(b.feet.x());
                if (std::isfinite(ground) && b.feet.y() >= ground)
                {
                    // landed: a cone breaks up, a rock lies a moment
                    b.feet.setY(ground);
                    foe.defeated = true;
                    foe.squash = site_ == AlpWeissenstein ? 1.0 : 0.3;
                    if (std::abs(b.feet.x() - player_.feet.x()) < 4.0 * BAR_W)
                        addPop(QPointF(b.feet.x(), ground - 30.0), pickFresh(fallPops()), AMBER);
                }
                else if (b.feet.y() > FLOOR + DEATH_DEPTH)
                {
                    foe.alive = false;
                }
                break;
            }
        }

        if (b.feet.x() < cameraX_ - 64.0)
            foe.alive = false;      // behind the camera, which never goes back
    }
}

void FluxRunner::updatePickups(qreal dt)
{
    const QRectF me(player_.feet.x() - player_.halfW, player_.feet.y() - player_.height,
                    2 * player_.halfW, player_.height);
    for (int i = pickups_.size() - 1; i >= 0; --i)
    {
        auto& pickup = pickups_[i];
        Body& b = pickup.body;
        if (pickup.rise < 18.0)
        {
            // out of the block first
            const qreal d = std::min(36.0 * dt, 18.0 - pickup.rise);
            pickup.rise += d;
            b.feet.ry() -= d;
            b.grounded = true;
        }
        else if (pickup.kind == Item::Hat || pickup.kind == Item::Coffee)
        {
            b.vel.setX(pickup.facing * (pickup.kind == Item::Hat ? HAT_SPEED : COFFEE_SPEED));
            b.vel.setY(std::min(b.vel.y() + G_FALL * dt, FALL_MAX));
            const Move move = moveBody(b, dt, STEP_UP);
            if (move.hitWall)
                pickup.facing = -pickup.facing;
            if (pickup.kind == Item::Coffee && b.grounded)
            {
                b.vel.setY(-420.0);
                b.grounded = false;
            }
        }

        if (b.feet.y() > FLOOR + DEATH_DEPTH || b.feet.x() < cameraX_ - 64.0)
        {
            pickups_.removeAt(i);
            continue;
        }

        const QRectF it(b.feet.x() - b.halfW, b.feet.y() - b.height, 2 * b.halfW, b.height);
        if (!me.intersects(it))
            continue;

        const QPointF where(b.feet.x(), b.feet.y() - 30.0);
        switch (pickup.kind)
        {
            case Item::Hat:
                if (power_ == Power::Small)
                {
                    power_ = Power::Hat;
                    hatStyle_ = pickup.hat;
                }
                addPop(where, chance(0.7) ? hatLine(static_cast<int>(pickup.hat))
                                          : pickFresh(hatPops()), HAT_YELLOW);
                sound("hat_on");
                break;
            case Item::Filter:
                power_ = Power::Filter;
                addPop(where, pickFresh(filterPops()), FILTER_ORANGE);
                sound("filter_on");
                break;
            case Item::Coffee:
                coffee_ = COFFEE_S;
                addPop(where, pickFresh(coffeePops()), AMBER);
                sound("coffee");
                break;
            case Item::Coin:
                break;
        }
        score_ += points(POWER_POINTS);
        pickups_.removeAt(i);
    }
}

void FluxRunner::updateShots(qreal dt)
{
    for (int i = shots_.size() - 1; i >= 0; --i)
    {
        auto& shot = shots_[i];
        shot.age += dt;
        Body& b = shot.body;
        b.vel.setY(std::min(b.vel.y() + SHOT_G * dt, FALL_MAX));
        const Move move = moveBody(b, dt, AIR_STEP_UP);
        if (b.grounded)
        {
            b.vel.setY(-300.0);     // it bounces along the bar tops
            b.grounded = false;
        }
        bool gone = move.hitWall || shot.age > 1.5 || b.feet.y() > FLOOR + 40.0;

        const QRectF pulse(b.feet.x() - b.halfW, b.feet.y() - b.height, 2 * b.halfW, b.height);
        for (auto& foe : foes_)
        {
            if (!foe.alive || !foe.active || foe.defeated)
                continue;
            const Body& f = foe.body;
            // a falling cone or rock is too quick to hit
            if (f.feet.y() - f.height > FLOOR || foe.kind == FoeKind::Faller)
                continue;
            if (pulse.intersects(QRectF(f.feet.x() - f.halfW, f.feet.y() - f.height,
                                        2 * f.halfW, f.height)))
            {
                // a cow or a tractor shrugs a filter off
                if (foe.kind != FoeKind::Cow && foe.kind != FoeKind::Tractor)
                    defeat(foe, KILL_POINTS, pickFresh(despikePops()));
                gone = true;
                break;
            }
        }
        if (gone)
            shots_.removeAt(i);
    }
}

void FluxRunner::collectCoins()
{
    const Body& p = player_;
    for (auto& coin : coins_)
    {
        if (coin.taken)
            continue;
        if (std::abs(coin.pos.x() - p.feet.x()) <= p.halfW + 7.0
            && coin.pos.y() >= p.feet.y() - p.height - 7.0
            && coin.pos.y() <= p.feet.y() + 7.0)
        {
            coin.taken = true;
            gainCoin(coin.pos);
        }
    }
}

void FluxRunner::gainCoin(const QPointF &where)
{
    ++coinCount_;
    score_ += points(COIN_POINTS);
    sound("coin");
    // counted over the whole run; no line for every one, that would be noise
    const int total = runCoins_ + coinCount_;
    if (total % 100 == 0)
    {
        ++lives_;
        addPop(where, pickFresh(oneUpPops()), COIN_GREEN);
    }
    else if (total % 10 == 0)
    {
        addPop(where, pickFresh(streakPops()).arg(total), COIN_GREEN);
    }
}

void FluxRunner::touchFoes(qreal previousFeet)
{
    static const int CHAIN[] = { 100, 200, 400, 800, 1000 };

    for (auto& foe : foes_)
    {
        if (!foe.alive || !foe.active || foe.defeated)
            continue;
        // a bubble waiting down in its pit is no stepping stone out of it
        if (foe.body.feet.y() - foe.body.height > FLOOR)
            continue;
        // a cone or a rock still up in the canopy is only a shadow so far
        if (foe.kind == FoeKind::Faller && foe.timer > 0.0)
            continue;
        const QRectF me(player_.feet.x() - player_.halfW, player_.feet.y() - player_.height,
                        2 * player_.halfW, player_.height);
        const Body& b = foe.body;
        const QRectF it(b.feet.x() - b.halfW, b.feet.y() - b.height, 2 * b.halfW, b.height);
        if (!me.intersects(it))
            continue;

        if (coffee_ > 0.0)
        {
            defeat(foe, KILL_POINTS, pickFresh(despikePops()));
            continue;
        }

        // from above, falling: a stomp, and each one before landing is worth
        // more; a cow or a tractor throws you back up unbeaten,
        // and a falling cone or rock is no place to land
        const qreal top = b.feet.y() - b.height;
        const bool fromAbove = player_.vel.y() > 0.0 && previousFeet <= top + 6.0;
        if (fromAbove && (foe.kind == FoeKind::Cow || foe.kind == FoeKind::Tractor))
        {
            const bool high = foe.kind != FoeKind::Tractor || (held_ & KeyJump);
            player_.vel.setY(-(high ? STOMP_HELD_V : STOMP_V));
            player_.grounded = false;
            const QStringList& pool = foe.kind == FoeKind::Cow ? cowPops() : tractorPops();
            addPop(QPointF(b.feet.x(), top - 8.0), pickFresh(pool), ICE);
            continue;
        }
        if (fromAbove && foe.kind != FoeKind::Faller)
        {
            const int points = CHAIN[std::min(stompChain_, 4)];
            ++stompChain_;
            const QStringList& pool = foe.kind == FoeKind::Reviewer ? reviewerPops()
                                    : foe.kind == FoeKind::Bubble   ? bubblePops()
                                    : foe.kind == FoeKind::Midge    ? midgePops()
                                                                    : advectionPops();
            defeat(foe, points, pickFresh(pool));
            player_.vel.setY(-((held_ & KeyJump) ? STOMP_HELD_V : STOMP_V));
            player_.grounded = false;
            continue;
        }

        if (invulnerable_ <= 0.0)
        {
            // a cone or a rock that hits glances off
            if (foe.kind == FoeKind::Faller)
            {
                foe.defeated = true;
                foe.squash = 0.3;
            }
            hurt();
            if (state_ != State::Running)
                return;
        }
    }
}

void FluxRunner::defeat(Foe &foe, int value, const QString &text)
{
    foe.defeated = true;
    foe.squash = foe.kind == FoeKind::Reviewer ? 0.4 : 0.0;
    sound("stomp");
    ++defeated_;
    const int scored = points(value);
    score_ += scored;
    const Body& b = foe.body;
    addPop(QPointF(b.feet.x(), b.feet.y() - b.height - 6.0),
           QStringLiteral("%1 +%2").arg(text).arg(scored), AMBER);
}

void FluxRunner::bumpBlock(int index)
{
    Block& block = blocks_[index];
    block.bump = 6.0;
    sound("bump");
    if (block.used)
        return;

    const QPointF top(block.column * BAR_W + BLOCK / 2, block.bottom - BLOCK);
    if (block.item == Item::Coin)
    {
        gainCoin(top);
        addPop(top, pickFresh(blockPops()), COIN_GREEN);
        if (--block.coinsLeft <= 0)
            block.used = true;
        return;
    }

    // a hat block holds a filter for somebody already wearing a hat
    Item item = block.item;
    if (item == Item::Hat && power_ != Power::Small)
        item = Item::Filter;
    pickups_.append({ item, { QPointF(top.x(), top.y() + 18.0), QPointF(), 9.0, 18.0, true },
                      0.0, 1, randomHat() });
    block.used = true;
    sound("item_appears");
}

void FluxRunner::fire()
{
    if (state_ != State::Running || power_ != Power::Filter || shots_.size() >= 2
        || fireCooldown_ > 0.0)
        return;
    const int dir = facingLeft_ ? -1 : 1;
    const QPointF start(player_.feet.x() + dir * 14.0, player_.feet.y() - 28.0);
    // not out of the far side of a wall
    if (groundTop(start.x()) < start.y())
        return;
    shots_.append({ { start, QPointF(dir * SHOT_SPEED + 0.5 * player_.vel.x(), 0.0),
                      4.0, 8.0, false }, 0.0 });
    fireCooldown_ = 0.25;
    sound("throw");
}

void FluxRunner::hurt(const QString &why)
{
    if (invulnerable_ > 0.0 || coffee_ > 0.0)
        return;
    if (power_ != Power::Small)
    {
        power_ = Power::Small;
        invulnerable_ = HURT_INVULNERABLE_S;
        sound("hurt");
        addPop(QPointF(player_.feet.x(), player_.feet.y() - 70.0),
               why.isEmpty() ? pickFresh(hurtPops()) : why, DANGER);
        return;
    }
    die(false);
}

void FluxRunner::die(bool pit)
{
    diedInPit_ = pit;
    state_ = State::Dying;
    if (driving_)
    {
        driving_ = false;
        roverAway_ = true;
    }
    // the deadline has its own alarm
    if (!diedOfDeadline_)
        sound("die");
    stateTime_ = 0.0;
    player_.vel = QPointF();
    shots_.clear();
}

void FluxRunner::respawn()
{
    const int c = respawnColumn_;
    const qreal x = c * BAR_W + BAR_W / 2;
    player_ = { QPointF(x, standTop(x, PLAYER_HALF_W)), QPointF(), PLAYER_HALF_W,
                PLAYER_HEIGHT, true };
    power_ = Power::Small;
    invulnerable_ = 0.0;
    coffee_ = 0.0;
    jumpBuffer_ = 0.0;
    coyote_ = 0.0;
    fireCooldown_ = 0.0;
    crouching_ = false;
    facingLeft_ = false;
    stompChain_ = 0;
    cardDuration_ = CARD_S;

    const qreal view = viewWidth();
    cameraX_ = std::clamp(player_.feet.x() - 0.45 * view, 0.0,
                          std::max(columnCount() * BAR_W - view, 0.0));

    // whatever is still undefeated ahead comes back to where it started;
    // what was collected and beaten stays that way
    for (auto& foe : foes_)
    {
        if (foe.defeated || foe.spawn.feet.x() <= player_.feet.x() + 4 * BAR_W)
            continue;
        foe.body = foe.spawn;
        foe.alive = true;
        foe.active = false;
        foe.facing = -1;
        foe.timer = uniform(0.5, 2.5);
    }
    pickups_.clear();
    shots_.clear();
    eddies_.clear();

    nextGap_ = 0;
    while (nextGap_ < gapEnds_.size() && gapEnds_.at(nextGap_) * BAR_W <= player_.feet.x())
        ++nextGap_;

    state_ = State::Card;
    stateTime_ = 0.0;
    accumulator_ = 0.0;
}

void FluxRunner::enterTube(int index)
{
    tubeIndex_ = index;
    clearStage_ = 0;
    sound("tube");
    stateTime_ = 0.0;
    state_ = State::Piping;
    player_.vel = QPointF();
    player_.feet.setX(tubes_.at(index).column * BAR_W + BAR_W);
    crouching_ = false;
    player_.height = PLAYER_HEIGHT;
}

void FluxRunner::reachTower()
{
    // the higher up the mast, the more it is worth
    const qreal ground = bars_.at(towerColumn_).top;
    const qreal above = ground - player_.feet.y();
    const int bonus = points(above > 200.0 ? 5000 : above > 150.0 ? 2000 : above > 100.0 ? 800
                             : above > 50.0 ? 400 : 100);
    score_ += bonus;
    addPop(QPointF(towerColumn_ * BAR_W + BAR_W / 2, player_.feet.y() - 20.0),
           QStringLiteral("+%1").arg(bonus), AMBER);
    sound("level_clear");

    state_ = State::Cleared;
    clearStage_ = 0;
    stateTime_ = 0.0;
    player_.vel = QPointF();
    player_.feet.setX(towerColumn_ * BAR_W + BAR_W / 2 - player_.halfW - 2.0);
    player_.feet.setY(std::min(player_.feet.y(), ground));
    crouching_ = false;
    player_.height = PLAYER_HEIGHT;
}

void FluxRunner::finishLevel(bool cleared)
{
    cleared_ = cleared;
    if (cleared)
    {
        score_ += points(10 * static_cast<int>(std::ceil(std::max(deadline_, 0.0))));
        ++levelsCleared_;
        // the higher the level, the more its quality counts
        qualitySum_ += level_ * levelQuality();
        qualityWeight_ += level_;
    }
    // what this level adds to the run, cleared or not
    runCoins_ += coinCount_;
    runTotalCoins_ += static_cast<int>(coins_.size()) + blockCoins_;
    runDefeated_ += defeated_;
    runGaps_ += gapsBridged_;
    runLivesLost_ += livesLost_;
    runSeconds_ += runTime_;
    state_ = State::Over;
    stateTime_ = 0.0;
    held_ = 0;
    if (!cleared)
    {
        GameAudio::instance().stopMusic();
        sound("game_over");
    }
}

void FluxRunner::togglePause()
{
    if (state_ == State::Running)
    {
        state_ = State::Paused;
        pauseLine_ = pickFresh(pauseLines());
        held_ = 0;
        sound("pause");
        GameAudio::instance().pauseMusic();
    }
    else if (state_ == State::Paused)
    {
        state_ = State::Running;
        GameAudio::instance().resumeMusic();
        accumulator_ = 0.0;
        clock_.restart();
    }
    update();
}

void FluxRunner::noticeDanger(int danger)
{
    // the site's own danger is named the first time it shows in a level
    if (dangerAnnounced_)
        return;
    dangerAnnounced_ = true;
    announce(pickFresh(dangerBanners(danger)), AMBER);
}

void FluxRunner::addPop(const QPointF &world, const QString &text, const QColor &color)
{
    pops_.append({ world, 0.0, text, color });
}

void FluxRunner::announce(const QString &text, const QColor &color)
{
    banner_ = text;
    bannerColor_ = color;
    bannerAge_ = 0.0;
}

qreal FluxRunner::levelQuality() const
{
    // as before, on this level alone: coverage, foes, pace for its length,
    // and the lives kept on it
    const int total = static_cast<int>(coins_.size()) + blockCoins_;
    const qreal coverage = std::min(1.0, coinCount_ / static_cast<qreal>(std::max(total, 1)));
    const qreal beaten = defeated_ / static_cast<qreal>(std::max(static_cast<int>(foes_.size()), 1));
    const qreal par = 150.0 * dataSlots_ / 336.0;
    const qreal pace = std::clamp((par - runTime_) / (2.0 / 3.0 * par), 0.0, 1.0);
    const qreal kept = std::clamp((3.0 - livesLost_) / 3.0, 0.0, 1.0);
    return 0.45 * coverage + 0.20 * beaten + 0.20 * pace + 0.15 * kept;
}

FluxRunner::Result FluxRunner::result() const
{
    Result r;
    r.coins = coinCount_;
    r.totalCoins = static_cast<int>(coins_.size()) + blockCoins_;
    r.defeated = defeated_;
    r.totalFoes = static_cast<int>(foes_.size());
    r.gapsBridged = gapsBridged_;
    r.seconds = runTime_;
    r.livesLost = livesLost_;
    r.firstDoy = firstDoy_;
    r.level = level_;
    r.site = siteName_;
    r.siteCode = siteCode_;
    r.season = season_;
    r.cleared = cleared_;
    r.flawless = cleared_ && (livesLost_ == 0 || r.coins >= r.totalCoins);
    r.score = score_;
    r.levelsCleared = levelsCleared_;
    r.lives = lives_;
    r.runCoins = runCoins_;
    r.runTotalCoins = runTotalCoins_;
    r.runDefeated = runDefeated_;
    r.runGaps = runGaps_;
    r.runLivesLost = runLivesLost_;
    r.runSeconds = runSeconds_;
    r.firstSite = firstSite_;
    r.timedOut = timedOut_;

    // the run's rating: how many levels, and how well, the higher ones
    // counting more; a run that cleared nothing only has its coverage
    const qreal cleared = levelsCleared_;
    if (levelsCleared_ <= 0)
    {
        r.rating = qRound(25.0 * r.runCoins / static_cast<qreal>(std::max(r.runTotalCoins, 1)));
    }
    else
    {
        const qreal quality = qualitySum_ / std::max(qualityWeight_, 1e-9);
        r.rating = qRound(100.0 * (0.5 * cleared / (cleared + 2.0) + 0.5 * quality));
    }
    return r;
}

////////////////////////////////////////////////////////////////////////////////
// FluxRunner: the keyboard

bool FluxRunner::event(QEvent *event)
{
    // a main-window shortcut on one of these keys would otherwise take it
    if (event->type() == QEvent::ShortcutOverride && state_ != State::Idle)
    {
        const auto key = static_cast<QKeyEvent*>(event);
        if (isGameKey(key->key()) && !commandModifiers(key))
        {
            event->accept();
            return true;
        }
    }
    return QWidget::event(event);
}

void FluxRunner::keyPressEvent(QKeyEvent *event)
{
    // a paused run can be given up, back to the menu
    if (state_ == State::Paused && event->key() == Qt::Key_Q && !commandModifiers(event))
    {
        event->accept();
        emit abandoned();
        return;
    }

    if (state_ == State::Idle || !isGameKey(event->key()) || commandModifiers(event))
    {
        QWidget::keyPressEvent(event);
        return;
    }

    // at the wheel, Esc gets off the rover rather than pausing
    if (driving_ && state_ == State::Running && event->key() == Qt::Key_Escape)
    {
        event->accept();
        if (!event->isAutoRepeat())
            leaveRover();
        return;
    }

    // never passed on: the scroll area around the page scrolls on arrows
    event->accept();
    // held keys are state; the repeats only add noise
    if (event->isAutoRepeat())
        return;

    const Control control = keyControl(event->key());
    if (!keyboardMovement_ && control != Control::Pause)
        return;
    press(control);
}

void FluxRunner::press(Control control)
{
    switch (control)
    {
        case Control::Left:
            held_ |= KeyLeft;
            break;
        case Control::Right:
            held_ |= KeyRight;
            break;
        case Control::Jump:
            held_ |= KeyJump;
            if (state_ == State::Running)
                jumpBuffer_ = JUMP_BUFFER_S;
            break;
        case Control::Down:
            held_ |= KeyDown;
            if (state_ == State::Running && player_.grounded)
            {
                for (int i = 0; i < tubes_.size(); ++i)
                {
                    const qreal x0 = tubes_.at(i).column * BAR_W;
                    if (player_.feet.x() >= x0 + 4.0 && player_.feet.x() <= x0 + 2 * BAR_W - 4.0
                        && std::abs(player_.feet.y() - bars_.at(tubes_.at(i).column).top) < 1.0)
                    {
                        enterTube(i);
                        break;
                    }
                }
            }
            break;
        case Control::Fire:
            fire();
            break;
        case Control::Pause:
            togglePause();
            break;
    }
}

void FluxRunner::keyReleaseEvent(QKeyEvent *event)
{
    if (state_ == State::Idle || !isGameKey(event->key()) || commandModifiers(event))
    {
        QWidget::keyReleaseEvent(event);
        return;
    }
    event->accept();
    if (event->isAutoRepeat() || !keyboardMovement_)
        return;
    release(keyControl(event->key()));
}

void FluxRunner::release(Control control)
{
    switch (control)
    {
        case Control::Left:
            held_ &= ~static_cast<unsigned>(KeyLeft);
            break;
        case Control::Right:
            held_ &= ~static_cast<unsigned>(KeyRight);
            break;
        case Control::Jump:
            held_ &= ~static_cast<unsigned>(KeyJump);
            break;
        case Control::Down:
            held_ &= ~static_cast<unsigned>(KeyDown);
            break;
        case Control::Fire:
        case Control::Pause:
            break;
    }
}

void FluxRunner::focusOutEvent(QFocusEvent *event)
{
    // a key released while somewhere else would otherwise stay held
    held_ = 0;
    if (state_ == State::Running)
        togglePause();
    QWidget::focusOutEvent(event);
}

void FluxRunner::hideEvent(QHideEvent *event)
{
    held_ = 0;
    if (state_ == State::Running)
        togglePause();
    QWidget::hideEvent(event);
}

void FluxRunner::mousePressEvent(QMouseEvent *event)
{
    setFocus(Qt::MouseFocusReason);
    if (state_ == State::Paused)
        togglePause();
    event->accept();
}

bool FluxRunner::focusNextPrevChild(bool next)
{
    // Tab does not leave a run in progress
    if (state_ != State::Idle)
        return false;
    return QWidget::focusNextPrevChild(next);
}

////////////////////////////////////////////////////////////////////////////////
// FluxRunner: drawing

void FluxRunner::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    // everything below is drawn in logical units, VIEW_HEIGHT high
    p.scale(scale(), scale());
    const QRectF play(0, 0, viewWidth(), PLAY_HEIGHT);

    if (bars_.isEmpty())
    {
        p.fillRect(QRectF(0, 0, viewWidth(), VIEW_HEIGHT), NIGHT_SKY);
        return;
    }

    p.save();
    p.setClipRect(play);
    paintSky(p);
    paintParallax(p);
    paintAxes(p);

    // the world, at a whole-pixel offset so nothing shimmers
    p.save();
    p.translate(-std::round(cameraX_), 0.0);
    paintAtmosphereBack(p);
    paintGround(p);
    paintRover(p);
    paintThings(p);
    paintFoes(p);
    paintEddies(p);
    paintPlayer(p);

    auto popFont = font();
    popFont.setBold(true);
    p.setFont(popFont);
    for (const auto& pop : pops_)
    {
        QColor color = pop.color;
        color.setAlphaF(std::clamp(1.0 - pop.age / POP_S, 0.0, 1.0));
        p.setPen(color);
        const qreal half = p.fontMetrics().horizontalAdvance(pop.text) / 2.0;
        p.drawText(pop.pos + QPointF(-half, -30.0 * pop.age), pop.text);
    }
    p.restore();

    paintWeather(p);
    p.restore();

    paintHud(p);
    paintOverlay(p);
}

void FluxRunner::paintSky(QPainter &p) const
{
    const QRectF play(0, 0, viewWidth(), PLAY_HEIGHT);
    QLinearGradient gradient(0, 0, 0, PLAY_HEIGHT);
    const qreal centre = cameraX_ + viewWidth() / 2.0;
    const qreal night = nightAt(centre);
    // an overcast week greys the day
    const QColor sky = weather_ == 2 ? mix(sky_, QColor(125, 130, 135), 0.45 * (1.0 - night)) : sky_;
    gradient.setColorAt(0.0, sky.darker(115));
    gradient.setColorAt(1.0, sky.lighter(125));
    p.fillRect(play, gradient);
    if (modifiers_ & Hochnebel)
        return;
    if (night > 0.05)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 255, 240, static_cast<int>(200 * night)));
        for (const auto& star : stars_)
            p.drawEllipse(QPointF(star.x() * viewWidth(), star.y() * PLAY_HEIGHT), 1.0, 1.0);
    }

    // the sun by day and the moon by night, each on its arc
    const qreal hour = hourAt(centre);
    const bool day = hour >= 5.5 && hour <= 20.5;
    const qreal f = day ? (hour - 5.5) / 15.0 : std::fmod(hour + 24.0 - 20.5, 24.0) / 9.0;
    const QPointF body(viewWidth() * (0.1 + 0.8 * f),
                       PLAY_HEIGHT * 0.45 - std::sin(PI * std::clamp(f, 0.0, 1.0)) * PLAY_HEIGHT * 0.35);
    p.setPen(Qt::NoPen);
    if (day)
    {
        p.setBrush(QColor(255, 225, 120, 70));
        p.drawEllipse(body, 24, 24);
        p.setBrush(QColor(255, 225, 120));
        p.drawEllipse(body, 14, 14);
    }
    else
    {
        p.setBrush(QColor(235, 235, 215));
        p.drawEllipse(body, 10, 10);
        p.setBrush(sky_.darker(110));
        p.drawEllipse(body + QPointF(4, -3), 9, 9);
    }
}

void FluxRunner::paintParallax(QPainter &p) const
{
    const qreal w = viewWidth();
    const qreal night = nightAt(cameraX_ + w / 2.0);

    paintFarScenery(p, night);

    // clouds, by day
    if (night < 0.95)
    {
        p.setPen(Qt::NoPen);
        const QColor cloud = weather_ == 2 ? QColor(205, 205, 210) : QColor(255, 255, 255);
        p.setBrush(QColor(cloud.red(), cloud.green(), cloud.blue(),
                          static_cast<int>(170 * (1.0 - night))));
        const qreal span = w + 240;
        for (int i = 0; i < cloudCount_; ++i)
        {
            qreal x = std::fmod(i * 260.0 - cameraX_ * 0.3, span);
            if (x < 0)
                x += span;
            x -= 120;
            const qreal y = 30 + (i * 37) % 70;
            p.drawEllipse(QPointF(x, y), 28, 11);
            p.drawEllipse(QPointF(x + 22, y - 6), 20, 10);
            p.drawEllipse(QPointF(x - 20, y + 2), 16, 8);
        }
    }

    // the Hochnebel: a low grey lid over everything
    if (modifiers_ & Hochnebel)
    {
        QLinearGradient lid(0, 0, 0, 0.55 * PLAY_HEIGHT);
        const QColor grey = mix(QColor(160, 164, 168), QColor(30, 34, 46), night);
        lid.setColorAt(0.0, QColor(grey.red(), grey.green(), grey.blue(), 250));
        lid.setColorAt(0.7, QColor(grey.red(), grey.green(), grey.blue(), 170));
        lid.setColorAt(1.0, QColor(grey.red(), grey.green(), grey.blue(), 0));
        p.fillRect(QRectF(0, 0, w, 0.55 * PLAY_HEIGHT), lid);
    }

    paintNearScenery(p, night);

    // distant flux towers, a red light at the top at night
    const qreal shift2 = cameraX_ * 0.5;
    const QColor lattice = mix(QColor(70, 90, 90), QColor(30, 34, 50), night);
    for (qreal tower = std::floor(shift2 / 900.0) * 900.0; tower < shift2 + w + 900.0; tower += 900.0)
    {
        const qreal x = tower - shift2 + 300.0;
        const qreal base = std::min(PLAY_HEIGHT - 140.0, groundLine_ - 8.0);
        p.setPen(QPen(lattice, 1.2));
        p.drawLine(QPointF(x - 3, base), QPointF(x - 1, base - 110));
        p.drawLine(QPointF(x + 3, base), QPointF(x + 1, base - 110));
        for (qreal y = base; y > base - 110; y -= 14)
            p.drawLine(QPointF(x - 3, y), QPointF(x + 3, y - 14));
        if (night > 0.3 && std::fmod(clockTime_, 1.2) < 0.6)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 40, 30));
            p.drawEllipse(QPointF(x, base - 112), 2.2, 2.2);
        }
    }

    // at Laegeren and Davos the run goes through the forest; at Hoenggerberg
    // Globi has the young plantation to himself
    if (site_ == Laegeren || site_ == Davos)
        paintForest(p, night);
    else if (site_ == Hoenggerberg)
        paintGlobi(p, night);
}

void FluxRunner::paintFarScenery(QPainter &p, qreal night) const
{
    // the far horizon: the country round the site, seen from a long way off
    const qreal w = viewWidth();
    const qreal shift = cameraX_ * 0.15;
    const qreal base = std::min(PLAY_HEIGHT - 165.0, groundLine_ - 40.0);
    const SiteKind kind = static_cast<SiteKind>(site_);
    auto haze = [&](const QColor& c, qreal toSky)
    {
        QColor out = mix(c, sky_, toSky);
        if (snowy_)
            out = mix(out, QColor(235, 240, 248), 0.45);
        return mix(out, QColor(20, 28, 45), night);
    };
    const QColor colour = haze(sites().at(site_).hills, 0.3);
    const QColor snowColour = mix(QColor(240, 244, 250), QColor(40, 48, 66), night);

    // mountains: a summit in every span, each of its own height and place,
    // and a valley of its own height between each two
    auto peaks = [](qreal x, qreal span, qreal low, qreal high, qreal salt)
    {
        const qreal k = std::floor(x / span);
        const qreal f = x / span - k;
        auto valley = [&](qreal n) { return low + 15.0 * hash01(n + salt + 911.0); };
        const qreal summit = low + 35.0 + (high - low - 35.0) * hash01(k + salt + 311.0);
        const qreal top = 0.3 + 0.4 * hash01(k + salt + 517.0);
        return f < top ? valley(k) + (summit - valley(k)) * f / top
                       : summit + (valley(k + 1.0) - summit) * (f - top) / (1.0 - top);
    };

    // how high the skyline stands above the base at world position x
    auto skyline = [&](qreal x) -> qreal
    {
        switch (kind)
        {
            case Laegeren:
                // the long wooded ridge of the Laegern, ragged with treetops
                return 30.0 + 50.0 * std::pow(std::abs(std::sin(x * 0.0011)), 0.7) + 6.0 * std::sin(x * 0.009)
                       + 4.0 * std::abs(std::sin(x * 0.12)) + 2.5 * std::abs(std::sin(x * 0.31 + 0.7));
            case Davos:
                return peaks(x, 150.0, 25.0, 170.0, 0.0) + 3.0 * std::sin(x * 0.09);
            case AlpWeissenstein:
                // jagged limestone
                return peaks(x, 110.0, 40.0, 175.0, 37.0) + 4.0 * std::abs(std::sin(x * 0.17));
            case Hoenggerberg:
                // the plateau's gentle wooded hills
                return 16.0 + 9.0 * std::sin(x * 0.003) + 5.0 * std::sin(x * 0.009 + 1.0)
                       + 4.0 * std::abs(std::sin(x * 0.12)) + 2.0 * std::abs(std::sin(x * 0.29));
            case Chamau:
                return 12.0 + 10.0 * std::sin(x * 0.0035) + 6.0 * std::sin(x * 0.009 + 2.0);
            case Fruebuel:
                return 24.0 + 16.0 * std::sin(x * 0.004) + 8.0 * std::sin(x * 0.011 + 0.4);
            case Oensingen:
                // the Jura: one long, even chain
                return 46.0 + 6.0 * std::sin(x * 0.0021) + 3.0 * std::sin(x * 0.011)
                       + 1.5 * std::abs(std::sin(x * 0.2));
            case Forel:
                // hedgerows along a flat horizon
                return 6.0 + 3.0 * std::sin(x * 0.004) + 5.0 * std::abs(std::sin(x * 0.07));
            case SiteCount:
                break;
        }
        return 0.0;
    };

    auto range = [&](auto height, const QColor& c)
    {
        QPainterPath path;
        path.moveTo(0, PLAY_HEIGHT);
        for (qreal x = 0; x <= w + 6; x += 6)
            path.lineTo(x, base - height(x + shift));
        path.lineTo(w + 6, PLAY_HEIGHT);
        path.closeSubpath();
        p.fillPath(path, c);
        return path;
    };
    auto snowAbove = [&](const QPainterPath& under, qreal line)
    {
        QPainterPath snow;
        snow.moveTo(0, 0);
        for (qreal x = 0; x <= w + 6; x += 6)
            snow.lineTo(x, line + 6.0 * std::sin((x + shift) * 0.08) + 4.0 * std::sin((x + shift) * 0.21));
        snow.lineTo(w + 6, 0);
        snow.closeSubpath();
        p.fillPath(snow.intersected(under), snowColour);
    };

    // the Alps on the horizon, beyond the hills of the plateau
    if (kind == Chamau || kind == Forel)
    {
        const QPainterPath alps = range([&](qreal x) { return peaks(x, 120.0, 45.0, 150.0, 71.0); },
                                        haze(QColor(135, 150, 175), 0.5));
        snowAbove(alps, base - 105.0);
    }
    const QPainterPath horizon = range(skyline, colour);
    // snow on the peaks, further down in a snowy week
    if (kind == Davos || kind == AlpWeissenstein)
        snowAbove(horizon, base - (snowy_ ? 70.0 : 105.0));

    // now and then something on the horizon, at a place of its own
    auto landmarks = [&](qreal every, qreal salt, qreal share, auto draw)
    {
        for (qreal k = std::floor((shift - 200.0) / every); k * every - shift < w + 200.0; k += 1.0)
        {
            if (hash01(k + salt) >= share)
                continue;
            const qreal x = k * every + 0.6 * every * hash01(k + salt + 0.5) - shift;
            draw(x, base - skyline(x + shift) + 2.0, k);
        }
    };
    const QColor building = colour.darker(115);
    p.setPen(Qt::NoPen);
    p.setBrush(building);
    switch (kind)
    {
        case Laegeren:
            // the flux tower, standing out of the trees on the ridge
            p.setPen(QPen(building, 1.0));
            landmarks(900.0, 17.0, 0.7, [&](qreal x, qreal y, qreal)
            {
                p.drawLine(QPointF(x - 3, y), QPointF(x - 1, y - 40));
                p.drawLine(QPointF(x + 3, y), QPointF(x + 1, y - 40));
                for (qreal z = y; z > y - 40; z -= 8)
                    p.drawLine(QPointF(x - 3, z), QPointF(x + 3, z - 8));
                p.drawLine(QPointF(x - 5, y - 40), QPointF(x + 5, y - 40));
            });
            p.setPen(Qt::NoPen);
            break;
        case Chamau:
        case Oensingen:
        case Forel:
            // a farmstead: a barn and its silo
            landmarks(700.0, 41.0, 0.6, [&](qreal x, qreal y, qreal)
            {
                p.drawRect(QRectF(x, y - 18, 34, 18));
                p.drawPolygon(QPolygonF { QPointF(x - 3, y - 18), QPointF(x + 17, y - 30), QPointF(x + 37, y - 18) });
                p.drawRect(QRectF(x + 40, y - 36, 10, 36));
                p.drawEllipse(QRectF(x + 40, y - 41, 10, 10));
            });
            break;
        case Fruebuel:
            // farms under wide, low roofs
            landmarks(640.0, 43.0, 0.6, [&](qreal x, qreal y, qreal)
            {
                p.drawRect(QRectF(x, y - 14, 40, 14));
                p.drawPolygon(QPolygonF { QPointF(x - 7, y - 13), QPointF(x + 20, y - 27), QPointF(x + 47, y - 13) });
            });
            break;
        case AlpWeissenstein:
            // a herder's hut
            landmarks(800.0, 47.0, 0.5, [&](qreal x, qreal y, qreal)
            {
                p.drawRect(QRectF(x, y - 9, 16, 9));
                p.drawPolygon(QPolygonF { QPointF(x - 3, y - 8), QPointF(x + 8, y - 16), QPointF(x + 19, y - 8) });
            });
            break;
        case Davos:
        case Hoenggerberg:
        case SiteCount:
            break;
    }

    // the ETH main building, once in a level, on a hill of its own
    if (ethX_ >= 0.0 && !subCanopy_)
    {
        const qreal x = ethX_ - shift;
        if (x > -260.0 && x < w + 80.0)
            paintEthBuilding(p, x, base - skyline(ethX_ + 75.0) + 2.0, colour, night);
    }

    // Laegeren above a sea of fog, on autumn and winter mornings
    const qreal hour = hourAt(cameraX_ + w / 2.0);
    if (kind == Laegeren && !subCanopy_ && (seasonIndex_ == Autumn || seasonIndex_ == Winter)
        && hour > 5.0 && hour < 11.0)
    {
        QPainterPath fog;
        fog.moveTo(0, PLAY_HEIGHT);
        for (qreal x = 0; x <= w + 6; x += 6)
            fog.lineTo(x, base - 24.0 + 3.0 * std::sin((x + shift) * 0.02) + 2.0 * std::sin((x + shift) * 0.05 + 1.0));
        fog.lineTo(w + 6, PLAY_HEIGHT);
        fog.closeSubpath();
        p.fillPath(fog, mix(QColor(236, 239, 243, 235), QColor(60, 66, 84, 235), night));
    }
}

// The ETH main building, far off: a long front with a wing at each end, the
// middle stepped forward under its columns, and the dome. It stands on a hill
// of its own, high enough that the trace never hides it.
void FluxRunner::paintEthBuilding(QPainter &p, qreal x, qreal ground, const QColor &hills, qreal night) const
{
    const qreal y = std::min(ground, groundLine_ - 34.0);
    p.setPen(Qt::NoPen);
    p.setBrush(hills);
    QPainterPath hill;
    hill.moveTo(x - 70.0, PLAY_HEIGHT);
    hill.quadTo(x - 30.0, y, x - 6.0, y);
    hill.lineTo(x + 156.0, y);
    hill.quadTo(x + 180.0, y, x + 220.0, PLAY_HEIGHT);
    hill.closeSubpath();
    p.drawPath(hill);

    auto far = [&](const QColor& c) { return mix(mix(c, sky_, 0.35), QColor(20, 28, 45), night); };
    const QColor stone = far(QColor(222, 214, 196));
    const QColor roof = far(QColor(96, 104, 112));
    const QColor dome = far(QColor(112, 140, 132));

    // the roofs, then the walls in front of them
    p.setBrush(roof);
    p.drawRect(QRectF(x, y - 27.0, 150.0, 3.0));
    p.drawRect(QRectF(x - 2.0, y - 32.0, 24.0, 3.0));
    p.drawRect(QRectF(x + 128.0, y - 32.0, 24.0, 3.0));
    p.setBrush(stone);
    p.drawRect(QRectF(x, y - 24.0, 150.0, 24.0));
    p.drawRect(QRectF(x - 2.0, y - 29.0, 24.0, 29.0));
    p.drawRect(QRectF(x + 128.0, y - 29.0, 24.0, 29.0));
    p.drawRect(QRectF(x + 52.0, y - 33.0, 46.0, 33.0));
    // the drum, the dome and its lantern
    p.setBrush(stone.darker(106));
    p.drawRect(QRectF(x + 61.0, y - 45.0, 28.0, 12.0));
    p.setBrush(dome);
    p.drawChord(QRectF(x + 59.0, y - 63.0, 32.0, 36.0), 0, 180 * 16);
    p.drawRect(QRectF(x + 73.0, y - 70.0, 4.0, 7.0));
    p.drawEllipse(QPointF(x + 75.0, y - 71.0), 2.5, 2.0);
    // the columns of the middle
    p.setBrush(stone.lighter(112));
    for (int i = 0; i < 6; ++i)
        p.drawRect(QRectF(x + 56.0 + 7.5 * i, y - 29.0, 2.5, 27.0));
    // two rows of windows, a few of them lit at night
    for (const qreal row : { y - 19.0, y - 10.0 })
    {
        for (qreal wx = x + 4.0; wx < x + 146.0; wx += 7.0)
        {
            if (wx > x + 49.0 && wx < x + 99.0)
                continue;
            const bool lit = night > 0.4 && hash01(wx * 0.37 + row) < 0.3;
            p.setBrush(lit ? QColor(255, 210, 120) : stone.darker(135));
            p.drawRect(QRectF(wx, row, 3.0, 5.0));
        }
    }
}

void FluxRunner::paintNearScenery(QPainter &p, qreal night) const
{
    // the near distance: what grows or stands at the site, between the far
    // horizon and the trace
    const qreal w = viewWidth();
    const qreal shift = cameraX_ * 0.35;
    const qreal base = std::min(PLAY_HEIGHT - 135.0, groundLine_ - 10.0);
    const Site& site = sites().at(site_);
    const SiteKind kind = static_cast<SiteKind>(site_);
    auto shade = [night](const QColor& c) { return mix(c, QColor(12, 16, 28), 0.85 * night); };
    // a field out of season is bare soil, as on the ground itself
    const bool bare = (kind == Oensingen || kind == Forel) && seasonFactor_ < 0.3;
    QColor ground = bare ? QColor(110, 85, 55) : site.scenery;
    if (snowy_)
        ground = mix(ground, QColor(225, 230, 238), 0.5);
    const QColor body = shade(ground);
    const QColor trunk = shade(site.scenery.darker(160));
    const QColor leaf = shade(site.scenery.lighter(115));
    const QColor snow = shade(QColor(240, 244, 250));

    // the ground they stand on: rolling on the pastures, gentle elsewhere
    auto groundAt = [&](qreal x) -> qreal
    {
        const qreal wx = x + shift;
        if (kind == AlpWeissenstein || kind == Fruebuel)
            return base - 10.0 - 10.0 * std::sin(wx * 0.006) - 4.0 * std::sin(wx * 0.017 + 1.0);
        return base - 4.0 * std::sin(wx * 0.01) - 2.0 * std::sin(wx * 0.027 + 1.0);
    };

    QPainterPath band;
    band.moveTo(0, PLAY_HEIGHT);
    for (qreal x = 0; x <= w + 6; x += 6)
        band.lineTo(x, groundAt(x));
    band.lineTo(w + 6, PLAY_HEIGHT);
    band.closeSubpath();
    p.fillPath(band, body);

    // one thing or none per tile: its kind, place and size from the tile's number
    auto tiles = [&](qreal tile, qreal salt, auto draw)
    {
        for (qreal k = std::floor((shift - 120.0) / tile); k * tile - shift < w + 120.0; k += 1.0)
        {
            const qreal x = (k + 0.15 + 0.7 * hash01(k * 1.31 + salt)) * tile - shift;
            draw(k, x, groundAt(x) + 2.0, hash01(k + salt));
        }
    };

    // a fir: three broad tiers
    auto conifer = [&](qreal x, qreal y, qreal h, const QColor& c)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(trunk);
        p.drawRect(QRectF(x - 1.5, y - 0.2 * h, 3.0, 0.2 * h));
        for (int i = 0; i < 3; ++i)
        {
            const qreal bottom = y - (0.15 + 0.25 * i) * h;
            const qreal half = (0.27 - 0.06 * i) * h;
            const qreal tier = 0.42 * h;
            p.setBrush(c);
            p.drawPolygon(QPolygonF { QPointF(x - half, bottom), QPointF(x, bottom - tier),
                                      QPointF(x + half, bottom) });
            if (snowy_)
            {
                p.setBrush(snow);
                p.drawPolygon(QPolygonF { QPointF(x - 0.3 * half, bottom - 0.7 * tier),
                                          QPointF(x, bottom - tier),
                                          QPointF(x + 0.3 * half, bottom - 0.7 * tier) });
            }
        }
    };
    // a spruce: tall, narrow, many tiers
    auto spruce = [&](qreal x, qreal y, qreal h, const QColor& c)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(trunk);
        p.drawRect(QRectF(x - 1.2, y - 0.12 * h, 2.4, 0.12 * h));
        for (int i = 0; i < 5; ++i)
        {
            const qreal bottom = y - (0.08 + 0.17 * i) * h;
            const qreal half = (0.17 - 0.028 * i) * h;
            p.setBrush(c);
            p.drawPolygon(QPolygonF { QPointF(x - half, bottom), QPointF(x, bottom - 0.3 * h),
                                      QPointF(x + half, bottom) });
            if (snowy_)
            {
                p.setBrush(snow);
                p.drawPolygon(QPolygonF { QPointF(x - 0.6 * half, bottom - 0.08 * h),
                                          QPointF(x, bottom - 0.13 * h),
                                          QPointF(x + 0.6 * half, bottom - 0.08 * h) });
            }
        }
    };
    auto broadleaf = [&](qreal x, qreal y, qreal h, const QColor& c)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(trunk);
        p.drawRect(QRectF(x - 2.0, y - 0.5 * h, 4.0, 0.5 * h));
        const qreal r = 0.26 * h;
        p.setBrush(c);
        p.drawEllipse(QPointF(x, y - 0.72 * h), r, 0.95 * r);
        p.drawEllipse(QPointF(x - 0.7 * r, y - 0.56 * h), 0.75 * r, 0.7 * r);
        p.drawEllipse(QPointF(x + 0.7 * r, y - 0.58 * h), 0.8 * r, 0.72 * r);
        if (snowy_)
        {
            p.setBrush(snow);
            p.drawEllipse(QPointF(x, y - 0.72 * h - 0.6 * r), 0.6 * r, 0.3 * r);
        }
    };
    // a broadleaf in winter: the trunk and its bare limbs
    auto bareTree = [&](qreal x, qreal y, qreal h)
    {
        p.setPen(QPen(trunk, 3.0, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(x, y), QPointF(x, y - 0.75 * h));
        p.setPen(QPen(trunk, 1.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(x, y - 0.45 * h), QPointF(x - 0.25 * h, y - 0.85 * h));
        p.drawLine(QPointF(x, y - 0.55 * h), QPointF(x + 0.24 * h, y - 0.9 * h));
        p.drawLine(QPointF(x, y - 0.7 * h), QPointF(x - 0.1 * h, y - h));
        p.drawLine(QPointF(x, y - 0.7 * h), QPointF(x + 0.12 * h, y - 0.98 * h));
    };
    // a shrub, a hedge or a boulder: the top half of an ellipse
    auto lump = [&](qreal x, qreal y, qreal across, qreal high, const QColor& c)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawChord(QRectF(x - across / 2, y - high, across, 2 * high), 0, 180 * 16);
        if (snowy_)
        {
            p.setBrush(snow);
            p.drawChord(QRectF(x - 0.35 * across, y - high, 0.7 * across, 0.8 * high), 0, 180 * 16);
        }
    };
    // a young tree in its guard, a pale tube with the leaves on top
    auto sapling = [&](qreal x, qreal y, qreal h, const QColor& c)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawEllipse(QPointF(x, y - h), 0.32 * h, 0.4 * h);
        p.setBrush(shade(QColor(205, 208, 195)));
        p.drawRect(QRectF(x - 1.8, y - 0.62 * h, 3.6, 0.62 * h));
    };
    // a farm's barn, and beside it a silo or not
    auto barn = [&](qreal x, qreal y, bool silo)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(shade(QColor(132, 88, 56)));
        p.drawRect(QRectF(x - 18, y - 16, 36, 16));
        p.setBrush(shade(QColor(92, 64, 50)));
        p.drawPolygon(QPolygonF { QPointF(x - 22, y - 15), QPointF(x, y - 28), QPointF(x + 22, y - 15) });
        p.setBrush(shade(QColor(70, 48, 36)));
        p.drawRect(QRectF(x - 5, y - 11, 10, 11));
        if (!silo)
            return;
        p.setBrush(shade(QColor(196, 196, 190)));
        p.drawRect(QRectF(x + 22, y - 32, 9, 32));
        p.drawEllipse(QRectF(x + 22, y - 36, 9, 8));
    };
    // a farmhouse under a wide, low roof, with its windows
    auto chalet = [&](qreal x, qreal y)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(shade(QColor(176, 128, 78)));
        p.drawRect(QRectF(x - 20, y - 15, 40, 15));
        p.setBrush(shade(QColor(98, 70, 56)));
        p.drawPolygon(QPolygonF { QPointF(x - 27, y - 14), QPointF(x, y - 29), QPointF(x + 27, y - 14) });
        p.setBrush(shade(QColor(235, 230, 215)));
        for (const qreal wx : { -13.0, -4.0, 5.0 })
            p.drawRect(QRectF(x + wx, y - 11, 5, 5));
    };
    // the research station's hut
    auto hut = [&](qreal x, qreal y)
    {
        p.setPen(Qt::NoPen);
        p.setBrush(shade(QColor(150, 145, 136)));
        p.drawRect(QRectF(x - 9, y - 10, 18, 10));
        p.setBrush(shade(QColor(80, 72, 66)));
        p.drawPolygon(QPolygonF { QPointF(x - 12, y - 9), QPointF(x, y - 18), QPointF(x + 12, y - 9) });
    };
    // fences along some stretches, eight posts at a time
    auto fences = [&](qreal share)
    {
        const qreal post = 30.0;
        p.setPen(QPen(trunk, 1.6));
        for (qreal k = std::floor((shift - 60.0) / post); k * post - shift < w + 60.0; k += 1.0)
        {
            if (hash01(std::floor(k / 8.0) + 77.0) > share)
                continue;
            const qreal x = k * post - shift;
            const qreal y = groundAt(x) + 2.0;
            p.drawLine(QPointF(x, y), QPointF(x, y - 14.0));
            if (std::floor((k + 1.0) / 8.0) != std::floor(k / 8.0))
                continue;
            const qreal next = groundAt(x + post) + 2.0;
            p.drawLine(QPointF(x, y - 11.0), QPointF(x + post, next - 11.0));
            p.drawLine(QPointF(x, y - 6.0), QPointF(x + post, next - 6.0));
        }
    };
    // tufts of grass all along
    auto grass = [&](const QColor& c, qreal tuft)
    {
        p.setPen(QPen(c, 1.2));
        for (qreal x = -std::fmod(shift, tuft); x < w + tuft; x += tuft)
        {
            const qreal y = groundAt(x) + 1.0;
            const qreal h = 4.0 + 5.0 * hash01(std::floor((x + shift) / tuft) + 51.0);
            p.drawLine(QPointF(x, y), QPointF(x - 3, y - h));
            p.drawLine(QPointF(x, y), QPointF(x, y - 1.1 * h));
            p.drawLine(QPointF(x, y), QPointF(x + 3, y - h));
        }
    };
    // a varied green, so that trees standing together stay apart
    auto tree = [&](qreal k, const QColor& c)
    {
        return shade(mix(snowy_ ? mix(c, QColor(225, 230, 238), 0.25) : c, c.lighter(135),
                         0.6 * hash01(k + 14.0)));
    };

    switch (kind)
    {
        case Laegeren:
            // beech with fir between, the beeches turning in autumn and bare in winter
            tiles(22.0, 11.0, [&](qreal k, qreal x, qreal y, qreal r)
            {
                const qreal h = 50.0 + 34.0 * hash01(k + 12.0);
                if (r < 0.4)
                    conifer(x, y, h, tree(k, QColor(30, 66, 40)));
                else if (seasonIndex_ == Winter)
                    bareTree(x, y, 0.9 * h);
                else if (seasonIndex_ == Autumn && hash01(k + 13.0) > 0.25)
                    broadleaf(x, y, 0.9 * h, shade(mix(QColor(190, 110, 40), QColor(205, 160, 55), hash01(k + 15.0))));
                else
                    broadleaf(x, y, 0.9 * h, tree(k, site.scenery.lighter(140)));
            });
            break;

        case Davos:
            // a dense stand of spruce
            tiles(16.0, 61.0, [&](qreal k, qreal x, qreal y, qreal r)
            {
                if (r < 0.85)
                    spruce(x, y, 56.0 + 36.0 * hash01(k + 62.0), tree(k, QColor(28, 56, 40)));
            });
            break;

        case Hoenggerberg:
        {
            // the old forest's edge behind, and in front the plantation's
            // rows of saplings in their guards
            tiles(30.0, 81.0, [&](qreal k, qreal x, qreal y, qreal r)
            {
                const qreal h = 60.0 + 22.0 * hash01(k + 82.0);
                if (r < 0.35)
                    conifer(x, y - 8.0, h, tree(k, QColor(32, 70, 42)));
                else if (r < 0.75)
                    broadleaf(x, y - 8.0, h, tree(k, site.scenery.lighter(125)));
            });
            const qreal row = 14.0;
            for (qreal x = -std::fmod(shift, row); x < w + row; x += row)
            {
                const qreal k = std::floor((x + shift) / row);
                sapling(x, groundAt(x) + 6.0, 10.0 + 6.0 * hash01(k + 83.0),
                        seasonIndex_ == Winter ? trunk : tree(k, leaf));
            }
            break;
        }

        case AlpWeissenstein:
            // the pasture: larches and stone pines here and there, boulders,
            // fences, the station's hut
            grass(shade(site.scenery.lighter(120)), 18.0);
            tiles(46.0, 91.0, [&](qreal k, qreal x, qreal y, qreal r)
            {
                if (r < 0.1)
                    conifer(x, y, 34.0 + 20.0 * hash01(k + 92.0),
                            seasonIndex_ == Autumn ? shade(QColor(200, 160, 60)) : tree(k, QColor(80, 120, 58)));
                else if (r < 0.18)
                    conifer(x, y, 26.0 + 12.0 * hash01(k + 92.0), tree(k, QColor(34, 62, 42)));
                else if (r < 0.32)
                    lump(x, y, 10.0 + 8.0 * hash01(k + 93.0), 6.0 + 5.0 * hash01(k + 94.0),
                         shade(QColor(150, 148, 140)));
            });
            tiles(700.0, 95.0, [&](qreal, qreal x, qreal y, qreal r)
            {
                if (r < 0.5)
                    hut(x, y);
            });
            fences(0.35);
            break;

        case Chamau:
            // the lush meadow of the valley floor, its fences, a tree or two
            // and the farm
            grass(shade(site.scenery.lighter(135)), 12.0);
            fences(0.6);
            tiles(90.0, 101.0, [&](qreal k, qreal x, qreal y, qreal r)
            {
                if (r < 0.14)
                    broadleaf(x, y, 66.0 + 20.0 * hash01(k + 102.0), tree(k, site.scenery.lighter(120)));
            });
            tiles(520.0, 103.0, [&](qreal, qreal x, qreal y, qreal r)
            {
                if (r < 0.6)
                    barn(x, y, true);
            });
            break;

        case Fruebuel:
            // rolling pasture, hedges and trees, and farms under wide roofs
            grass(shade(site.scenery.lighter(125)), 16.0);
            fences(0.5);
            tiles(64.0, 111.0, [&](qreal k, qreal x, qreal y, qreal r)
            {
                if (r < 0.12)
                    broadleaf(x, y, 66.0 + 20.0 * hash01(k + 112.0), tree(k, site.scenery.lighter(120)));
                else if (r < 0.26)
                    lump(x, y, 26.0 + 14.0 * hash01(k + 113.0), 8.0 + 4.0 * hash01(k + 114.0),
                         tree(k, site.scenery.darker(115)));
            });
            tiles(560.0, 115.0, [&](qreal, qreal x, qreal y, qreal r)
            {
                if (r < 0.6)
                    chalet(x, y);
            });
            break;

        case Oensingen:
        case Forel:
        {
            // the field: rows of the crop, or stubble, and its furrows; maize
            // in Forel stands tall from summer on
            p.setPen(QPen(shade(site.scenery.darker(120)), 1.0));
            for (qreal y = base + 10.0; y < PLAY_HEIGHT; y += 9.0)
                p.drawLine(QPointF(0, y), QPointF(w, y));
            const bool maize = kind == Forel && (seasonIndex_ == Summer || seasonIndex_ == Autumn);
            p.setPen(QPen(shade(bare ? QColor(140, 110, 70) : site.scenery.lighter(125)), maize ? 1.8 : 1.2));
            const qreal row = 7.0;
            for (qreal x = -std::fmod(shift, row); x < w + row; x += row)
            {
                const qreal y = groundAt(x) + 1.0;
                const qreal h = (bare ? 3.0 : (maize ? 13.0 : 6.0)) + 3.0 * hash01(std::floor((x + shift) / row));
                p.drawLine(QPointF(x, y), QPointF(x - 1.5, y - h));
                p.drawLine(QPointF(x + 2.5, y), QPointF(x + 3.5, y - 0.8 * h));
            }
            // hedgerows and field trees
            tiles(140.0, 121.0, [&](qreal k, qreal x, qreal y, qreal r)
            {
                if (r < 0.3)
                    lump(x, y, 30.0 + 16.0 * hash01(k + 122.0), 9.0 + 4.0 * hash01(k + 123.0),
                         tree(k, site.scenery.darker(130)));
                else if (r < 0.42)
                    broadleaf(x, y, 60.0 + 20.0 * hash01(k + 124.0), tree(k, QColor(60, 100, 50)));
            });
            tiles(kind == Forel ? 460.0 : 640.0, 125.0, [&](qreal, qreal x, qreal y, qreal r)
            {
                if (r < 0.6)
                    barn(x, y, true);
            });
            break;
        }

        case SiteCount:
            break;
    }
}

// Globi's picture, from assets/globi.png beside the exe if it is there,
// trimmed to the figure
const QImage& globiArt()
{
    static const QImage art = []()
    {
        QImage image(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("assets/globi.png")));
        if (image.isNull())
            return QImage();
        image = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
        int left = image.width();
        int right = -1;
        int top = image.height();
        int bottom = -1;
        for (int y = 0; y < image.height(); ++y)
        {
            const QRgb* line = reinterpret_cast<const QRgb*>(image.constScanLine(y));
            for (int x = 0; x < image.width(); ++x)
            {
                if (qAlpha(line[x]) <= 40)
                    continue;
                left = std::min(left, x);
                right = std::max(right, x);
                top = std::min(top, y);
                bottom = std::max(bottom, y);
            }
        }
        if (right < left)
            return QImage();
        return image.copy(QRect(QPoint(left, top), QPoint(right, bottom)));
    }();
    return art;
}

// The forest the run goes through at Laegeren and Davos: trunks right behind
// the trace, on a floor of their own, and the canopy above. Deeper in, at a
// sub-canopy station, the canopy hides most of the sky, and by day the sun
// comes through in shafts.
void FluxRunner::paintForest(QPainter &p, qreal night) const
{
    const qreal w = viewWidth();
    const qreal shift = cameraX_ * FOREST_PARALLAX;
    const bool beech = site_ == Laegeren;
    auto shade = [night](const QColor& c) { return mix(c, QColor(12, 16, 28), 0.85 * night); };
    const QColor bark = shade(beech ? QColor(126, 124, 116) : QColor(96, 66, 48));
    const qreal floor = groundLine_ - 6.0;

    if (subCanopy_)
    {
        p.fillRect(QRectF(0, 0, w, PLAY_HEIGHT), shade(QColor(16, 34, 22, 150)));
        if (night < 0.5)
        {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(255, 245, 200, static_cast<int>(34 * (1.0 - 2.0 * night))));
            for (qreal k = std::floor((shift - 200.0) / 260.0); k * 260.0 - shift < w + 200.0; k += 1.0)
            {
                if (hash01(k + 701.0) > 0.6)
                    continue;
                const qreal x = k * 260.0 + 120.0 * hash01(k + 702.0) - shift;
                const qreal wide = 18.0 + 26.0 * hash01(k + 703.0);
                p.drawPolygon(QPolygonF { QPointF(x, 0), QPointF(x + wide, 0),
                                          QPointF(x + wide - 70.0, floor), QPointF(x - 70.0 - 0.6 * wide, floor) });
            }
        }
    }

    // the forest floor
    QColor litter = beech ? QColor(86, 64, 40) : QColor(52, 60, 36);
    if (snowy_)
        litter = mix(litter, QColor(225, 230, 238), 0.7);
    p.fillRect(QRectF(0, floor, w, PLAY_HEIGHT - floor), shade(litter));

    // a row of trunks further in, thinner and paler
    const qreal behind = cameraX_ * 0.45;
    const QColor hazy = mix(bark, mix(sky_, QColor(20, 28, 45), night), subCanopy_ ? 0.25 : 0.45);
    p.setPen(Qt::NoPen);
    p.setBrush(hazy);
    for (qreal k = std::floor((behind - 60.0) / 38.0); k * 38.0 - behind < w + 60.0; k += 1.0)
    {
        if (hash01(k + 811.0) > 0.7)
            continue;
        const qreal x = (k + 0.2 + 0.6 * hash01(k + 812.0)) * 38.0 - behind;
        const qreal wide = 3.0 + 4.0 * hash01(k + 813.0);
        p.drawRect(QRectF(x - wide / 2.0, -4.0, wide, floor + 2.0));
    }

    // the trunks, with room left round Globi
    const qreal tile = subCanopy_ ? 46.0 : 74.0;
    const QRectF globi = globiRect();
    for (qreal k = std::floor((shift - 60.0) / tile); k * tile - shift < w + 60.0; k += 1.0)
    {
        if (hash01(k + 801.0) > (subCanopy_ ? 0.85 : 0.55))
            continue;
        const qreal x = (k + 0.2 + 0.6 * hash01(k + 802.0)) * tile - shift;
        const qreal wide = (subCanopy_ ? 10.0 : 7.0) + 6.0 * hash01(k + 803.0);
        if (!globi.isEmpty() && x + wide > globi.left() - 4.0 && x - wide < globi.right() + 4.0)
            continue;
        const QColor own = mix(bark, bark.darker(130), hash01(k + 804.0));
        p.setPen(Qt::NoPen);
        p.setBrush(own);
        p.drawRect(QRectF(x - wide / 2.0, -4.0, wide, floor + 6.0));
        p.drawPolygon(QPolygonF { QPointF(x - wide / 2.0, floor - 8.0), QPointF(x - wide, floor + 2.0),
                                  QPointF(x + wide, floor + 2.0), QPointF(x + wide / 2.0, floor - 8.0) });
        p.setBrush(own.lighter(118));
        p.drawRect(QRectF(x - wide / 2.0 + 1.0, -4.0, 0.25 * wide, floor + 2.0));
        // its branches: a spruce's droop all the way down, a beech's reach up
        p.setPen(QPen(own.darker(110), 1.6, Qt::SolidLine, Qt::RoundCap));
        if (beech)
        {
            p.drawLine(QPointF(x, 70.0), QPointF(x - 20.0, 34.0));
            p.drawLine(QPointF(x, 60.0), QPointF(x + 22.0, 26.0));
        }
        else
        {
            for (qreal y = 30.0; y < floor - 50.0; y += 16.0)
            {
                const qreal reach = 10.0 + 8.0 * hash01(k + y);
                p.drawLine(QPointF(x, y), QPointF(x - reach, y + 6.0));
                p.drawLine(QPointF(x, y + 4.0), QPointF(x + reach, y + 10.0));
            }
        }
    }

    paintGlobi(p, night);

    // the canopy over it all: beech leaves (bare in winter) or spruce
    const bool leafless = beech && seasonIndex_ == Winter;
    const qreal depth = subCanopy_ ? 110.0 : 34.0;
    QColor leaves = beech ? QColor(64, 116, 52) : QColor(26, 58, 40);
    if (beech && seasonIndex_ == Autumn)
        leaves = QColor(186, 116, 44);
    if (snowy_ && !beech)
        leaves = mix(leaves, QColor(225, 230, 238), 0.3);
    // under it, the leaves come down in layers, the highest darkest
    const int layers = subCanopy_ ? 3 : 1;
    p.setPen(Qt::NoPen);
    for (int layer = 0; layer < layers; ++layer)
    {
        const qreal down = (layer + 1.0) / layers;
        const QColor own = leaves.darker(100 + 18 * (layers - 1 - layer));
        for (qreal k = std::floor((shift - 60.0) / 26.0); k * 26.0 - shift < w + 60.0; k += 1.0)
        {
            const qreal salt = k + 37.0 * layer;
            const qreal x = (k + 0.5 * layer) * 26.0 - shift;
            if (leafless)
            {
                if (layer > 0)
                    break;
                p.setPen(QPen(bark.darker(115), 1.2));
                p.drawLine(QPointF(x, 0), QPointF(x + 16.0 * (hash01(salt + 901.0) - 0.5),
                                                  depth * (0.4 + 0.5 * hash01(salt + 902.0))));
                p.setPen(Qt::NoPen);
                continue;
            }
            p.setBrush(shade(mix(own, own.lighter(125), hash01(salt + 903.0))));
            const qreal r = 18.0 + 16.0 * hash01(salt + 904.0);
            p.drawEllipse(QPointF(x, depth * down * (0.2 + 0.6 * hash01(salt + 905.0))), r, 0.7 * r);
        }
    }
}

// where Globi stands on the forest floor, on the screen; empty if not in view
QRectF FluxRunner::globiRect() const
{
    const QImage& art = globiArt();
    if (globiX_ < 0.0 || art.isNull())
        return QRectF();
    const qreal high = GLOBI_HEIGHT;
    const qreal wide = high * art.width() / art.height();
    const qreal x = globiX_ - cameraX_ * FOREST_PARALLAX;
    if (x + wide < -40.0 || x > viewWidth() + 40.0)
        return QRectF();
    return QRectF(x, groundLine_ - 6.0 - high, wide, high);
}

// Globi, bent over his magnifying glass at a couple of mushrooms
void FluxRunner::paintGlobi(QPainter &p, qreal night) const
{
    const QRectF where = globiRect();
    if (where.isEmpty())
        return;
    auto shade = [night](const QColor& c) { return mix(c, QColor(12, 16, 28), 0.85 * night); };

    // the mushrooms under the glass
    const qreal floor = where.bottom();
    for (const auto& [dx, size] : { std::pair<qreal, qreal>(1.04, 1.0), std::pair<qreal, qreal>(1.14, 0.7) })
    {
        const QPointF foot(where.left() + dx * where.width(), floor);
        p.setPen(Qt::NoPen);
        p.setBrush(shade(QColor(232, 222, 200)));
        p.drawRect(QRectF(foot.x() - 1.0 * size, foot.y() - 5.0 * size, 2.0 * size, 5.0 * size));
        p.setBrush(shade(QColor(150, 86, 46)));
        p.drawChord(QRectF(foot.x() - 4.0 * size, foot.y() - 8.0 * size, 8.0 * size, 7.0 * size), 0, 180 * 16);
    }

    // the picture, scaled once for this size and screen, darkened at night
    static QImage scaled;
    const qreal ratio = scale() * devicePixelRatioF();
    const QSize pixels(qRound(where.width() * ratio), qRound(where.height() * ratio));
    if (scaled.size() != pixels)
        scaled = globiArt().scaled(pixels, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    if (night > 0.02)
    {
        QImage dark = scaled;
        QPainter q(&dark);
        q.setCompositionMode(QPainter::CompositionMode_SourceAtop);
        q.fillRect(dark.rect(), QColor(12, 16, 28, static_cast<int>(0.8 * 255 * night)));
        q.end();
        p.drawImage(where, dark);
    }
    else
    {
        p.drawImage(where, scaled);
    }
}

void FluxRunner::paintAxes(QPainter &p) const
{
    // the plot the level is drawn in: CO2 on the left, faint grid lines
    auto small = font();
    small.setPointSizeF(std::max(small.pointSizeF() - 2.0, 7.0));
    p.setFont(small);
    for (int co2 = 380; co2 <= 440; co2 += 20)
    {
        const qreal y = FLOOR - (co2 - CO2_AT_FLOOR) / CO2_PER_PX;
        p.setPen(QPen(QColor(255, 255, 255, 30), 1, Qt::DashLine));
        p.drawLine(QPointF(0, y), QPointF(viewWidth(), y));
        p.setPen(QColor(255, 255, 255, 130));
        p.drawText(QRectF(4, y - 15, 40, 14), Qt::AlignLeft | Qt::AlignVCenter, QString::number(co2));
    }
    p.setPen(QColor(255, 255, 255, 160));
    const GameData& data = GameData::instance();
    p.drawText(QRectF(8, 6, 420, 16), Qt::AlignLeft | Qt::AlignVCenter,
               data.active() ? tr("Your data: %1").arg(data.column() + QLatin1Char(' ') + data.unit())
                             : QStringLiteral("CO₂ (µmol mol⁻¹), 10 Hz"));
}

void FluxRunner::paintAtmosphereBack(QPainter &p) const
{
    const qreal viewLeft = cameraX_;
    const qreal viewRight = cameraX_ + viewWidth();

    for (int z = 0; z < zones_.size(); ++z)
    {
        const Zone& zone = zones_.at(z);
        const qreal x0 = zone.start * BAR_W;
        const qreal x1 = (zone.end + 1) * BAR_W;
        if (x1 < viewLeft || x0 > viewRight)
            continue;

        p.fillRect(QRectF(x0, 0, x1 - x0, FLOOR), QColor(255, 255, 255, 14));

        // wind streaks moving with the gust, so the next surge can be read
        const qreal g = gust(z);
        const qreal speed = 4.0 * g;
        const qreal span = x1 - x0;
        const qreal length = 10.0 + 16.0 * std::abs(g) / spec_.gustMax;
        p.setPen(QPen(QColor(255, 255, 255, 70), 1.2));
        for (int i = 0; i < 18; ++i)
        {
            qreal x = std::fmod(i * 97.0 + clockTime_ * speed + 1000.0 * span, span);
            if (x < 0)
                x += span;
            const qreal y = 40.0 + std::fmod(i * 53.0, FLOOR - 160.0);
            p.drawLine(QPointF(x0 + x, y), QPointF(x0 + x + (g >= 0 ? length : -length), y));
        }

        // the updraft shimmers upwards
        if (zone.thermal >= 0)
        {
            const qreal tx = zone.thermal * BAR_W;
            qreal ground = groundTop(tx + 1.5 * BAR_W);
            if (!std::isfinite(ground))
                ground = FLOOR;
            p.setPen(QPen(QColor(255, 240, 200, 70), 1.4));
            p.setBrush(Qt::NoBrush);
            for (int k = 0; k < 3; ++k)
            {
                QPainterPath wave;
                const qreal x = tx + BAR_W * (0.5 + k);
                wave.moveTo(x, ground);
                for (qreal y = ground; y > ground - 230; y -= 6)
                    wave.lineTo(x + 3.0 * std::sin((y + clockTime_ * 90.0) * 0.08 + k), y);
                p.drawPath(wave);
            }
        }

        // a windsock at the edge of the zone
        const qreal wx = zone.start * BAR_W + BAR_W / 2;
        qreal ground = groundTop(wx);
        if (!std::isfinite(ground))
            continue;
        const qreal poleTop = ground - 46.0;
        p.setPen(QPen(QColor(90, 90, 90), 2));
        p.drawLine(QPointF(wx, ground), QPointF(wx, poleTop));
        const qreal strength = std::abs(g) / spec_.gustMax;
        const qreal reach = 26.0 * (0.3 + 0.7 * strength) * (g >= 0 ? 1 : -1);
        const qreal droop = 14.0 * (1.0 - strength);
        const QPointF a(wx, poleTop);
        const QPointF b(wx, poleTop + 9);
        const QPointF tip(wx + reach, poleTop + 3 + droop);
        const QPointF mid1 = a + (tip - a) * 0.5;
        const QPointF mid2 = b + (tip - b) * 0.5;
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(250, 120, 40));
        p.drawPolygon(QPolygonF { a, mid1, mid2, b });
        p.setBrush(QColor(245, 245, 245));
        p.drawPolygon(QPolygonF { mid1, tip, mid2 });
    }
}

void FluxRunner::paintGround(QPainter &p) const
{
    const int count = static_cast<int>(samples_.size());
    const int first = std::max(sampleOf(cameraX_) - 2, 0);
    const int last = std::min(sampleOf(cameraX_ + viewWidth()) + 2, count - 1);
    const int firstSlot = std::max(columnOf(cameraX_) - 1, 0);
    const int lastSlot = std::min(columnOf(cameraX_ + viewWidth()) + 1, columnCount() - 1);

    auto small = font();
    small.setPointSizeF(std::max(small.pointSizeF() - 2.0, 7.0));
    p.setFont(small);

    // the time axis: a faint line every three hours, the day at midnight
    for (int c = std::max(firstSlot, LEAD); c <= lastSlot; ++c)
    {
        const int slot = c - LEAD + startSlot_;
        if (slot % 6 != 0)
            continue;
        const qreal x = c * BAR_W;
        p.setPen(QPen(QColor(255, 255, 255, 28), 1));
        p.drawLine(QPointF(x, 0), QPointF(x, FLOOR));
        p.setPen(QColor(255, 255, 255, 150));
        const QString label = slot % 48 == 0
            ? QStringLiteral("DOY %1").arg(wrapDoy(firstDoy_ + slot / 48))
            : QStringLiteral("%1:00").arg((slot % 48) / 2, 2, 10, QLatin1Char('0'));
        p.drawText(QRectF(x + 3, FLOOR - 16, 80, 14), Qt::AlignLeft | Qt::AlignVCenter, label);
    }

    // a fixed scatter per pixel: the drawing of the data only, so that the
    // trace looks like the thousands of 10 Hz points it stands for while the
    // ground under the feet stays the smooth line through the samples
    const auto hash = hash01;
    // the trace without its needles, where it is right now
    auto baseAt = [this](int i)
    {
        const Sample& s = samples_.at(i);
        return surfaceAt(i) - (s.top - s.base);
    };

    QLinearGradient earth(0, FLOOR - 220, 0, FLOOR);
    // the site's own ground; a cropland out of season is bare soil
    const Site& site = sites().at(site_);
    const bool bare = (site_ == Oensingen || site_ == Forel) && seasonFactor_ < 0.3;
    earth.setColorAt(0.0, bare ? QColor(85, 60, 40, 240) : site.fillTop);
    earth.setColorAt(1.0, bare ? QColor(30, 22, 15, 250) : site.fillBottom);

    // one stretch of valid data at a time
    int i = first;
    while (i <= last)
    {
        if (samples_.at(i).gap)
        {
            ++i;
            continue;
        }
        const int start = i;
        QPolygonF line;
        while (i <= last && !samples_.at(i).gap)
        {
            line << QPointF(i * SAMPLE_W + SAMPLE_W / 2, baseAt(i));
            ++i;
        }

        QPainterPath ground;
        ground.moveTo(line.first().x(), FLOOR + 2);
        for (const auto& point : line)
            ground.lineTo(point);
        ground.lineTo(line.last().x(), FLOOR + 2);
        ground.closeSubpath();
        p.fillPath(ground, earth);

        // the scatter: wide by day, narrow on a stable night, with the odd
        // burst of intermittent turbulence; flat where a tube sits
        QVector<QLineF> scatter;
        scatter.reserve(static_cast<int>(line.last().x() - line.first().x()) + 2);
        for (int s = 0; s + 1 < line.size(); ++s)
        {
            const QPointF a = line.at(s);
            const QPointF b = line.at(s + 1);
            const int sample = start + s;
            const bool flat = samples_.at(sample).tube || samples_.at(sample + 1).tube;
            const qreal night = nightAt(a.x());
            const bool burst = night > 0.5 && hash(std::floor(a.x() / 40.0) + 7777.0) > 0.93;
            const qreal width = flat ? 0.0 : (8.5 - 6.9 * night) + (burst ? 5.0 : 0.0);
            for (qreal x = std::floor(a.x()); x < b.x(); x += 1.0)
            {
                const qreal y = a.y() + (b.y() - a.y()) * (x - a.x()) / (b.x() - a.x());
                const qreal spread = width * (0.45 + 0.55 * hash(x));
                scatter << QLineF(x + 0.5, y - 0.7 * spread * hash(x * 3.0 + 1.0),
                                  x + 0.5, y + spread * hash(x * 3.0 + 2.0) + 0.6);
            }
        }
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(90, 225, 90, 45), 5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(line);
        p.setPen(QPen(QColor(120, 240, 110, 190), 1.0));
        p.drawLines(scatter);
        p.setPen(QPen(QColor(170, 255, 160, 110), 1.0));
        p.drawPolyline(line);

        // where the data stop, the plot drops to the -9999 they were filled with
        p.setPen(QPen(QColor(230, 50, 40, 170), 1.3));
        if (start > 0 && samples_.at(start - 1).gap)
            p.drawLine(QPointF(line.first().x() - 3, FLOOR + 8), line.first());
        if (i < count && samples_.at(i).gap)
            p.drawLine(line.last(), QPointF(line.last().x() + 3, FLOOR + 8));
    }

    // the outliers: needles standing out of the trace
    for (int g = first; g <= last; ++g)
    {
        if (!samples_.at(g).spike)
            continue;
        const qreal x = g * SAMPLE_W + SAMPLE_W / 2;
        const QPointF tip(x, surfaceAt(g));
        p.setPen(QPen(QColor(120, 240, 110), 1.6, Qt::SolidLine, Qt::FlatCap));
        p.drawLine(QPointF(x, baseAt(g)), tip);
        p.setPen(Qt::NoPen);
        p.setBrush(DANGER);
        p.drawEllipse(tip, 2.2, 2.2);
    }

    for (int g = first; g <= last; ++g)
    {
        const Sample& sample = samples_.at(g);

        // the pit itself: -9999 at the bottom of the axis
        if (sample.gap && (g == 0 || !samples_.at(g - 1).gap))
        {
            int end = g;
            while (end < count && samples_.at(end).gap)
                ++end;
            p.setPen(QPen(QColor(230, 50, 40, 120), 1, Qt::DotLine));
            p.drawLine(QPointF(g * SAMPLE_W, FLOOR - 1), QPointF(end * SAMPLE_W, FLOOR - 1));
            p.setPen(QColor(230, 50, 40, 170));
            p.drawText(QRectF(g * SAMPLE_W, FLOOR - 18, BAR_W * 3, 16), Qt::AlignLeft | Qt::AlignVCenter,
                       QStringLiteral("-9999"));
        }

        // the tallest outlier of each outburst gets a flag at its tip
        bool tallest = sample.spike;
        for (int s = std::max(g - 12, 0); tallest && s <= std::min(g + 12, count - 1); ++s)
        {
            if (s != g && samples_.at(s).spike && surfaceAt(s) < surfaceAt(g))
                tallest = false;
        }
        if (tallest)
        {
            const QPointF tip(g * SAMPLE_W + SAMPLE_W / 2, surfaceAt(g));
            p.setBrush(DANGER);
            p.setPen(QPen(QColor(60, 60, 60), 1.2));
            p.drawLine(tip, tip + QPointF(0, -14));
            p.setPen(Qt::NoPen);
            p.drawPolygon(QPolygonF { tip + QPointF(0, -14), tip + QPointF(10, -10.5), tip + QPointF(0, -7) });
        }

        // a stretch that bobs is labelled for what it is
        if (sample.moving >= 0 && (g == 0 || samples_.at(g - 1).moving != sample.moving))
        {
            p.setPen(QColor(255, 255, 255, 120));
            p.drawText(QRectF(g * SAMPLE_W - 10, surfaceAt(g) - 22, BAR_W * 6, 14),
                       Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("non-stationary"));
        }
    }

    // ice, glinting
    for (const auto& patch : patches_)
    {
        const qreal x0 = patch.start * BAR_W;
        const qreal x1 = (patch.end + 1) * BAR_W;
        if (x1 < cameraX_ - 40.0 || x0 > cameraX_ + viewWidth() + 40.0)
            continue;
        {
            QPolygonF sheet;
            for (qreal x = x0; x <= x1; x += SAMPLE_W)
            {
                const qreal top = groundTop(std::min(x, x1 - 0.5));
                if (std::isfinite(top))
                    sheet << QPointF(x, top - 1.0);
            }
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(QColor(200, 230, 255, 200), 4.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawPolyline(sheet);
            p.setPen(QPen(QColor(255, 255, 255, 220), 1.0));
            p.drawPolyline(sheet.translated(0.0, -1.5));
            // a glint here and there
            for (qreal x = x0 + 10.0; x < x1 - 4.0; x += 22.0)
            {
                const qreal top = groundTop(x);
                const int alpha = static_cast<int>(255 * std::max(0.0, std::sin(3.0 * clockTime_ + x)));
                if (!std::isfinite(top) || alpha < 20)
                    continue;
                p.setPen(QPen(QColor(255, 255, 255, alpha), 1.0));
                p.drawLine(QPointF(x - 3.0, top - 4.0), QPointF(x + 3.0, top - 4.0));
                p.drawLine(QPointF(x, top - 7.0), QPointF(x, top - 1.0));
            }
        }
    }

    // sampling tubes over their raised pair of half-hours, with a rain cap
    for (int c = firstSlot; c <= lastSlot; ++c)
    {
        if (!bars_.at(c).tube || (c > 0 && bars_.at(c - 1).tube))
            continue;
        const qreal x = c * BAR_W;
        const qreal top = bars_.at(c).top;
        QLinearGradient steel(x, 0, x + 2 * BAR_W, 0);
        steel.setColorAt(0.0, QColor(120, 125, 130));
        steel.setColorAt(0.45, QColor(215, 220, 225));
        steel.setColorAt(1.0, QColor(100, 105, 110));
        p.setPen(QPen(QColor(60, 62, 66), 1));
        p.setBrush(steel);
        p.drawRect(QRectF(x + 4, top + 6, 2 * BAR_W - 8, TUBE_HEIGHT));
        p.drawRect(QRectF(x, top, 2 * BAR_W, 8));
        p.setBrush(QColor(80, 82, 86));
        p.drawRect(QRectF(x + 14, top - 10, 2 * BAR_W - 28, 4));
        p.drawLine(QPointF(x + 18, top - 6), QPointF(x + 18, top));
        p.drawLine(QPointF(x + 2 * BAR_W - 18, top - 6), QPointF(x + 2 * BAR_W - 18, top));
    }

}

void FluxRunner::paintThings(QPainter &p) const
{
    const qreal viewLeft = cameraX_ - 40;
    const qreal viewRight = cameraX_ + viewWidth() + 40;

    // good half-hours, spinning
    for (const auto& coin : coins_)
    {
        if (coin.taken || coin.pos.x() < viewLeft || coin.pos.x() > viewRight)
            continue;
        const qreal spin = std::abs(std::cos(clockTime_ * 4.0 + coin.pos.x() * 0.05));
        p.setPen(QPen(COIN_GREEN.darker(160), 1));
        p.setBrush(COIN_GREEN);
        p.drawEllipse(coin.pos, 6.0 * std::max(spin, 0.15), 6.0);
        if (spin > 0.5)
        {
            p.setPen(QPen(Qt::white, 1.4));
            p.drawPolyline(QPolygonF { coin.pos + QPointF(-3, 0), coin.pos + QPointF(-1, 2.5),
                                       coin.pos + QPointF(3, -2.5) });
        }
    }

    // logger blocks
    auto bold = font();
    bold.setBold(true);
    p.setFont(bold);
    for (const auto& block : blocks_)
    {
        const qreal x = block.column * BAR_W;
        if (x + BLOCK < viewLeft || x > viewRight)
            continue;
        const QRectF box(x, block.bottom - BLOCK - block.bump, BLOCK, BLOCK);
        if (block.used)
        {
            p.setPen(QPen(QColor(60, 60, 60), 1.2));
            p.setBrush(QColor(110, 110, 110));
            p.drawRect(box);
            continue;
        }
        p.setPen(QPen(QColor(90, 60, 10), 1.2));
        p.setBrush(AMBER);
        p.drawRect(box);
        p.setBrush(QColor(30, 40, 30));
        p.drawRect(box.adjusted(4, 4, -4, -8));
        p.setPen(COIN_GREEN);
        p.drawText(box.adjusted(4, 3, -4, -8), Qt::AlignCenter, QStringLiteral("?"));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(90, 60, 10));
        p.drawEllipse(QPointF(box.left() + 6, box.bottom() - 4), 1.5, 1.5);
        p.drawEllipse(QPointF(box.right() - 6, box.bottom() - 4), 1.5, 1.5);
    }

    // what came out of them
    for (const auto& pickup : pickups_)
    {
        const QPointF f = pickup.body.feet;
        switch (pickup.kind)
        {
            case Item::Hat:
                paintHat(p, pickup.hat, QPointF(f.x(), f.y() - 3), pickup.facing < 0);
                break;
            case Item::Filter:
            {
                QColor glow = FILTER_ORANGE;
                glow.setAlpha(70);
                p.setPen(Qt::NoPen);
                p.setBrush(glow);
                p.drawEllipse(QPointF(f.x(), f.y() - 9), 13, 13);
                p.setPen(QPen(FILTER_ORANGE.darker(160), 1));
                p.setBrush(FILTER_ORANGE);
                p.drawRect(QRectF(f.x() - 6, f.y() - 10, 12, 10));
                p.setPen(QPen(QColor(70, 70, 70), 1.5));
                for (int i = -1; i <= 1; ++i)
                    p.drawLine(QPointF(f.x() + i * 4, f.y() - 10), QPointF(f.x() + i * 6, f.y() - 18));
                break;
            }
            case Item::Coffee:
                p.setPen(QPen(COFFEE_BROWN.darker(160), 1));
                p.setBrush(QColor(240, 235, 225));
                p.drawRect(QRectF(f.x() - 6, f.y() - 13, 12, 13));
                p.setBrush(Qt::NoBrush);
                p.drawArc(QRectF(f.x() + 3, f.y() - 10, 8, 7), -90 * 16, 180 * 16);
                p.setBrush(COFFEE_BROWN);
                p.drawRect(QRectF(f.x() - 5, f.y() - 12, 10, 3));
                p.setPen(QPen(QColor(255, 255, 255, 140), 1));
                for (int i = 0; i < 2; ++i)
                {
                    const qreal x = f.x() - 2 + i * 4;
                    p.drawLine(QPointF(x, f.y() - 15), QPointF(x + std::sin(clockTime_ * 6 + i) * 1.5, f.y() - 21));
                }
                break;
            case Item::Coin:
                break;
        }
    }

    // pulses from the despiking filter
    for (const auto& shot : shots_)
    {
        const QPointF c(shot.body.feet.x(), shot.body.feet.y() - 4);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(255, 170, 60, 90));
        p.drawEllipse(c, 7, 7);
        p.setBrush(FILTER_ORANGE);
        p.drawEllipse(c, 4, 4);
    }

    // the backup station: a laptop on a tripod
    {
        const qreal x = checkpointColumn_ * BAR_W + BAR_W / 2;
        const qreal ground = groundTop(x);
        if (x > viewLeft && x < viewRight && std::isfinite(ground))
        {
            p.setPen(QPen(QColor(50, 50, 50), 1.5));
            p.drawLine(QPointF(x, ground - 34), QPointF(x - 10, ground));
            p.drawLine(QPointF(x, ground - 34), QPointF(x, ground));
            p.drawLine(QPointF(x, ground - 34), QPointF(x + 10, ground));
            p.setPen(QPen(QColor(40, 40, 40), 1));
            p.setBrush(QColor(170, 170, 175));
            p.drawRect(QRectF(x - 12, ground - 37, 24, 3));
            p.setBrush(checkpointTaken_ ? COIN_GREEN.darker(120) : QColor(40, 45, 55));
            p.drawRect(QRectF(x - 11, ground - 51, 22, 14));
        }
    }

    // the flux tower and its flag
    const qreal tx = towerColumn_ * BAR_W + BAR_W / 2;
    const qreal ground = bars_.at(towerColumn_).top;
    if (tx > viewLeft - 60 && tx < viewRight + 60 && std::isfinite(ground))
    {
        const qreal top = ground - 250.0;
        p.setPen(QPen(QColor(150, 155, 160), 2));
        p.drawLine(QPointF(tx - 5, ground), QPointF(tx - 5, top));
        p.drawLine(QPointF(tx + 5, ground), QPointF(tx + 5, top));
        p.setPen(QPen(QColor(150, 155, 160), 1));
        for (qreal y = ground; y > top; y -= 18)
            p.drawLine(QPointF(tx - 5, y), QPointF(tx + 5, y - 18));
        // a boom, a sonic and an analyser at the top
        p.setPen(QPen(QColor(110, 115, 120), 2));
        p.drawLine(QPointF(tx, top + 10), QPointF(tx + 26, top + 10));
        p.setPen(QPen(QColor(60, 60, 60), 1.5));
        for (int i = -1; i <= 1; ++i)
            p.drawLine(QPointF(tx + 26, top + 10), QPointF(tx + 26 + i * 5, top - 2));
        p.setPen(QPen(QColor(40, 40, 40), 1));
        p.setBrush(QColor(200, 200, 205));
        p.drawRect(QRectF(tx + 14, top + 12, 6, 12));
        // the QC 0 flag
        p.setPen(Qt::NoPen);
        p.setBrush(COIN_GREEN);
        const QPolygonF flag { { tx - 5, flagY_ }, { tx - 37, flagY_ + 10 }, { tx - 5, flagY_ + 20 } };
        p.drawPolygon(flag);
        auto tiny = font();
        tiny.setPointSizeF(std::max(tiny.pointSizeF() - 3.0, 6.0));
        tiny.setBold(true);
        p.setFont(tiny);
        p.setPen(QColor(20, 50, 20));
        p.drawText(QRectF(tx - 30, flagY_ + 3, 24, 14), Qt::AlignCenter, QStringLiteral("QC 0"));
    }

    // the logger hut
    const qreal hx = hutColumn_ * BAR_W;
    const qreal hutGround = bars_.at(hutColumn_).top;
    if (hx > viewLeft - 80 && hx < viewRight + 80 && std::isfinite(hutGround))
    {
        p.setPen(QPen(QColor(70, 45, 25), 1.2));
        p.setBrush(QColor(150, 105, 65));
        p.drawRect(QRectF(hx - 10, hutGround - 44, 56, 44));
        p.setBrush(QColor(120, 40, 30));
        p.drawPolygon(QPolygonF { { hx - 16, hutGround - 44 }, { hx + 18, hutGround - 68 },
                                  { hx + 52, hutGround - 44 } });
        p.setBrush(QColor(50, 35, 25));
        p.drawRect(QRectF(hx + 6, hutGround - 30, 12, 30));
        p.setPen(QPen(QColor(60, 60, 60), 1));
        p.drawLine(QPointF(hx + 40, hutGround - 56), QPointF(hx + 40, hutGround - 80));
    }
}

void FluxRunner::paintFoes(QPainter &p) const
{
    const qreal viewLeft = cameraX_ - 40;
    const qreal viewRight = cameraX_ + viewWidth() + 40;
    auto tiny = font();
    tiny.setPointSizeF(std::max(tiny.pointSizeF() - 3.0, 6.0));
    tiny.setBold(true);
    p.setFont(tiny);

    for (const auto& foe : foes_)
    {
        if (!foe.alive || !foe.active)
            continue;
        const QPointF f = foe.body.feet;
        if (f.x() < viewLeft || f.x() > viewRight)
            continue;

        switch (foe.kind)
        {
            case FoeKind::Reviewer:
            {
                if (foe.defeated)
                {
                    // flattened into a single page
                    p.setPen(QPen(QColor(120, 120, 120), 1));
                    p.setBrush(QColor(245, 245, 240));
                    p.drawRect(QRectF(f.x() - 12, f.y() - 5, 24, 5));
                    break;
                }
                const qreal stride = std::sin(clockTime_ * 12.0 + foe.spawn.feet.x());
                p.setPen(QPen(QColor(40, 40, 40), 2));
                p.drawLine(QPointF(f.x() - 4, f.y() - 5), QPointF(f.x() - 4 + 3 * stride, f.y()));
                p.drawLine(QPointF(f.x() + 4, f.y() - 5), QPointF(f.x() + 4 - 3 * stride, f.y()));
                const QRectF sheet(f.x() - 10, f.y() - 24, 20, 20);
                p.setPen(QPen(QColor(110, 110, 110), 1));
                p.setBrush(QColor(248, 248, 244));
                p.drawPolygon(QPolygonF { sheet.topLeft(), sheet.topRight() - QPointF(6, 0),
                                          sheet.topRight() + QPointF(0, 6), sheet.bottomRight(),
                                          sheet.bottomLeft() });
                p.setBrush(QColor(200, 200, 195));
                p.drawPolygon(QPolygonF { sheet.topRight() - QPointF(6, 0), sheet.topRight() + QPointF(-6, 6),
                                          sheet.topRight() + QPointF(0, 6) });
                // red ink, and an expression to match
                p.setPen(QPen(DANGER, 1.2));
                p.drawLine(QPointF(sheet.left() + 3, sheet.top() + 14), QPointF(sheet.right() - 4, sheet.top() + 12));
                p.drawLine(QPointF(sheet.left() + 3, sheet.top() + 17), QPointF(sheet.right() - 7, sheet.top() + 17));
                p.setPen(QPen(QColor(30, 30, 30), 1.4));
                const qreal look = foe.facing * 1.5;
                p.drawLine(QPointF(sheet.left() + 4, sheet.top() + 4), QPointF(sheet.left() + 9, sheet.top() + 6));
                p.drawLine(QPointF(sheet.right() - 4, sheet.top() + 4), QPointF(sheet.right() - 9, sheet.top() + 6));
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(30, 30, 30));
                p.drawEllipse(QPointF(sheet.left() + 7 + look, sheet.top() + 8.5), 1.4, 1.4);
                p.drawEllipse(QPointF(sheet.right() - 7 + look, sheet.top() + 8.5), 1.4, 1.4);
                break;
            }
            case FoeKind::Bubble:
            {
                if (foe.defeated)
                    break;
                const QPointF c(f.x(), f.y() - 9);
                const qreal wobble = 0.08 * std::sin(clockTime_ * 9.0 + foe.spawn.feet.x());
                p.setPen(QPen(QColor(220, 255, 220, 200), 1.2));
                p.setBrush(QColor(170, 220, 170, 110));
                p.drawEllipse(c, 9.5 * (1 + wobble), 9.5 * (1 - wobble));
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(255, 255, 255, 170));
                p.drawEllipse(c + QPointF(-3, -4), 2.5, 1.8);
                p.setPen(QColor(30, 80, 30));
                p.drawText(QRectF(c.x() - 10, c.y() - 5, 20, 12), Qt::AlignCenter, QStringLiteral("CH₄"));
                break;
            }
            case FoeKind::Puff:
            {
                if (foe.defeated)
                    break;
                const QPointF c(f.x(), f.y() - 7);
                p.setPen(QPen(QColor(255, 255, 255, 80), 1));
                for (int i = 0; i < 3; ++i)
                {
                    const qreal y = c.y() - 4 + i * 4;
                    p.drawLine(QPointF(c.x() + 16 + i * 3, y), QPointF(c.x() + 28 + i * 3, y));
                }
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(150, 130, 110, 210));
                p.drawEllipse(c + QPointF(-6, 1), 9, 6);
                p.drawEllipse(c + QPointF(5, 0), 10, 7);
                p.drawEllipse(c + QPointF(0, -4), 8, 6);
                p.setPen(QColor(40, 30, 20));
                p.drawText(QRectF(c.x() - 12, c.y() - 6, 24, 12), Qt::AlignCenter, QStringLiteral("CO₂"));
                break;
            }
            case FoeKind::Cow:
            {
                if (foe.defeated)
                    break;
                const int s = foe.facing;
                const qreal stride = 2.0 * std::sin(6.0 * clockTime_ + foe.spawn.feet.x());
                p.setPen(QPen(QColor(40, 40, 40), 2.2, Qt::SolidLine, Qt::RoundCap));
                for (qreal leg : { -10.0, -4.0, 5.0, 11.0 })
                    p.drawLine(QPointF(f.x() + leg, f.y() - 9), QPointF(f.x() + leg + (leg < 0 ? stride : -stride), f.y()));
                p.setPen(QPen(QColor(60, 60, 60), 1));
                p.setBrush(QColor(245, 245, 240));
                p.drawRoundedRect(QRectF(f.x() - 15, f.y() - 22, 30, 14), 6, 6);
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(35, 35, 35));
                p.drawEllipse(QPointF(f.x() - 6, f.y() - 17), 4.5, 3.5);
                p.drawEllipse(QPointF(f.x() + 5, f.y() - 13), 3.5, 2.5);
                // the head, on the side it walks towards
                const QPointF head(f.x() + s * 17, f.y() - 22);
                p.setPen(QPen(QColor(60, 60, 60), 1));
                p.setBrush(QColor(245, 245, 240));
                p.drawEllipse(head, 6.0, 5.0);
                p.setBrush(QColor(240, 170, 160));
                p.drawEllipse(head + QPointF(s * 4, 2.5), 3.5, 2.5);
                p.setPen(QPen(QColor(220, 210, 180), 1.6));
                p.drawLine(head + QPointF(-3, -4), head + QPointF(-5, -8));
                p.drawLine(head + QPointF(3, -4), head + QPointF(5, -8));
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(20, 20, 20));
                p.drawEllipse(head + QPointF(s * 1.5, -1), 1.1, 1.1);
                break;
            }
            case FoeKind::Tractor:
            {
                if (foe.defeated)
                    break;
                const int s = foe.facing;
                // the chassis, the bonnet in front, the cab behind
                p.setPen(QPen(QColor(30, 50, 25), 1));
                p.setBrush(QColor(60, 140, 50));
                p.drawRect(QRectF(f.x() - 18, f.y() - 20, 36, 10));
                p.drawRect(QRectF(s > 0 ? f.x() : f.x() - 18, f.y() - 27, 18, 8));
                const qreal cabX = s > 0 ? f.x() - 18 : f.x() + 4;
                p.drawRect(QRectF(cabX, f.y() - 36, 14, 17));
                p.setBrush(QColor(190, 220, 235));
                p.drawRect(QRectF(cabX + 3, f.y() - 33, 8, 7));
                // the exhaust, puffing
                const QPointF pipe(f.x() + s * 8, f.y() - 27);
                p.setPen(QPen(QColor(50, 50, 50), 2));
                p.drawLine(pipe, pipe + QPointF(0, -8));
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(110, 110, 110, 120));
                for (int k = 0; k < 2; ++k)
                {
                    const qreal age = std::fmod(2.0 * clockTime_ + 0.5 * k, 1.0);
                    p.drawEllipse(pipe + QPointF(-s * 10.0 * age, -10.0 - 14.0 * age), 2.0 + 3.0 * age, 2.0 + 3.0 * age);
                }
                // the wheels, turning
                const qreal turn = -s * 8.0 * clockTime_;
                for (const auto& wheel : { QPointF(f.x() - s * 9, f.y() - 10), QPointF(f.x() + s * 12, f.y() - 6) })
                {
                    const qreal r = wheel.y() < f.y() - 8 ? 10.0 : 6.0;
                    p.setPen(QPen(QColor(25, 25, 25), 1));
                    p.setBrush(QColor(45, 45, 45));
                    p.drawEllipse(wheel, r, r);
                    p.setBrush(QColor(230, 190, 40));
                    p.drawEllipse(wheel, 0.45 * r, 0.45 * r);
                    p.setPen(QPen(QColor(25, 25, 25), 1.2));
                    p.drawLine(wheel + QPointF(r * std::cos(turn), r * std::sin(turn)),
                               wheel - QPointF(r * std::cos(turn), r * std::sin(turn)));
                }
                break;
            }
            case FoeKind::Midge:
            {
                if (foe.defeated)
                    break;
                const QPointF c(f.x(), f.y() - 5);
                const int s = foe.facing;
                const qreal flap = std::sin(60.0 * clockTime_ + foe.spawn.feet.x());
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(220, 230, 240, 130));
                p.drawEllipse(c + QPointF(-2.5, -4.0 - 1.5 * flap), 4.5, 2.2);
                p.drawEllipse(c + QPointF(2.5, -4.0 + 1.5 * flap), 4.5, 2.2);
                p.setBrush(QColor(40, 35, 30));
                p.drawEllipse(c, 4.0, 2.4);
                p.drawEllipse(c + QPointF(s * 4.0, -0.5), 1.8, 1.8);
                p.setPen(QPen(QColor(40, 35, 30), 0.8));
                p.drawLine(c + QPointF(s * 5.5, 0.0), c + QPointF(s * 9.5, 1.5));
                for (int k = -1; k <= 1; ++k)
                    p.drawLine(c + QPointF(2.0 * k, 1.0), c + QPointF(3.5 * k, 5.0));
                break;
            }
            case FoeKind::Faller:
            {
                const bool rock = site_ == AlpWeissenstein;
                const QPointF landing = foe.spawn.feet;
                if (foe.timer > 0.0)
                {
                    // the warning: a shadow growing where it will land, and
                    // a trickle of debris
                    const qreal t = 1.0 - foe.timer / FALL_WARNING_S;
                    p.setPen(Qt::NoPen);
                    p.setBrush(QColor(0, 0, 0, static_cast<int>(40 + 80 * t)));
                    p.drawEllipse(landing + QPointF(0.0, -1.0), 4.0 + 8.0 * t, 1.5 + 1.5 * t);
                    p.setBrush(rock ? QColor(150, 145, 140) : QColor(120, 90, 50));
                    for (int k = 0; k < 4; ++k)
                    {
                        const qreal y = std::fmod(260.0 * clockTime_ + 61.0 * k, std::max(landing.y(), 1.0));
                        p.drawEllipse(QPointF(landing.x() + 5.0 * std::sin(2.1 * k), y), 1.3, 1.3);
                    }
                    break;
                }
                p.setOpacity(foe.defeated ? std::clamp(foe.squash / 0.3, 0.0, 1.0) : 1.0);
                const QPointF c(f.x(), f.y() - foe.body.height / 2);
                if (rock)
                {
                    const qreal turn = foe.defeated ? 0.0 : 6.0 * clockTime_;
                    QPolygonF stone;
                    for (int k = 0; k < 7; ++k)
                    {
                        const qreal a = turn + k * 2.0 * PI / 7.0;
                        const qreal r = 8.0 + 2.5 * hash01(k + foe.spawn.feet.x());
                        stone << c + QPointF(r * std::cos(a), 0.85 * r * std::sin(a));
                    }
                    p.setPen(QPen(QColor(70, 70, 72), 1));
                    p.setBrush(QColor(140, 138, 135));
                    p.drawPolygon(stone);
                }
                else
                {
                    p.setPen(QPen(QColor(80, 50, 25), 1));
                    p.setBrush(QColor(150, 100, 50));
                    p.drawEllipse(c, 4.5, 7.5);
                    p.setPen(QPen(QColor(90, 60, 30), 0.8));
                    for (int k = -1; k <= 1; ++k)
                        p.drawLine(c + QPointF(-4.0, 3.5 * k), c + QPointF(4.0, 3.5 * k + 1.5));
                }
                p.setOpacity(1.0);
                break;
            }
        }
    }
}

void FluxRunner::paintEddies(QPainter &p) const
{
    p.setBrush(Qt::NoBrush);
    for (const auto& eddy : eddies_)
    {
        const qreal alpha = std::min(1.0, eddy.age / 0.5) * std::clamp((7.0 - eddy.age) / 0.8, 0.0, 1.0);
        // Qt's angles run anticlockwise, the kick of a positive spin clockwise
        const int turn = static_cast<int>(-eddy.age * 220.0 * eddy.spin) % 360;
        for (int k = 0; k < 3; ++k)
        {
            const qreal r = eddy.radius * (1.0 - 0.33 * k);
            const int start = turn + k * 50;
            p.setPen(QPen(QColor(255, 255, 255, static_cast<int>(110 * alpha)), 1.8 - 0.4 * k));
            p.drawArc(QRectF(eddy.pos.x() - r, eddy.pos.y() - r, 2 * r, 2 * r), start * 16, 240 * 16);

            // an arrowhead on the leading end of each ring, so that which way
            // it turns, and so where it pushes, can be read at a glance
            const qreal lead = (eddy.spin > 0 ? start : start + 240) * PI / 180.0;
            const QPointF tip = eddy.pos + QPointF(r * std::cos(lead), -r * std::sin(lead));
            const QPointF ahead = eddy.spin * QPointF(std::sin(lead), std::cos(lead));
            const QPointF side(-ahead.y(), ahead.x());
            const qreal size = 4.5 - k;
            p.drawLine(tip, tip - size * ahead + 0.7 * size * side);
            p.drawLine(tip, tip - size * ahead - 0.7 * size * side);
        }
    }
}

int FluxRunner::playerFrame() const
{
    if (state_ == State::Dying)
        return Hurt;

    // the run cycle follows the distance covered, so its cadence follows the speed
    auto running = [this]()
    {
        const SpriteSheet& sheet = SpriteSheet::sheet(figure_);
        const int frames = sheet.valid() ? sheet.runFrames() : 3;
        const int step = static_cast<int>(runDistance_ / 20.0);
        if (frames <= 1)
            return step % 2 == 0 ? static_cast<int>(Run1) : static_cast<int>(Stand);
        return Run1 + step % frames;
    };

    if (state_ == State::Cleared)
        return clearStage_ == 0 ? Stand : clearStage_ == 1 ? running() : Cheer;
    if (!player_.grounded && state_ != State::Piping)
        return Jump;
    if (crouching_)
        return Crouch;
    if (std::abs(player_.vel.x()) < 10.0)
        return Stand;
    return running();
}

void FluxRunner::paintPlayer(QPainter &p) const
{
    if (state_ == State::Idle)
        return;
    // inside the hut, or inside a tube
    if ((state_ == State::Cleared && clearStage_ == 2)
        || (state_ == State::Piping && clearStage_ == 1))
        return;
    if (invulnerable_ > 0.0 && std::fmod(clockTime_ * 10.0, 2.0) < 1.0)
        return;

    p.save();
    if (state_ == State::Piping)
    {
        // only what is above the mouth of the tube shows
        const Tube& tube = tubes_.at(tubeIndex_);
        const int column = clearStage_ == 0 ? tube.column : tube.exitColumn;
        p.setClipRect(QRectF(cameraX_ - 100, -1000, viewWidth() + 200, bars_.at(column).top + 1000),
                      Qt::IntersectClip);
    }

    const int frame = playerFrame();
    paintFigure(p, player_.feet, frame, facingLeft_, 1.0);

    if (power_ != Power::Small)
        paintHeadgear(p, player_.feet, frame, facingLeft_);
    p.restore();
}

// The hat or the sonic helmet, on the runner's head in that frame: sat down
// on it just above the eyes, the crown as wide as the head is there, and a
// little lower than drawn, as hats on these big heads look right; fitted to
// the head found in this figure's picture (or else the old fixed spots).
void FluxRunner::paintHeadgear(QPainter &p, const QPointF &feet, int frame, bool left) const
{
    if (frame == Hurt)
        return;
    const auto head = SpriteSheet::sheet(figure_).head(frame);
    const HatSpot spot = HAT_SPOTS[frame];
    const qreal dx = head.found ? head.dx : spot.dx;
    const qreal crownWidth = head.found ? head.brimWidth : 20.0;
    const QPointF brim(feet.x() + (left ? -dx : dx),
                       feet.y() + (head.found ? head.top + head.brim : spot.top + 5));
    const qreal scale = crownWidth / HAT_CROWN_WIDTH;
    if (power_ == Power::Hat)
    {
        paintHat(p, hatStyle_, brim, left, scale, HAT_HEIGHT);
        return;
    }

    // the filter: a sonic for a helmet, its three arms on top
    p.save();
    p.translate(brim);
    p.scale(left ? -scale : scale, scale * HAT_HEIGHT);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(FILTER_ORANGE.darker(150), 1));
    p.setBrush(FILTER_ORANGE);
    p.drawChord(QRectF(-12, -11, 24, 22), 0, 180 * 16);
    p.drawRect(QRectF(-14, -1, 28, 3));
    p.setPen(QPen(QColor(70, 70, 70), 1.4));
    for (int i = -1; i <= 1; ++i)
        p.drawLine(QPointF(i * 3, -11), QPointF(i * 5, -18));
    p.restore();
}

// The rover turns up in about one level in three, on the longest flat stretch
// with nothing on it, and drives to and fro along it; the level's checks are
// made without it, and it changes nothing they rely on.
void FluxRunner::placeRover()
{
    hasRover_ = false;
    onRover_ = false;
    roverKeyOn_ = false;
    roverAnnounced_ = false;
    hasRoverKey_ = false;
    driving_ = false;
    roverAway_ = false;
    roverVel_ = 0.0;
    if (!RoverSprite::instance().valid() || !chance(ROVER_CHANCE))
        return;

    const qreal width = ROVER_HEIGHT * RoverSprite::instance().aspect();
    const int needed = static_cast<int>(std::ceil(width / BAR_W)) + 6;
    auto clear = [this](int c)
    {
        const Bar& bar = bars_.at(c);
        if (bar.gap || bar.spike || bar.tube || bar.moving >= 0 || bar.patch >= 0)
            return false;
        for (const Block& block : blocks_)
        {
            if (std::abs(block.column - c) <= 1)
                return false;
        }
        return true;
    };

    int bestStart = -1;
    int bestLength = 0;
    const int first = LEAD + 4;
    const int last = std::min(towerColumn_ - 8, columnCount() - 1);
    for (int c = first; c < last;)
    {
        if (!clear(c))
        {
            ++c;
            continue;
        }
        int end = c + 1;
        // flat enough for the wheels: no step bigger than a kerb
        while (end < last && clear(end) && std::abs(bars_.at(end).top - bars_.at(end - 1).top) <= 8.0)
            ++end;
        if (end - c > bestLength)
        {
            bestLength = end - c;
            bestStart = c;
        }
        c = end;
    }
    if (bestStart < 0 || bestLength < needed)
        return;

    const qreal margin = width / 2 + BAR_W;
    rover_.minX = bestStart * BAR_W + margin;
    rover_.maxX = (bestStart + bestLength) * BAR_W - margin;
    rover_.x = uniform(rover_.minX, rover_.maxX);
    rover_.dir = chance(0.5) ? 1 : -1;
    rover_.slope = 0.0;
    hasRover_ = true;
    //> Its key rides along on the deck: touch it, and the next time on the
    //> deck is a drive.
    roverKeyOn_ = true;
    // on its wheels from the start, the title card included
    updateRover(0.0);
}

//> Where the rover rests at x: on all three wheels where the ground allows,
//> or else on the two the third does not stick up past, tilting to suit (y
//> grows downwards, so a wheel is clear of the ground where the line is above
//> it). With one wheel over a pit it rolls on, level with how it was, so its
//> long wheelbase bridges the gap; with none on the ground it cannot be there.
bool FluxRunner::roverRest(qreal x, qreal &ground, qreal &slope) const
{
    const qreal width = ROVER_HEIGHT * RoverSprite::instance().aspect();
    std::array<QPointF, 3> wheel;
    std::array<bool, 3> on {};
    int count = 0;
    for (int i = 0; i < 3; ++i)
    {
        const qreal wx = x + ROVER_WHEELS[i] * width;
        const qreal g = groundTop(wx);
        wheel[i] = QPointF(wx, g);
        on[i] = std::isfinite(g);
        count += on[i] ? 1 : 0;
    }
    if (count == 0)
        return false;
    if (count == 1)
    {
        // over a pit: as it was, resting on the one wheel that has ground
        const int i = on[0] ? 0 : on[1] ? 1 : 2;
        slope = rover_.slope;
        ground = wheel[i].y() - slope * (wheel[i].x() - x);
        return true;
    }

    auto clearOf = [&](int a, int b, int other)
    {
        if (!on[other])
            return true;
        const qreal sl = (wheel[b].y() - wheel[a].y()) / (wheel[b].x() - wheel[a].x());
        return wheel[a].y() + sl * (wheel[other].x() - wheel[a].x()) <= wheel[other].y() + 0.5;
    };
    int a = -1, b = -1;
    for (const auto& pair : { std::pair<int, int>(0, 2), std::pair<int, int>(0, 1), std::pair<int, int>(1, 2) })
    {
        const int other = 3 - pair.first - pair.second;
        if (on[pair.first] && on[pair.second] && clearOf(pair.first, pair.second, other))
        {
            a = pair.first;
            b = pair.second;
            break;
        }
    }
    if (a < 0)
        return false;
    slope = std::clamp((wheel[b].y() - wheel[a].y()) / (wheel[b].x() - wheel[a].x()),
                       -ROVER_MAX_SLOPE, ROVER_MAX_SLOPE);
    ground = wheel[a].y() + slope * (x - wheel[a].x());
    // capped, it may not reach every wheel: then no wheel goes into the ground
    for (int i = 0; i < 3; ++i)
    {
        if (on[i])
            ground = std::min(ground, wheel[i].y() - slope * (wheel[i].x() - x));
    }
    return true;
}

// the rover by dx, unless the way is shut: no ground, a wall or a needle
// (higher than a wheel above where the leading wheel is), the level's ends,
// or, while it is driven, the edge of the view. Left to itself it may go
// out of sight, and nothing ever carries it along after the runner.
bool FluxRunner::moveRover(qreal dx)
{
    if (dx == 0.0)
        return true;
    const qreal width = ROVER_HEIGHT * RoverSprite::instance().aspect();
    qreal lo = LEAD * BAR_W + width / 2;
    if (driving_)
        lo = std::max(lo, cameraX_ + width / 2);
    const qreal hi = (towerColumn_ - 2) * BAR_W - width / 2;
    const qreal x = std::clamp(rover_.x + dx, lo, hi);
    if ((x - rover_.x) * dx <= 1e-9)
        return false;
    // the leading wheel: ground ahead of it higher than it can climb is a wall
    const qreal lead = (dx > 0.0 ? ROVER_WHEELS[2] : ROVER_WHEELS[0]) * width;
    const qreal wheelNow = rover_.ground + rover_.slope * lead;
    const qreal ahead = groundTop(x + lead);
    if (std::isfinite(ahead) && wheelNow - ahead > WHEEL_CLIMB)
        return false;
    qreal ground = 0.0, slope = 0.0;
    if (!roverRest(x, ground, slope))
        return false;
    rover_.x = x;
    rover_.ground = ground;
    rover_.slope = slope;
    return true;
}

void FluxRunner::updateRover(qreal dt)
{
    roverMoved_ = 0.0;
    if (!hasRover_)
        return;
    const qreal width = ROVER_HEIGHT * RoverSprite::instance().aspect();
    const qreal half = 0.4 * width;
    const qreal startX = rover_.x;

    if (driving_)
    {
        // the driver moves it, in drive()
    }
    else if (roverAway_)
    {
        // its own slow way, turning back where it cannot go on
        const qreal before = rover_.x;
        moveRover(rover_.dir * ROVER_AWAY_SPEED * dt);
        if (dt > 0.0 && std::abs(rover_.x - before) < 1e-6)
            rover_.dir = -rover_.dir;
    }
    else
    {
        // to and fro along its stretch
        rover_.x += rover_.dir * ROVER_SPEED * dt;
        if (rover_.x >= rover_.maxX)
        {
            rover_.x = rover_.maxX;
            rover_.dir = -1;
        }
        else if (rover_.x <= rover_.minX)
        {
            rover_.x = rover_.minX;
            rover_.dir = 1;
        }
        qreal ground = rover_.ground, slope = rover_.slope;
        if (roverRest(rover_.x, ground, slope))
        {
            rover_.ground = ground;
            rover_.slope = slope;
        }
    }

    roverMoved_ = rover_.x - startX;

    // its hum while it is in view, and the first time, its key pointed out
    const qreal view = viewWidth();
    const bool inView = rover_.x + half > cameraX_ && rover_.x - half < cameraX_ + view;
    GameAudio::instance().setLoop(QStringLiteral("rover_hum"), inView && state_ == State::Running);
    if (inView && roverKeyOn_ && !roverAnnounced_ && state_ == State::Running)
    {
        roverAnnounced_ = true;
        announce(tr("THE ETHZ ROVER! GRAB ITS KEY TO DRIVE IT"), AMBER);
    }
}

// where the key rides: over the middle of the deck, low enough that the
// runner standing there has it
QPointF FluxRunner::roverKeyAt() const
{
    return QPointF(rover_.x, rover_.ground - ROVER_DECK_SHARE * ROVER_HEIGHT - ROVER_KEY_LIFT);
}

// The key on the rover, as plain as can be: a big gold key in a pulsing
// glow, bobbing, with a sign above it.
void FluxRunner::paintRoverKey(QPainter &p) const
{
    const QPointF c = roverKeyAt() + QPointF(0.0, 2.5 * std::sin(clockTime_ * 3.0));
    const qreal pulse = 0.5 + 0.5 * std::sin(clockTime_ * 5.0);

    QRadialGradient glow(c, 30.0);
    glow.setColorAt(0.0, QColor(255, 235, 130, static_cast<int>(170 + 80 * pulse)));
    glow.setColorAt(0.6, QColor(255, 215, 80, static_cast<int>(90 + 60 * pulse)));
    glow.setColorAt(1.0, QColor(255, 215, 80, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(glow);
    p.drawEllipse(c, 30.0, 30.0);
    // a bright ring, swelling and fading, to catch the eye
    const qreal ring = 18.0 + 10.0 * std::fmod(clockTime_ * 0.8, 1.0);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(255, 245, 190, static_cast<int>(230 * (1.0 - (ring - 18.0) / 10.0))), 2.0));
    p.drawEllipse(c, ring, ring);

    // the key: its bow, the shaft, two teeth
    p.save();
    p.translate(c + QPointF(-3.0, 0.0));
    p.scale(2.3, 2.3);
    p.setPen(QPen(QColor(150, 110, 20), 1.0));
    p.setBrush(QColor(250, 205, 60));
    p.drawEllipse(QPointF(-5, 0), 4.5, 4.5);
    p.drawRect(QRectF(-1, -1.5, 10, 3));
    p.drawRect(QRectF(5, 1.5, 2, 3));
    p.drawRect(QRectF(8, 1.5, 2, 4));
    p.setBrush(QColor(60, 45, 20));
    p.drawEllipse(QPointF(-5, 0), 1.6, 1.6);
    p.restore();

    // a twinkle going round it
    const qreal turn = clockTime_ * 2.5;
    p.setBrush(QColor(255, 255, 230));
    for (int i = 0; i < 3; ++i)
    {
        const qreal a = turn + i * 2.0 * PI / 3.0;
        p.drawEllipse(c + QPointF(20.0 * std::cos(a), 14.0 * std::sin(a)), 1.6, 1.6);
    }

    // the sign
    auto small = p.font();
    small.setBold(true);
    small.setPointSizeF(std::max(small.pointSizeF() - 1.0, 7.0));
    p.setFont(small);
    const QString text = tr("KEY: DRIVE ME!");
    const qreal wide = p.fontMetrics().horizontalAdvance(text) + 10.0;
    const QRectF sign(c.x() - wide / 2.0, c.y() - 46.0, wide, 16.0);
    p.setPen(QPen(QColor(150, 110, 20), 1.0));
    p.setBrush(QColor(30, 30, 36, 220));
    p.drawRoundedRect(sign, 4.0, 4.0);
    p.setPen(QColor(255, 210, 80));
    p.drawText(sign, Qt::AlignCenter, text);
    p.setBrush(QColor(255, 210, 80));
    p.setPen(Qt::NoPen);
    const qreal tip = sign.bottom() + 9.0 + 2.0 * pulse;
    p.drawPolygon(QPolygonF { QPointF(c.x() - 4.0, tip - 6.0), QPointF(c.x() + 4.0, tip - 6.0), QPointF(c.x(), tip) });
}

// standing on the rover with the key: the runner takes the wheel
void FluxRunner::startDriving()
{
    driving_ = true;
    hasRoverKey_ = false;
    roverVel_ = 0.0;
    sound("rover_beep");
    addPop(QPointF(rover_.x, rover_.ground - ROVER_HEIGHT - 10.0),
           keyboardMovement_ ? tr("DRIVING THE ROVER! SPACE OR ESC TO GET OFF")
                             : tr("DRIVING THE ROVER! JUMP TO GET OFF"),
           AMBER);
}

// at the wheel: left and right drive it, and the driver goes where it goes
void FluxRunner::drive(qreal dt)
{
    Body& b = player_;
    const int dir = ((held_ & KeyRight) ? 1 : 0) - ((held_ & KeyLeft) ? 1 : 0);
    const qreal target = dir * DRIVE_SPEED;
    const qreal step = DRIVE_ACCEL * dt;
    roverVel_ = std::abs(target - roverVel_) <= step ? target
                                                     : roverVel_ + std::copysign(step, target - roverVel_);
    if (dir != 0)
    {
        facingLeft_ = dir < 0;
        rover_.dir = dir;
    }
    if (!moveRover(roverVel_ * dt))
        roverVel_ = 0.0;

    const qreal width = ROVER_HEIGHT * RoverSprite::instance().aspect();
    const qreal seat = rover_.x + (facingLeft_ ? -ROVER_SEAT : ROVER_SEAT) * width;
    b.feet = QPointF(seat, rover_.ground + rover_.slope * (seat - rover_.x)
                               - ROVER_DECK_SHARE * ROVER_HEIGHT);
    b.vel = QPointF(roverVel_, 0.0);
    b.grounded = true;
    crouching_ = false;
    b.height = PLAYER_HEIGHT;
    coyote_ = COYOTE_S;
    runDistance_ += std::abs(roverVel_) * dt;

    // a jump hops off
    if (jumpBuffer_ > 0.0)
    {
        jumpBuffer_ = 0.0;
        leaveRover();
    }
}

// off the rover, with a hop; it drives on by itself, slowly, the other way
void FluxRunner::leaveRover()
{
    if (!driving_)
        return;
    driving_ = false;
    onRover_ = false;
    roverAway_ = true;
    rover_.dir = facingLeft_ ? 1 : -1;
    roverVel_ = 0.0;
    player_.vel = QPointF(player_.vel.x(), -0.8 * JUMP_V);
    player_.grounded = false;
    sound("jump");
}

void FluxRunner::paintRover(QPainter &p) const
{
    if (!hasRover_)
        return;
    auto& sprite = RoverSprite::instance();
    const QPixmap& pixmap = sprite.pixmap(devicePixelRatioF());
    const qreal width = ROVER_HEIGHT * sprite.aspect();
    // standing on its wheel line, turned to its slope
    p.save();
    p.translate(rover_.x, rover_.ground);
    p.rotate(qRadiansToDegrees(std::atan(rover_.slope)));
    p.setRenderHint(QPainter::SmoothPixmapTransform, rover_.slope != 0.0);
    p.drawPixmap(QPointF(-width / 2, -ROVER_HEIGHT), pixmap);
    p.restore();
    if (roverKeyOn_)
        paintRoverKey(p);
}

QPixmap FluxRunner::figurePortrait(int figure, qreal dpr)
{
    auto& sheet = SpriteSheet::sheet(figure);
    return sheet.valid() ? sheet.frame(Stand, false, dpr) : QPixmap();
}

// the hat a logger holds: any style but the last one worn
FluxRunner::HatStyle FluxRunner::randomHat() const
{
    constexpr int styles = static_cast<int>(HatStyle::Souwester) + 1;
    int style = QRandomGenerator::global()->bounded(styles - 1);
    if (style >= static_cast<int>(hatStyle_))
        ++style;
    return static_cast<HatStyle>(style);
}

// A hat, drawn facing right around base: the middle of its brim line, at
// the forehead. Facing left it is mirrored; scale fits it to the head, and
// tall to the height wanted against that.
void FluxRunner::paintHat(QPainter &p, HatStyle style, const QPointF &base, bool left, qreal scale,
                          qreal tall)
{
    // drawn for a head 20 px wide; every crown is at least that at the brim
    p.save();
    p.translate(base);
    p.scale(left ? -scale : scale, scale * tall);
    p.setRenderHint(QPainter::Antialiasing);

    auto outline = [&p](const QColor& fill)
    {
        p.setPen(QPen(fill.darker(170), 1.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(fill);
    };

    switch (style)
    {
        case HatStyle::Cap:
        {
            const QColor red(205, 45, 45);
            outline(red);
            p.drawChord(QRectF(-11.5, -12, 23, 24), 0, 180 * 16);
            // the visor, out to the front
            QPainterPath visor;
            visor.moveTo(4, -1);
            visor.quadTo(14, -3, 19, 1);
            visor.lineTo(4, 2);
            visor.closeSubpath();
            p.drawPath(visor);
            p.setBrush(red.lighter(130));
            p.drawEllipse(QPointF(0, -12), 1.6, 1.2);
            p.setPen(QPen(Qt::white, 1.2));
            p.drawLine(QPointF(-6, -5), QPointF(4, -5));
            break;
        }
        case HatStyle::Cowboy:
        {
            const QColor brown(140, 90, 45);
            outline(brown);
            // a brim that turns up at both ends
            QPainterPath brim;
            brim.moveTo(-17, -4);
            brim.quadTo(-12, 2, 0, 2);
            brim.quadTo(12, 2, 17, -4);
            brim.quadTo(12, -1, 0, -1);
            brim.quadTo(-12, -1, -17, -4);
            p.drawPath(brim);
            // the crown, dented on top
            QPainterPath crown;
            crown.moveTo(-11, -1);
            crown.lineTo(-10.5, -13);
            crown.quadTo(-5, -16, 0, -13);
            crown.quadTo(5, -16, 10.5, -13);
            crown.lineTo(11, -1);
            crown.closeSubpath();
            p.drawPath(crown);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(70, 40, 20));
            p.drawRect(QRectF(-11, -4, 22, 2.2));
            break;
        }
        case HatStyle::Sombrero:
        {
            const QColor straw(230, 190, 90);
            outline(straw);
            // the wide brim, its edge rolled up
            QPainterPath brim;
            brim.moveTo(-23, -5);
            brim.quadTo(-18, 3, 0, 3);
            brim.quadTo(18, 3, 23, -5);
            brim.quadTo(18, 0, 0, 0);
            brim.quadTo(-18, 0, -23, -5);
            p.drawPath(brim);
            // the tall crown
            QPainterPath crown;
            crown.moveTo(-11, 0);
            crown.quadTo(-10, -17, 0, -18);
            crown.quadTo(10, -17, 11, 0);
            crown.closeSubpath();
            p.drawPath(crown);
            // a red band with green stitches
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(200, 40, 40));
            p.drawRect(QRectF(-10.5, -4.5, 21, 2.5));
            p.setBrush(QColor(40, 150, 60));
            for (int i = -3; i <= 3; ++i)
                p.drawRect(QRectF(i * 2.8 - 0.6, -4.2, 1.2, 1.9));
            break;
        }
        case HatStyle::Safari:
        {
            const QColor khaki(215, 195, 140);
            outline(khaki);
            // the short brim all round, and the high dome of a pith helmet
            p.drawEllipse(QRectF(-16, -3, 32, 6));
            p.drawChord(QRectF(-12, -16, 24, 30), 0, 180 * 16);
            p.setPen(Qt::NoPen);
            p.setBrush(khaki.darker(130));
            p.drawRect(QRectF(-12, -3.5, 24, 2.5));
            p.setBrush(khaki.lighter(115));
            p.drawEllipse(QPointF(0, -15.5), 2.0, 1.2);
            break;
        }
        case HatStyle::Beanie:
        {
            const QColor wool(60, 110, 200);
            outline(wool);
            // ear flaps, then the knitted dome with its turn-up and pompom
            p.drawRoundedRect(QRectF(-11, -2, 5, 11), 2, 2);
            p.drawRoundedRect(QRectF(6, -2, 5, 11), 2, 2);
            p.drawChord(QRectF(-11.5, -15, 23, 28), 0, 180 * 16);
            p.setBrush(Qt::white);
            p.drawRoundedRect(QRectF(-11.5, -3.5, 23, 4), 1.5, 1.5);
            p.setPen(QPen(wool.darker(140), 0.8));
            for (int i = -3; i <= 3; ++i)
                p.drawLine(QPointF(i * 2.8, -4), QPointF(i * 2.0, -12 + std::abs(i) * 0.9));
            outline(Qt::white);
            p.drawEllipse(QPointF(0, -16), 3.2, 3.2);
            break;
        }
        case HatStyle::Tyrolean:
        {
            const QColor felt(60, 110, 60);
            // the feather behind, first
            p.setPen(QPen(QColor(120, 90, 50), 1.0));
            p.setBrush(QColor(170, 140, 90));
            QPainterPath feather;
            feather.moveTo(-6, -6);
            feather.quadTo(-14, -16, -11, -22);
            feather.quadTo(-8, -15, -4, -8);
            feather.closeSubpath();
            p.drawPath(feather);
            outline(felt);
            // a narrow brim, up at the back, and a pinched crown
            QPainterPath brim;
            brim.moveTo(-15, -5);
            brim.quadTo(-10, 1, 0, 1);
            brim.lineTo(14, 1);
            brim.lineTo(14, -1);
            brim.lineTo(0, -1);
            brim.quadTo(-10, -2, -15, -5);
            p.drawPath(brim);
            QPainterPath crown;
            crown.moveTo(-11, -1);
            crown.quadTo(-11, -12, -3, -14);
            crown.lineTo(3, -12);
            crown.quadTo(11, -11, 11, -1);
            crown.closeSubpath();
            p.drawPath(crown);
            // the cord
            p.setPen(QPen(QColor(200, 60, 50), 1.6));
            p.drawLine(QPointF(-11, -3), QPointF(11, -3));
            break;
        }
        case HatStyle::Ranger:
        {
            const QColor olive(150, 135, 85);
            outline(olive);
            // a flat wide brim and the four-dented peak of a campaign hat
            p.drawRoundedRect(QRectF(-18, -1.5, 36, 3.5), 1.5, 1.5);
            QPainterPath crown;
            crown.moveTo(-11, -1);
            crown.lineTo(-9.5, -11);
            crown.lineTo(0, -17);
            crown.lineTo(9.5, -11);
            crown.lineTo(11, -1);
            crown.closeSubpath();
            p.drawPath(crown);
            p.setPen(QPen(olive.darker(150), 0.8));
            p.drawLine(QPointF(0, -17), QPointF(0, -6));
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(110, 70, 35));
            p.drawRect(QRectF(-11, -4, 22, 2.4));
            break;
        }
        case HatStyle::Souwester:
        {
            const QColor oilskin(245, 205, 40);
            outline(oilskin);
            // the brim drops long at the back to shed the rain
            QPainterPath brim;
            brim.moveTo(-19, 6);
            brim.quadTo(-14, -2, 0, -1);
            brim.quadTo(9, -1, 13, 1);
            brim.lineTo(12, 3);
            brim.quadTo(6, 1, 0, 2);
            brim.quadTo(-12, 2, -19, 6);
            p.drawPath(brim);
            p.drawChord(QRectF(-11.5, -14, 23, 28), 0, 180 * 16);
            p.setPen(QPen(oilskin.darker(150), 0.8));
            p.drawLine(QPointF(0, -13), QPointF(0, -1));
            break;
        }
    }
    p.restore();
}

void FluxRunner::paintFigure(QPainter &p, const QPointF &feet, int frame, bool left,
                             qreal opacity) const
{
    auto& sheet = SpriteSheet::sheet(figure_);
    if (sheet.valid())
    {
        const qreal dpr = devicePixelRatioF();
        const QPixmap& pixmap = sheet.frame(frame, left, dpr);
        const QPointF at(std::round(feet.x() - 32.0), std::round(feet.y() - 64.0));
        p.save();
        p.setOpacity(opacity);
        p.setRenderHint(QPainter::SmoothPixmapTransform, false);
        p.drawPixmap(at, pixmap);
        if (coffee_ > 0.0 && state_ != State::Card)
        {
            // coffee: the silhouette cycles through the colours, slower near the end
            QPixmap tint(pixmap.size());
            tint.setDevicePixelRatio(dpr);
            tint.fill(Qt::transparent);
            QPainter tp(&tint);
            tp.drawPixmap(0, 0, pixmap);
            tp.setCompositionMode(QPainter::CompositionMode_SourceIn);
            tp.fillRect(QRectF(0, 0, 64, 64),
                        QColor::fromHsvF(std::fmod(clockTime_ * 1.5, 1.0), 0.8, 1.0));
            tp.end();
            const bool fading = coffee_ < 2.0 && std::fmod(clockTime_ * 4.0, 2.0) < 1.0;
            p.setOpacity(fading ? 0.2 : 0.55);
            p.drawPixmap(at, tint);
        }
        p.restore();
        return;
    }

    // no strip: a figure drawn here, in the same colours and on the same feet
    const qreal x = feet.x();
    const qreal y = feet.y();
    const int s = left ? -1 : 1;
    const qreal h = frame == Crouch ? 44.0 : 60.0;
    const bool runFrame = frame == Run1 || frame == Run2 || frame == Run3;
    const qreal swing = runFrame ? 7.0 * std::sin(runDistance_ / 20.0 * PI) : 0.0;
    const qreal tuck = frame == Jump ? 8.0 : 0.0;

    p.save();
    p.setOpacity(opacity);
    const QColor skin(230, 170, 130);
    const QColor jeans(60, 100, 180);
    const QColor shirt(25, 35, 70);
    const QColor shoes(120, 70, 35);

    p.setPen(QPen(jeans, 5, Qt::SolidLine, Qt::RoundCap));
    const QPointF hip(x, y - 0.45 * h);
    const QPointF footA(x - 4 + swing, y - 3 - tuck);
    const QPointF footB(x + 4 - swing, y - 3 - tuck * 0.5);
    p.drawLine(hip, footA);
    p.drawLine(hip, footB);
    p.setPen(Qt::NoPen);
    p.setBrush(shoes);
    p.drawRect(QRectF(footA.x() - 3 + s, footA.y() - 1, 7, 4));
    p.drawRect(QRectF(footB.x() - 3 + s, footB.y() - 1, 7, 4));

    p.setBrush(shirt);
    p.drawRoundedRect(QRectF(x - 9, y - 0.82 * h, 18, 0.4 * h), 3, 3);
    p.setPen(QPen(skin, 3.5, Qt::SolidLine, Qt::RoundCap));
    const qreal shoulder = y - 0.76 * h;
    const qreal armUp = (frame == Cheer || frame == Hurt) ? -16.0 : 0.0;
    p.drawLine(QPointF(x - 8, shoulder), QPointF(x - 10 - swing * 0.6, shoulder + 14 + armUp));
    p.drawLine(QPointF(x + 8, shoulder), QPointF(x + 10 + swing * 0.6, shoulder + 14 + armUp));

    const QPointF head(x + s, y - 0.9 * h);
    p.setPen(Qt::NoPen);
    p.setBrush(skin);
    p.drawEllipse(head, 7, 7.5);
    p.setBrush(QColor(110, 75, 45));
    p.drawChord(QRectF(head.x() - 7, head.y() - 7.5, 14, 10), 20 * 16, 140 * 16);
    p.setPen(QPen(QColor(30, 30, 30), 1));
    p.drawLine(QPointF(head.x() + s * 1, head.y() - 1), QPointF(head.x() + s * 6, head.y() - 1));
    p.restore();
}

void FluxRunner::paintWeather(QPainter &p) const
{
    // rain, and the puddles on the bars beneath it
    for (const auto& shower : showers_)
    {
        const qreal x0 = shower.start * BAR_W - cameraX_;
        const qreal x1 = (shower.end + 1) * BAR_W - cameraX_;
        if (x1 < 0 || x0 > viewWidth())
            continue;
        const qreal from = std::max(x0, 0.0);
        const qreal to = std::min(x1, static_cast<qreal>(viewWidth()));
        const qreal span = std::max(to - from, 1.0);
        const int drops = static_cast<int>(span / 6.0);
        if (snowy_)
        {
            // snow: slow, drifting flakes
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(250, 250, 255, 200));
            for (int i = 0; i < drops; ++i)
            {
                const qreal seed = (i * 37 % 97) / 97.0;
                const qreal x = from + std::fmod(i * 13.7 + seed * 50.0
                                                 + 12.0 * std::sin(clockTime_ * 1.3 + i), span);
                const qreal y = std::fmod(seed * PLAY_HEIGHT + clockTime_ * 60.0 * (0.7 + 0.6 * seed),
                                          static_cast<qreal>(PLAY_HEIGHT));
                p.drawEllipse(QPointF(x, y), 1.6, 1.6);
            }
        }
        else
        {
            p.setPen(QPen(QColor(170, 200, 255, 130), 1));
            for (int i = 0; i < drops; ++i)
            {
                const qreal seed = (i * 37 % 97) / 97.0;
                const qreal x = from + std::fmod(i * 13.7 + seed * 50.0, span);
                const qreal y = std::fmod(seed * PLAY_HEIGHT + clockTime_ * 420.0 * (0.8 + 0.4 * seed),
                                          static_cast<qreal>(PLAY_HEIGHT));
                p.drawLine(QPointF(x, y), QPointF(x - 2, y + 9));
            }
        }
        p.setPen(Qt::NoPen);
        p.setBrush(snowy_ ? QColor(250, 250, 255, 170) : QColor(170, 200, 255, 110));
        for (int c = shower.start; c <= shower.end; ++c)
        {
            const qreal top = groundTop(c * BAR_W + BAR_W / 2);
            const qreal x = c * BAR_W - cameraX_;
            if (std::isfinite(top) && x > -BAR_W && x < viewWidth())
                p.drawEllipse(QRectF(x + 6, top - 1.5, BAR_W - 12, 3));
        }
    }

    // the stable night: mist over the bars, and the view closing in
    const qreal night = nightAt(cameraX_ + viewWidth() / 2.0);
    if (night > 0.05)
    {
        QLinearGradient mist(0, FLOOR - 200, 0, FLOOR);
        mist.setColorAt(0.0, QColor(200, 210, 230, 0));
        mist.setColorAt(1.0, QColor(200, 210, 230, static_cast<int>(70 * night)));
        p.fillRect(QRectF(0, FLOOR - 200, viewWidth(), 200), mist);

        const QPointF centre(player_.feet.x() - cameraX_, player_.feet.y() - 30.0);
        QRadialGradient vignette(centre, 360);
        vignette.setColorAt(0.0, QColor(0, 0, 0, 0));
        vignette.setColorAt(0.35, QColor(0, 0, 0, 0));
        vignette.setColorAt(1.0, QColor(0, 0, 0, static_cast<int>(150 * night)));
        p.fillRect(QRectF(0, 0, viewWidth(), PLAY_HEIGHT), vignette);
    }

    // how turbulent it is where the player stands
    QString ustar;
    const int zone = zoneAt(player_.feet.x());
    if (zone >= 0)
    {
        const qreal value = 0.25 + 0.65 * zones_.at(zone).strength
                                       * (0.5 + 0.5 * std::abs(gust(zone)) / spec_.gustMax);
        ustar = QStringLiteral("u* %1 m/s").arg(value, 0, 'f', 2);
    }
    else if (nightAt(player_.feet.x()) > 0.7)
    {
        ustar = QStringLiteral("u* < threshold");
    }
    if (!ustar.isEmpty() && state_ != State::Card)
    {
        auto bold = font();
        bold.setBold(true);
        p.setFont(bold);
        p.setPen(zone >= 0 ? AMBER : ICE);
        p.drawText(QRectF(0, 6, viewWidth() - 10, 18), Qt::AlignRight | Qt::AlignVCenter, ustar);
    }
}

void FluxRunner::paintHud(QPainter &p) const
{
    const QRectF hud(0, PLAY_HEIGHT, viewWidth(), HUD_HEIGHT);
    p.fillRect(hud, HUD_BG);
    p.setPen(QPen(QColor(90, 80, 70), 1));
    p.drawLine(hud.topLeft(), hud.topRight());

    auto hudFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    hudFont.setBold(true);
    hudFont.setPointSize(11);
    p.setFont(hudFont);
    const QRectF text = hud.adjusted(10, 0, -10, 0);

    p.setPen(lives_ <= 1 ? DANGER : AMBER);
    p.drawText(text, Qt::AlignVCenter | Qt::AlignLeft,
               QStringLiteral("♥ ×%1 · L%2").arg(lives_).arg(level_)
                   + (hasRoverKey_ ? tr(" · ROVER KEY") : driving_ ? tr(" · DRIVING") : QString()));

    const int total = static_cast<int>(coins_.size()) + blockCoins_;
    const int coverage = qRound(100.0 * coinCount_ / std::max(total, 1));
    p.setPen(AMBER);
    p.drawText(text, Qt::AlignCenter,
               tr("COVERAGE %1%  ✓%2  SCORE %3").arg(coverage).arg(coinCount_).arg(score_));

    const qreal x = player_.feet.x();
    const qreal hour = hourAt(x);
    const int hh = static_cast<int>(hour);
    const int mm = (hour - hh) > 0.25 ? 30 : 0;
    const int left = static_cast<int>(std::ceil(std::max(deadline_, 0.0)));
    p.setPen(deadline_ < 60.0 ? DANGER : AMBER);
    p.drawText(text, Qt::AlignVCenter | Qt::AlignRight,
               tr("DOY %1 %2:%3  DEADLINE %4:%5")
                   .arg(doyAt(x))
                   .arg(hh, 2, 10, QLatin1Char('0'))
                   .arg(mm, 2, 10, QLatin1Char('0'))
                   .arg(left / 60)
                   .arg(left % 60, 2, 10, QLatin1Char('0')));
}

void FluxRunner::paintOverlay(QPainter &p) const
{
    const QRectF play(0, 0, viewWidth(), PLAY_HEIGHT);

    // a banner across the top
    if (!banner_.isEmpty() && bannerAge_ < BANNER_S && state_ != State::Card)
    {
        const qreal alpha = std::min(bannerAge_ / 0.2, 1.0) * std::clamp((BANNER_S - bannerAge_) / 0.5, 0.0, 1.0);
        p.fillRect(QRectF(0, 28, viewWidth(), 26), QColor(0, 0, 0, static_cast<int>(130 * alpha)));
        auto big = font();
        big.setBold(true);
        big.setPointSizeF(big.pointSizeF() + 2.0);
        p.setFont(big);
        QColor colour = bannerColor_;
        colour.setAlphaF(alpha);
        p.setPen(colour);
        p.drawText(QRectF(0, 28, viewWidth(), 26), Qt::AlignCenter, banner_);
    }

    auto title = font();
    title.setBold(true);
    title.setPointSizeF(title.pointSizeF() + 10.0);
    auto line = font();
    line.setPointSizeF(line.pointSizeF() + 1.0);

    switch (state_)
    {
        case State::Card:
        {
            // the level, where and when it is, and what it is like
            p.fillRect(play, QColor(10, 10, 16, 235));
            p.setFont(title);
            p.setPen(mix(AMBER, DANGER, laterShare(level_)));
            p.drawText(QRectF(0, PLAY_HEIGHT * 0.08, viewWidth(), 40), Qt::AlignCenter,
                       tr("LEVEL %1").arg(level_));
            auto name = font();
            name.setBold(true);
            name.setPointSizeF(name.pointSizeF() + 4.0);
            p.setFont(name);
            p.setPen(QColor(240, 240, 240));
            p.drawText(QRectF(0, PLAY_HEIGHT * 0.08 + 42, viewWidth(), 28), Qt::AlignCenter, siteName_);
            p.setFont(line);
            p.setPen(QColor(200, 200, 200));
            const int lastDoy = doyAt((LEAD + dataSlots_ - 1) * BAR_W);
            const int hour = startSlot_ / 2;
            QString facts = QStringLiteral("%1 · DOY %2–%3 · %4 · from %5:%6 · %7")
                                .arg(siteCode_).arg(firstDoy_).arg(lastDoy).arg(season_)
                                .arg(hour, 2, 10, QLatin1Char('0'))
                                .arg(startSlot_ % 2 ? 30 : 0, 2, 10, QLatin1Char('0'))
                                .arg(weatherName_);
            p.drawText(QRectF(20, PLAY_HEIGHT * 0.08 + 74, viewWidth() - 40, 22), Qt::AlignCenter, facts);
            p.setPen(QColor(230, 230, 230));
            p.drawText(QRectF(30, PLAY_HEIGHT * 0.08 + 102, viewWidth() - 60, 44),
                       Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, cardLine_);
            if (!modifierNames_.isEmpty())
            {
                p.setPen(AMBER);
                p.drawText(QRectF(20, PLAY_HEIGHT * 0.08 + 150, viewWidth() - 40, 22), Qt::AlignCenter,
                           tr("This week: %1").arg(modifierNames_.join(QStringLiteral(", "))));
            }
            if (GameData::instance().active())
            {
                p.setPen(QColor(140, 200, 230));
                p.drawText(QRectF(20, PLAY_HEIGHT * 0.08 + 204, viewWidth() - 40, 22), Qt::AlignCenter,
                           tr("Your data: %1").arg(GameData::instance().label()));
            }
            if (!cardNote_.isEmpty())
            {
                p.setPen(cardHeld_ ? AMBER : QColor(140, 220, 120));
                p.drawText(QRectF(20, PLAY_HEIGHT * 0.08 + 178, viewWidth() - 40, 22), Qt::AlignCenter,
                           cardNote_);
            }
            paintFigure(p, QPointF(viewWidth() / 2.0 - 34.0, PLAY_HEIGHT * 0.86), Stand, false, 1.0);
            p.setFont(title);
            p.setPen(QColor(230, 230, 230));
            p.drawText(QRectF(viewWidth() / 2.0 - 4.0, PLAY_HEIGHT * 0.86 - 44, 120, 40),
                       Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("× %1").arg(lives_));
            break;
        }
        case State::Paused:
            p.fillRect(play, QColor(0, 0, 0, 160));
            p.setFont(title);
            p.setPen(AMBER);
            p.drawText(QRectF(0, PLAY_HEIGHT * 0.3, viewWidth(), 40), Qt::AlignCenter, tr("PAUSED"));
            p.setFont(line);
            p.setPen(QColor(230, 230, 230));
            p.drawText(QRectF(20, PLAY_HEIGHT * 0.3 + 46, viewWidth() - 40, 24), Qt::AlignCenter, pauseLine_);
            p.drawText(QRectF(20, PLAY_HEIGHT * 0.3 + 74, viewWidth() - 40, 24), Qt::AlignCenter,
                       pauseHint_);
            break;
        case State::Over:
        {
            p.fillRect(play, QColor(0, 0, 0, 120));
            p.setFont(title);
            QString text = tr("GAME OVER");
            QColor colour = DANGER;
            if (cleared_)
            {
                text = tr("DATA SUBMITTED");
                colour = COIN_GREEN;
            }
            else if (timedOut_)
            {
                text = tr("DEADLINE MISSED");
                colour = AMBER;
            }
            p.setPen(colour);
            p.drawText(play, Qt::AlignCenter, text);
            break;
        }
        default:
            break;
    }
}

////////////////////////////////////////////////////////////////////////////////
// FluxRunnerPanel

FluxRunnerPanel::FluxRunnerPanel(QWidget *parent) :
    QWidget(parent),
    stack_(new QStackedWidget),
    menu_(new QWidget),
    loading_(new FakeLoading(this)),
    intro_(makeText()),
    controls_(new HowToBox),
    startButton_(makeButton(tr("Start the run"))),
    bar_(makeBar()),
    status_(makeText()),
    game_(new FluxRunner),
    result_(new QWidget),
    rank_(makeText()),
    stats_(makeText()),
    tag_(makeText()),
    again_(makeButton(tr("Play again"))),
    next_(makeButton(tr("Next level"))),
    keyboardButton_(makeButton(tr("Keyboard"))),
    kinectButton_(makeButton(tr("Kinect"))),
    mode_(new QButtonGroup(this)),
    kinectStatus_(makeText()),
    holdBar_(makeBar()),
    kinect_(new KinectSensor(this)),
    kinectMode_(false),
    wasOnCard_(false),
    board_(QDir(ScoreBoard::dataDir(QStringLiteral("Flux Run"))).filePath(QStringLiteral("scores.json"))),
    player_(new QComboBox),
    runners_(new QButtonGroup(this)),
    siteBox_(new QComboBox),
    continue_(makeButton()),
    scores_(new ScoreBox),
    dataLine_(makeText()),
    figure_(0)
{
    connect(startButton_, &QPushButton::clicked, this, &FluxRunnerPanel::launch);
    connect(game_, &FluxRunner::levelCleared, this, &FluxRunnerPanel::showLevelSummary);
    connect(game_, &FluxRunner::runOver, this, &FluxRunnerPanel::showResult);
    connect(game_, &FluxRunner::abandoned, this, &FluxRunnerPanel::reset);
    connect(game_, &FluxRunner::levelStarted, this, &FluxRunnerPanel::saveCheckpoint);

    auto rankFont = rank_->font();
    rankFont.setPointSize(rankFont.pointSize() + 5);
    rankFont.setBold(true);
    rank_->setFont(rankFont);

    connect(again_, &QPushButton::clicked, this, &FluxRunnerPanel::play);
    connect(next_, &QPushButton::clicked, this, &FluxRunnerPanel::continueRun);
    auto back = makeButton(tr("Back to the menu"));
    connect(back, &QPushButton::clicked, this, &FluxRunnerPanel::reset);
    auto quit = makeButton(tr("Quit"));
    connect(quit, &QPushButton::clicked, this, &FluxRunnerPanel::quitRequested);

    //> Who is playing: a name typed in, or picked from those who played
    //> before (the most recent first), and which runner they run as.
    board_.load();
    player_->setEditable(true);
    player_->setInsertPolicy(QComboBox::NoInsert);
    player_->setMinimumContentsLength(ScoreBoard::MAX_NAME);
    player_->addItems(board_.playerNames());
    player_->lineEdit()->setMaxLength(ScoreBoard::MAX_NAME);
    player_->lineEdit()->setPlaceholderText(tr("Type your name"));
    connect(player_, &QComboBox::currentTextChanged, this, &FluxRunnerPanel::choosePlayer);
    auto playerLabel = makeText(tr("Player:"));
    playerLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    auto playerRow = centredRow({ playerLabel, player_ });

    const int portrait = 3 * fontMetrics().height();
    QList<QWidget*> runnerRowWidgets;
    auto runnerLabel = makeText(tr("Runner:"));
    runnerLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    runnerRowWidgets.append(runnerLabel);
    for (int figure = 0; figure < FluxRunner::FIGURE_COUNT; ++figure)
    {
        auto button = new QPushButton;
        button->setCheckable(true);
        button->setProperty("runnerButton", true);
        button->setIcon(QIcon(FluxRunner::figurePortrait(figure, 2.0)));
        button->setIconSize(QSize(portrait, portrait));
        button->setToolTip(tr("Run as runner %1").arg(figure + 1));
        runners_->addButton(button, figure);
        runnerButtons_.append(button);
        runnerRowWidgets.append(button);
    }
    runnerButtons_.first()->setChecked(true);
    connect(runners_, &QButtonGroup::idClicked, this, &FluxRunnerPanel::setFigure);
    auto runnerRow = new QHBoxLayout;
    runnerRow->addStretch(1);
    for (QWidget* w : runnerRowWidgets)
        runnerRow->addWidget(w);
    runnerRow->addStretch(1);

    //> Where the run goes: a different site each level, or one site all the way.
    siteBox_->addItem(tr("Swiss tour: a different site each level"), -1);
    for (int site = 0; site < FluxRunner::siteCount(); ++site)
        siteBox_->addItem(FluxRunner::siteLabel(site), site);
    auto siteLabel = makeText(tr("Site:"));
    siteLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    auto siteRow = centredRow({ siteLabel, siteBox_ });

    connect(continue_, &QPushButton::clicked, this, &FluxRunnerPanel::resume);
    auto settings = makeButton(tr("Settings"));
    connect(settings, &QPushButton::clicked, this, &FluxRunnerPanel::openSettings);
    dataLine_->setObjectName(QStringLiteral("howToFooter"));
    connect(&GameData::instance(), &GameData::changed, this, &FluxRunnerPanel::showDataLine);
    showDataLine();

    //> The controls are chosen here, before a run: the keyboard, or the
    //> Kinect when its runtime is installed. Nothing is saved; every start
    //> begins with the keyboard.
    for (auto button : { keyboardButton_, kinectButton_ })
    {
        button->setCheckable(true);
        mode_->addButton(button);
    }
    keyboardButton_->setChecked(true);
    if (!KinectSensor::runtimeAvailable())
    {
        kinectButton_->setEnabled(false);
        kinectButton_->setToolTip(tr("Install the Kinect for Windows Runtime 1.8 to play with "
                                     "the original Kinect"));
    }
    connect(kinectButton_, &QPushButton::toggled, this, &FluxRunnerPanel::setKinectMode);
    auto modeLabel = makeText(tr("Controls:"));
    modeLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    auto modeRow = centredRow({ modeLabel, keyboardButton_, kinectButton_ });

    holdBar_->setTextVisible(false);
    holdBar_->setMaximumHeight(fontMetrics().height() / 2);
    connect(kinect_, &KinectSensor::stateChanged, this, &FluxRunnerPanel::kinectStateChanged);
    connect(kinect_, &KinectSensor::skeleton, this, &FluxRunnerPanel::kinectFrame);

    auto resultLayout = new QVBoxLayout(result_);
    resultLayout->setContentsMargins(0, 0, 0, 0);
    resultLayout->setSpacing(12);
    resultLayout->addWidget(rank_);
    resultLayout->addWidget(stats_);
    resultLayout->addWidget(tag_);
    resultLayout->addLayout(centredRow({ next_, again_, back }));

    //> The menu is a column in the middle of the screen, as wide as about
    //> 70 lines of text are high, so it grows with the font; How to play and
    //> the Top 10 sit side by side in it.
    auto column = new QWidget;
    column->setMaximumWidth(70 * fontMetrics().height());
    column->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto columnLayout = new QVBoxLayout(column);
    columnLayout->setContentsMargins(0, 0, 0, 0);
    columnLayout->setSpacing(16);
    columnLayout->addWidget(makeTitle(QStringLiteral("Super Flux Run")));
    columnLayout->addWidget(intro_);
    columnLayout->addWidget(dataLine_);
    columnLayout->addLayout(playerRow);
    columnLayout->addLayout(runnerRow);
    columnLayout->addLayout(siteRow);
    columnLayout->addLayout(modeRow);
    auto boxes = new QHBoxLayout;
    boxes->setSpacing(fontMetrics().height());
    boxes->addWidget(controls_, 3);
    boxes->addWidget(scores_, 2, Qt::AlignTop);
    columnLayout->addLayout(boxes);
    columnLayout->addLayout(centredRow({ startButton_, continue_, settings, quit }));
    columnLayout->addWidget(kinectStatus_);
    columnLayout->addWidget(holdBar_);
    columnLayout->addWidget(bar_);
    columnLayout->addWidget(status_);
    columnLayout->addWidget(result_);

    // centre with stretches, not alignment, so the column gets a real width
    auto row = new QHBoxLayout;
    row->addStretch(1);
    row->addWidget(column, 10);
    row->addStretch(1);

    auto content = new QWidget;
    auto contentLayout = new QVBoxLayout(content);
    contentLayout->addStretch(1);
    contentLayout->addLayout(row);
    contentLayout->addStretch(2);

    // a small window scrolls rather than cutting text off
    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // the keyboard belongs to the buttons, not to scrolling
    scroll->setFocusPolicy(Qt::NoFocus);
    scroll->setWidget(content);

    auto menuLayout = new QVBoxLayout(menu_);
    menuLayout->setContentsMargins(0, 0, 0, 0);
    menuLayout->addWidget(scroll);

    stack_->addWidget(menu_);
    stack_->addWidget(game_);

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(stack_);

    setKinectMode(false);
    reset();
    // the last one to play, ready to go again
    if (player_->count() > 0)
        player_->setCurrentIndex(0);
    choosePlayer(player_->currentText());
}

bool FluxRunnerPanel::atIntro() const
{
    // isHidden, not isVisible: this is also asked before the window is shown
    return stack_->currentWidget() == menu_ && !startButton_->isHidden()
        && result_->isHidden() && bar_->isHidden();
}

void FluxRunnerPanel::useKinect()
{
    if (kinectButton_->isEnabled())
        kinectButton_->setChecked(true);
}

// the game fills the panel and has the keyboard
void FluxRunnerPanel::showGame()
{
    stack_->setCurrentWidget(game_);
    game_->setFocus(Qt::OtherFocusReason);
}

void FluxRunnerPanel::showMenu()
{
    stack_->setCurrentWidget(menu_);
}

void FluxRunnerPanel::reset()
{
    loading_->stop();
    game_->stop();
    GameAudio::instance().stopMusic();
    showMenu();
    result_->setVisible(false);
    bar_->setVisible(false);
    status_->clear();
    status_->setVisible(false);
    intro_->setText(pickFresh(introLines()));
    intro_->setVisible(true);
    controls_->setVisible(true);
    startButton_->setVisible(true);
    setModeEnabled(true);
    scores_->setEntries(board_.top(10));
    choosePlayer(player_->currentText());
    body_.resetHold();
    updateKinectStatus();
    // Space or Enter starts the run; once shown, as a hidden button takes no focus
    QTimer::singleShot(0, startButton_, [this]() { startButton_->setFocus(Qt::OtherFocusReason); });
}

void FluxRunnerPanel::launch()
{
    const QString name = playerName();
    if (name.isEmpty())
        return;
    // a new run: its entry comes with the first level's end
    ScoreBoard::Player& player = board_.touch(name);
    player.data[QStringLiteral("figure")] = figure_;
    player.data[QStringLiteral("site")] = siteBox_->currentData().toInt();
    board_.save();
    runId_.clear();
    startLoading(sample(loadingSteps(), 4), 450, [this]() { play(); });
}

// the loading bar, then on: the menu's choices are fixed meanwhile
void FluxRunnerPanel::startLoading(const QStringList &steps, int stepMs, std::function<void()> then)
{
    startButton_->setEnabled(false);
    continue_->setVisible(false);
    setModeEnabled(false);
    // the instructions are for the intro; the loading and the summaries take their place
    controls_->setVisible(false);
    // off the buttons, or a second Space would press Quit, next in line
    menu_->setFocus(Qt::OtherFocusReason);
    bar_->setVisible(true);
    status_->setVisible(true);
    loading_->run(bar_, status_, steps, stepMs, std::move(then));
}

void FluxRunnerPanel::play()
{
    // the Start button goes first, or Space would press it
    startButton_->setVisible(false);
    bar_->setVisible(false);
    status_->setVisible(false);
    result_->setVisible(false);
    continue_->setVisible(false);
    showGame();
    GameAudio::instance().startMusic();
    // a new run, with its own entry on the board
    runId_.clear();
    game_->setSiteChoice(siteBox_->currentData().toInt());
    game_->startRun(figure_);
}

void FluxRunnerPanel::continueRun()
{
    result_->setVisible(false);
    setModeEnabled(false);
    menu_->setFocus(Qt::OtherFocusReason);
    bar_->setVisible(true);
    status_->setVisible(true);
    loading_->run(bar_, status_, sample(nextLevelLines(), 2), 300, [this]()
    {
        bar_->setVisible(false);
        status_->setVisible(false);
        showGame();
        GameAudio::instance().startMusic();
        game_->nextLevel();
    });
}

void FluxRunnerPanel::showLevelSummary(const FluxRunner::Result &result)
{
    const int coverage = qRound(100.0 * result.coins / std::max(result.totalCoins, 1));
    rank_->setText(tr("Level %1 cleared: %2").arg(result.level).arg(result.site.toHtmlEscaped()));
    stats_->setText(QStringLiteral("%1<br>%2")
                        .arg(tr("%1 · coverage %2% (%3 of %4 good half-hours), %5 foes stomped, "
                                "%6 gaps bridged, time %7, lives lost %8.")
                                 .arg(result.siteCode.toHtmlEscaped()).arg(coverage)
                                 .arg(result.coins).arg(result.totalCoins).arg(result.defeated)
                                 .arg(result.gapsBridged).arg(minutes(result.seconds))
                                 .arg(result.livesLost),
                             tr("The run so far: score %1, %2 left, %3 cleared. Rank so far: %4.")
                                 .arg(result.score)
                                 .arg(counted(result.lives, "life", "lives"))
                                 .arg(counted(result.levelsCleared, "level", "levels"))
                                 .arg(runRank(result).title.toHtmlEscaped())));
    QString tag = fillRunTemplate(pickFresh(levelClearedLines()), result, true);
    if (result.flawless)
        tag += QLatin1Char(' ') + fillRunTemplate(pickFresh(flawlessTemplates()), result, true);
    tag_->setText(QStringLiteral("<i>%1</i>").arg(tag.toHtmlEscaped()));
    recordRun(result);
    stats_->setText(stats_->text() + QStringLiteral("<br>") + rankLine());

    next_->setVisible(true);
    again_->setVisible(false);
    showMenu();
    GameAudio::instance().stopMusic();
    result_->setVisible(true);
    setModeEnabled(true);
    body_.resetHold();
    updateKinectStatus();
    // away from the buttons, so a Space still held cannot press Next level
    result_->setFocus(Qt::OtherFocusReason);
}

void FluxRunnerPanel::showResult(const FluxRunner::Result &result)
{
    const Rank rank = runRank(result);
    const int coverage = qRound(100.0 * result.runCoins / std::max(result.runTotalCoins, 1));
    rank_->setText(tr("Rank: %1").arg(rank.title.toHtmlEscaped()));
    stats_->setText(QStringLiteral("%1<br>%2")
                        .arg(rank.sentence.toHtmlEscaped(),
                             tr("Score %1: reached level %2, cleared %3; coverage %4% (%5 of %6 "
                                "good half-hours), %7 foes stomped, %8 gaps bridged, time %9.")
                                 .arg(result.score).arg(result.level).arg(result.levelsCleared)
                                 .arg(coverage).arg(result.runCoins).arg(result.runTotalCoins)
                                 .arg(result.runDefeated).arg(result.runGaps)
                                 .arg(minutes(result.runSeconds))));
    tag_->setText(QStringLiteral("<i>%1</i>").arg(pickFresh(resultTags()).toHtmlEscaped()));
    recordRun(result);
    stats_->setText(stats_->text() + QStringLiteral("<br>") + rankLine());

    next_->setVisible(false);
    again_->setVisible(true);
    showMenu();
    GameAudio::instance().stopMusic();
    result_->setVisible(true);
    setModeEnabled(true);
    body_.resetHold();
    updateKinectStatus();
    // away from the buttons, so a Space still held cannot press Play again
    result_->setFocus(Qt::OtherFocusReason);
}

// the button the menu is showing, as a hands-up hold presses it
void FluxRunnerPanel::confirm()
{
    if (atIntro())
    {
        if (!playerName().isEmpty())
            launch();
    }
    else if (!result_->isHidden())
        next_->isHidden() ? play() : continueRun();
}

////////////////////////////////////////////////////////////////////////////////
// the Kinect

void FluxRunnerPanel::showHowTo(bool kinect)
{
    const QString goal = tr("Run right along a week of data to the flux tower at the end of each "
                            "level, before the deadline. Collect the ✓ good half-hours, jump on "
                            "foes to stomp them, and don't fall into the gaps. You have three lives.");
    const HowToBox::Row loggers { tr("Power-ups"),
                                  tr("Jump up into a logger from below to knock out "
                                     "what's inside: half-hours, and now and then a "
                                     "hat, a filter or a coffee.") };
    if (!kinect)
    {
        controls_->setContent(tr("How to play"), goal, {
            { tr("Run"), tr("← → or A D") },
            { tr("Jump"), tr("Space, ↑ or W. Hold it to jump higher.") },
            { tr("Crouch"), tr("↓ or S. On a sampling tube, it takes you down the tube.") },
            loggers,
            { tr("Throw the filter"), tr("X or Shift, once you have a filter.") },
            { tr("Drive the rover"), tr("Grab the gold key riding on the rover and land on its "
                                        "deck: \u2190 \u2192 drive it, over the gaps too. Space or Esc "
                                        "gets off.") },
            { tr("Pause"), tr("P or Esc. While paused, Q gives up the run.") }
        }, tr("M mutes the sound · F11 window or full screen · Ctrl+Q quits"));
        return;
    }
    controls_->setContent(tr("How to play with the Kinect"), goal, {
        { tr("Get ready"), tr("Stand 2–3 m in front of the sensor, with your whole body in "
                              "view, feet too, and some room around you.") },
        { tr("Start"), tr("Hold both hands above your head for a second.") },
        { tr("Before each level"), tr("Stand still while the title card calibrates. It says "
                                      "\"Ready\" when it's done.") },
        { tr("Run"), tr("Run on the spot, knees up.") },
        { tr("Run back left"), tr("Take a big step to your left, then run on the spot. Step "
                                  "back to run right again.") },
        { tr("Jump"), tr("Jump! A bigger jump goes higher.") },
        { tr("Crouch"), tr("Squat down. On a sampling tube, it takes you down the tube.") },
        loggers,
        { tr("Throw the filter"), tr("Throw overarm towards the screen, once you have a filter.") },
        { tr("Drive the rover"), tr("Jump onto the rover and grab the gold key on its deck; then "
                                    "run on the spot to drive it, over the gaps too. Jump to get off.") },
        { tr("Pause, carry on"), tr("Hold both hands above your head for a second.") }
    }, tr("Esc pauses, and Q then gives up the run · M mutes the sound · F11 window or full screen · Ctrl+Q quits"));
}

void FluxRunnerPanel::setKinectMode(bool on)
{
    kinectMode_ = on;
    showHowTo(on);
    game_->setKeyboardMovement(!on);
    game_->setPauseHint(on ? tr("Both hands up, P, Esc or a click to carry on · Q to give up "
                                "the run")
                           : tr("P, Esc or a click to carry on · Q to give up the run"));
    game_->setCardHold(false);
    body_.lost();
    body_.resetHold();
    if (on)
        kinect_->start();
    else
        kinect_->stop();
    updateKinectStatus();
}

void FluxRunnerPanel::setModeEnabled(bool enabled)
{
    keyboardButton_->setEnabled(enabled);
    player_->setEnabled(enabled);
    for (QPushButton* button : std::as_const(runnerButtons_))
        button->setEnabled(enabled);
    siteBox_->setEnabled(enabled);
    kinectButton_->setEnabled(enabled && KinectSensor::runtimeAvailable());
}

void FluxRunnerPanel::kinectStateChanged(KinectSensor::State state)
{
    if (state != KinectSensor::State::Tracking)
    {
        body_.lost();
        for (auto control : { FluxRunner::Control::Left, FluxRunner::Control::Right,
                              FluxRunner::Control::Jump, FluxRunner::Control::Down })
            game_->setControl(control, false);
        // nobody to play: the run waits for them
        if (stack_->currentWidget() == game_)
            game_->pause(tr("The Kinect has lost sight of you. Step back in, then raise both "
                            "hands."));
    }
    updateKinectStatus();
}

void FluxRunnerPanel::kinectFrame(const KinectSkeleton &skeleton)
{
    body_.update(skeleton);
    const bool inGame = stack_->currentWidget() == game_;

    //> Each title card takes a new standing baseline, and waits for it.
    if (inGame && game_->onCard())
    {
        if (!wasOnCard_)
        {
            body_.recalibrate();
            wasOnCard_ = true;
        }
        const QString note = body_.calibrated()      ? tr("Ready: run on the spot to go!")
                             : !body_.legsInView()   ? tr("Step back until your feet are in view")
                                                     : tr("Stand still for a moment…");
        game_->setCardHold(!body_.calibrated(), note);
    }
    else
    {
        wasOnCard_ = false;
    }

    // held controls only while the level runs; a pause lets them all go
    const auto held = body_.controls();
    const bool live = inGame && game_->isRunning();
    game_->setControl(FluxRunner::Control::Left, live && held.left);
    game_->setControl(FluxRunner::Control::Right, live && held.right);
    game_->setControl(FluxRunner::Control::Jump, live && held.jump);
    game_->setControl(FluxRunner::Control::Down, live && held.down);

    for (const auto event : body_.takeEvents())
    {
        switch (event)
        {
            case KinectBody::Event::Fire:
                if (live)
                    game_->setControl(FluxRunner::Control::Fire, true);
                break;
            case KinectBody::Event::Hold:
                if (inGame && (game_->isRunning() || game_->isPaused()))
                    game_->setControl(FluxRunner::Control::Pause, true);
                else if (!inGame)
                    confirm();
                break;
        }
    }
    updateKinectStatus();
}

void FluxRunnerPanel::updateKinectStatus()
{
    QString text;
    bool holding = false;
    if (kinectMode_)
    {
        switch (kinect_->state())
        {
            case KinectSensor::State::Off:
                break;
            case KinectSensor::State::Unavailable:
                text = tr("Kinect: the Kinect for Windows Runtime 1.8 is not installed");
                break;
            case KinectSensor::State::NoSensor:
                text = tr("Kinect: looking for the sensor…");
                break;
            case KinectSensor::State::NoPlayer:
                text = tr("Kinect: stand in front of the sensor, with your feet in view");
                break;
            case KinectSensor::State::Tracking:
                if (!body_.legsInView())
                {
                    text = tr("Kinect: step back until your feet are in view");
                }
                else if (atIntro() && playerName().isEmpty())
                {
                    text = tr("Kinect: type your name first, then raise both hands");
                }
                else if (atIntro())
                {
                    text = tr("Kinect: raise both hands to start the run");
                    holding = true;
                }
                else if (!result_->isHidden())
                {
                    text = next_->isHidden() ? tr("Kinect: raise both hands to play again")
                                             : tr("Kinect: raise both hands for the next level");
                    holding = true;
                }
                else
                {
                    text = tr("Kinect: you're in view");
                }
                break;
        }
    }

    if (kinectStatus_->text() != text)
        kinectStatus_->setText(text);
    kinectStatus_->setVisible(!text.isEmpty());
    holdBar_->setVisible(holding && !text.isEmpty());
    if (holding)
        holdBar_->setValue(qRound(100 * body_.holdProgress()));
}

////////////////////////////////////////////////////////////////////////////////
// the players and the scoreboard

QString FluxRunnerPanel::playerName() const
{
    return ScoreBoard::normalise(player_->currentText());
}

// a name typed or picked: that player's runner, and their run to carry on
void FluxRunnerPanel::choosePlayer(const QString &name)
{
    const ScoreBoard::Player* known = board_.player(name);
    if (known && known->data.contains(QStringLiteral("figure")))
        setFigure(known->data.value(QStringLiteral("figure")).toInt());
    if (known && known->data.contains(QStringLiteral("site")))
        setSite(known->data.value(QStringLiteral("site")).toInt());

    const QJsonObject run = known ? known->data.value(QStringLiteral("resume")).toObject()
                                  : QJsonObject();
    const bool canResume = !run.isEmpty() && atIntro();
    if (canResume)
        continue_->setText(tr("Continue from level %1 (score %2)")
                               .arg(run.value(QStringLiteral("level")).toInt())
                               .arg(run.value(QStringLiteral("score")).toInt()));
    continue_->setVisible(canResume);
    startButton_->setEnabled(!ScoreBoard::normalise(name).isEmpty());
    continue_->setEnabled(startButton_->isEnabled());
    updateKinectStatus();
}

void FluxRunnerPanel::setFigure(int figure)
{
    figure_ = std::clamp(figure, 0, FluxRunner::FIGURE_COUNT - 1);
    if (QAbstractButton* button = runners_->button(figure_))
        button->setChecked(true);
}

void FluxRunnerPanel::setSite(int site)
{
    const int index = siteBox_->findData(site);
    siteBox_->setCurrentIndex(std::max(index, 0));
}

// carry on a run from where the player last got to: that level, three lives
void FluxRunnerPanel::resume()
{
    const QString name = playerName();
    const ScoreBoard::Player* known = board_.player(name);
    if (name.isEmpty() || !known)
        return;
    const QJsonObject run = known->data.value(QStringLiteral("resume")).toObject();
    if (run.isEmpty())
        return;

    FluxRunner::RunCheckpoint cp;
    cp.level = run.value(QStringLiteral("level")).toInt(1);
    cp.score = run.value(QStringLiteral("score")).toInt();
    cp.levelsCleared = run.value(QStringLiteral("levelsCleared")).toInt();
    cp.runCoins = run.value(QStringLiteral("runCoins")).toInt();
    cp.runTotalCoins = run.value(QStringLiteral("runTotalCoins")).toInt();
    cp.runDefeated = run.value(QStringLiteral("runDefeated")).toInt();
    cp.runGaps = run.value(QStringLiteral("runGaps")).toInt();
    cp.runLivesLost = run.value(QStringLiteral("runLivesLost")).toInt();
    cp.runSeconds = run.value(QStringLiteral("runSeconds")).toDouble();
    cp.qualitySum = run.value(QStringLiteral("qualitySum")).toDouble();
    cp.qualityWeight = run.value(QStringLiteral("qualityWeight")).toDouble();
    cp.firstSite = run.value(QStringLiteral("firstSite")).toString();
    cp.figure = run.value(QStringLiteral("figure")).toInt(figure_);
    cp.site = run.value(QStringLiteral("site")).toInt(-1);
    runId_ = run.value(QStringLiteral("runId")).toString();
    setFigure(cp.figure);
    setSite(cp.site);
    board_.touch(name);
    board_.save();

    startLoading(sample(nextLevelLines(), 2), 300, [this, cp]()
    {
        startButton_->setVisible(false);
        bar_->setVisible(false);
        status_->setVisible(false);
        showGame();
        GameAudio::instance().startMusic();
        game_->resumeRun(cp);
    });
}

// each level's start, kept with the player, so the run can be carried on
void FluxRunnerPanel::saveCheckpoint()
{
    const QString name = playerName();
    if (name.isEmpty())
        return;
    const FluxRunner::RunCheckpoint cp = game_->checkpoint();
    board_.touch(name).data[QStringLiteral("resume")] = QJsonObject {
        { QStringLiteral("level"), cp.level },
        { QStringLiteral("score"), cp.score },
        { QStringLiteral("levelsCleared"), cp.levelsCleared },
        { QStringLiteral("runCoins"), cp.runCoins },
        { QStringLiteral("runTotalCoins"), cp.runTotalCoins },
        { QStringLiteral("runDefeated"), cp.runDefeated },
        { QStringLiteral("runGaps"), cp.runGaps },
        { QStringLiteral("runLivesLost"), cp.runLivesLost },
        { QStringLiteral("runSeconds"), cp.runSeconds },
        { QStringLiteral("qualitySum"), cp.qualitySum },
        { QStringLiteral("qualityWeight"), cp.qualityWeight },
        { QStringLiteral("firstSite"), cp.firstSite },
        { QStringLiteral("figure"), cp.figure },
        { QStringLiteral("site"), cp.site },
        { QStringLiteral("runId"), runId_ }
    };
    board_.save();
}

// the run's score on the board: a new entry, or its own raised
void FluxRunnerPanel::recordRun(const FluxRunner::Result &result)
{
    const QString name = playerName();
    if (name.isEmpty())
        return;
    QString detail = tr("level %1").arg(result.level);
    const QString site = FluxRunner::siteName(game_->siteChoice());
    if (!site.isEmpty())
        detail += QStringLiteral(" \u00b7 ") + site;
    if (runId_.isEmpty() || !board_.update(runId_, result.score, detail))
        runId_ = board_.add(name, result.score, detail);
    // the checkpoint learns which entry it belongs to
    ScoreBoard::Player& player = board_.touch(name);
    QJsonObject run = player.data.value(QStringLiteral("resume")).toObject();
    if (!run.isEmpty())
    {
        run[QStringLiteral("runId")] = runId_;
        player.data[QStringLiteral("resume")] = run;
    }
    board_.save();
    scores_->setEntries(board_.top(10), board_.best(runId_).id);
}

// where the player stands: with this run, or still with a better one
QString FluxRunnerPanel::rankLine() const
{
    const int rank = board_.rank(runId_);
    if (rank <= 0)
        return QString();
    const ScoreBoard::Entry best = board_.best(runId_);
    return best.id == runId_ ? tr("<b>On the board: #%1.</b>").arg(rank)
                             : tr("<b>Your best, %1, stays #%2 on the board.</b>").arg(best.score).arg(rank);
}

void FluxRunnerPanel::openSettings()
{
    SettingsDialog dialog(QStringLiteral("Flux Run"), this);
    dialog.exec();
}

// which data the levels are made of
void FluxRunnerPanel::showDataLine()
{
    const GameData& data = GameData::instance();
    dataLine_->setText(data.active() ? tr("Playing on your data: %1").arg(data.label().toHtmlEscaped())
                                     : tr("Playing on the built-in data \u00b7 your own raw data can "
                                          "be loaded in Settings"));
}
