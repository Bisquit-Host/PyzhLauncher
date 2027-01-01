// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2027 Pyzh Launcher Contributors
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "TextCache.h"

#include <QFontMetrics>
#include <QPainter>

void TextCache::setFonts(const QFont& base, const QFont& first, const QFont& second)
{
    m_initialized = true;
    m_base = base;
    m_fonts = { first, second };
    m_heights = { QFontMetrics(first).height(), QFontMetrics(second).height() };
    m_texts.clear();
}

void TextCache::draw(QPainter* painter, int font, const QString& text, const QRect& rect, Qt::LayoutDirection direction)
{
    if (text.isEmpty() || rect.width() <= 0) {
        return;
    }
    const Key key{ .text = text, .width = rect.width(), .font = font };
    auto* cached = m_texts.object(key);
    if (!cached) {
        cached = new QStaticText(QFontMetrics(m_fonts.at(font)).elidedText(text, Qt::ElideRight, rect.width()));
        cached->setTextFormat(Qt::PlainText);
        cached->setPerformanceHint(QStaticText::AggressiveCaching);
        QTextOption option;
        option.setWrapMode(QTextOption::NoWrap);
        option.setTextDirection(direction);
        cached->setTextOption(option);
        cached->prepare(painter->transform(), m_fonts.at(font));
        m_texts.insert(key, cached);
    }
    painter->setFont(m_fonts.at(font));
    const qreal x = direction == Qt::LeftToRight ? rect.left() : rect.right() + 1 - cached->size().width();
    painter->drawStaticText(QPointF(x, rect.top()), *cached);
}
