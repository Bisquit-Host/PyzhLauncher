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

#include <QColor>
#include <QIcon>
#include <QPalette>
#include <QRectF>
#include <QString>

class QPainter;

/// Colors, icons and shapes shared by the self-painted widgets and PyzhStyle.
/// Everything is derived from the palette, so it fits whatever theme is active.
namespace UiKit {

inline constexpr int s_radius = 7;
inline constexpr int s_cardRadius = 10;

struct Colors {
    QColor window;
    QColor surface;       ///< raised elements: cards, buttons
    QColor surfaceHover;  ///< surface below the mouse cursor
    QColor surfacePress;
    QColor border;
    QColor sidebar;
    QColor group;  ///< background of grouped content
    QColor text;
    QColor muted;  ///< secondary text
    QColor accent;
    QColor onAccent;  ///< text on top of the accent color
    QColor danger;
    bool dark;
};

Colors colors(const QPalette& palette);

/// Linear blend, 0 is all a and 1 is all b
QColor mix(const QColor& a, const QColor& b, qreal amount);
QColor withAlpha(QColor color, qreal alpha);
bool isDark(const QPalette& palette);

/// Monochrome interface icon that's always painted in a color fitting the current palette.
/// These don't come from the icon theme because the other themes don't have all of them.
QIcon icon(const QString& name);
QIcon icon(const QString& name, const QColor& color);

/// Icon of a mod or modpack with rounded corners, or a placeholder if there's none
void drawProjectIcon(QPainter* painter, const QRect& rect, const QIcon& icon, qreal radius, const QPalette& palette);

/// Pixel aligned rounded rectangle with an optional 1px border
void drawPanel(QPainter* painter, const QRectF& rect, qreal radius, const QColor& fill, const QColor& border = {});

}  // namespace UiKit
