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

class QMainWindow;
class QMenu;
class QMenuBar;

/// Menus and shortcuts that every window is supposed to have on macOS
namespace StandardMenus {

/// Undo, cut, copy, paste and so on for whatever has the focus
void addEditActions(QMenu* menu);
/// Minimize, zoom, full screen and the list of windows
QMenu* createWindowMenu(QMainWindow* window);

/// Give a secondary window its own menu bar. Does nothing on other systems, where menu bars are part of the window.
/// The returned menu is for actions specific to the window. It's null if there's no menu bar.
QMenu* install(QMainWindow* window, const char* fileMenuTitle);

}  // namespace StandardMenus
