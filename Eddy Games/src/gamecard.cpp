/***************************************************************************
  gamecard.cpp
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

#include "gamecard.h"

#include <QPainter>
#include <QPainterPath>

namespace {

const QColor AMBER(245, 185, 49);
const QColor LINE_GREY(58, 63, 72);
const QColor TEXT(225, 228, 232);
const QColor DIM_TEXT(154, 163, 173);
const int RADIUS = 10;
const int FRAME = 3;

} // namespace

GameCard::GameCard(const QString &name, const QString &title, const QString &line,
                   const QString &picture, QWidget *parent) :
    QAbstractButton(parent),
    name_(name),
    line_(line),
    picture_(picture)
{
    setText(title);
    setAccessibleDescription(line);
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::PointingHandCursor);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
}

QFont GameCard::titleFont() const
{
    QFont big = font();
    big.setPointSizeF(1.7 * big.pointSizeF());
    big.setBold(true);
    return big;
}

int GameCard::margin() const
{
    return fontMetrics().height() * 3 / 4;
}

int GameCard::textHeight(int width) const
{
    const QRect room(0, 0, width - 2 * margin(), 10000);
    return 3 * margin() + QFontMetrics(titleFont()).height()
         + fontMetrics().boundingRect(room, Qt::AlignHCenter | Qt::TextWordWrap, line_).height();
}

QSize GameCard::sizeHint() const
{
    const int width = 26 * fontMetrics().height();
    return QSize(width, heightForWidth(width));
}

int GameCard::heightForWidth(int width) const
{
    return width * picture_.height() / std::max(picture_.width(), 1) + textHeight(width);
}

void GameCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const bool lit = isEnabled() && (hasFocus() || underMouse());

    const QRectF frame = QRectF(rect()).adjusted(FRAME / 2.0, FRAME / 2.0, -FRAME / 2.0, -FRAME / 2.0);
    QPainterPath outline;
    outline.addRoundedRect(frame, RADIUS, RADIUS);
    p.fillPath(outline, isDown() ? QColor(52, 48, 38) : lit ? QColor(42, 42, 42) : QColor(33, 35, 41));

    // the picture across the top, and the words under it
    const QRectF top(0, 0, width(), width() * picture_.height() / std::max(picture_.width(), 1));
    p.save();
    p.setClipPath(outline);
    p.setOpacity(isEnabled() ? 1.0 : 0.3);
    p.drawPixmap(top, picture_, QRectF(picture_.rect()));
    p.restore();

    QRect words(margin(), qRound(top.bottom()) + margin(), width() - 2 * margin(), 0);
    words.setHeight(QFontMetrics(titleFont()).height());
    p.setFont(titleFont());
    p.setPen(!isEnabled() ? DIM_TEXT : lit ? AMBER : TEXT);
    p.drawText(words, Qt::AlignCenter, text());
    words.translate(0, words.height() + margin() / 2);
    words.setBottom(height());
    p.setFont(font());
    p.setPen(DIM_TEXT);
    p.drawText(words, Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, line_);

    p.setPen(QPen(lit ? AMBER : LINE_GREY, FRAME));
    p.setBrush(Qt::NoBrush);
    p.drawPath(outline);
}

void GameCard::enterEvent(QEnterEvent *event)
{
    QAbstractButton::enterEvent(event);
    // one card lit at a time, whether by the mouse or the keyboard
    if (isEnabled())
        setFocus(Qt::MouseFocusReason);
    update();
}

void GameCard::leaveEvent(QEvent *event)
{
    QAbstractButton::leaveEvent(event);
    update();
}
