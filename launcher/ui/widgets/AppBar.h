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

#include <QWidget>

class QHBoxLayout;
class QLabel;

/// Bar at the top of a window. On macOS it replaces the title bar, so it can be used to move the window and leaves space for the window
/// buttons if it's in the top left corner.
class AppBar : public QWidget {
    Q_OBJECT
   public:
    explicit AppBar(QWidget* parent = nullptr);

    /// Whether the window buttons are on top of this bar
    void setHasWindowButtons(bool has);

    void setTitle(const QString& title);
    void setSubtitle(const QString& subtitle);

    /// Add a widget before the title
    void addLeadingWidget(QWidget* widget);
    /// Add a widget after the title
    void addWidget(QWidget* widget, int stretch = 0);
    void addStretch(int stretch = 1);
    /// Space between the content and the edges
    void setSideMargins(int left, int right);
    void setSeparatorVisible(bool visible);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

   protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void updateMargins();

    QHBoxLayout* m_layout;
    QWidget* m_titles = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_subtitle = nullptr;
    bool m_hasWindowButtons = false;
    bool m_separator = false;
    int m_leading = 0;
    int m_left = 20;
    int m_right = 16;
    QPoint m_pressed;
};
