/***************************************************************************
  playerpicker.cpp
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

#include "playerpicker.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "scoreboard.h"

PlayerPicker::PlayerPicker(QWidget *parent) :
    QWidget(parent),
    name_(new QLineEdit),
    or_(new QLabel(tr("or choose a previous player:"))),
    previous_(new QComboBox)
{
    name_->setObjectName(QStringLiteral("playerName"));
    name_->setMaxLength(ScoreBoard::MAX_NAME);
    name_->setPlaceholderText(tr("Type your name"));
    QFont big = name_->font();
    big.setPointSizeF(1.25 * big.pointSizeF());
    name_->setFont(big);
    name_->setMinimumWidth(QFontMetrics(big).averageCharWidth() * (ScoreBoard::MAX_NAME + 6));
    name_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    QFont bold = or_->font();
    bold.setPointSizeF(1.15 * bold.pointSizeF());
    bold.setBold(true);
    or_->setFont(bold);
    previous_->setObjectName(QStringLiteral("previousPlayers"));
    previous_->setPlaceholderText(tr("Previous players…"));
    previous_->setMinimumContentsLength(ScoreBoard::MAX_NAME);
    previous_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);

    auto nameLabel = new QLabel(tr("Player:"));
    nameLabel->setFont(big);
    auto top = new QHBoxLayout;
    top->addStretch(1);
    top->addWidget(nameLabel);
    top->addWidget(name_);
    top->addStretch(1);
    auto bottom = new QHBoxLayout;
    bottom->addStretch(1);
    bottom->addWidget(or_);
    bottom->addWidget(previous_);
    bottom->addStretch(1);
    auto layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(fontMetrics().height() / 2);
    layout->addLayout(top);
    layout->addLayout(bottom);

    // the keyboard goes to the name
    setFocusProxy(name_);

    connect(name_, &QLineEdit::textChanged, this, [this](const QString& text)
    {
        showPicked();
        emit nameChanged(text);
    });
    connect(name_, &QLineEdit::returnPressed, this, &PlayerPicker::submitted);
    connect(previous_, &QComboBox::activated, this, [this](int index)
    {
        setName(previous_->itemText(index));
    });
    setPlayers({});
}

void PlayerPicker::setPlayers(const QStringList &names)
{
    {
        const QSignalBlocker block(previous_);
        previous_->clear();
        previous_->addItems(names);
    }
    // nothing to choose from: only the field
    or_->setVisible(!names.isEmpty());
    previous_->setVisible(!names.isEmpty());
    showPicked();
}

QStringList PlayerPicker::players() const
{
    QStringList names;
    for (int i = 0; i < previous_->count(); ++i)
        names << previous_->itemText(i);
    return names;
}

QString PlayerPicker::name() const
{
    return name_->text();
}

void PlayerPicker::setName(const QString &name)
{
    name_->setText(name);
}

// the list shows the player whose name is typed, whatever its case, or
// nobody
void PlayerPicker::showPicked()
{
    const QSignalBlocker block(previous_);
    const QString typed = ScoreBoard::normalise(name_->text());
    int found = -1;
    for (int i = 0; i < previous_->count() && !typed.isEmpty(); ++i)
    {
        if (previous_->itemText(i).compare(typed, Qt::CaseInsensitive) == 0)
        {
            found = i;
            break;
        }
    }
    previous_->setCurrentIndex(found);
}
