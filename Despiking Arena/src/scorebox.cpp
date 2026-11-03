/***************************************************************************
  scorebox.cpp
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

#include "scorebox.h"

#include <QGridLayout>
#include <QLabel>

ScoreBox::ScoreBox(QWidget *parent) :
    QFrame(parent),
    grid_(new QGridLayout(this))
{
    setObjectName(QStringLiteral("howTo"));
    const int gap = fontMetrics().height();
    grid_->setContentsMargins(gap, gap * 2 / 3, gap, gap * 2 / 3);
    grid_->setHorizontalSpacing(gap * 2 / 3);
    grid_->setVerticalSpacing(gap / 4);
    grid_->setColumnStretch(1, 1);
    setEntries({});
}

void ScoreBox::setEntries(const QList<ScoreBoard::Entry> &entries, const QString &highlight)
{
    while (QLayoutItem* item = grid_->takeAt(0))
    {
        delete item->widget();
        delete item;
    }

    auto heading = new QLabel(tr("Top 10"));
    QFont headingFont = heading->font();
    headingFont.setBold(true);
    headingFont.setPointSizeF(headingFont.pointSizeF() * 1.25);
    heading->setFont(headingFont);
    heading->setAlignment(Qt::AlignCenter);
    grid_->addWidget(heading, 0, 0, 1, 4);

    if (entries.isEmpty())
    {
        auto none = new QLabel(tr("No scores yet: be the first!"));
        none->setAlignment(Qt::AlignCenter);
        none->setObjectName(QStringLiteral("howToFooter"));
        grid_->addWidget(none, 1, 0, 1, 4);
        return;
    }

    for (int i = 0; i < entries.size(); ++i)
    {
        const auto& e = entries.at(i);
        const bool mine = !highlight.isEmpty() && e.id == highlight;
        const QStringList cells { QStringLiteral("%1.").arg(i + 1), e.name,
                                  QString::number(e.score), e.detail };
        for (int column = 0; column < cells.size(); ++column)
        {
            auto label = new QLabel(cells.at(column));
            label->setTextFormat(Qt::PlainText);
            label->setAlignment((column == 0 || column == 2 ? Qt::AlignRight : Qt::AlignLeft)
                                | Qt::AlignVCenter);
            if (mine)
            {
                QFont bold = label->font();
                bold.setBold(true);
                label->setFont(bold);
                // the run just played, picked out in amber
                label->setStyleSheet(QStringLiteral("color: #f5b931;"));
            }
            else if (column == 3)
            {
                label->setObjectName(QStringLiteral("howToFooter"));
            }
            grid_->addWidget(label, i + 1, column);
        }
    }
}
