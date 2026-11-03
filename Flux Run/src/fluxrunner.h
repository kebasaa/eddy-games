/***************************************************************************
  fluxrunner.h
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

#ifndef FLUXRUNNER_H
#define FLUXRUNNER_H

#include <QColor>
#include <QElapsedTimer>
#include <QList>
#include <QPointF>
#include <QWidget>

#include <functional>

#include "kinectbody.h"
#include "kinectsensor.h"
#include "scoreboard.h"

class FakeLoading;
class HowToBox;
class QButtonGroup;
class QComboBox;
class ScoreBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QStackedWidget;
class QTimer;

/// "Super Flux Run": a side-scroller across a week of raw eddy covariance
/// data. The 10 Hz CO2 trace is the ground - high under the stable night,
/// drawn down by the day's uptake, ragged with turbulence - missing data
/// drop to -9999 and leave a pit, and spikes stand up as needles; the
/// boundary layer above it gusts, swirls and rains on the same diurnal
/// clock. The flux tower at the end of each level is the goal, and every
/// level is a new site, season and week, harder than the last.
class FluxRunner : public QWidget
{
    Q_OBJECT
    // the level tests build levels the way startLevel does
    friend class TestLevels;
public:
    struct Result
    {
        // this level
        int coins;
        int totalCoins;
        int defeated;
        int totalFoes;
        int gapsBridged;
        qreal seconds;
        int livesLost;
        int firstDoy;
        int level;
        QString site;
        QString siteCode;
        QString season;
        bool cleared;
        bool flawless;      // the level cleared without a life lost, or every half-hour taken
        // the run so far
        int score;
        int rating;         // 0..100 for the whole run, independent of the levels drawn
        int levelsCleared;
        int lives;
        int runCoins;
        int runTotalCoins;
        int runDefeated;
        int runGaps;
        int runLivesLost;
        qreal runSeconds;
        QString firstSite;
        bool timedOut;      // the last life went to the deadline
    };

    /// what the player can do, from the keyboard or the Kinect
    enum class Control { Left, Right, Jump, Down, Fire, Pause };

    /// a run as it stood at the start of a level: enough to carry on from
    /// there later, with three fresh lives
    struct RunCheckpoint
    {
        int level = 1;
        int score = 0;
        int levelsCleared = 0;
        int runCoins = 0;
        int runTotalCoins = 0;
        int runDefeated = 0;
        int runGaps = 0;
        int runLivesLost = 0;
        qreal runSeconds = 0.0;
        qreal qualitySum = 0.0;
        qreal qualityWeight = 0.0;
        QString firstSite;
        int figure = 0;
        int site = -1;      // the site chosen, or -1 for the tour
    };

    explicit FluxRunner(QWidget* parent = nullptr);

    /// how many runners there are to choose from
    static const int FIGURE_COUNT = 5;
    /// a runner's picture, standing, for choosing between them
    static QPixmap figurePortrait(int figure, qreal dpr);

    /// how many sites there are to choose from, and each one's name, and
    /// its name with its code and land cover
    static int siteCount();
    static QString siteName(int site);
    static QString siteLabel(int site);
    /// where the runs are played: one site, or -1 for a different one each level
    void setSiteChoice(int site);
    int siteChoice() const { return siteChoice_; }

    /// a new run: three lives, no score, one of the figures, level 1
    void startRun(int figure);
    /// the next, harder level of the same run
    void nextLevel();
    /// a run carried on from a checkpoint: that level, three lives
    void resumeRun(const RunCheckpoint& checkpoint);
    /// the start of the level being played
    RunCheckpoint checkpoint() const { return checkpoint_; }
    void stop();
    bool isPaused() const;
    bool isRunning() const;
    /// the title card before a level or a new life is up
    bool onCard() const;

    /// a control held or let go by something other than the keyboard;
    /// repeating the same state does nothing, and Fire and Pause act on
    /// down only
    void setControl(Control control, bool down);
    /// off while the Kinect plays: the movement and filter keys do nothing,
    /// P and Esc still pause
    void setKeyboardMovement(bool enabled);
    /// keeps the title card up, with a note on it, until let go
    void setCardHold(bool hold, const QString& note = QString());
    /// pauses a running level, with why in place of the usual pause line
    void pause(const QString& why);
    /// the line under the pause screen that says how to carry on
    void setPauseHint(const QString& hint);

    QSize sizeHint() const override;

signals:
    void levelCleared(const FluxRunner::Result& result);
    void runOver(const FluxRunner::Result& result);
    /// the player gave up a paused run
    void abandoned();
    /// a level has been set up; checkpoint() is its start
    void levelStarted();

protected:
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    bool focusNextPrevChild(bool next) override;
    void paintEvent(QPaintEvent* event) override;

private:
    enum class State { Idle, Card, Running, Paused, Dying, Piping, Cleared, Over };
    enum KeyBit : unsigned { KeyLeft = 1, KeyRight = 2, KeyJump = 4, KeyDown = 8 };
    enum class Power { Small, Hat, Filter };
    enum class Item { Coin, Hat, Filter, Coffee };
    // the hats a logger can hold; each site has its own, and caps are everywhere
    enum class HatStyle { Cap, Cowboy, Sombrero, Safari, Beanie, Tyrolean, Ranger, Souwester };
    // the shared foes first, then each site's own
    enum class FoeKind { Reviewer, Bubble, Puff, Cow, Tractor, Midge, Faller };

    // everything that makes one level harder than another, from its number;
    // each knob is clamped to a cap the jump can always manage
    struct LevelSpec
    {
        int level;
        int minSlots;
        int maxSlots;
        qreal pitsPer100;
        qreal wallsPer100;
        int earlyPitMin;
        int earlyPitMax;
        int latePitMin;
        int latePitMax;
        int maxPit;
        int maxZonePit;
        qreal maxLandingRise;
        qreal earlyRiseMin;
        qreal earlyRiseMax;
        qreal lateRiseMin;
        qreal lateRiseMax;
        qreal doubleWallChance;
        int pad;
        int movingMin;
        int movingMax;
        qreal movingAmplitude;
        qreal movingPeriod;
        int tubesMin;
        int tubesMax;
        int showersMin;
        int showersMax;
        qreal zoneShare;
        qreal zoneStrengthMin;
        qreal zoneStrengthMax;
        qreal gustMax;
        qreal eddyKick;
        qreal eddyIntervalMin;
        qreal eddyIntervalMax;
        int maxEddies;
        int reviewerGapMin;
        int reviewerGapMax;
        qreal reviewerSpeed;
        qreal puffsPer100;
        qreal puffSpeed;
        qreal bubbleChance;
        qreal bubblePauseMin;
        qreal bubblePauseMax;
        qreal dangersPer100;    // the site's own danger
        int hats;
        int filters;
        int coffees;
        int maxBlocks;
        qreal coinRowChance;
        qreal deadlinePerSlot;
        qreal pointsFactor;
    };

    // a half-hour of the level: what it holds, and its mean level
    struct Bar
    {
        qreal top;      // world y of the half-hour's mean, FLOOR - height
        qreal flux;     // the flux behind it, umol m-2 s-1
        bool gap;       // missing data: no ground at all
        bool spike;
        bool tube;      // one of the two half-hours of a sampling tube
        int moving;     // index into moving_, or -1
        int patch;      // index into patches_, or -1
    };

    // one point of the raw trace: the ground the game is played on
    struct Sample
    {
        qreal top;      // what is stood on, a needle included
        qreal base;     // the trace without its needle
        int moving;
        bool gap;
        bool spike;
        bool tube;
    };

    struct Body
    {
        QPointF feet;   // bottom centre
        QPointF vel;
        qreal halfW;
        qreal height;
        bool grounded;
    };

    struct Foe
    {
        FoeKind kind;
        Body body;
        Body spawn;
        qreal timer;    // bubbles: until the next leap
        qreal squash;   // seconds of the flattened sheet left
        int facing;
        bool alive;
        bool active;
        bool defeated;
    };

    struct Block
    {
        int column;
        qreal bottom;
        Item item;
        int coinsLeft;
        qreal bump;
        bool used;
    };

    struct Coin
    {
        QPointF pos;
        bool taken;
    };

    struct Pickup
    {
        Item kind;
        Body body;
        qreal rise;     // px risen out of the block so far
        int facing;
        HatStyle hat;   // for a hat, which one
    };

    struct Shot
    {
        Body body;
        qreal age;
    };

    struct Pop
    {
        QPointF pos;    // world coordinates
        qreal age;
        QString text;
        QColor color;
    };

    struct Zone
    {
        int start;
        int end;
        qreal strength; // 0..1
        qreal phase;
        qreal noise;    // smoothed random walk, -1..1
        int direction;  // the mean wind, +1 with the run
        int thermal;    // first column of the updraft, or -1
        bool announced;
    };

    struct Eddy
    {
        QPointF pos;
        qreal radius;
        int spin;       // +1 clockwise on screen: top forward, bottom back
        qreal age;
        qreal cooldown;
        int zone;
    };

    struct Tube
    {
        int column;
        int exitColumn;
        qreal lag;      // seconds
    };

    struct MovingRun
    {
        int start;
        int end;
        qreal amplitude;
        qreal period;
        qreal phase;
    };

    struct Shower
    {
        int start;
        int end;
        bool announced;
    };

    // ice on the tundra, a grass fire in the savanna
    struct Patch
    {
        int start;
        int end;
        bool announced;
    };

    // the ETHZ rover: a platform that drives to and fro along a flat stretch
    struct Rover
    {
        qreal x;        // the middle of its wheelbase
        qreal ground;   // the line its wheels rest on, at x
        qreal slope;    // of that line: it tilts to follow the ground
        int dir;
        qreal minX;
        qreal maxX;
    };

    struct Move
    {
        bool hitWall;
        bool landed;
        int bumpedBlock;
    };

    // the level
    static LevelSpec specFor(int level);
    static qreal laterShare(int level);
    void startLevel(int level);
    void drawSetting();
    bool generateLevel(bool hazards);
    bool verifyLevel() const;
    void buildSamples();
    void placeThings();
    void placeRover();
    void updateRover(qreal dt);
    // where the rover would rest at x: false where it cannot stand there
    bool roverRest(qreal x, qreal& ground, qreal& slope) const;
    // moves the rover by dx if it can go there; false if something stops it
    bool moveRover(qreal dx);
    void startDriving();
    QPointF roverKeyAt() const;
    void paintRoverKey(QPainter& p) const;
    void drive(qreal dt);
    void leaveRover();
    void paintRover(QPainter& p) const;
    int columnCount() const { return static_cast<int>(bars_.size()); }
    int columnOf(qreal x) const;        // the half-hour under x
    int sampleOf(qreal x) const;        // the trace sample under x
    qreal surfaceAt(int sample) const;
    qreal groundTop(qreal x) const;
    qreal standTop(qreal x, qreal halfW) const;
    qreal supportTop(qreal left, qreal right, qreal feet) const;
    bool nearGap(int column, int reach) const;
    qreal hourOfSlot(int t) const;      // t counts half-hours from the first of the data
    qreal sunElevation(qreal hour) const;
    qreal hourAt(qreal x) const;
    qreal nightAt(qreal x) const;
    int doyAt(qreal x) const;
    int zoneAt(qreal x) const;
    bool inThermal(qreal x) const;
    bool raining(qreal x) const;
    bool icyGround() const;
    int patchAt(qreal x) const;         // the patch under x, or -1
    qreal gust(int zone) const;
    qreal rhythmDensity(int t) const;
    qreal rhythmLateness(int t) const;
    int points(int base) const;

    // the widget shows a logical view VIEW_HEIGHT high, scaled to fit
    qreal scale() const;
    qreal viewWidth() const;

    // the run
    void tick();
    void step(qreal dt);
    Move moveBody(Body& body, qreal dt, qreal stepUp);
    void updatePlayer(qreal dt);
    void updateAtmosphere(qreal dt);
    void updateFoes(qreal dt);
    void updatePickups(qreal dt);
    void updateShots(qreal dt);
    void collectCoins();
    void touchFoes(qreal previousFeet);
    void bumpBlock(int index);
    void defeat(Foe& foe, int value, const QString& text);
    void gainCoin(const QPointF& where);
    void fire();
    void hurt(const QString& why = QString());
    void die(bool pit);
    void respawn();
    void enterTube(int index);
    void reachTower();
    void finishLevel(bool cleared);
    void togglePause();
    void press(Control control);
    void release(Control control);
    void addPop(const QPointF& world, const QString& text, const QColor& color);
    void announce(const QString& text, const QColor& color);
    void noticeDanger(int danger);
    qreal levelQuality() const;
    Result result() const;

    // drawing
    void paintSky(QPainter& p) const;
    void paintParallax(QPainter& p) const;
    void paintFarScenery(QPainter& p, qreal night) const;
    void paintEthBuilding(QPainter& p, qreal x, qreal ground, const QColor& hills, qreal night) const;
    void paintNearScenery(QPainter& p, qreal night) const;
    void paintForest(QPainter& p, qreal night) const;
    QRectF globiRect() const;
    void paintGlobi(QPainter& p, qreal night) const;
    void paintAxes(QPainter& p) const;
    void paintAtmosphereBack(QPainter& p) const;
    void paintGround(QPainter& p) const;
    void paintThings(QPainter& p) const;
    void paintFoes(QPainter& p) const;
    void paintEddies(QPainter& p) const;
    void paintPlayer(QPainter& p) const;
    void paintFigure(QPainter& p, const QPointF& feet, int frame, bool left,
                     qreal opacity) const;
    void paintWeather(QPainter& p) const;
    void paintHud(QPainter& p) const;
    void paintOverlay(QPainter& p) const;
    int playerFrame() const;
    void paintHeadgear(QPainter& p, const QPointF& feet, int frame, bool left) const;
    HatStyle randomHat() const;
    static void paintHat(QPainter& p, HatStyle style, const QPointF& base, bool left,
                         qreal scale = 1.0, qreal tall = 1.0);

    State state_;
    QTimer* timer_;
    QElapsedTimer clock_;
    qreal accumulator_;
    qreal stateTime_;
    qreal clockTime_;   // seconds of play, for animations

    unsigned held_;
    qreal jumpBuffer_;
    qreal coyote_;
    qreal invulnerable_;
    qreal coffee_;
    qreal fireCooldown_;
    qreal runDistance_;
    bool facingLeft_;
    bool crouching_;
    Power power_;
    HatStyle hatStyle_;     // the hat being worn, while power_ is Hat
    Body player_;
    qreal cameraX_;
    int stompChain_;
    int figure_;        // which of the two figures this run is played with

    QList<Bar> bars_;
    QList<Sample> samples_;
    QList<Foe> foes_;
    QList<Block> blocks_;
    QList<Coin> coins_;
    QList<Pickup> pickups_;
    QList<Shot> shots_;
    QList<Pop> pops_;
    QList<Zone> zones_;
    QList<Eddy> eddies_;
    QList<Tube> tubes_;
    QList<MovingRun> moving_;
    QList<Shower> showers_;
    QList<Patch> patches_;
    bool hasRover_;
    Rover rover_;
    bool onRover_;          // the runner is riding it
    bool roverKeyOn_;       // the key rides on the rover, there to be taken
    bool roverAnnounced_;   // the rover and its key have been pointed out
    bool hasRoverKey_;      // the key taken: the next ride is a drive
    bool driving_;          // the runner is driving it
    bool roverAway_;        // driven and left: it makes its own slow way
    qreal roverMoved_ = 0.0;    // how far it went this step, to carry a rider
    qreal roverVel_;
    QList<QPointF> stars_;      // the night sky, in screen fractions
    QList<int> gapEnds_;        // first column after each pit, in order
    QList<int> clusters_;       // where a clustered rhythm puts its hazards
    int blockCoins_;            // the half-hours waiting inside blocks

    // the level's setting: a site, a date, a time of day, the weather
    LevelSpec spec_;
    int level_;
    int siteChoice_ = -1;   // the player's site, or -1 for the tour
    int site_;
    bool subCanopy_ = false;    // at the site's sub-canopy station
    qreal ethX_ = -1.0;         // the ETH building, on the far horizon, or -1
    qreal globiX_ = -1.0;       // Globi, in the forest, or -1
    qreal groundLine_ = 230.0;  // the trace's usual height
    QString siteName_;
    QString siteCode_;
    QString season_;
    int seasonIndex_;
    QString weatherName_;
    QStringList modifierNames_;
    unsigned modifiers_;
    qreal seasonFactor_;    // the growing season's share of full uptake
    qreal sunrise_;
    qreal sunset_;
    int startSlot_;         // the time of day of the first half-hour, in half-hours
    int dataSlots_;
    int weather_;           // 0 clear, 1 mixed, 2 overcast
    int frontDay_;          // a grey day with a shower tied to it, or -1
    int rhythm_;
    qreal rhythmPhase_;
    qreal rhythmPeriod_;
    int cloudCount_;
    bool snowy_;
    qreal cardDuration_;

    int checkpointColumn_;
    int towerColumn_;
    int hutColumn_;
    int respawnColumn_;
    bool checkpointTaken_;
    int nextGap_;
    int firstDoy_;
    int tubeIndex_;
    int clearStage_;
    qreal flagY_;
    qreal nextEddy_;
    bool diedInPit_;
    bool diedOfDeadline_;
    bool nightAnnounced_;
    bool dangerAnnounced_;
    QColor sky_;
    QString banner_;
    QColor bannerColor_;
    qreal bannerAge_;
    QString cardLine_;
    QString pauseLine_;
    QString pauseHint_;
    QString cardNote_;
    bool cardHeld_;
    bool keyboardMovement_;

    // this level
    int lives_;
    int livesLost_;
    int coinCount_;
    int defeated_;
    int gapsBridged_;
    qreal deadline_;
    qreal levelDeadline_;
    qreal runTime_;
    bool cleared_;
    bool timedOut_;

    // the run
    int score_;
    int levelsCleared_;
    int runCoins_;
    int runTotalCoins_;
    int runDefeated_;
    int runGaps_;
    int runLivesLost_;
    qreal runSeconds_;
    qreal qualitySum_;
    qreal qualityWeight_;
    QString firstSite_;
    RunCheckpoint checkpoint_;
};

/// The panel around the game, in two pages: a menu with the intro and its
/// Start button, a short loading sequence, a summary between levels and the
/// rank at the end of the run; and the game itself, filling the panel.
class FluxRunnerPanel : public QWidget
{
    Q_OBJECT
public:
    explicit FluxRunnerPanel(QWidget* parent = nullptr);

    /// back to the intro; stops anything that is running
    void reset();
    /// on the intro, with nothing loading or running
    bool atIntro() const;
    /// play with the Kinect rather than the keyboard, if its runtime is there
    void useKinect();

signals:
    void quitRequested();

private:
    void launch();
    void play();
    void continueRun();
    void showLevelSummary(const FluxRunner::Result& result);
    void showResult(const FluxRunner::Result& result);
    void showGame();
    void showMenu();
    void confirm();
    void startLoading(const QStringList& steps, int stepMs, std::function<void()> then);

    // the players, their runners and the scoreboard
    QString playerName() const;
    void choosePlayer(const QString& name);
    void setFigure(int figure);
    void setSite(int site);
    void resume();
    void saveCheckpoint();
    void recordRun(const FluxRunner::Result& result);
    QString rankLine() const;
    void openSettings();
    void showDataLine();

    /// the "How to play" box, for the keyboard or the Kinect
    void showHowTo(bool kinect);
    void setKinectMode(bool on);
    void setModeEnabled(bool enabled);
    void kinectStateChanged(KinectSensor::State state);
    void kinectFrame(const KinectSkeleton& skeleton);
    void updateKinectStatus();

    QStackedWidget* stack_;
    QWidget* menu_;
    FakeLoading* loading_;
    QLabel* intro_;
    HowToBox* controls_;
    QPushButton* startButton_;
    QProgressBar* bar_;
    QLabel* status_;
    FluxRunner* game_;
    QWidget* result_;
    QLabel* rank_;
    QLabel* stats_;
    QLabel* tag_;
    QPushButton* again_;
    QPushButton* next_;

    QPushButton* keyboardButton_;
    QPushButton* kinectButton_;
    QButtonGroup* mode_;
    QLabel* kinectStatus_;
    QProgressBar* holdBar_;
    KinectSensor* kinect_;
    KinectBody body_;
    bool kinectMode_;
    bool wasOnCard_;

    ScoreBoard board_;
    QComboBox* player_;
    QButtonGroup* runners_;
    QList<QPushButton*> runnerButtons_;
    QComboBox* siteBox_;
    QPushButton* continue_;
    ScoreBox* scores_;
    QLabel* dataLine_;
    QString runId_;     // this run's entry on the board, once it has one
    int figure_;
};

#endif // FLUXRUNNER_H
