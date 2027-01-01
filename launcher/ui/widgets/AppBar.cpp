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

#include "AppBar.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QVBoxLayout>
#include <QWindow>

#include "ui/MacWindow.h"
#include "ui/themes/UiKit.h"

AppBar::AppBar(QWidget* parent) : QWidget(parent), m_layout(new QHBoxLayout(this))
{
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
    m_layout->setSpacing(8);
    updateMargins();
    if (parent) {
        parent->window()->installEventFilter(this);
    }
}

void AppBar::setHasWindowButtons(bool has)
{
    m_hasWindowButtons = has;
    updateMargins();
}

void AppBar::setSideMargins(int left, int right)
{
    m_left = left;
    m_right = right;
    updateMargins();
}

void AppBar::setSeparatorVisible(bool visible)
{
    m_separator = visible;
    update();
}

void AppBar::updateMargins()
{
    const int buttons = m_hasWindowButtons ? MacWindow::windowButtonsWidth(window()) : 0;
    m_layout->setContentsMargins(qMax(m_left, buttons), 0, m_right, 0);
    updateGeometry();
}

void AppBar::setTitle(const QString& title)
{
    if (!m_titles) {
        m_titles = new QWidget(this);
        // clicks on it should move the window
        m_titles->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_titles->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        auto* layout = new QVBoxLayout(m_titles);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        m_title = new QLabel(m_titles);
        m_title->setTextFormat(Qt::PlainText);
        QFont font = m_title->font();
        font.setPointSizeF(font.pointSizeF() + 2);
        font.setWeight(QFont::DemiBold);
        m_title->setFont(font);
        m_subtitle = new QLabel(m_titles);
        m_subtitle->setTextFormat(Qt::PlainText);
        m_subtitle->setForegroundRole(QPalette::PlaceholderText);
        font = m_subtitle->font();
        font.setPointSizeF(font.pointSizeF() - 2);
        m_subtitle->setFont(font);
        m_subtitle->hide();
        layout->addStretch();
        layout->addWidget(m_title);
        layout->addWidget(m_subtitle);
        layout->addStretch();
        m_layout->insertWidget(m_leading, m_titles, 1);
    }
    m_title->setText(title);
}

void AppBar::setSubtitle(const QString& subtitle)
{
    if (m_subtitle) {
        m_subtitle->setText(subtitle);
        m_subtitle->setVisible(!subtitle.isEmpty());
    }
}

void AppBar::addLeadingWidget(QWidget* widget)
{
    m_layout->insertWidget(m_leading++, widget, 0, Qt::AlignVCenter);
}

void AppBar::addWidget(QWidget* widget, int stretch)
{
    m_layout->addWidget(widget, stretch, Qt::AlignVCenter);
}

void AppBar::addStretch(int stretch)
{
    m_layout->addStretch(stretch);
}

QSize AppBar::sizeHint() const
{
    const int height = MacWindow::titleBarHeight(window());
    return { m_layout->sizeHint().width(), height > 0 ? height : 52 };
}

QSize AppBar::minimumSizeHint() const
{
    return { m_layout->minimumSize().width(), sizeHint().height() };
}

bool AppBar::event(QEvent* event)
{
    if (event->type() == QEvent::ParentChange || event->type() == QEvent::Show) {
        updateMargins();
    }
    return QWidget::event(event);
}

bool AppBar::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::WindowStateChange || event->type() == QEvent::Show) {
        updateMargins();  // no window buttons in full screen
    }
    return QWidget::eventFilter(watched, event);
}

void AppBar::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    if (m_separator) {
        QPainter painter(this);
        painter.fillRect(0, height() - 1, width(), 1, UiKit::colors(palette()).border);
    }
}

void AppBar::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && MacWindow::hasUnifiedTitleBar(window())) {
        m_pressed = event->globalPosition().toPoint();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void AppBar::mouseMoveEvent(QMouseEvent* event)
{
    if (!m_pressed.isNull() && (event->buttons() & Qt::LeftButton)) {
        if ((event->globalPosition().toPoint() - m_pressed).manhattanLength() > 2) {
            m_pressed = {};
            if (auto* handle = window()->windowHandle()) {
                handle->startSystemMove();
            }
        }
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void AppBar::mouseDoubleClickEvent(QMouseEvent* event)
{
    m_pressed = {};
    if (event->button() == Qt::LeftButton && MacWindow::hasUnifiedTitleBar(window())) {
        MacWindow::titleBarDoubleClicked(window());
        event->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(event);
}
