/***************************************************************************
  gamedata.cpp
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

#include "gamedata.h"

#include <QFileInfo>
#include <QRandomGenerator>
#include <QThread>

#include <utility>

GameData& GameData::instance()
{
    static GameData data;
    return data;
}

QString GameData::label() const
{
    if (!active())
        return QString();
    QString text = fileName_ + QStringLiteral(" · ") + column_;
    if (!unit_.isEmpty())
        text += QLatin1Char(' ') + unit_;
    return text;
}

int GameData::randomStart(int length) const
{
    const int n = static_cast<int>(values_.size());
    if (n <= length)
        return 0;
    return static_cast<int>(QRandomGenerator::global()->bounded(n - length));
}

void GameData::load(const QString &path, const RawData::Format &format, int column,
                    const QString &columnName, const QString &unit)
{
    cancel();
    loading_ = true;
    progress_.store(0);
    auto cancelled = std::make_shared<std::atomic<bool>>(false);
    cancel_ = cancelled;

    // the reading, standardising and spike finding off the main thread
    struct Result
    {
        std::vector<float> values;
        std::vector<std::uint8_t> spikes;
        QString error;
        bool ok = false;
    };
    auto result = std::make_shared<Result>();
    QThread* thread = QThread::create([=]()
    {
        std::vector<float> raw;
        if (!RawData::readColumn(path, format, column, raw, &result->error, &progress_,
                                 cancelled.get()))
            return;
        result->values = RawData::standardised(raw);
        result->spikes = RawData::spikes(raw);
        result->ok = true;
    });
    connect(thread, &QThread::finished, this, [=]()
    {
        thread->deleteLater();
        if (cancelled->load())
            return;
        loading_ = false;
        if (!result->ok)
        {
            emit failed(result->error);
            return;
        }
        path_ = path;
        fileName_ = QFileInfo(path).fileName();
        column_ = columnName;
        unit_ = unit;
        values_ = std::move(result->values);
        spikes_ = std::move(result->spikes);
        emit changed();
    });
    thread->start();
}

void GameData::cancel()
{
    if (cancel_)
        cancel_->store(true);
    cancel_.reset();
    loading_ = false;
}

void GameData::clear()
{
    cancel();
    path_.clear();
    fileName_.clear();
    column_.clear();
    unit_.clear();
    values_.clear();
    spikes_.clear();
    emit changed();
}
