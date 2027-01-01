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

#include "FlatButton.h"

#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QStyle>

#include "ui/themes/UiKit.h"

namespace {
constexpr int s_iconSpacing = 9;
constexpr int s_menuWidth = 28;

int paddingFor(FlatButton::Kind kind)
{
    return kind == FlatButton::Kind::Nav ? 10 : 14;
}
}  // namespace

FlatButton::FlatButton(Kind kind, QWidget* parent) : QAbstractButton(parent), m_kind(kind)
{
    setAttribute(Qt::WA_Hover);
    setMouseTracking(true);
    setFocusPolicy(Qt::TabFocus);
    setIconSize({ 18, 18 });
    setSizePolicy(kind == Kind::Nav ? QSizePolicy::Expanding : QSizePolicy::Preferred, QSizePolicy::Fixed);
}

FlatButton::FlatButton(Kind kind, const QString& iconName, const QString& text, QWidget* parent) : FlatButton(kind, parent)
{
    m_iconName = iconName;
    setText(text);
}

void FlatButton::setIconName(const QString& name)
{
    m_iconName = name;
    updateGeometry();
    update();
}

void FlatButton::setTrailingText(const QString& text)
{
    if (m_trailingText != text) {
        m_trailingText = text;
        updateGeometry();
        update();
    }
}

void FlatButton::setMenu(QMenu* menu, bool split)
{
    m_menu = menu;
    m_split = split;
    updateGeometry();
    update();
}

void FlatButton::setDanger(bool danger)
{
    m_danger = danger;
    update();
}

QSize FlatButton::sizeHint() const
{
    const auto metrics = fontMetrics();
    int width = 2 * paddingFor(m_kind);
    const bool hasIcon = !m_iconName.isEmpty() || !icon().isNull();
    if (hasIcon) {
        width += iconSize().width();
    }
    if (!text().isEmpty()) {
        width += metrics.boundingRect(QRect(), Qt::TextShowMnemonic, text()).width() + 2 + (hasIcon ? s_iconSpacing : 0);
    } else {
        width -= paddingFor(m_kind) / 2;
    }
    if (!m_trailingText.isEmpty()) {
        width += metrics.horizontalAdvance(m_trailingText) + s_iconSpacing;
    }
    if (m_menu && m_split) {
        width += s_menuWidth;
    }
    return { width, qMax(32, metrics.height() + 14) };
}

QSize FlatButton::minimumSizeHint() const
{
    // text gets elided if there's not enough space
    return { qMin(sizeHint().width(), 2 * paddingFor(m_kind) + iconSize().width()), sizeHint().height() };
}

QRect FlatButton::menuRect() const
{
    if (!m_menu || !m_split) {
        return {};
    }
    return QStyle::visualRect(layoutDirection(), rect(), QRect(width() - s_menuWidth, 0, s_menuWidth, height()));
}

