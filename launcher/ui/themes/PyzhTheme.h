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

#include <QMap>
#include <QPalette>
#include <cstdint>

#include "MessageLevel.h"

struct LogColors {
    QMap<MessageLevel, QColor> background;
    QMap<MessageLevel, QColor> foreground;
};

/// Colors of the interface
namespace PyzhTheme {

enum class Appearance : std::uint8_t { System, Light, Dark };

/// Whether the given appearance is currently dark
bool isDark(Appearance appearance);
QPalette palette(bool dark);
LogColors logColors(const QPalette& palette);

/// Set style and colors of the application
void apply(Appearance appearance);

}  // namespace PyzhTheme
