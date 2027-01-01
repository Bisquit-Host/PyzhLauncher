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

#include "InstanceCardDelegate.h"

#include <QLineEdit>
#include <QPainter>
#include <QStyle>

#include "BaseInstance.h"
#include "InstanceList.h"
#include "InstanceView.h"
#include "ui/themes/UiKit.h"

namespace {
constexpr int s_minWidth = 224;
constexpr int s_padding = 10;
constexpr int s_iconSize = 44;
constexpr int s_iconSpacing = 12;
constexpr int s_lineSpacing = 2;
constexpr int s_launchSize = 28;

BaseInstance* instanceOf(const QModelIndex& index)
{
    return static_cast<BaseInstance*>(index.data(InstanceList::InstancePointerRole).value<void*>());
}

QFont nameFont(const QStyleOptionViewItem& option)
{
    QFont font = option.font;
    font.setWeight(QFont::Medium);
    return font;
}

QFont detailsFont(const QStyleOptionViewItem& option)
{
    QFont font = option.font;
    font.setPointSizeF(font.pointSizeF() - 2);
    return font;
}

/// Mirrors a rectangle inside of the card for right-to-left languages
QRect place(const QStyleOptionViewItem& option, const QRect& rect)
{
    return QStyle::visualRect(option.direction, option.rect, rect);
}

QRect nameRect(const QStyleOptionViewItem& option)
{
    const QFontMetrics name(nameFont(option));
    const int height = name.height() + s_lineSpacing + QFontMetrics(detailsFont(option)).height();
    const int left = option.rect.left() + s_padding + s_iconSize + s_iconSpacing;
    return { left, option.rect.top() + (option.rect.height() - height) / 2, option.rect.right() - s_padding - left + 1, name.height() };
}
}  // namespace

QRect InstanceCardDelegate::launchButtonRect(const QRect& card, Qt::LayoutDirection direction)
{
    const QRect button(card.right() - s_padding - s_launchSize + 1, card.top() + (card.height() - s_launchSize) / 2, s_launchSize,
                       s_launchSize);
    return QStyle::visualRect(direction, card, button);
}

bool InstanceCardDelegate::canLaunch(const QModelIndex& index)
{
    const auto* instance = instanceOf(index);
    return instance && instance->canLaunch();
}

void InstanceCardDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    const auto c = UiKit::colors(option.palette);
    const auto* view = qobject_cast<const InstanceView*>(option.widget);
    const auto* instance = instanceOf(index);
    const bool selected = option.state & QStyle::State_Selected;
    const bool hovered = option.state & QStyle::State_MouseOver;
    const bool showLaunch = hovered && view && instance && instance->canLaunch();

    painter->save();

    if (selected) {
        const bool active = option.state & QStyle::State_Active;
        UiKit::drawPanel(painter, option.rect, UiKit::s_cardRadius,
                         active ? UiKit::withAlpha(c.accent, c.dark ? 0.26 : 0.14) : UiKit::withAlpha(c.text, 0.09));
    } else if (hovered) {
        UiKit::drawPanel(painter, option.rect, UiKit::s_cardRadius, UiKit::withAlpha(c.text, 0.055));
    }

    // icon
    const QRect iconRect = place(
        option, { option.rect.left() + s_padding, option.rect.top() + (option.rect.height() - s_iconSize) / 2, s_iconSize, s_iconSize });
    index.data(Qt::DecorationRole)
        .value<QIcon>()
        .paint(painter, iconRect, Qt::AlignCenter, option.state & QStyle::State_Enabled ? QIcon::Normal : QIcon::Disabled);

    // name
    if (!m_text.hasFonts(option.font)) {
        m_text.setFonts(option.font, nameFont(option), detailsFont(option));
    }
    const int textHeight = m_text.lineHeight(0) + s_lineSpacing + m_text.lineHeight(1);
    const int left = option.rect.left() + s_padding + s_iconSize + s_iconSpacing;
    QRect rect(left, option.rect.top() + (option.rect.height() - textHeight) / 2, option.rect.right() - s_padding - left + 1,
               m_text.lineHeight(0));
    if (showLaunch) {
        rect.setRight(rect.right() - s_launchSize - 8);
    }
    painter->setPen(c.text);
    m_text.draw(painter, 0, index.data(Qt::DisplayRole).toString(), place(option, rect), option.direction);

    // version or state
    rect = QRect(rect.left(), rect.bottom() + 1 + s_lineSpacing, rect.width(), m_text.lineHeight(1));
    QString details;
    painter->setPen(c.muted);
    if (instance && instance->isRunning()) {
        details = tr("Running");
        painter->setPen(c.accent);
    } else if (instance && (instance->hasCrashed() || instance->hasVersionBroken())) {
        details = instance->hasCrashed() ? tr("Crashed") : tr("Broken");
        painter->setPen(c.danger);
    } else {
        details = index.data(InstanceList::VersionSummaryRole).toString();
    }
    m_text.draw(painter, 1, details, place(option, rect), option.direction);

    // launch button
    if (showLaunch) {
        const QRectF button(launchButtonRect(option.rect, option.direction));
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        const bool active = view->isLaunchButtonHovered();
        painter->setBrush(active ? c.accent : UiKit::withAlpha(c.text, 0.10));
        painter->drawEllipse(button);
        const QColor glyph = active ? c.onAccent : c.text;
        const QPointF center = button.center() + QPointF(1, 0);
        const QPointF triangle[] = { center + QPointF(-3.5, -4.8), center + QPointF(4.8, 0), center + QPointF(-3.5, 4.8) };
        painter->setBrush(glyph);
        painter->setPen(QPen(glyph, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter->drawPolygon(triangle, 3);
    }

    painter->restore();
}

QSize InstanceCardDelegate::sizeHint(const QStyleOptionViewItem& option, [[maybe_unused]] const QModelIndex& index) const
{
    const int text = QFontMetrics(nameFont(option)).height() + s_lineSpacing + QFontMetrics(detailsFont(option)).height();
    return { s_minWidth, qMax(s_iconSize, text) + 2 * s_padding };
}

QWidget* InstanceCardDelegate::createEditor(QWidget* parent,
                                            [[maybe_unused]] const QStyleOptionViewItem& option,
                                            [[maybe_unused]] const QModelIndex& index) const
{
    auto* editor = new QLineEdit(parent);
    editor->setMaxLength(128);
    editor->setAutoFillBackground(true);
    return editor;
}

void InstanceCardDelegate::updateEditorGeometry(QWidget* editor,
                                                const QStyleOptionViewItem& option,
                                                [[maybe_unused]] const QModelIndex& index) const
{
    QRect rect = nameRect(option).adjusted(-9, 0, 4, 0);
    rect.setHeight(editor->sizeHint().height());
    rect.moveTop(option.rect.top() + (option.rect.height() - rect.height()) / 2);
    editor->setGeometry(place(option, rect));
}

void InstanceCardDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    const auto text = static_cast<QLineEdit*>(editor)->text();
    const auto before = index.data().toString();
    const QPersistentModelIndex persistent = index;  // renaming can move it
    if (model->setData(index, text)) {
        emit textChanged(before, persistent.data().toString());
    }
}
