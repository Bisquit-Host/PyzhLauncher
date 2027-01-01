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
#include <QTimer>

class QScrollBar;
class QVariantAnimation;

/// Shows a scroll bar only while it's needed, on systems where that's how they work
class ScrollBarFader : public QObject {
    Q_OBJECT
   public:
    explicit ScrollBarFader(QScrollBar* bar);

    static ScrollBarFader* of(const QWidget* bar);
    qreal opacity() const { return m_opacity; }

    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void flash();
    void setOpacity(qreal opacity);

    QScrollBar* m_bar;
    qreal m_opacity = 0;
    QTimer m_hideTimer;
    QVariantAnimation* m_animation;
};
