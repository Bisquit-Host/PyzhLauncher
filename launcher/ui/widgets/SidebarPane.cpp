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

#include "SidebarPane.h"

#include <QPainter>

#include "ui/themes/UiKit.h"

SidebarPane::SidebarPane(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
    setAttribute(Qt::WA_OpaquePaintEvent);
}

void SidebarPane::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    QPainter painter(this);
    const auto c = UiKit::colors(palette());
    painter.fillRect(rect(), c.sidebar);
    painter.fillRect(layoutDirection() == Qt::LeftToRight ? width() - 1 : 0, 0, 1, height(), c.border);
}
