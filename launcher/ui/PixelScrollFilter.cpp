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

#include "PixelScrollFilter.h"

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QSlider>
#include <QWheelEvent>

namespace {

/// The scroll area that a widget is a direct part of
QAbstractScrollArea* areaOf(QWidget* widget)
{
    if (auto* area = qobject_cast<QAbstractScrollArea*>(widget)) {
        return area;
    }
    auto* area = qobject_cast<QAbstractScrollArea*>(widget->parentWidget());
    if (area && area->viewport() == widget) {
        return area;
    }
    if (qobject_cast<QScrollBar*>(widget) && widget->parentWidget()) {
        area = qobject_cast<QAbstractScrollArea*>(widget->parentWidget()->parentWidget());
        return area && (area->verticalScrollBar() == widget || area->horizontalScrollBar() == widget) ? area : nullptr;
    }
    return nullptr;
}

/// Some can only show whole lines or items, a distance in pixels has no meaning for their scroll bars
bool scrollsByPixels(const QAbstractScrollArea* area)
{
    if (const auto* view = qobject_cast<const QAbstractItemView*>(area)) {
        return view->verticalScrollMode() == QAbstractItemView::ScrollPerPixel;
    }
    return !qobject_cast<const QPlainTextEdit*>(area);
}

bool moveBy(QScrollBar* bar, int distance)
{
    const int before = bar->value();
    bar->setValue(before + distance);
    return bar->value() != before;
}

}  // namespace

bool PixelScrollFilter::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() != QEvent::Wheel || !watched->isWidgetType()) {
        return false;
    }
    auto* widget = static_cast<QWidget*>(watched);
    auto* wheel = static_cast<QWheelEvent*>(event);

    // The page below should move, instead of changing the value of a control that happens to be below the cursor
    if (qobject_cast<QComboBox*>(widget) || qobject_cast<QAbstractSpinBox*>(widget) || qobject_cast<QSlider*>(widget)) {
        wheel->ignore();
        return true;
    }

    if (wheel->phase() == Qt::NoScrollPhase || wheel->modifiers().testFlag(Qt::ControlModifier)) {
        return false;
    }
    auto* area = areaOf(widget);
    if (!area || !scrollsByPixels(area)) {
        return false;
    }

    if (wheel->phase() == Qt::ScrollBegin) {
        m_scrolled = nullptr;
    }
    const QPoint delta = wheel->pixelDelta();
    if (!m_scrolled || m_scrolled == area) {
        const bool horizontal = moveBy(area->horizontalScrollBar(), area->isRightToLeft() ? delta.x() : -delta.x());
        const bool vertical = moveBy(area->verticalScrollBar(), -delta.y());
        if (horizontal || vertical) {
            m_scrolled = area;
        }
    }
    // Qt offers it to the parents if it's ignored
    wheel->setAccepted(m_scrolled == area || delta.isNull());
    if (wheel->phase() == Qt::ScrollEnd) {
        m_scrolled = nullptr;
    }
    return true;
}
