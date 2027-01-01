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

#include "MacWindow.h"

// see MacWindow.mm for the actual implementation
#ifndef Q_OS_MACOS

namespace MacWindow {

bool setUnifiedTitleBar([[maybe_unused]] QWidget* window)
{
    return false;
}
bool hasUnifiedTitleBar([[maybe_unused]] const QWidget* window)
{
    return false;
}
int titleBarHeight([[maybe_unused]] const QWidget* window)
{
    return 0;
}
int windowButtonsWidth([[maybe_unused]] const QWidget* window)
{
    return 0;
}
void titleBarDoubleClicked([[maybe_unused]] QWidget* window) {}
void setWindowMenu([[maybe_unused]] QMenu* menu) {}
void bringAllToFront() {}
std::optional<QColor> accentColor()
{
    return {};
}
bool reduceMotion()
{
    return false;
}
bool overlayScrollBars()
{
    return false;
}

}  // namespace MacWindow

#endif
