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
    // the pictures and actions take what they need, the explanations the rest
    grid_->setColumnStretch(0, 0);
    grid_->setColumnStretch(1, 1);
    grid_->setColumnStretch(2, 0);
    grid_->setColumnStretch(3, 1);
}

int HowToBox::iconSize() const
{
    return fontMetrics().height() * 2;
}

void HowToBox::setContent(const QString &title, const QString &goal, const QList<Row> &rows,
                          const QString &footer)
{
    while (QLayoutItem* item = grid_->takeAt(0))
    {
        delete item->widget();
        delete item;
    }

    // four columns: the actions (or a picture) and what they do, and a
    // second picture and its words, so that things with a picture go two
    // to a line; the rest span the three on the right
    const int wide = 3;
    int line = 0;
    auto heading = label(title, Qt::AlignCenter);
    QFont headingFont = heading->font();
    headingFont.setBold(true);
    headingFont.setPointSizeF(headingFont.pointSizeF() * 1.25);
    heading->setFont(headingFont);
    grid_->addWidget(heading, line++, 0, 1, wide + 1);

    auto goalLabel = label(goal, Qt::AlignCenter);
    grid_->addWidget(goalLabel, line++, 0, 1, wide + 1);
    grid_->setRowMinimumHeight(line++, fontMetrics().height() / 2);

    int pair = 0;   // a thing with a picture waiting for its neighbour
    for (const auto& row : rows)
    {
        if (row.icon.isNull())
        {
            if (pair)
            {
                ++line;
                pair = 0;
            }
            auto action = label(row.action, Qt::AlignRight | Qt::AlignTop);
            QFont bold = action->font();
            bold.setBold(true);
            action->setFont(bold);
            action->setWordWrap(false);
            grid_->addWidget(action, line, 0);
            grid_->addWidget(label(row.how, Qt::AlignLeft | Qt::AlignTop), line, 1, 1, wide);
            ++line;
            continue;
        }

        auto picture = new QLabel;
        picture->setPixmap(row.icon);
        picture->setObjectName(QStringLiteral("howToIcon"));
        auto words = new QLabel(QStringLiteral("<b>%1</b>&nbsp;&nbsp;%2")
                                    .arg(row.action.toHtmlEscaped(), row.how.toHtmlEscaped()));
        words->setTextFormat(Qt::RichText);
        words->setWordWrap(true);
        words->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        grid_->addWidget(picture, line, 2 * pair, Qt::AlignRight | Qt::AlignVCenter);
        grid_->addWidget(words, line, 2 * pair + 1);
        pair = 1 - pair;
        if (pair == 0)
            ++line;
    }
    if (pair)
        ++line;

    grid_->setRowMinimumHeight(line++, fontMetrics().height() / 2);
    auto footerLabel = label(footer, Qt::AlignCenter);
    footerLabel->setObjectName(QStringLiteral("howToFooter"));
    grid_->addWidget(footerLabel, line, 0, 1, wide + 1);
}
