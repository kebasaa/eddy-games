/***************************************************************************
  settingsdialog.cpp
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

#include "settingsdialog.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSlider>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <memory>

#include "gameaudio.h"
#include "gamedata.h"
#include "scoreboard.h"

namespace {

QSettings* openSettings(const QString& game, QObject* parent = nullptr)
{
    return new QSettings(QDir(ScoreBoard::dataDir(game)).filePath(QStringLiteral("settings.ini")),
                         QSettings::IniFormat, parent);
}

} // namespace

////////////////////////////////////////////////////////////////////////////////
// the column picker

// the first rows of a column, as a line; missing values leave a break
class ColumnPicker::Preview : public QWidget
{
public:
    explicit Preview(QWidget* parent = nullptr) : QWidget(parent)
    {
        setMinimumHeight(8 * fontMetrics().height());
    }

    void setValues(const std::vector<float>* values, const QString& title)
    {
        values_ = values;
        title_ = title;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF area = rect().adjusted(4, fontMetrics().height() + 6, -4, -4);
        p.fillRect(rect(), QColor(16, 16, 16));
        p.setPen(QColor(150, 150, 150));
        p.drawText(rect().adjusted(6, 4, -6, 0), Qt::AlignLeft | Qt::AlignTop, title_);
        if (!values_ || values_->empty())
            return;

        float lo = 0.0f, hi = 0.0f;
        bool any = false;
        for (float v : *values_)
        {
            if (std::isnan(v))
                continue;
            lo = any ? std::min(lo, v) : v;
            hi = any ? std::max(hi, v) : v;
            any = true;
        }
        if (!any)
            return;
        if (hi - lo < 1e-9f)
            hi = lo + 1.0f;

        QPainterPath line;
        bool drawing = false;
        const int n = static_cast<int>(values_->size());
        for (int i = 0; i < n; ++i)
        {
            const float v = (*values_)[size_t(i)];
            if (std::isnan(v))
            {
                drawing = false;
                continue;
            }
            const QPointF at(area.left() + area.width() * i / std::max(n - 1, 1),
                             area.bottom() - area.height() * (v - lo) / (hi - lo));
            if (drawing)
                line.lineTo(at);
            else
                line.moveTo(at);
            drawing = true;
        }
        p.setPen(QPen(QColor(90, 210, 110), 1.0));
        p.drawPath(line);
    }

private:
    const std::vector<float>* values_ = nullptr;
    QString title_;
};

ColumnPicker::ColumnPicker(const QString &path, const RawData::Inspection &inspection, QWidget *parent) :
    QDialog(parent),
    inspection_(inspection),
    table_(new QTableWidget(inspection.columns.size(), 6)),
    preview_(new Preview)
{
    setWindowTitle(tr("Choose a column"));
    table_->setHorizontalHeaderLabels({ tr("Column"), tr("Unit"), tr("Missing"), tr("Min"),
                                        tr("Mean"), tr("Max") });
    table_->verticalHeader()->setVisible(false);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (int row = 0; row < inspection.columns.size(); ++row)
    {
        const auto& c = inspection.columns.at(row);
        const QStringList cells { c.name, c.unit, QStringLiteral("%1 %").arg(100.0 * c.missingShare, 0, 'f', 1),
                                  QString::number(c.min, 'g', 5), QString::number(c.mean, 'g', 5),
                                  QString::number(c.max, 'g', 5) };
        for (int column = 0; column < cells.size(); ++column)
            table_->setItem(row, column, new QTableWidgetItem(cells.at(column)));
    }
    table_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table_->resizeColumnsToContents();
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this]()
    {
        const int row = chosen();
        if (row >= 0)
            preview_->setValues(&inspection_.columns.at(row).preview,
                                tr("%1: the first %2 rows").arg(inspection_.columns.at(row).name)
                                    .arg(inspection_.previewRows));
    });

    auto buttons = new QDialogButtonBox;
    auto play = buttons->addButton(tr("Play on this column"), QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(table_, &QTableWidget::cellDoubleClicked, this, &QDialog::accept);

    auto layout = new QVBoxLayout(this);
    auto file = new QLabel(tr("<b>%1</b><br>%2 header line(s), %3 numeric column(s). Pick the one to "
                              "play on.").arg(QFileInfo(path).fileName().toHtmlEscaped())
                               .arg(inspection.format.headerLines).arg(inspection.columns.size()));
    file->setWordWrap(true);
    layout->addWidget(file);
    layout->addWidget(table_, 1);
    layout->addWidget(preview_);
    layout->addWidget(buttons);

    play->setEnabled(false);
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this, play]() { play->setEnabled(chosen() >= 0); });
    if (table_->rowCount() > 0)
        table_->selectRow(0);
    resize(60 * fontMetrics().averageCharWidth() * 2, 34 * fontMetrics().height());
}

int ColumnPicker::chosen() const
{
    const auto rows = table_->selectionModel()->selectedRows();
    return rows.isEmpty() ? -1 : rows.first().row();
}

////////////////////////////////////////////////////////////////////////////////
// the settings

SettingsDialog::SettingsDialog(const QString &game, QWidget *parent) :
    QDialog(parent),
    settings_(openSettings(game, this)),
    music_(new QSlider(Qt::Horizontal)),
    effects_(new QSlider(Qt::Horizontal)),
    mute_(new QCheckBox(tr("Mute everything (M)"))),
    updates_(new QCheckBox(tr("Look for a new version when the game starts"))),
    data_(new QLabel),
    builtIn_(new QPushButton(tr("Back to the built-in data"))),
    progress_(new QProgressBar),
    poll_(new QTimer(this))
{
    setWindowTitle(tr("Settings"));
    GameAudio& audio = GameAudio::instance();

    // the sound, changed as the sliders move
    for (auto slider : { music_, effects_ })
        slider->setRange(0, 100);
    music_->setValue(qRound(100 * audio.musicVolume()));
    effects_->setValue(qRound(100 * audio.effectsVolume()));
    mute_->setChecked(audio.muted());
    connect(music_, &QSlider::valueChanged, this, [this](int v)
    {
        GameAudio::instance().setMusicVolume(v / 100.0f);
        settings_->setValue(QStringLiteral("audio/music"), v);
    });
    connect(effects_, &QSlider::valueChanged, this, [this](int v)
    {
        GameAudio::instance().setEffectsVolume(v / 100.0f);
        GameAudio::instance().play(QStringLiteral("countdown"));
        settings_->setValue(QStringLiteral("audio/effects"), v);
    });
    connect(mute_, &QCheckBox::toggled, this, [this](bool on)
    {
        GameAudio::instance().setMuted(on);
        settings_->setValue(QStringLiteral("audio/muted"), on);
    });
    auto sound = new QGroupBox(tr("Sound"));
    auto soundLayout = new QFormLayout(sound);
    soundLayout->addRow(tr("Music"), music_);
    soundLayout->addRow(tr("Effects"), effects_);
    soundLayout->addRow(QString(), mute_);

    // a newer release, offered at start
    updates_->setChecked(settings_->value(QStringLiteral("updates/check"), true).toBool());
    connect(updates_, &QCheckBox::toggled, this, [this](bool on)
    {
        settings_->setValue(QStringLiteral("updates/check"), on);
    });
    auto updates = new QGroupBox(tr("Updates"));
    auto updatesLayout = new QVBoxLayout(updates);
    updatesLayout->addWidget(updates_);
    const QString version = QCoreApplication::applicationVersion();
    auto versionLabel = new QLabel(version.isEmpty() || version == QStringLiteral("0.0.0")
                                       ? tr("This build has no version number, so it never looks.")
                                       : tr("This is version %1.").arg(version));
    versionLabel->setObjectName(QStringLiteral("howToFooter"));
    updatesLayout->addWidget(versionLabel);

    // advanced: the data to play on
    auto load = new QPushButton(tr("Load raw data file…"));
    connect(load, &QPushButton::clicked, this, &SettingsDialog::loadFile);
    connect(builtIn_, &QPushButton::clicked, this, &SettingsDialog::useBuiltIn);
    data_->setWordWrap(true);
    progress_->setRange(0, 1000);
    progress_->setVisible(false);
    auto advanced = new QGroupBox(tr("Advanced — data"));
    auto advancedLayout = new QVBoxLayout(advanced);
    auto explain = new QLabel(tr("Play on a column of your own raw data: an ASCII file (CSV, "
                                 "tab- or space-separated) such as an eddy covariance export. "
                                 "The file is only read, never changed."));
    explain->setWordWrap(true);
    explain->setObjectName(QStringLiteral("howToFooter"));
    advancedLayout->addWidget(explain);
    advancedLayout->addWidget(data_);
    advancedLayout->addWidget(progress_);
    auto dataButtons = new QHBoxLayout;
    dataButtons->addWidget(load);
    dataButtons->addWidget(builtIn_);
    dataButtons->addStretch(1);
    advancedLayout->addLayout(dataButtons);

    auto close = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::accept);

    auto layout = new QVBoxLayout(this);
    layout->addWidget(sound);
    layout->addWidget(updates);
    layout->addWidget(advanced);
    layout->addStretch(1);
    layout->addWidget(close);

    poll_->setInterval(100);
    connect(poll_, &QTimer::timeout, this, &SettingsDialog::showProgress);
    connect(&GameData::instance(), &GameData::changed, this, &SettingsDialog::dataChanged);
    connect(&GameData::instance(), &GameData::failed, this, [this](const QString& error)
    {
        poll_->stop();
        progress_->setVisible(false);
        QMessageBox::warning(this, tr("Raw data"), tr("The column could not be read: %1").arg(error));
        dataChanged();
    });
    dataChanged();
    if (GameData::instance().loading())
        poll_->start();
    resize(42 * fontMetrics().averageCharWidth() * 2, sizeHint().height());
}

SettingsDialog::~SettingsDialog() = default;

void SettingsDialog::applySaved(const QString &game)
{
    std::unique_ptr<QSettings> s(openSettings(game));
    GameAudio& audio = GameAudio::instance();
    audio.setMusicVolume(s->value(QStringLiteral("audio/music"), qRound(100 * audio.musicVolume())).toInt() / 100.0f);
    audio.setEffectsVolume(s->value(QStringLiteral("audio/effects"), qRound(100 * audio.effectsVolume())).toInt() / 100.0f);
    audio.setMuted(s->value(QStringLiteral("audio/muted"), false).toBool());

    // the data file chosen last time, read again in the background if it is still there
    const QString path = s->value(QStringLiteral("data/path")).toString();
    const QString column = s->value(QStringLiteral("data/column")).toString();
    if (path.isEmpty() || column.isEmpty() || !QFileInfo::exists(path))
        return;
    const RawData::Inspection inspection = RawData::inspect(path, 50);
    for (const auto& c : inspection.columns)
    {
        if (c.name == column)
        {
            GameData::instance().load(path, inspection.format, c.index, c.name, c.unit);
            return;
        }
    }
}

bool SettingsDialog::checksForUpdates(const QString &game)
{
    std::unique_ptr<QSettings> s(openSettings(game));
    return s->value(QStringLiteral("updates/check"), true).toBool();
}

void SettingsDialog::loadFile()
{
    const QString start = settings_->value(QStringLiteral("data/lastDir")).toString();
    // open, never save: the file is read and nothing is written next to it
    const QString path = QFileDialog::getOpenFileName(this, tr("Raw data file"), start,
        tr("Raw data (*.csv *.txt *.dat *.asc *.tsv);;All files (*)"));
    if (path.isEmpty())
        return;
    settings_->setValue(QStringLiteral("data/lastDir"), QFileInfo(path).absolutePath());

    const RawData::Inspection inspection = RawData::inspect(path);
    if (!inspection.error.isEmpty())
    {
        QMessageBox::warning(this, tr("Raw data"), tr("%1 cannot be played on: %2")
                                                       .arg(QFileInfo(path).fileName(), inspection.error));
        return;
    }
    ColumnPicker picker(path, inspection, this);
    if (picker.exec() != QDialog::Accepted || picker.chosen() < 0)
        return;

    const auto& column = inspection.columns.at(picker.chosen());
    settings_->setValue(QStringLiteral("data/path"), path);
    settings_->setValue(QStringLiteral("data/column"), column.name);
    GameData::instance().load(path, inspection.format, column.index, column.name, column.unit);
    poll_->start();
    showProgress();
}

void SettingsDialog::useBuiltIn()
{
    settings_->remove(QStringLiteral("data/path"));
    settings_->remove(QStringLiteral("data/column"));
    GameData::instance().clear();
}

void SettingsDialog::showProgress()
{
    const bool loading = GameData::instance().loading();
    progress_->setVisible(loading);
    progress_->setValue(GameData::instance().progress());
    if (loading)
        data_->setText(tr("Reading the column…"));
    else
        poll_->stop();
}

void SettingsDialog::dataChanged()
{
    const GameData& data = GameData::instance();
    progress_->setVisible(data.loading());
    if (data.active())
        data_->setText(tr("Playing on: <b>%1</b> (%2 values)").arg(data.label().toHtmlEscaped())
                           .arg(data.values().size()));
    else
        data_->setText(tr("Playing on: the built-in, simulated data."));
    builtIn_->setEnabled(data.active());
}
