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

#include <QObject>
#include <QPointer>

class QAbstractScrollArea;

/// Makes scroll areas move by as many pixels as the system says when scrolling with a trackpad.
///
/// macOS takes care of the acceleration and momentum, and Qt of which widget a gesture belongs to. All that's missing is that Qt's scroll
/// bars ignore the distance in pixels, and use a number of steps instead. Everything that doesn't come with such a distance, like the
/// events of a regular mouse wheel, is left to Qt.
class PixelScrollFilter : public QObject {
    Q_OBJECT
   public:
    using QObject::QObject;

    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    /// What the current gesture has scrolled. Like in native apps, it doesn't continue with something else after reaching the end.
    QPointer<QAbstractScrollArea> m_scrolled;
};
