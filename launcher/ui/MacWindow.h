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
#include <QtGlobal>
#include <optional>

class QMenu;
class QWidget;

/// Integration with the native window on macOS. Everything in here does nothing on other systems.
namespace MacWindow {

/// Let the window's content extend below the title bar, so that an AppBar can take its place. Has to be called before the window is shown.
/// Returns false if that isn't possible and the regular title bar stays.
bool setUnifiedTitleBar(QWidget* window);
bool hasUnifiedTitleBar(const QWidget* window);

/// Height of the area that's shared with the window buttons
int titleBarHeight(const QWidget* window);
/// Space that's taken up by the window buttons, starting from the left edge
int windowButtonsWidth(const QWidget* window);
/// Do whatever is configured in the system settings for double-clicking a title bar
void titleBarDoubleClicked(QWidget* window);

/// The system adds the list of open windows to this menu
void setWindowMenu(QMenu* menu);
void bringAllToFront();

std::optional<QColor> accentColor();
bool reduceMotion();
/// Whether scroll bars are only shown while scrolling, on top of the content
bool overlayScrollBars();

}  // namespace MacWindow
