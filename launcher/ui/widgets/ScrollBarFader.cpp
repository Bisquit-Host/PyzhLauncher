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

#include "ScrollBarFader.h"

#include <QAbstractScrollArea>
#include <QEvent>
#include <QScrollBar>
#include <QVariantAnimation>

ScrollBarFader::ScrollBarFader(QScrollBar* bar) : QObject(bar), m_bar(bar), m_animation(new QVariantAnimation(this))
{
    bar->installEventFilter(this);
    m_hideTimer.setSingleShot(true);
    m_hideTimer.setInterval(700);
    m_animation->setDuration(220);
    connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) { setOpacity(value.toReal()); });
    connect(&m_hideTimer, &QTimer::timeout, this, [this] {
        if (m_bar->underMouse() || m_bar->isSliderDown()) {
            m_hideTimer.start();
            return;
        }
        m_animation->setStartValue(m_opacity);
        m_animation->setEndValue(0.0);
        m_animation->start();
    });
    connect(bar, &QScrollBar::valueChanged, this, &ScrollBarFader::flash);
    setOpacity(0);
}

ScrollBarFader* ScrollBarFader::of(const QWidget* bar)
{
    return bar ? bar->findChild<ScrollBarFader*>(Qt::FindDirectChildrenOnly) : nullptr;
}

void ScrollBarFader::flash()
{
    m_animation->stop();
    setOpacity(1);
    m_hideTimer.start();
}

void ScrollBarFader::setOpacity(qreal opacity)
{
    m_opacity = opacity;
    // Clicks go to the content while it can't be seen
    const bool hidden = opacity <= 0;
    m_bar->setAttribute(Qt::WA_TransparentForMouseEvents, hidden);
    if (auto* container = m_bar->parentWidget(); container && !qobject_cast<QAbstractScrollArea*>(container)) {
        container->setAttribute(Qt::WA_TransparentForMouseEvents, hidden);
    }
    m_bar->update();
}

bool ScrollBarFader::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Show) {
        flash();  // hints at there being more
    }
    return QObject::eventFilter(watched, event);
}