void FlatButton::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto c = UiKit::colors(palette());
    const bool hovered = isEnabled() && underMouse();
    const bool pressed = isEnabled() && (isDown() || (m_menu && m_menu->isVisible()));

    QColor fill;
    QColor border;
    QColor foreground = c.text;
    switch (m_kind) {
        case Kind::Primary:
            // gray in inactive windows, like native buttons
            fill = isActiveWindow() ? c.accent : c.surfaceHover;
            foreground = isActiveWindow() ? c.onAccent : c.text;
            if (pressed) {
                fill = UiKit::mix(fill, Qt::black, 0.12);
            } else if (hovered) {
                fill = UiKit::mix(fill, Qt::white, 0.10);
            }
            break;
        case Kind::Secondary:
            fill = pressed ? c.surfacePress : (hovered ? c.surfaceHover : c.surface);
            break;
        case Kind::Ghost:
        case Kind::Nav:
            if (isChecked()) {
                fill = UiKit::withAlpha(c.text, hovered ? 0.13 : 0.10);
            } else if (hovered || pressed) {
                fill = UiKit::withAlpha(c.text, pressed ? 0.10 : 0.06);
            } else {
                foreground = m_kind == Kind::Nav ? UiKit::mix(c.text, c.window, 0.18) : c.text;
            }
            break;
    }
    if (m_danger) {
        foreground = c.danger;
    }
    if (!isEnabled()) {
        painter.setOpacity(0.45);
    }
    if (fill.isValid()) {
        UiKit::drawPanel(&painter, rect(), UiKit::s_radius, fill, border);
    }
    if (hasFocus()) {
        painter.setPen(QPen(filled() ? c.text : c.accent, 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.75, 0.75, -0.75, -0.75), UiKit::s_radius, UiKit::s_radius);
    }

    QRect content = rect().adjusted(paddingFor(m_kind), 0, -paddingFor(m_kind), 0);
    if (m_menu && m_split) {
        content.setRight(width() - s_menuWidth - paddingFor(m_kind) - 1);
        const QRect menu = menuRect();
        painter.setPen(UiKit::withAlpha(foreground, 0.25));
        const int x = layoutDirection() == Qt::LeftToRight ? menu.left() : menu.right();
        painter.drawLine(x, 8, x, height() - 9);
        QRect arrow(0, 0, 14, 14);
        arrow.moveCenter(menu.center());
        UiKit::icon(QStringLiteral("chevron-down"), UiKit::withAlpha(foreground, m_menuHovered ? 1.0 : 0.75)).paint(&painter, arrow);
    }

    const auto metrics = fontMetrics();
    if (!m_trailingText.isEmpty()) {
        const int width = metrics.horizontalAdvance(m_trailingText);
        const QRect trailing(content.right() - width + 1, content.top(), width, content.height());
        painter.setPen(UiKit::mix(c.muted, c.window, 0.15));
        painter.drawText(QStyle::visualRect(layoutDirection(), rect(), trailing), Qt::AlignCenter, m_trailingText);
        content.setRight(trailing.left() - s_iconSpacing);
    }

    const bool hasIcon = !m_iconName.isEmpty() || !icon().isNull();
    const int textWidth = text().isEmpty() ? 0 : metrics.boundingRect(QRect(), Qt::TextShowMnemonic, text()).width() + 2;
    const int iconWidth = hasIcon ? iconSize().width() + (textWidth > 0 ? s_iconSpacing : 0) : 0;
    if (m_kind != Kind::Nav && iconWidth + textWidth < content.width()) {
        const int space = content.width() - iconWidth - textWidth;
        content.adjust(space / 2, 0, -(space - space / 2), 0);
    } else if (textWidth == 0) {
        content = rect().adjusted((width() - iconWidth) / 2, 0, 0, 0);
    }
    if (hasIcon) {
        const QRect iconRect(content.left(), (height() - iconSize().height()) / 2, iconSize().width(), iconSize().height());
        const QRect target = QStyle::visualRect(layoutDirection(), rect(), iconRect);
        const auto shown = m_iconName.isEmpty() ? icon() : UiKit::icon(m_iconName, foreground);
        shown.paint(&painter, target, Qt::AlignCenter);
        content.setLeft(content.left() + iconWidth);
    }
    if (textWidth > 0) {
        QFont font = this->font();
        if (filled()) {
            font.setWeight(QFont::Medium);
        }
        painter.setFont(font);
        painter.setPen(foreground);
        const QRect target = QStyle::visualRect(layoutDirection(), rect(), content);
        painter.drawText(target,
                         Qt::AlignVCenter | Qt::TextShowMnemonic | Qt::TextHideMnemonic | Qt::TextSingleLine |
                             (layoutDirection() == Qt::LeftToRight ? Qt::AlignLeft : Qt::AlignRight),
                         metrics.elidedText(text(), Qt::ElideRight, content.width() + 1, Qt::TextShowMnemonic));
    }
}

void FlatButton::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::ActivationChange && m_kind == Kind::Primary) {
        update();
    }
    QAbstractButton::changeEvent(event);
}

void FlatButton::showMenu()
{
    if (!m_menu) {
        return;
    }
    // Opens above the button if there's no space below it
    const QSize size = m_menu->sizeHint();
    QPoint position = mapToGlobal(QPoint(0, height() + 4));
    if (layoutDirection() == Qt::RightToLeft) {
        position.rx() += width() - size.width();
    }
    if (const auto* screen = this->screen(); screen && position.y() + size.height() > screen->availableGeometry().bottom()) {
        position.setY(mapToGlobal(QPoint(0, 0)).y() - size.height() - 4);
    }
    m_menu->exec(position);
    setDown(false);
    update();
}

void FlatButton::mousePressEvent(QMouseEvent* event)
{
    if (m_menu && event->button() == Qt::LeftButton && (!m_split || menuRect().contains(event->position().toPoint()))) {
        showMenu();
        event->accept();
        return;
    }
    QAbstractButton::mousePressEvent(event);
}

void FlatButton::mouseMoveEvent(QMouseEvent* event)
{
    const bool hovered = menuRect().contains(event->position().toPoint());
    if (m_menuHovered != hovered) {
        m_menuHovered = hovered;
        update();
    }
    QAbstractButton::mouseMoveEvent(event);
}

void FlatButton::leaveEvent(QEvent* event)
{
    m_menuHovered = false;
    QAbstractButton::leaveEvent(event);
}

void FlatButton::keyPressEvent(QKeyEvent* event)
{
    const bool activate = event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter;
    if (m_menu && (event->key() == Qt::Key_Down || (!m_split && (activate || event->key() == Qt::Key_Space)))) {
        showMenu();
        return;
    }
    if (activate) {
        click();
        return;
    }
    QAbstractButton::keyPressEvent(event);
}
