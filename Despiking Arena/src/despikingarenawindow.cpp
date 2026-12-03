/***************************************************************************
  despikingarenawindow.cpp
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

#include "despikingarenawindow.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QProgressBar>
#include <QButtonGroup>
#include <QComboBox>
#include <QDir>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QShortcut>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <limits>

#include "despikearena.h"
#include "eastereggwidgets.h"
#include "gameaudio.h"
#include "gamedata.h"
#include "settingsdialog.h"
#include "scorebox.h"
#include "howtobox.h"

using namespace EggUi;

// The rank tables, loading lines and tag lines are EddyFlow's Doom panel
// (eastereggpage.cpp), unchanged.

namespace {

////////////////////////////////////////////////////////////////////////////////
// Doom

// loading lines; each run shows five of them
const QStringList& doomSteps()
{
    static const QStringList list {
        QStringLiteral("Loading DOOM.WAD…"),
        QStringLiteral("Despiking demons…"),
        QStringLiteral("Applying WPL correction to the plasma rifle…"),
        QStringLiteral("Rotating coordinates into hell (double rotation)…"),
        QStringLiteral("Computing the footprint of the Cyberdemon…"),
        QStringLiteral("Calibrating the chainsaw against span gas…"),
        QStringLiteral("Detrending the Imp population…"),
        QStringLiteral("Estimating the time lag between shotgun and splatter…"),
        QStringLiteral("Planar-fitting the floor of Hell…"),
        QStringLiteral("Heating the IRGA to 666 °C…"),
        QStringLiteral("Applying a high-frequency correction to the BFG…"),
        QStringLiteral("Converting demons to µmol m⁻² s⁻¹…"),
        QStringLiteral("Checking the Barons of Hell for stationarity…"),
        QStringLiteral("Loading the blue keycard (sonic calibration file)…"),
        QStringLiteral("Filling gaps in the demon population with MDS…"),
        QStringLiteral("Removing the u* threshold from Hell…"),
        QStringLiteral("Synchronising the sonic with the rocket launcher…"),
        QStringLiteral("Spectrally correcting the screams…"),
        QStringLiteral("Unpacking the .ghg files of the damned…"),
        QStringLiteral("Averaging each demon over thirty minutes…"),
        QStringLiteral("Cleaning demon blood off the IRGA window…"),
        QStringLiteral("Aligning the sonic with the north gate of Hell…"),
        QStringLiteral("Computing the ogive of the Spider Mastermind…"),
        QStringLiteral("Flagging the Cacodemons as quality 2…"),
        QStringLiteral("Correcting the Cyberdemon for high-frequency losses…"),
        QStringLiteral("Tilt-correcting the Icon of Sin…"),
        QStringLiteral("Measuring the sensible heat flux of the lava…"),
        QStringLiteral("Filling the ammo storage term…"),
        QStringLiteral("Waking the Lost Souls from stable nighttime conditions…"),
        QStringLiteral("Checking the energy balance of Hell (it never closes)…")
    };
    return list;
}

// tag lines under the result
const QStringList& doomSentences()
{
    static const QStringList list {
        QStringLiteral("The only demons you're allowed to fight today are spikes in your w′ time series."),
        QStringLiteral("Your flux footprint is not supposed to extend into Hell."),
        QStringLiteral("The Cyberdemon failed the stationarity test anyway."),
        QStringLiteral("BFG stands for Big Flux Gap. Go fill yours."),
        QStringLiteral("No rip and tear: only despike and detrend."),
        QStringLiteral("Your u* filter says it's too calm for demon slaying."),
        QStringLiteral("The only thing to shoot at today is the energy balance closure."),
        QStringLiteral("Hell is warm, but the WPL correction still applies."),
        QStringLiteral("Keycard required: blue for Basic Settings, red for Advanced."),
        QStringLiteral("Nightmare difficulty is reserved for gap-filling winter nighttime data."),
        QStringLiteral("The Spider Mastermind has eight legs and still better spatial coverage than your tower."),
        QStringLiteral("Rip and tear your data? No: rotate and correct."),
        QStringLiteral("Your nighttime fluxes are scarier than any Cacodemon."),
        QStringLiteral("Even the Barons of Hell apply a density correction."),
        QStringLiteral("Hell has a closed energy balance. It's the only place that does."),
        QStringLiteral("IDKFA gives you every key. It still won't unlock your logger."),
        QStringLiteral("The Imps prefer Reynolds decomposition to fireballs."),
        QStringLiteral("Real demons don't sit in your footprint. Cows do."),
        QStringLiteral("The BFG 9000 fires one enormous flux. Please don't publish it."),
        QStringLiteral("Nobody has ever despiked the Icon of Sin. Nobody."),
        QStringLiteral("Your time lag is longer than a Doom level loading on a 386."),
        QStringLiteral("The Cyberdemon's footprint covers the whole map. Yours covers a car park."),
        QStringLiteral("Lost Souls are just half-hours without a quality flag."),
        QStringLiteral("Demons spawn at random. So do the gaps in your data."),
        QStringLiteral("The shotgun is just a median filter with attitude."),
        QStringLiteral("The gate of Hell is guarded by a quality flag."),
        QStringLiteral("Only the Doom Slayer and PhD students work without sleep."),
        QStringLiteral("Your cospectra look like a Doom level map. That's not a compliment."),
        QStringLiteral("Every demon you shot was a spike. Every spike you missed is in your paper."),
        QStringLiteral("Nightmare difficulty: processing a whole year of data the week before the deadline.")
    };
    return list;
}

// A rank tier holds titles and sentence templates. The templates take
// placeholders: {n} despiked count, {n_spikes} / {e_spikes} / {v_points} /
// {n_gaps} / {g_gaps} counted nouns, and {tool}, {place}, {who}, which are
// filled in at random.
struct RankTier
{
    int maxScore;
    QStringList titles;
    QStringList templates;
};

const RankTier& diedTier()
{
    static const RankTier tier
    { 0,
      {
        QStringLiteral("Reviewer 2's Favourite Example"),
        QStringLiteral("Cautionary Tale"),
        QStringLiteral("Quality Flag 2 Incarnate"),
        QStringLiteral("Spike Casualty"),
        QStringLiteral("Overrun by Outliers"),
        QStringLiteral("Former Flux Slayer"),
        QStringLiteral("Demon Chow"),
        QStringLiteral("Case Study in the Methods Section"),
        QStringLiteral("Victim of Non-Stationarity"),
        QStringLiteral("Lost in the Noise"),
        QStringLiteral("Buried in the Residual"),
        QStringLiteral("Gap in the Record"),
        QStringLiteral("Fallen at the 03:30 Half-Hour"),
        QStringLiteral("Statistically Insignificant"),
        QStringLiteral("Rejected Without Review"),
        QStringLiteral("Missing Value"),
        QStringLiteral("Sensor Offline"),
        QStringLiteral("Error Bar Personified"),
        QStringLiteral("Flagged and Filtered"),
        QStringLiteral("Awaiting Reprocessing"),
        QStringLiteral("Deleted by Quality Control"),
        QStringLiteral("Victim of the Spider Mastermind"),
        QStringLiteral("Out of Warranty"),
        QStringLiteral("Ghost in the Logger"),
        QStringLiteral("Below the Detection Limit"),
        QStringLiteral("Unrecoverable Half-Hour"),
        QStringLiteral("Corrupted .ghg File"),
        QStringLiteral("Casualty of the Cow Herd"),
        QStringLiteral("Footnote in the Annual Report"),
        QStringLiteral("Dropped from the Author List")
      },
      {
        QStringLiteral("The spikes overran your w′ series after only {n_spikes} despiked. {who} has been informed."),
        QStringLiteral("{e_spikes} escaped into {place}. Not even {tool} can save this dataset now."),
        QStringLiteral("You fell after {n_spikes}. The data will be published anyway, with a long footnote."),
        QStringLiteral("Your health hit zero with {e_spikes} still loose in {place}."),
        QStringLiteral("{who} found your remains next to the sonic, clutching {tool}."),
        QStringLiteral("The demons won. {place} belongs to them now."),
        QStringLiteral("You despiked {n}, but the {e_spikes} that escaped were a bit much. {who} sends condolences."),
        QStringLiteral("Game over. {tool} was right there, and you never used it."),
        QStringLiteral("Your w′ is now mostly demon. {who} wants to know why the fluxes doubled."),
        QStringLiteral("You held out for {n_spikes}. Then {place} went dark."),
        QStringLiteral("The spikes ate your health, then your deadline. {who} is not surprised."),
        QStringLiteral("{e_spikes} escaped and set up camp in {place}."),
        QStringLiteral("Down you go, with {n_spikes} to your name. Next time, bring {tool}."),
        QStringLiteral("The tower is now haunted by {e_spikes}. {who} refuses to climb it."),
        QStringLiteral("You fought bravely. {place} did not."),
        QStringLiteral("The data manager marks your run as unrecoverable. {who} agrees."),
        QStringLiteral("{n_spikes} despiked, one PhD lost. {who} will write the obituary in the methods section."),
        QStringLiteral("Your last words were \"it's probably just noise\". It wasn't."),
        QStringLiteral("The demons flagged you as a 2 and removed you from the dataset."),
        QStringLiteral("{e_spikes} got through. {place} will never be the same."),
        QStringLiteral("You should have trusted {tool}. {who} did, and they're fine."),
        QStringLiteral("Overrun after {n_spikes}. Your fluxes are now mostly fiction."),
        QStringLiteral("{who} reprocessed your data with {tool}. It made no difference."),
        QStringLiteral("The spikes escaped into {place}, and so did your sanity."),
        QStringLiteral("Your run ends here. The spikes are celebrating in {place}."),
        QStringLiteral("{e_spikes} made it into the annual budget. Your carbon sink is now a source."),
        QStringLiteral("You despiked {n}. The Cyberdemon despiked you."),
        QStringLiteral("Health: 0%. Spikes: plenty. {who}: disappointed."),
        QStringLiteral("The demons sent your data to {place} and your manuscript to Reviewer 2."),
        QStringLiteral("You'll respawn tomorrow. The spikes in {place} already have.")
      } };
    return tier;
}

const QList<RankTier>& rankTiers()
{
    static const QList<RankTier> tiers {
        { 12,
          {
            QStringLiteral("Summer Intern"),
            QStringLiteral("Lab Tourist"),
            QStringLiteral("Unpaid Field Assistant"),
            QStringLiteral("Work Experience Student"),
            QStringLiteral("Visitor with a Lanyard"),
            QStringLiteral("First-Week Master's Student"),
            QStringLiteral("Person Holding the Ladder"),
            QStringLiteral("Honorary Cable Tie"),
            QStringLiteral("Apprentice Button Presser"),
            QStringLiteral("Occasional Tower Climber"),
            QStringLiteral("Keeper of the Spare Screws"),
            QStringLiteral("Trainee Despiker"),
            QStringLiteral("Spike Spectator"),
            QStringLiteral("Lost Undergraduate"),
            QStringLiteral("Assistant to the Assistant"),
            QStringLiteral("Clipboard Holder"),
            QStringLiteral("Probationary Flux Enthusiast"),
            QStringLiteral("Tower Tourist"),
            QStringLiteral("Novice of the Noise"),
            QStringLiteral("Fresh Graduate"),
            QStringLiteral("Hut Sweeper"),
            QStringLiteral("Junior Guy-Wire Inspector"),
            QStringLiteral("Learner Driver of the Logger"),
            QStringLiteral("Casual Observer"),
            QStringLiteral("Weekend Volunteer"),
            QStringLiteral("Squire of the Sonic"),
            QStringLiteral("Page of the Processing Queue"),
            QStringLiteral("Data Entry Temp"),
            QStringLiteral("Enthusiastic Amateur"),
            QStringLiteral("Tea Maker to the Tower Crew")
          },
          {
            QStringLiteral("{n_spikes} despiked, {e_spikes} escaped into {place}. Have you tried {tool}?"),
            QStringLiteral("Only {n}? {who} hoped for more, but at least you didn't unplug the logger."),
            QStringLiteral("With {n} despiked, {place} now looks like a hedgehog. Consider {tool}."),
            QStringLiteral("{n_spikes}. It's a start. {who} has seen worse. Not often, but they have."),
            QStringLiteral("You despiked {n}. The rest are in {place}, waving."),
            QStringLiteral("{who} suggests {tool} and a long rest."),
            QStringLiteral("{e_spikes} got away. {place} will need a lot of {tool}."),
            QStringLiteral("A modest {n_spikes}. The tower thanks you for your enthusiasm."),
            QStringLiteral("You've discovered that spikes move. {who} is proud of this breakthrough."),
            QStringLiteral("{n_spikes} despiked. Most of your shots went into the sky, which is technically upwind."),
            QStringLiteral("{who} watched the whole thing and quietly reached for {tool}."),
            QStringLiteral("Your despiking has the precision of {tool} run with the wrong settings."),
            QStringLiteral("With {n} despiked, {place} is only slightly haunted."),
            QStringLiteral("{e_spikes} escaped. {who} is updating the risk assessment."),
            QStringLiteral("You got {n_spikes}. The demons are calling it a moral victory."),
            QStringLiteral("Keep practising. {tool} took years to get this good."),
            QStringLiteral("{n_spikes} removed. The rest are now peer-reviewing each other."),
            QStringLiteral("{who} says it looks fine, but they were looking at {place}."),
            QStringLiteral("Your aim is roughly as good as a sonic with a spider in it."),
            QStringLiteral("{n_spikes}: enough for one very short methods paragraph."),
            QStringLiteral("{e_spikes} are now living rent-free in {place}."),
            QStringLiteral("{who} asks if you'd like to try the tutorial level. It's called \"calibration\"."),
            QStringLiteral("You found the trigger. Next time, find the demons."),
            QStringLiteral("{n_spikes} despiked. The rest have been reclassified as natural variability."),
            QStringLiteral("{place} is still full of spikes, but you tried, and that's what matters to {who}."),
            QStringLiteral("{tool} would have got at least twice as many. Just saying."),
            QStringLiteral("A gentle {n_spikes}. The demons barely noticed."),
            QStringLiteral("{e_spikes} escaped. They've already emailed {who}."),
            QStringLiteral("You despiked {n}, which is {n} more than the default settings manage."),
            QStringLiteral("{who} awards you a participation certificate, printed on the back of an old calibration sheet.")
          } },
        { 28,
          {
            QStringLiteral("PhD Student"),
            QStringLiteral("Survivor of Thesis Chapter 2"),
            QStringLiteral("Junior Flux Wrangler"),
            QStringLiteral("Second-Year Despiker"),
            QStringLiteral("Methods Section Author"),
            QStringLiteral("Keeper of the Raw Files"),
            QStringLiteral("Night-Shift Observer"),
            QStringLiteral("Certified Tower Climber"),
            QStringLiteral("Holder of the Hut Key"),
            QStringLiteral("Apprentice Micrometeorologist"),
            QStringLiteral("Wrangler of the Time Lag"),
            QStringLiteral("Assistant Keeper of the Ogive"),
            QStringLiteral("Conference Poster Presenter"),
            QStringLiteral("First-Author Hopeful"),
            QStringLiteral("Spike Hunter, Second Class"),
            QStringLiteral("Guardian of the Logger"),
            QStringLiteral("Squire of the Spectral Correction"),
            QStringLiteral("Journeyman Despiker"),
            QStringLiteral("Friend of the Technician"),
            QStringLiteral("Operator of the Median Filter"),
            QStringLiteral("Junior Keeper of the Sonic"),
            QStringLiteral("Summer School Graduate"),
            QStringLiteral("Master's Student of Distinction"),
            QStringLiteral("Early-Career Flux Enthusiast"),
            QStringLiteral("Collector of Half-Hours"),
            QStringLiteral("Reader of the Manual"),
            QStringLiteral("Trusted Cable Carrier"),
            QStringLiteral("Apprentice to the Data Manager"),
            QStringLiteral("Adjuster of the Guy Wires"),
            QStringLiteral("Cadet of the Covariance")
          },
          {
            QStringLiteral("{n_spikes} despiked. {who} calls it a promising start and wants a draft by Friday."),
            QStringLiteral("{e_spikes} still got into {place}, but {tool} wouldn't have done any better."),
            QStringLiteral("{n_spikes} down. Your thesis now has a methods section."),
            QStringLiteral("{who} nods slowly, which counts as high praise."),
            QStringLiteral("A respectable {n_spikes}. {place} is noticeably cleaner."),
            QStringLiteral("You despiked {n}. {tool} would be proud, if it had feelings."),
            QStringLiteral("{e_spikes} escaped, which your co-authors will call \"within the uncertainty\"."),
            QStringLiteral("{n_spikes}! That's a whole figure's worth. {who} wants it in colour."),
            QStringLiteral("You've outperformed {tool}. Please don't tell it."),
            QStringLiteral("{n_spikes} despiked. {place} will only need minor revisions."),
            QStringLiteral("{who} forwards your score to the whole lab with the subject line \"see?\"."),
            QStringLiteral("Solid work. The remaining {e_spikes} are someone else's problem."),
            QStringLiteral("{n_spikes} removed. You may now call yourself a despiker, but only in the methods section."),
            QStringLiteral("{place} looks almost publishable. Almost."),
            QStringLiteral("With {n} despiked, you've earned a second coffee. {who} is buying."),
            QStringLiteral("{e_spikes} got away, but they looked scared."),
            QStringLiteral("{n_spikes}. Your supervisor would say \"good\", then ask for twice as many."),
            QStringLiteral("{tool} and you: a partnership for the ages."),
            QStringLiteral("You despiked {n}. The spikes have started a support group."),
            QStringLiteral("{who} would like to cite your score in their review."),
            QStringLiteral("{n_spikes} despiked. The demons have added you to their watchlist."),
            QStringLiteral("{place} thanks you. It had been getting noisy."),
            QStringLiteral("{e_spikes} escaped into {place}. You'll get them in the next round of revisions."),
            QStringLiteral("A good day on the tower: {n_spikes} and all ten fingers."),
            QStringLiteral("{who} says it's the best despiking they've seen since {tool}."),
            QStringLiteral("{n_spikes}. You're getting the hang of this. Terrifying."),
            QStringLiteral("You despiked {n}, roughly one per chapter of your thesis."),
            QStringLiteral("{place} is now clean enough to show at a conference."),
            QStringLiteral("{e_spikes} escaped. {who} has kindly offered to look into it."),
            QStringLiteral("{n_spikes} down, one thesis to go.")
          } },
        { 46,
          {
            QStringLiteral("Postdoc of Doom"),
            QStringLiteral("Flux Tower Veteran"),
            QStringLiteral("Keeper of the Sonic"),
            QStringLiteral("Knight of the Planar Fit"),
            QStringLiteral("Warden of the Footprint"),
            QStringLiteral("Spike Slayer, First Class"),
            QStringLiteral("Master of the Median"),
            QStringLiteral("Veteran of the Night Shift"),
            QStringLiteral("Guardian of the Ogive"),
            QStringLiteral("Lord of the Logger"),
            QStringLiteral("Time-Lag Tamer"),
            QStringLiteral("Senior Tower Climber"),
            QStringLiteral("Champion of the Cospectra"),
            QStringLiteral("Captain of the Covariance"),
            QStringLiteral("Ranger of the Raw Data"),
            QStringLiteral("Paladin of the Quality Flags"),
            QStringLiteral("Keeper of the Calibration Gas"),
            QStringLiteral("Defender of the Diurnal Cycle"),
            QStringLiteral("Scourge of the Outliers"),
            QStringLiteral("Sentinel of Stationarity"),
            QStringLiteral("Warden of the Webb Correction"),
            QStringLiteral("Protector of the Half-Hour"),
            QStringLiteral("Commander of the Gap-Filling"),
            QStringLiteral("Custodian of the Closure"),
            QStringLiteral("Hunter of the High Frequencies"),
            QStringLiteral("Tamer of Turbulence"),
            QStringLiteral("Vanquisher of Noise"),
            QStringLiteral("Guardian of the Guy Wires"),
            QStringLiteral("Marshal of the Metadata"),
            QStringLiteral("Keeper of the Sacred Spreadsheet")
          },
          {
            QStringLiteral("{n_spikes} despiked. {who} wants you on the next grant proposal."),
            QStringLiteral("Only {e_spikes} escaped into {place}. You and {tool} make a fine team."),
            QStringLiteral("{n_spikes} removed by hand. Who needs {tool}?"),
            QStringLiteral("{place} hasn't been this clean since the tower went up."),
            QStringLiteral("{n_spikes}! {who} has started calling you \"the despiker\"."),
            QStringLiteral("You despiked {n} while {tool} was still loading."),
            QStringLiteral("{e_spikes} got away, and they'll be telling stories about you."),
            QStringLiteral("{who} asked you to review {tool}. You gave it two stars."),
            QStringLiteral("{n_spikes}. The demons have requested a transfer to another site."),
            QStringLiteral("{place} is so clean it squeaks. {who} is suspicious."),
            QStringLiteral("With {n} despiked, your fluxes finally look like the textbook."),
            QStringLiteral("{n_spikes} despiked. The spikes now avoid your tower on purpose."),
            QStringLiteral("{who} offers you co-authorship. And the night shift."),
            QStringLiteral("Only {e_spikes} escaped. Reviewer 2 is running out of things to say."),
            QStringLiteral("{n_spikes}! Your ogive has never been flatter."),
            QStringLiteral("You've made {tool} look like a toy."),
            QStringLiteral("{place} applauds. Quietly, so as not to add noise."),
            QStringLiteral("{n_spikes} despiked. The network wants to adopt your settings."),
            QStringLiteral("{who} is writing a methods paper about you."),
            QStringLiteral("{e_spikes} escaped, all of them trembling."),
            QStringLiteral("With {n} despiked, you can finally close the laptop at a reasonable hour."),
            QStringLiteral("{n_spikes}. The Cyberdemon has quietly left the footprint."),
            QStringLiteral("{place} will be in the next annual report, thanks to you."),
            QStringLiteral("{who} tried {tool} and got fewer. They're not happy about it."),
            QStringLiteral("{n_spikes} despiked with the calm of a sonic sampling at 20 Hz."),
            QStringLiteral("You despiked {n}. The quality flags are mostly zeros now. Suspiciously so."),
            QStringLiteral("{e_spikes} escaped into {place}, where they'll be very lonely."),
            QStringLiteral("{n_spikes}: enough for a paper, a poster and a slightly smug email."),
            QStringLiteral("{who} has framed your score and hung it in the hut."),
            QStringLiteral("The demons are drafting a formal complaint to {who}.")
          } },
        { 70,
          {
            QStringLiteral("Senior Scientist"),
            QStringLiteral("Principal Investigator"),
            QStringLiteral("Chair of the QC Committee"),
            QStringLiteral("Director of Despiking"),
            QStringLiteral("Grand Master of the Median"),
            QStringLiteral("Keeper of the Network Standards"),
            QStringLiteral("Head of the Flux Lab"),
            QStringLiteral("Distinguished Micrometeorologist"),
            QStringLiteral("Archmage of the Ogive"),
            QStringLiteral("High Priest of the Planar Fit"),
            QStringLiteral("Warden of All Footprints"),
            QStringLiteral("Lord Protector of the Energy Balance"),
            QStringLiteral("Senior Keeper of the Sonic"),
            QStringLiteral("Emeritus Tower Climber"),
            QStringLiteral("Grand Inquisitor of Outliers"),
            QStringLiteral("Chancellor of the Covariance"),
            QStringLiteral("Principal Despiker"),
            QStringLiteral("Keynote Speaker"),
            QStringLiteral("Editor of the Flux Journal"),
            QStringLiteral("Guardian of the Annual Budget"),
            QStringLiteral("Commander of the Night Shift"),
            QStringLiteral("Marshal of the Measurement Network"),
            QStringLiteral("Supreme Leveller of Sonics"),
            QStringLiteral("Overseer of the Quality Flags"),
            QStringLiteral("Archivist of the Raw Data"),
            QStringLiteral("Lord of the Time Lag"),
            QStringLiteral("Sage of Stationarity"),
            QStringLiteral("Great Filter of the Spikes"),
            QStringLiteral("Protector of the Carbon Sink"),
            QStringLiteral("President of the Tower Society")
          },
          {
            QStringLiteral("{n_spikes} despiked. {place} has never looked this clean."),
            QStringLiteral("{who} will cite your {n_spikes} in their next keynote."),
            QStringLiteral("With {n_spikes} despiked, you've made {tool} obsolete."),
            QStringLiteral("{n_spikes}! The flux network is renaming its QC step after you."),
            QStringLiteral("{place} is pristine. {who} is taking photos."),
            QStringLiteral("Only {e_spikes} escaped, and they're writing their memoirs."),
            QStringLiteral("You despiked {n}. {tool} has asked for your autograph."),
            QStringLiteral("{who} wants your settings. You've told them to find their own."),
            QStringLiteral("{n_spikes}: enough to rewrite the textbook chapter on despiking."),
            QStringLiteral("{place} is so clean that the random uncertainty has gone home."),
            QStringLiteral("The demons have filed for bankruptcy. You despiked {n}."),
            QStringLiteral("{n_spikes} despiked. Your name now appears in the default configuration."),
            QStringLiteral("{who} invites you to give the plenary. The topic: \"Just shoot them\"."),
            QStringLiteral("{e_spikes} escaped, but they'll never work in this footprint again."),
            QStringLiteral("With {n} despiked, your energy balance almost closed out of respect."),
            QStringLiteral("{tool} is thinking about retiring."),
            QStringLiteral("{n_spikes}. {place} could be used as a calibration standard."),
            QStringLiteral("{who} is updating the network protocol to say \"do what they did\"."),
            QStringLiteral("You despiked {n}. The spikes have unionised."),
            QStringLiteral("{n_spikes} despiked. Reviewer 2 accepted without comments, for the first time in history."),
            QStringLiteral("{place} is spotless, and {who} can't stop talking about it."),
            QStringLiteral("{n_spikes}: the tower has put up a small plaque."),
            QStringLiteral("Your despiking is so good that {tool} now calls you for advice."),
            QStringLiteral("{e_spikes} escaped, and they'll be flagged the moment they land."),
            QStringLiteral("{n_spikes} despiked. The funding agency doubled your budget, then halved it again, as usual."),
            QStringLiteral("{who} says you're wasted on eddy covariance. They're wrong."),
            QStringLiteral("With {n} despiked, your paper writes itself."),
            QStringLiteral("{place} is ready for the database, the journal and the museum."),
            QStringLiteral("{n_spikes}. Future students will hear about you, in hushed tones."),
            QStringLiteral("The demons now warn their children about you.")
          } },
        { std::numeric_limits<int>::max(),
          {
            QStringLiteral("Tenured Doom Slayer"),
            QStringLiteral("Lord of the Ogive"),
            QStringLiteral("Sonic Whisperer"),
            QStringLiteral("Legend of the Flux Tower"),
            QStringLiteral("Eternal Despiker"),
            QStringLiteral("Grand Architect of the Median"),
            QStringLiteral("Sovereign of the Covariance"),
            QStringLiteral("Emperor of Eddies"),
            QStringLiteral("Keeper of the Perfect Half-Hour"),
            QStringLiteral("Immortal of the Night Shift"),
            QStringLiteral("Supreme Guardian of the Footprint"),
            QStringLiteral("Master of All Time Lags"),
            QStringLiteral("High Lord of the Planar Fit"),
            QStringLiteral("The One Who Closed the Energy Balance"),
            QStringLiteral("Terror of the Outliers"),
            QStringLiteral("Oracle of the Ogive"),
            QStringLiteral("Archon of Turbulence"),
            QStringLiteral("Eternal Keeper of the Sonic"),
            QStringLiteral("Destroyer of Noise"),
            QStringLiteral("Titan of the Tower"),
            QStringLiteral("Paragon of the Quality Flags"),
            QStringLiteral("Warlord of Wavelets"),
            QStringLiteral("Grand Duke of the Diurnal Cycle"),
            QStringLiteral("Sultan of Stationarity"),
            QStringLiteral("Pharaoh of the Flux Footprint"),
            QStringLiteral("Kaiser of the Kolmogorov Scale"),
            QStringLiteral("Deity of Despiking"),
            QStringLiteral("Champion of Champions (Micrometeorology Division)"),
            QStringLiteral("The Doom Slayer of Eddy Covariance"),
            QStringLiteral("Mythical Beast of the Flux Network")
          },
          {
            QStringLiteral("{n_spikes} despiked! {place} is spotless and {who} is speechless."),
            QStringLiteral("{n_spikes} despiked, {e_spikes} escaped. Every flux network wants to hire you."),
            QStringLiteral("Legend says {tool} was named after you."),
            QStringLiteral("{n_spikes}. The demons have formally surrendered to {who}."),
            QStringLiteral("{place} is now a protected area. Spikes are banned."),
            QStringLiteral("You despiked {n}. Somewhere, a sonic anemometer wept with joy."),
            QStringLiteral("{who} has retired, knowing the data are in safe hands."),
            QStringLiteral("{n_spikes}! Your cospectra follow the theoretical curve exactly. Nobody believes it."),
            QStringLiteral("{tool} has been deprecated in your honour."),
            QStringLiteral("{e_spikes} escaped. They were later found hiding in another site's data."),
            QStringLiteral("With {n} despiked, the energy balance closed. Briefly. Everyone saw it."),
            QStringLiteral("{n_spikes}. The Cyberdemon has asked for a signed photo."),
            QStringLiteral("{who} is building a statue of you out of old sonic parts."),
            QStringLiteral("{place} is so clean it now counts as a reference dataset."),
            QStringLiteral("You despiked {n}. The spikes have switched careers to remote sensing."),
            QStringLiteral("{n_spikes}: a new world record, pending review by {who}."),
            QStringLiteral("The demons now use your name as a curse."),
            QStringLiteral("{n_spikes} despiked. The half-hours are queueing up to thank you."),
            QStringLiteral("{who} has nominated you for a medal. It's made of recycled guy wire."),
            QStringLiteral("{place} will be taught in textbooks as \"the clean one\"."),
            QStringLiteral("With {n} despiked, your u* threshold lowered itself out of respect."),
            QStringLiteral("{n_spikes}! Hell has requested your despiking settings."),
            QStringLiteral("{tool} is now simply called \"doing what you did\"."),
            QStringLiteral("Only {e_spikes} escaped, and they're in therapy."),
            QStringLiteral("{n_spikes} despiked. The time lag synchronised itself out of sheer admiration."),
            QStringLiteral("{who} has renamed the tower after you. The tower agrees."),
            QStringLiteral("You despiked {n}. Your data now get cited more than you do."),
            QStringLiteral("{place} gleams. Even the cows are impressed."),
            QStringLiteral("{n_spikes}: the stuff of legends and very good annual budgets."),
            QStringLiteral("Rip and tear? No: despike and publish. {who} is in awe.")
          } }
    };
    return tiers;
}

QString spikes(int count)
{
    return count == 1 ? QStringLiteral("1 spike")
                      : QStringLiteral("%1 spikes").arg(count);
}

// added to the rank sentence when the player shot valid data
const QStringList& validDataTemplates()
{
    static const QStringList list {
        QStringLiteral("You also deleted {v_points} of perfectly good data. {who} noticed."),
        QStringLiteral("Sadly, {v_points} of valid data went down with the demons."),
        QStringLiteral("{v_points} of real turbulence got despiked too. {place} will remember."),
        QStringLiteral("You shot {v_points} of genuine eddies. They had families."),
        QStringLiteral("{who} would like a word about the {v_points} of valid data you removed."),
        QStringLiteral("Also: {v_points} of good data are now in the bin. {tool} would have spared them."),
        QStringLiteral("{v_points} of perfectly valid turbulence, gone. {place} feels emptier."),
        QStringLiteral("You flagged {v_points} of real data as spikes. Reviewer 2 will find them."),
        QStringLiteral("Collateral damage: {v_points} of honest fluxes."),
        QStringLiteral("{v_points} of valid data were harmed in the making of this score."),
        QStringLiteral("{who} is restoring your {v_points} from the raw archive, sighing loudly."),
        QStringLiteral("Those stars were data, and you shot {v_points} of them."),
        QStringLiteral("{v_points} of good measurements now count as gaps. The gap-filler thanks you."),
        QStringLiteral("You removed {v_points} of valid data. Your annual sum has quietly changed."),
        QStringLiteral("{place} has lost {v_points} of honest turbulence and wants them back."),
        QStringLiteral("{v_points} of good data, deleted. {who} is adding a sentence to the methods section."),
        QStringLiteral("The stars you shot ({v_points}) were the best data of the day."),
        QStringLiteral("Your trigger finger took out {v_points} of real eddies. Oops."),
        QStringLiteral("{v_points} of valid data won't make it into {place}."),
        QStringLiteral("{who} counted {v_points} of good data among the casualties."),
        QStringLiteral("Friendly fire cost you {v_points}. The eddies forgive you. The reviewers won't."),
        QStringLiteral("{v_points} of real turbulence despiked. The random uncertainty just went up."),
        QStringLiteral("You also filtered out {v_points} of good data, which, to be fair, is how most despiking works."),
        QStringLiteral("{v_points} of perfectly nice data are now missing. {who} has put up posters."),
        QStringLiteral("Friendly fire: {v_points}. The quality flags are confused."),
        QStringLiteral("After your {v_points} of friendly fire, {who} wrote \"please don't shoot the stars\" on the hut door."),
        QStringLiteral("You deleted {v_points} of valid data. {tool} would never."),
        QStringLiteral("Somewhere in {place}, {v_points} of good data are sadly missed."),
        QStringLiteral("{v_points} of valid data lost. It'll show up as a suspicious gap in July."),
        QStringLiteral("The stars were innocent. You still shot {v_points} of them.")
    };
    return list;
}

QString dataPoints(int count)
{
    return count == 1 ? QStringLiteral("1 point")
                      : QStringLiteral("%1 points").arg(count);
}

QString gaps(int count)
{
    return count == 1 ? QStringLiteral("1 gap")
                      : QStringLiteral("%1 gaps").arg(count);
}

// added to the rank sentence when a drop-out got away
const QStringList& gapTemplates()
{
    static const QStringList list {
        QStringLiteral("{g_gaps} slipped through as well. The gap-filler is working overtime."),
        QStringLiteral("You also let {g_gaps} into the record. {who} found them in the annual sum."),
        QStringLiteral("{g_gaps} of missing data made it past you. -9999 sends its regards."),
        QStringLiteral("Somewhere in {place}, {g_gaps} are now permanent features of the time series."),
        QStringLiteral("{g_gaps} got away. {tool} could have filled those."),
        QStringLiteral("The record now has {g_gaps} in it. Reviewer 2 has already circled them."),
        QStringLiteral("{who} would like to discuss the {g_gaps} you let through."),
        QStringLiteral("Your coverage took {g_gaps} of damage. The data-availability plot is not pretty."),
        QStringLiteral("{g_gaps} escaped, so the cumulative sum now has a staircase in it."),
        QStringLiteral("{g_gaps} left unfilled. Marginal distribution sampling will have to cope."),
        QStringLiteral("Also lost: {g_gaps}. The logger insists it never saw them."),
        QStringLiteral("{g_gaps} went into the archive as -9999. {place} will notice in July."),
        QStringLiteral("You let {g_gaps} through. The neural network gap-filler sighed audibly."),
        QStringLiteral("{g_gaps} are now officially missing. {who} has put up posters."),
        QStringLiteral("{g_gaps} slipped by. The energy balance did not close either, but that is not your fault."),
        QStringLiteral("The {g_gaps} you missed will be blamed on a power cut. {who} knows better."),
        QStringLiteral("{g_gaps} got away. The data coverage table now needs a footnote."),
        QStringLiteral("Your record has {g_gaps} in it. {tool} would have patched them before lunch."),
        QStringLiteral("{g_gaps} of missing data won. The look-up table is filling them with guesses."),
        QStringLiteral("{g_gaps} escaped and are now hiding in the night-time data of {place}."),
        QStringLiteral("You missed {g_gaps}. The annual budget gained an error bar."),
        QStringLiteral("{g_gaps} are still open. The modem is blamed, as usual."),
        QStringLiteral("{g_gaps} were never filled in. The SD card is being questioned."),
        QStringLiteral("{who} found {g_gaps} in your record and asked whether the mice are back."),
        QStringLiteral("{g_gaps} made it into the final dataset. The methods section grows a paragraph."),
        QStringLiteral("You let {g_gaps} through. The flux tower in {place} feels let down."),
        QStringLiteral("{g_gaps} lost to the void. The gap-filled product will pretend otherwise."),
        QStringLiteral("{g_gaps} slipped past. Next time, click them until they are green."),
        QStringLiteral("There are {g_gaps} in the record now, roughly where the battery died."),
        QStringLiteral("{g_gaps} escaped. The coverage statistics will say \"mostly complete\".")
    };
    return list;
}

struct GameStats
{
    int despiked;
    int escaped;
    int validRemoved;
    int gapsSealed;
    int gapsLost;
};

QString fillTemplate(const QString& sentence, const GameStats& stats)
{
    return fillFlavour(sentence, { { QStringLiteral("n_spikes"), spikes(stats.despiked) },
                                   { QStringLiteral("e_spikes"), spikes(stats.escaped) },
                                   { QStringLiteral("v_points"), dataPoints(stats.validRemoved) },
                                   { QStringLiteral("n_gaps"), gaps(stats.gapsSealed) },
                                   { QStringLiteral("g_gaps"), gaps(stats.gapsLost) },
                                   { QStringLiteral("n"), QString::number(stats.despiked) } });
}

struct Rank
{
    QString title;
    QString sentence;
};

// the tier follows the score, so shooting valid data costs rank too
Rank doomRank(int score, const GameStats& stats, bool died)
{
    const RankTier* tier = &diedTier();
    if (!died)
    {
        for (const auto& candidate : rankTiers())
        {
            if (score <= candidate.maxScore)
            {
                tier = &candidate;
                break;
            }
        }
    }

    QString sentence = fillTemplate(pickFresh(tier->templates), stats);
    if (stats.validRemoved > 0)
        sentence += QLatin1Char(' ') + fillTemplate(pickFresh(validDataTemplates()), stats);
    if (stats.gapsLost > 0)
        sentence += QLatin1Char(' ') + fillTemplate(pickFresh(gapTemplates()), stats);

    return { pickFresh(tier->titles), sentence };
}

////////////////////////////////////////////////////////////////////////////////
// the window icon

// the palette and frame of the EddyFlow view-toolbar icons (img/view_toolbar)
const QColor ICON_GREY(102, 102, 102);
const QColor ICON_RED(230, 70, 60);
const QColor ICON_GREEN(118, 189, 29);
const QSize ICON_SIZE(42, 40);
const QRectF ICON_FRAME(5.5, 8.5, 31, 24);

// a spike demon standing up out of a w' series, an ammo spike hanging below
QPixmap paintArenaIcon(int scale)
{
    QPixmap pixmap(ICON_SIZE * scale);
    pixmap.fill(Qt::transparent);

    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(scale, scale);

    p.setPen(QPen(ICON_GREY, 1.0));
    p.setBrush(QColor(16, 16, 16));
    p.drawRect(ICON_FRAME);

    const qreal mid = ICON_FRAME.center().y() + 2.0;
    QPainterPath series;
    series.moveTo(ICON_FRAME.left() + 1.0, mid);
    for (int i = 1; i <= 14; ++i)
        series.lineTo(ICON_FRAME.left() + 1.0 + 2.1 * i,
                      mid + ((i % 3 == 0) ? -1.2 : (i % 2 ? 0.8 : 0.0)));
    p.setPen(QPen(QColor(200, 200, 200), 0.8));
    p.setBrush(Qt::NoBrush);
    p.drawPath(series);

    p.setPen(QPen(ICON_RED, 1.1, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(19.0, mid), QPointF(19.0, 14.5));
    p.setPen(Qt::NoPen);
    p.setBrush(ICON_RED);
    p.drawEllipse(QPointF(19.0, 13.5), 2.6, 2.4);
    p.drawPolygon(QPolygonF { { 16.7, 12.8 }, { 16.0, 10.2 }, { 17.9, 11.8 } });
    p.drawPolygon(QPolygonF { { 21.3, 12.8 }, { 22.0, 10.2 }, { 20.1, 11.8 } });
    p.setBrush(Qt::black);
    p.drawEllipse(QPointF(18.1, 13.4), 0.45, 0.45);
    p.drawEllipse(QPointF(19.9, 13.4), 0.45, 0.45);

    p.setPen(QPen(ICON_GREEN, 1.1, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(QPointF(28.0, mid), QPointF(28.0, mid + 6.0));
    p.setPen(Qt::NoPen);
    p.setBrush(ICON_GREEN);
    p.drawPolygon(QPolygonF { { 26.2, mid + 5.4 }, { 29.8, mid + 5.4 }, { 28.0, mid + 8.0 } });
    return pixmap;
}

const int DOOM_STEP_MS = 600;

} // namespace

DespikingArenaWindow::DespikingArenaWindow(QWidget *parent) :
    QWidget(parent),
    stack_(new QStackedWidget),
    menu_(new QWidget),
    loading_(new FakeLoading(this)),
    launchButton_(makeButton(tr("Launch the arena"))),
    bar_(makeBar()),
    status_(makeText()),
    arena_(new DespikeArena),
    result_(new QWidget),
    rank_(makeText()),
    stats_(makeText()),
    tag_(makeText()),
    controlsText_(new HowToBox),
    mouseButton_(makeButton(tr("Mouse"))),
    kinectButton_(makeButton(tr("Kinect"))),
    controls_(new QButtonGroup(this)),
    kinectStatus_(makeText()),
    holdBar_(makeBar()),
    kinect_(new KinectSensor(this)),
    kinectMode_(false),
    board_(QDir(ScoreBoard::dataDir(QStringLiteral("Despiking Arena"))).filePath(QStringLiteral("scores.json"))),
    player_(new QComboBox),
    scores_(new ScoreBox),
    dataLine_(makeText())
{
    setWindowTitle(QStringLiteral("Despiking Arena"));
    setWindowIcon(appIcon());

    connect(launchButton_, &QPushButton::clicked, this, &DespikingArenaWindow::launch);
    connect(arena_, &DespikeArena::gameOver, this, &DespikingArenaWindow::showGameResult);

    auto rankFont = rank_->font();
    rankFont.setPointSize(rankFont.pointSize() + 5);
    rankFont.setBold(true);
    rank_->setFont(rankFont);

    auto quit = makeButton(tr("Quit"));
    connect(quit, &QPushButton::clicked, this, &QWidget::close);

    //> Who is playing: a name typed in, or picked from those who played
    //> before, the most recent first.
    board_.load();
    player_->setEditable(true);
    player_->setInsertPolicy(QComboBox::NoInsert);
    player_->setMinimumContentsLength(ScoreBoard::MAX_NAME);
    player_->addItems(board_.playerNames());
    player_->lineEdit()->setMaxLength(ScoreBoard::MAX_NAME);
    player_->lineEdit()->setPlaceholderText(tr("Type your name"));
    connect(player_, &QComboBox::currentTextChanged, this, &DespikingArenaWindow::choosePlayer);
    auto playerLabel = makeText(tr("Player:"));
    playerLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    auto playerRow = centredRow({ playerLabel, player_ });

    auto settings = makeButton(tr("Settings"));
    connect(settings, &QPushButton::clicked, this, &DespikingArenaWindow::openSettings);
    dataLine_->setObjectName(QStringLiteral("howToFooter"));
    connect(&GameData::instance(), &GameData::changed, this, &DespikingArenaWindow::showDataLine);
    showDataLine();

    auto playAgain = makeButton(tr("Play again"));
    connect(playAgain, &QPushButton::clicked, this, &DespikingArenaWindow::startGame);
    auto back = makeButton(tr("Back to the menu"));
    connect(back, &QPushButton::clicked, this, &DespikingArenaWindow::reset);

    //> The controls are chosen here, before a round: the mouse, or the
    //> Kinect when its runtime is installed. Nothing is saved; every start
    //> begins with the mouse.
    for (auto button : { mouseButton_, kinectButton_ })
    {
        button->setCheckable(true);
        controls_->addButton(button);
    }
    mouseButton_->setChecked(true);
    if (!KinectSensor::runtimeAvailable())
    {
        kinectButton_->setEnabled(false);
        kinectButton_->setToolTip(tr("To play with the original Kinect, put libfreenect beside "
                                     "the game (see the README), or install the Kinect for "
                                     "Windows Runtime 1.8"));
    }
    connect(kinectButton_, &QPushButton::toggled, this, &DespikingArenaWindow::setKinectMode);
    auto controlsLabel = makeText(tr("Controls:"));
    controlsLabel->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
    auto controlsRow = centredRow({ controlsLabel, mouseButton_, kinectButton_ });

    holdBar_->setTextVisible(false);
    holdBar_->setMaximumHeight(fontMetrics().height() / 2);
    connect(kinect_, &KinectSensor::stateChanged, this, &DespikingArenaWindow::kinectStateChanged);
    connect(kinect_, &KinectSensor::skeleton, this, &DespikingArenaWindow::kinectFrame);

    auto resultLayout = new QVBoxLayout(result_);
    resultLayout->setContentsMargins(0, 0, 0, 0);
    resultLayout->setSpacing(12);
    resultLayout->addWidget(rank_);
    resultLayout->addWidget(stats_);
    resultLayout->addWidget(tag_);
    resultLayout->addLayout(centredRow({ playAgain, back }));

    //> The menu is a column in the middle of the screen, as wide as about
    //> 45 lines of text are high, so it grows with the font.
    auto column = new QWidget;
    column->setMaximumWidth(70 * fontMetrics().height());
    column->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto columnLayout = new QVBoxLayout(column);
    columnLayout->setContentsMargins(0, 0, 0, 0);
    columnLayout->setSpacing(16);
    columnLayout->addWidget(makeTitle(QStringLiteral("Despiking Arena")));
    columnLayout->addWidget(makeText(tr("Despike or die.")));
    columnLayout->addWidget(dataLine_);
    columnLayout->addLayout(playerRow);
    columnLayout->addLayout(controlsRow);
    auto boxes = new QHBoxLayout;
    boxes->setSpacing(fontMetrics().height());
    boxes->addWidget(controlsText_, 3);
    boxes->addWidget(scores_, 2, Qt::AlignTop);
    columnLayout->addLayout(boxes);
    columnLayout->addLayout(centredRow({ launchButton_, settings, quit }));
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
    stack_->addWidget(arena_);

    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(stack_);

    auto fullScreen = new QShortcut(QKeySequence(Qt::Key_F11), this);
    connect(fullScreen, &QShortcut::activated, this, &DespikingArenaWindow::toggleFullScreen);
    auto quitKey = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Q), this);
    connect(quitKey, &QShortcut::activated, this, &QWidget::close);
    auto esc = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(esc, &QShortcut::activated, this, &DespikingArenaWindow::escape);
    auto mute = new QShortcut(QKeySequence(Qt::Key_M), this);
    connect(mute, &QShortcut::activated, this, []()
    {
        GameAudio::instance().setMuted(!GameAudio::instance().muted());
    });

    setKinectMode(false);
    reset();
    // the last one to play, ready to go again
    if (player_->count() > 0)
        player_->setCurrentIndex(0);
    choosePlayer(player_->currentText());
}

void DespikingArenaWindow::useKinect()
{
    if (kinectButton_->isEnabled())
        kinectButton_->setChecked(true);
}

QIcon DespikingArenaWindow::appIcon()
{
    QIcon icon;
    for (int scale : { 1, 2, 4, 6 })
        icon.addPixmap(paintArenaIcon(scale));
    return icon;
}

void DespikingArenaWindow::launch()
{
    const QString name = playerName();
    if (name.isEmpty())
        return;
    board_.touch(name);
    board_.save();
    launchButton_->setEnabled(false);
    setControlsEnabled(false);
    // the instructions are for the intro; the loading and the rank take their place
    controlsText_->setVisible(false);
    // off the buttons, or a second Space would press Quit, next in line
    menu_->setFocus(Qt::OtherFocusReason);
    loading_->run(bar_, status_, sample(doomSteps(), 5), DOOM_STEP_MS, [this]()
    {
        startGame();
    });
}

void DespikingArenaWindow::startGame()
{
    launchButton_->setVisible(false);
    bar_->setVisible(false);
    status_->setVisible(false);
    result_->setVisible(false);
    stack_->setCurrentWidget(arena_);
    arena_->start();
    GameAudio::instance().startMusic();
}

void DespikingArenaWindow::showGameResult(int score, int despiked, int escaped, int validRemoved,
                                          int shots, int gapsSealed, int gapsLost, int rotations,
                                          bool died)
{
    const int accuracy = std::min(qRound(100.0 * despiked / std::max(shots, 1)), 100);

    const Rank rank = doomRank(score, { despiked, escaped, validRemoved, gapsSealed, gapsLost },
                               died);
    rank_->setText(tr("Rank: %1").arg(rank.title.toHtmlEscaped()));
    stats_->setText(QStringLiteral("%1<br>%2")
                        .arg(rank.sentence.toHtmlEscaped(),
                             tr("Score %1: despiked %2, escaped %3, gaps filled %4, gaps lost %5, "
                                "valid data removed %6 (−%7 each), accuracy %8%, rotations "
                                "applied %9.")
                                 .arg(score).arg(despiked).arg(escaped)
                                 .arg(gapsSealed).arg(gapsLost).arg(validRemoved)
                                 .arg(DespikeArena::VALID_DATA_PENALTY).arg(accuracy)
                                 .arg(rotations)));
    tag_->setText(QStringLiteral("<i>%1</i>").arg(
        pickFresh(doomSentences()).toHtmlEscaped()));

    // on the board, picked out
    const QString run = board_.add(playerName(), score,
                                   tr("despiked %1 · accuracy %2%").arg(despiked).arg(accuracy));
    board_.save();
    // where the player stands: with this round, or still with a better one
    const ScoreBoard::Entry best = board_.best(run);
    const QString standing = best.id == run
        ? tr("<b>On the board: #%1.</b>").arg(board_.rank(run))
        : tr("<b>Your best, %1, stays #%2 on the board.</b>").arg(best.score).arg(board_.rank(run));
    stats_->setText(stats_->text() + QStringLiteral("<br>") + standing);
    scores_->setEntries(board_.top(10), best.id);

    stack_->setCurrentWidget(menu_);
    GameAudio::instance().stopMusic();
    result_->setVisible(true);
    setControlsEnabled(true);
    arena_->setAim(std::nullopt);
    kinectAim_.resetConfirm();
    updateKinectStatus();
    // away from the buttons, so a click still in flight cannot press one
    result_->setFocus(Qt::OtherFocusReason);
}

void DespikingArenaWindow::reset()
{
    loading_->stop();
    arena_->stop();
    GameAudio::instance().stopMusic();
    stack_->setCurrentWidget(menu_);
    result_->setVisible(false);
    bar_->setVisible(false);
    status_->clear();
    status_->setVisible(false);
    launchButton_->setVisible(true);
    controlsText_->setVisible(true);
    setControlsEnabled(true);
    scores_->setEntries(board_.top(10));
    choosePlayer(player_->currentText());
    arena_->setAim(std::nullopt);
    kinectAim_.resetConfirm();
    updateKinectStatus();
    // Space or Enter launches the arena; once shown, as a hidden button takes no focus
    QTimer::singleShot(0, launchButton_, [this]() { launchButton_->setFocus(Qt::OtherFocusReason); });
}

bool DespikingArenaWindow::atIntro() const
{
    // isHidden, not isVisible: this is also asked before the window is shown
    return stack_->currentWidget() == menu_ && !launchButton_->isHidden()
        && result_->isHidden() && bar_->isHidden();
}

void DespikingArenaWindow::toggleFullScreen()
{
    if (isFullScreen())
        showMaximized();
    else
        showFullScreen();
}

void DespikingArenaWindow::escape()
{
    // a finished round goes on to its result; otherwise back, or out
    if (stack_->currentWidget() == arena_ && arena_->isFinished())
        arena_->finish();
    else if (atIntro())
        close();
    else
        reset();
}

////////////////////////////////////////////////////////////////////////////////
// the Kinect

void DespikingArenaWindow::showHowTo(bool kinect)
{
    const QString goal = tr("Spike demons rise out of the w′ series. Shoot them before they escape: "
                            "every one that gets away costs you health. Survive the 40-second round "
                            "and despike as many as you can.");
    const HowToBox::Row spare { tr("Don't shoot"),
                                tr("The blue ★ stars. They are valid data and cost you "
                                   "points.") };
    if (!kinect)
    {
        controlsText_->setContent(tr("How to play"), goal, {
            { tr("Shoot a demon"), tr("Left-click it. The iced ones take two hits.") },
            { tr("Reload"), tr("Click a green ▼ spike hanging below the line.") },
            { tr("Fill a -9999 gap"), tr("Click it until it is filled in, before it gets away.") },
            { tr("Grab supplies"), tr("Click them as they drift past below the line.") },
            { tr("Fire the BFG 42"), tr("Right-click once its gauge is full.") },
            { tr("Level the sonic"), tr("When the plot tilts, shoot the spinning ⟲ axes to "
                                        "rotate the wind.") },
            spare
        }, tr("Esc gives up a round, and at its end shows your result · M mutes the sound · "
              "F11 window or full screen · Ctrl+Q quits"));
        return;
    }
    controlsText_->setContent(tr("How to play with the Kinect"), goal, {
        { tr("Get ready"), tr("Stand about 2 m in front of the sensor, facing the screen. The line "
                              "under the buttons tells you when it can see you.") },
        { tr("Start"), tr("Hold both hands above your head for a second.") },
        { tr("Aim"), tr("Point at the screen. The hand nearer the sensor moves the cross.") },
        { tr("Shoot"), tr("Flick that hand up quickly, then hold it still to aim again.") },
        { tr("Reload, fill gaps, grab supplies"),
          tr("Aim at the green ▼ spikes, the -9999 gaps and the supplies, and flick, just like "
             "shooting.") },
        { tr("Fire the BFG 42"), tr("Raise both hands above your head once its gauge is full.") },
        { tr("Level the sonic"), tr("When the plot tilts, flick at the spinning ⟲ axes to "
                                    "rotate the wind.") },
        spare
    }, tr("Esc gives up a round · M mutes the sound · F11 window or full screen · Ctrl+Q quits"));
}

void DespikingArenaWindow::setKinectMode(bool on)
{
    kinectMode_ = on;
    showHowTo(on);
    arena_->setMouseEnabled(!on);
    arena_->setAim(std::nullopt);
    kinectAim_.lost();
    kinectAim_.resetConfirm();
    if (on)
    {
        // the motor keeps the whole player in view for running and
        // jumping, or the upper body and hands for aiming
        kinect_->setFraming(KinectSensor::Framing::UpperBody);
        kinect_->start();
    }
    else
    {
        kinect_->stop();
    }
    updateKinectStatus();
}

void DespikingArenaWindow::setControlsEnabled(bool enabled)
{
    mouseButton_->setEnabled(enabled);
    player_->setEnabled(enabled);
    kinectButton_->setEnabled(enabled && KinectSensor::runtimeAvailable());
}

void DespikingArenaWindow::kinectStateChanged(KinectSensor::State state)
{
    if (state != KinectSensor::State::Tracking)
    {
        // nobody to aim with: the cross goes, the round goes on
        kinectAim_.lost();
        arena_->setAim(std::nullopt);
    }
    updateKinectStatus();
}

void DespikingArenaWindow::kinectFrame(const KinectSkeleton &skeleton)
{
    kinectAim_.update(skeleton);
    const bool playing = stack_->currentWidget() == arena_;

    for (const auto& event : kinectAim_.takeEvents())
    {
        switch (event.kind)
        {
            case KinectAim::Event::Kind::Shot:
                if (playing)
                {
                    arena_->setAim(event.at);
                    arena_->shootAtAim();
                }
                break;
            case KinectAim::Event::Kind::Bfg:
                if (playing)
                {
                    arena_->setAim(event.at);
                    arena_->bfgAtAim();
                }
                break;
            case KinectAim::Event::Kind::Confirm:
                // "OK": on from a finished round, and on the menu launch, or another round
                if (playing && arena_->isFinished())
                    arena_->finish();
                else if (!playing && atIntro() && !playerName().isEmpty())
                    launch();
                else if (!playing && !result_->isHidden())
                    startGame();
                break;
        }
    }

    if (stack_->currentWidget() == arena_)
        arena_->setAim(kinectAim_.aim());
    updateKinectStatus();
}

void DespikingArenaWindow::updateKinectStatus()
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
                text = tr("Kinect: neither libfreenect nor the Kinect for Windows Runtime was found");
                break;
            case KinectSensor::State::NoModel:
            case KinectSensor::State::NoSensor:
                text = tr("Kinect: %1").arg(kinect_->detail().isEmpty() ? tr("looking for the sensor…")
                                                                        : kinect_->detail());
                break;
            case KinectSensor::State::NoPlayer:
                text = tr("Kinect: stand in front of the sensor");
                break;
            case KinectSensor::State::Tracking:
                if (const auto away = kinect_->distance(); away && *away < KinectSensor::NEAREST)
                {
                    text = tr("Kinect: step back, you're %1 m away; 2 to 3 m works best")
                               .arg(*away, 0, 'f', 1);
                }
                else if (away && *away > KinectSensor::FARTHEST)
                {
                    text = tr("Kinect: come closer, you're %1 m away; 2 to 3 m works best")
                               .arg(*away, 0, 'f', 1);
                }
                else if (atIntro() && playerName().isEmpty())
                {
                    text = tr("Kinect: type your name first, then raise both hands");
                }
                else if (atIntro())
                {
                    text = tr("Kinect: raise both hands to launch");
                    holding = true;
                }
                else if (!result_->isHidden())
                {
                    text = tr("Kinect: raise both hands to play again");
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
    holdBar_->setVisible(holding);
    if (holding)
        holdBar_->setValue(qRound(100 * kinectAim_.confirmProgress()));
}

////////////////////////////////////////////////////////////////////////////////
// the players

QString DespikingArenaWindow::playerName() const
{
    return ScoreBoard::normalise(player_->currentText());
}

// a round needs a name to go on the board under
void DespikingArenaWindow::choosePlayer(const QString &name)
{
    launchButton_->setEnabled(!ScoreBoard::normalise(name).isEmpty());
    updateKinectStatus();
}

void DespikingArenaWindow::openSettings()
{
    SettingsDialog dialog(QStringLiteral("Despiking Arena"), this);
    dialog.exec();
}

// which data the arena plays on
void DespikingArenaWindow::showDataLine()
{
    const GameData& data = GameData::instance();
    dataLine_->setText(data.active() ? tr("Despiking your data: %1").arg(data.label().toHtmlEscaped())
                                     : tr("Playing on the built-in data \u00b7 your own raw data can "
                                          "be loaded in Settings"));
}
