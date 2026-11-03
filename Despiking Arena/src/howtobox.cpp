/***************************************************************************
  howtobox.cpp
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

#include "howtobox.h"

#include <QGridLayout>
#include <QLabel>

namespace {

QLabel* label(const QString& text, Qt::Alignment alignment)
{
    auto l = new QLabel(text);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    l->setAlignment(alignment);
    return l;
}

} // namespace

HowToBox::HowToBox(QWidget *parent) :
    QFrame(parent),
    grid_(new QGridLayout(this))
{
    setObjectName(QStringLiteral("howTo"));
    const int gap = fontMetrics().height();
    grid_->setContentsMargins(gap, gap * 2 / 3, gap, gap * 2 / 3);
    grid_->setHorizontalSpacing(gap);
    grid_->setVerticalSpacing(gap / 3);
    // the actions take what they need, the explanations the rest
    grid_->setColumnStretch(0, 0);
    grid_->setColumnStretch(1, 1);
}

void HowToBox::setContent(const QString &title, const QString &goal, const QList<Row> &rows,
                          const QString &footer)
{
    while (QLayoutItem* item = grid_->takeAt(0))
    {
        delete item->widget();
        delete item;
    }

    int line = 0;
    auto heading = label(title, Qt::AlignCenter);
    QFont headingFont = heading->font();
    headingFont.setBold(true);
    headingFont.setPointSizeF(headingFont.pointSizeF() * 1.25);
    heading->setFont(headingFont);
    grid_->addWidget(heading, line++, 0, 1, 2);

    auto goalLabel = label(goal, Qt::AlignCenter);
    grid_->addWidget(goalLabel, line++, 0, 1, 2);
    grid_->setRowMinimumHeight(line++, fontMetrics().height() / 2);

    for (const auto& row : rows)
    {
        auto action = label(row.action, Qt::AlignRight | Qt::AlignTop);
        QFont bold = action->font();
        bold.setBold(true);
        action->setFont(bold);
        action->setWordWrap(false);
        grid_->addWidget(action, line, 0);
        grid_->addWidget(label(row.how, Qt::AlignLeft | Qt::AlignTop), line, 1);
        ++line;
    }

    grid_->setRowMinimumHeight(line++, fontMetrics().height() / 2);
    auto footerLabel = label(footer, Qt::AlignCenter);
    footerLabel->setObjectName(QStringLiteral("howToFooter"));
    grid_->addWidget(footerLabel, line, 0, 1, 2);
}
