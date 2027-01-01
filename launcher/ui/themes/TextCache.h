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

#pragma once

#include <QCache>
#include <QFont>
#include <QRect>
#include <QStaticText>
#include <array>

class QPainter;

/// Single lines of text that are painted again and again, like the ones in a list.
/// Shortening a text and turning it into glyphs takes a lot longer than painting them.
class TextCache {
   public:
    bool hasFonts(const QFont& base) const { return m_initialized && m_base == base; }
    /// Forgets everything. The other fonts have to be derived from the base font.
    void setFonts(const QFont& base, const QFont& first, const QFont& second);
    int lineHeight(int font) const { return m_heights.at(font); }

    /// Paints with the current pen, vertically at the top of the rectangle. The text is elided if it's too long.
    void draw(QPainter* painter, int font, const QString& text, const QRect& rect, Qt::LayoutDirection direction);

   private:
    struct Key {
        QString text;
        int width;
        int font;
        bool operator==(const Key&) const = default;
    };
    friend size_t qHash(const Key& key, size_t seed) { return qHashMulti(seed, key.text, key.width, key.font); }

    bool m_initialized = false;
    QFont m_base;
    std::array<QFont, 2> m_fonts;
    std::array<int, 2> m_heights{};
    QCache<Key, QStaticText> m_texts{ 1500 };
};
