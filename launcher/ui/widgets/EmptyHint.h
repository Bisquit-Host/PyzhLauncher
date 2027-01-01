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

#include <QAbstractItemView>
#include <QEvent>
#include <QObject>
#include <QPainter>

#include "ui/themes/UiKit.h"

/// Text in the middle of a list while there's nothing in it
class EmptyHint : public QObject {
    Q_OBJECT
   public:
    EmptyHint(QAbstractItemView* view, QString title, QString text = {})
        : QObject(view), m_view(view), m_title(std::move(title)), m_text(std::move(text))
    {
        view->viewport()->installEventFilter(this);
    }

    void setText(const QString& title, const QString& text = {})
    {
        m_title = title;
        m_text = text;
        m_view->viewport()->update();
    }

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        // after the view is done, it may paint a background
        if (event->type() == QEvent::Paint && !m_painting && m_view->model() && m_view->model()->rowCount(m_view->rootIndex()) == 0) {
            m_painting = true;
            QCoreApplication::sendEvent(watched, event);
            m_painting = false;
            paint();
            return true;
        }
        return QObject::eventFilter(watched, event);
    }

   private:
    void paint() const
    {
        auto* viewport = m_view->viewport();
        QPainter painter(viewport);
        const auto c = UiKit::colors(m_view->palette());
        const QRect area = viewport->rect().adjusted(24, 0, -24, 0);
        const int middle = area.center().y();
        QFont font = m_view->font();
        font.setWeight(QFont::DemiBold);
        painter.setFont(font);
        painter.setPen(UiKit::mix(c.text, c.window, 0.25));
        painter.drawText(QRect(area.left(), 0, area.width(), middle), Qt::AlignHCenter | Qt::AlignBottom | Qt::TextWordWrap, m_title);
        painter.setFont(m_view->font());
        painter.setPen(c.muted);
        painter.drawText(QRect(area.left(), middle + 4, area.width(), area.height() - middle - 4),
                         Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_text);
    }

    QAbstractItemView* m_view;
    QString m_title;
    QString m_text;
    bool m_painting = false;
};
