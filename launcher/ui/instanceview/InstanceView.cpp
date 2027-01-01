// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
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
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "InstanceView.h"

#include <Application.h>
#include <InstanceList.h>

#include <QAccessible>
#include <QDrag>
#include <QHash>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollBar>
#include <algorithm>

#include "InstanceCardDelegate.h"
#include "icons/IconList.h"
#include "ui/themes/CatPainter.h"
#include "ui/themes/ThemeManager.h"
#include "ui/themes/UiKit.h"

namespace {
constexpr int s_margin = 14;
constexpr int s_topMargin = 0;
constexpr int s_spacing = 4;
constexpr int s_groupSpacing = 10;
constexpr int s_headerHeight = 32;
}  // namespace

InstanceView::InstanceView(QWidget* parent) : QAbstractItemView(parent)
{
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    setVerticalScrollMode(ScrollPerPixel);
    setAcceptDrops(true);
    setAutoScroll(true);
    viewport()->setMouseTracking(true);
    setPaintCat(APPLICATION->settings()->get("TheCat").toBool());
}

void InstanceView::setModel(QAbstractItemModel* newModel)
{
    if (model()) {
        disconnect(model(), &QAbstractItemModel::rowsRemoved, this, nullptr);
    }
    QAbstractItemView::setModel(newModel);
    if (newModel) {
        connect(newModel, &QAbstractItemModel::rowsRemoved, this, [this] { scheduleDelayedItemsLayout(); });
    }
    scheduleDelayedItemsLayout();
}

void InstanceView::setForceExpanded(bool force)
{
    if (m_forceExpanded != force) {
        m_forceExpanded = force;
        scheduleDelayedItemsLayout();
    }
}

void InstanceView::dataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QList<int>& roles)
{
    // All cards have the same size, so only a different group affects the layout. Position changes are announced by layoutChanged.
    if (!roles.isEmpty() && !roles.contains(InstanceViewRoles::GroupRole)) {
        for (int row = topLeft.row(); row <= bottomRight.row(); row++) {
            viewport()->update(visualRect(model()->index(row, 0)));
        }
        return;
    }
    scheduleDelayedItemsLayout();
}

void InstanceView::rowsInserted([[maybe_unused]] const QModelIndex& parent, [[maybe_unused]] int start, [[maybe_unused]] int end)
{
    scheduleDelayedItemsLayout();
}

void InstanceView::rowsAboutToBeRemoved(const QModelIndex& parent, int start, int end)
{
    // picks a new current item if the old one is among the removed ones
    QAbstractItemView::rowsAboutToBeRemoved(parent, start, end);
    scheduleDelayedItemsLayout();
}

void InstanceView::currentChanged(const QModelIndex& current, const QModelIndex& previous)
{
    QAbstractItemView::currentChanged(current, previous);
    // TODO: for accessibility support, implement+register a factory, steal QAccessibleTable from Qt and return an instance of it for
    // InstanceView.
#ifndef QT_NO_ACCESSIBILITY
    if (QAccessible::isActive() && current.isValid()) {
        QAccessibleEvent event(this, QAccessible::Focus);
        event.setChild(current.row());
        QAccessible::updateAccessibility(&event);
    }
#endif /* !QT_NO_ACCESSIBILITY */
}

/* ---- layout ---- */

void InstanceView::ensureLayout() const
{
    const_cast<InstanceView*>(this)->executeDelayedItemsLayout();
}

void InstanceView::updateGeometries()
{
    QHash<QString, bool> collapsed;
    for (const auto& group : std::as_const(m_groups)) {
        collapsed.insert(group.text, group.collapsed);
    }

    m_groups.clear();
    const int count = model() ? model()->rowCount() : 0;
    QHash<QString, int> groupIndices;
    for (int row = 0; row < count; row++) {
        const auto name = model()->index(row, 0).data(InstanceViewRoles::GroupRole).toString();
        auto it = groupIndices.constFind(name);
        if (it == groupIndices.constEnd()) {
            it = groupIndices.insert(name, static_cast<int>(m_groups.size()));
            VisualGroup group;
            group.text = name;
            group.iconKey = APPLICATION->instances()->getGroupIconKey(name);
            const auto known = collapsed.constFind(name);
            group.collapsed = known != collapsed.constEnd() ? *known : (m_fVisibility && m_fVisibility(name));
            m_groups.append(group);
        }
        m_groups[*it].items.append(row);
    }
    std::ranges::sort(m_groups, [](const VisualGroup& a, const VisualGroup& b) {
        if (a.text.isEmpty() != b.text.isEmpty()) {
            return b.text.isEmpty();  // ungrouped goes last, like in the sidebar
        }
        return a.text.localeAwareCompare(b.text) < 0;
    });

    m_positions.resize(count);
    for (int g = 0; g < m_groups.size(); g++) {
        const auto& items = m_groups.at(g).items;
        for (int i = 0; i < items.size(); i++) {
            m_positions[items.at(i)] = { .group = g, .index = i };
        }
    }
    m_hoveredHeader = -1;
    m_dropTarget = -1;

    layoutGroups();
}

void InstanceView::layoutGroups()
{
    QStyleOptionViewItem option;
    initViewItemOption(&option);
    const QSize minimum = itemDelegate() ? itemDelegate()->sizeHint(option, {}) : QSize(100, 100);

    // Fill the available width by stretching the cards a bit
    const int width = qMax(viewport()->width() - 2 * s_margin, minimum.width());
    m_columns = qMax(1, (width + s_spacing) / (minimum.width() + s_spacing));
    m_itemSize = QSize((width - s_spacing * (m_columns - 1)) / m_columns, minimum.height());

    // There's no point in a header if nothing is grouped
    const bool showHeaders = m_groups.size() > 1 || (m_groups.size() == 1 && !m_groups.first().text.isEmpty());
    int y = s_topMargin;
    for (auto& group : m_groups) {
        group.top = y;
        group.headerHeight = showHeaders ? s_headerHeight : 0;
        group.bodyHeight = 0;
        if (!isCollapsed(group) || !showHeaders) {
            const int rows = group.rowCount(m_columns);
            group.bodyHeight = rows * (m_itemSize.height() + s_spacing) - s_spacing;
        }
        y = group.bottom() + (group.bodyHeight > 0 ? s_groupSpacing : 0);
    }
    const int totalHeight = m_groups.isEmpty() ? 0 : m_groups.last().bottom() + s_margin;

    auto* bar = verticalScrollBar();
    bar->setSingleStep(24);
    bar->setPageStep(viewport()->height());
    bar->setRange(0, qMax(0, totalHeight - viewport()->height()));

    QAbstractItemView::updateGeometries();  // moves open editors

    viewport()->update();
}

InstanceView::ItemPosition InstanceView::positionOf(const QModelIndex& index) const
{
    ensureLayout();
    if (!index.isValid() || index.row() >= m_positions.size()) {
        return {};
    }
    return m_positions.at(index.row());
}

QRect InstanceView::itemRect(const VisualGroup& group, int index) const
{
    const int column = index % m_columns;
    const int row = index / m_columns;
    QRect rect(QPoint(s_margin + column * (m_itemSize.width() + s_spacing), group.bodyTop() + row * (m_itemSize.height() + s_spacing)),
               m_itemSize);
    if (isRightToLeft()) {
        rect.moveRight(viewport()->width() - 1 - rect.left());
    }
    return rect;
}

QRect InstanceView::headerRect(const VisualGroup& group) const
{
    return { s_margin, group.top, viewport()->width() - 2 * s_margin, group.headerHeight };
}

int InstanceView::groupAt(const QPoint& pos) const
{
    for (int i = 0; i < m_groups.size(); i++) {
        const auto& group = m_groups.at(i);
        if (pos.y() >= group.top && pos.y() < group.bottom()) {
            return i;
        }
    }
    return -1;
}

void InstanceView::forEachItemIn(const QRect& rect, const std::function<void(int, const QRect&)>& f) const
{
    const int rowHeight = m_itemSize.height() + s_spacing;
    for (const auto& group : m_groups) {
        if (group.bodyHeight == 0 || group.bottom() < rect.top()) {
            continue;
        }
        if (group.bodyTop() > rect.bottom()) {
            break;
        }
        const int firstRow = qMax(0, (rect.top() - group.bodyTop()) / rowHeight);
        const int lastRow = (rect.bottom() - group.bodyTop()) / rowHeight;
        const int last = static_cast<int>(qMin<qsizetype>(group.items.size(), static_cast<qsizetype>(lastRow + 1) * m_columns));
        for (int i = firstRow * m_columns; i < last; i++) {
            const QRect item = itemRect(group, i);
            if (item.intersects(rect)) {
                f(group.items.at(i), item);
            }
        }
    }
}

bool InstanceView::isIndexHidden(const QModelIndex& index) const
{
    const auto position = positionOf(index);
    return position.group >= 0 && m_groups.at(position.group).bodyHeight == 0;
}

QRect InstanceView::geometryRect(const QModelIndex& index) const
{
    const auto position = positionOf(index);
    if (position.group < 0 || index.column() > 0 || m_groups.at(position.group).bodyHeight == 0) {
        return {};
    }
    return itemRect(m_groups.at(position.group), position.index);
}

QRect InstanceView::visualRect(const QModelIndex& index) const
{
    const QRect rect = geometryRect(index);
    return rect.isValid() ? rect.translated(-offset()) : rect;
}

QModelIndex InstanceView::indexAt(const QPoint& point) const
{
    ensureLayout();
    QModelIndex result;
    forEachItemIn(QRect(point + offset(), QSize(1, 1)), [&](int row, const QRect&) { result = model()->index(row, 0); });
    return result;
}

QString InstanceView::groupNameAt(const QPoint& point)
{
    ensureLayout();
    const int group = groupAt(point + offset());
    return group >= 0 ? m_groups.at(group).text : QString();
}

void InstanceView::setSelection(const QRect& rect, const QItemSelectionModel::SelectionFlags commands)
{
    ensureLayout();
    QItemSelection selection;
    forEachItemIn(rect.normalized().translated(offset()), [&](int row, const QRect&) {
        const auto index = model()->index(row, 0);
        selection.select(index, index);
    });
    if (!selection.isEmpty()) {
        selectionModel()->select(selection, commands);
    }
}

QRegion InstanceView::visualRegionForSelection(const QItemSelection& selection) const
{
    QRegion region;
    for (const auto& range : selection) {
        for (int row = range.top(); row <= range.bottom(); row++) {
            region += visualRect(model()->index(row, 0, rootIndex()));
        }
    }
    return region;
}

/* ---- scrolling ---- */

int InstanceView::horizontalOffset() const
{
    return 0;
}

int InstanceView::verticalOffset() const
{
    return verticalScrollBar()->value();
}

void InstanceView::scrollContentsBy(int dx, int dy)
{
    scrollDirtyRegion(dx, dy);
    if (m_cat) {
        viewport()->update();  // the cat stays in place, so nothing can be reused
    } else if (const QRect overlay = overlaidArea(); overlay.isValid() && viewport()->findChildren<QWidget*>().isEmpty()) {
        // Qt gives up on reusing pixels as soon as something's on top of them, so leave out the part below the scroll bar
        QRect rest = viewport()->rect();
        if (overlay.left() > 0) {
            rest.setRight(overlay.left() - 1);
        } else {
            rest.setLeft(overlay.right() + 1);
        }
        viewport()->scroll(dx, dy, rest);
        viewport()->update(overlay);
    } else {
        viewport()->scroll(dx, dy);
    }
    if (viewport()->underMouse()) {
        updateHover(viewport()->mapFromGlobal(QCursor::pos()));
    }
}

QRect InstanceView::overlaidArea() const
{
    const auto* container = verticalScrollBar()->parentWidget();
    if (!container || container == this || container->isHidden()) {
        return {};
    }
    QRect rect = container->geometry().translated(-viewport()->pos()).intersected(viewport()->rect());
    if (rect.isValid()) {
        rect.setTop(0);
        rect.setBottom(viewport()->height() - 1);
    }
    return rect;
}

void InstanceView::scrollTo(const QModelIndex& index, ScrollHint hint)
{
    const QRect rect = visualRect(index);
    if (!rect.isValid()) {
        return;
    }
    const int height = viewport()->height();
    const int top = rect.top() - s_spacing;
    const int bottom = rect.bottom() + s_spacing;
    int delta = 0;
    switch (hint) {
        case EnsureVisible:
            if (top < 0) {
                delta = top;
            } else if (bottom > height) {
                delta = qMin(top, bottom - height + 1);
            }
            break;
        case PositionAtTop:
            delta = top;
            break;
        case PositionAtBottom:
            delta = bottom - height + 1;
            break;
        case PositionAtCenter:
            delta = rect.center().y() - height / 2;
            break;
    }
    verticalScrollBar()->setValue(verticalScrollBar()->value() + delta);
}

/* ---- mouse ---- */

void InstanceView::setHover(const QModelIndex& index, bool launch, int header)
{
    if (m_hovered != index || m_launchHovered != launch) {
        viewport()->update(visualRect(m_hovered));
        m_hovered = index;
        m_launchHovered = launch;
        viewport()->update(visualRect(m_hovered));
    }
    if (m_hoveredHeader != header) {
        for (const int i : { m_hoveredHeader, header }) {
            if (i >= 0 && i < m_groups.size()) {
                viewport()->update(headerRect(m_groups.at(i)).translated(-offset()));
            }
        }
        m_hoveredHeader = header;
    }
}

void InstanceView::updateHover(const QPoint& viewportPos)
{
    const auto index = indexAt(viewportPos);
    const bool launch = index.isValid() &&
                        InstanceCardDelegate::launchButtonRect(visualRect(index), layoutDirection()).contains(viewportPos) &&
                        InstanceCardDelegate::canLaunch(index);
    int header = -1;
    if (!index.isValid()) {
        const int group = groupAt(viewportPos + offset());
        if (group >= 0 && headerRect(m_groups.at(group)).contains(viewportPos + offset())) {
            header = group;
        }
    }
    setHover(index, launch, header);
}

bool InstanceView::viewportEvent(QEvent* event)
{
    if (event->type() == QEvent::Leave) {
        setHover({}, false, -1);
    }
    return QAbstractItemView::viewportEvent(event);
}

void InstanceView::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange || event->type() == QEvent::LayoutDirectionChange) {
        scheduleDelayedItemsLayout();
    }
    QAbstractItemView::changeEvent(event);
}

void InstanceView::mousePressEvent(QMouseEvent* event)
{
    const QPoint pos = event->position().toPoint();
    const QPersistentModelIndex index = indexAt(pos);
    updateHover(pos);

    m_pressedIndex = index;
    m_pressedPosition = pos + offset();
    m_pressedHeader.reset();
    m_pressedLaunch = false;

    if (event->button() == Qt::LeftButton) {
        if (m_hoveredHeader >= 0) {
            // Remember the name, the groups can be rebuilt before the button is released
            m_pressedHeader = m_groups.at(m_hoveredHeader).text;
            return;
        }
        m_pressedLaunch = m_launchHovered;
    }

    if (!index.isValid() || !(index.flags() & Qt::ItemIsEnabled)) {
        // Finishes editing
        selectionModel()->select(QModelIndex(), QItemSelectionModel::Select);
        return;
    }

    if (index != currentIndex()) {
        m_cursorColumn = -1;
    }
    // Don't scroll, the item would move away from the cursor
    const bool autoScroll = hasAutoScroll();
    setAutoScroll(false);
    selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
    setAutoScroll(autoScroll);

    // signal handlers may change the model
    emit pressed(index);
}

void InstanceView::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint pos = event->position().toPoint();
    updateHover(pos);

    if (!(event->buttons() & Qt::LeftButton) || !m_pressedIndex.isValid() || m_pressedLaunch) {
        return;
    }
    if ((m_pressedPosition - offset() - pos).manhattanLength() > QApplication::startDragDistance()) {
        setState(DraggingState);
        startDrag(model()->supportedDragActions());
        setState(NoState);
        stopAutoScroll();
        m_pressedIndex = QModelIndex();
    }
}

void InstanceView::mouseReleaseEvent(QMouseEvent* event)
{
    const QPoint pos = event->position().toPoint();
    const QPersistentModelIndex index = indexAt(pos);
    updateHover(pos);

    const auto header = std::exchange(m_pressedHeader, std::nullopt);
    const bool launch = std::exchange(m_pressedLaunch, false);
    setState(NoState);
    if (event->button() != Qt::LeftButton) {
        return;
    }

    if (header) {
        if (m_hoveredHeader >= 0 && m_groups.at(m_hoveredHeader).text == *header && !m_forceExpanded) {
            auto& group = m_groups[m_hoveredHeader];
            group.collapsed = !group.collapsed;
            const bool collapsed = group.collapsed;
            layoutGroups();
            emit groupStateChanged(*header, collapsed);
        }
        return;
    }

    if (!index.isValid() || index != m_pressedIndex) {
        return;
    }
    if (launch) {
        if (m_launchHovered) {
            emit launchRequested(index);
        }
        return;
    }
    emit clicked(index);
    QStyleOptionViewItem option;
    initViewItemOption(&option);
    if (index.isValid() && (index.flags() & Qt::ItemIsEnabled) &&
        style()->styleHint(QStyle::SH_ItemView_ActivateItemOnSingleClick, &option, this)) {
        emit activated(index);
    }
}

void InstanceView::mouseDoubleClickEvent(QMouseEvent* event)
{
    const QPersistentModelIndex index = indexAt(event->position().toPoint());
    if (event->button() != Qt::LeftButton || !index.isValid() || !(index.flags() & Qt::ItemIsEnabled) || m_pressedIndex != index ||
        m_launchHovered) {
        // Treat it as two separate clicks
        mousePressEvent(event);
        return;
    }
    // signal handlers may change the model
    emit doubleClicked(index);

    QStyleOptionViewItem option;
    initViewItemOption(&option);
    if (index.isValid() && !style()->styleHint(QStyle::SH_ItemView_ActivateItemOnSingleClick, &option, this)) {
        emit activated(index);
    }
}

/* ---- painting ---- */

void InstanceView::setPaintCat(bool visible)
{
    delete m_cat;
    m_cat = nullptr;
    if (visible) {
        m_cat = new CatPainter(APPLICATION->themeManager()->getCatPack(), this);
        connect(m_cat, &CatPainter::updateFrame, this, [this] { viewport()->update(m_cat->lastRect()); });
    }
    viewport()->update();
}

void InstanceView::showEvent(QShowEvent* event)
{
    if (m_cat) {
        m_cat->setPaused(false);
    }
    QAbstractItemView::showEvent(event);
}

void InstanceView::hideEvent(QHideEvent* event)
{
    if (m_cat) {
        m_cat->setPaused(true);
    }
    QAbstractItemView::hideEvent(event);
}

void InstanceView::setPlaceholder(const QString& title, const QString& text)
{
    if (m_placeholderTitle == title && m_placeholderText == text) {
        return;
    }
    m_placeholderTitle = title;
    m_placeholderText = text;
    viewport()->update();
}

void InstanceView::paintEvent(QPaintEvent* event)
{
    ensureLayout();

    QPainter painter(viewport());
    if (m_cat) {
        m_cat->paint(&painter, viewport()->rect());
    }
    if (m_groups.isEmpty()) {
        paintPlaceholder(&painter);
        return;
    }

    const QPoint origin = offset();
    const QRect exposed = event->rect().translated(origin);
    // Often it's only a few cards that are far away from each other
    const QRegion region = event->region();
    const auto isDirty = [&region](const QRect& rect) { return region.rectCount() == 1 || region.intersects(rect); };

    for (int i = 0; i < m_groups.size(); i++) {
        const auto& group = m_groups.at(i);
        const QRect rect = headerRect(group);
        if (rect.isValid() && rect.intersects(exposed) && isDirty(rect.translated(-origin))) {
            paintHeader(&painter, group, rect.translated(-origin), i == m_hoveredHeader);
        }
        if (i == m_dropTarget) {
            const auto c = UiKit::colors(palette());
            const QRect target = QRect(rect.left(), group.top, rect.width(), group.bottom() - group.top).translated(-origin);
            UiKit::drawPanel(&painter, target, UiKit::s_cardRadius, UiKit::withAlpha(c.accent, 0.08), c.accent);
        }
    }

    QStyleOptionViewItem option;
    initViewItemOption(&option);
    option.widget = this;
    forEachItemIn(exposed, [&](int row, const QRect& rect) {
        if (const QRect visible = rect.translated(-origin); isDirty(visible)) {
            paintItem(&painter, option, visible, model()->index(row, 0));
        }
    });
}

void InstanceView::paintItem(QPainter* painter, const QStyleOptionViewItem& base, const QRect& rect, const QModelIndex& index) const
{
    QStyleOptionViewItem option(base);
    option.rect = rect;
    option.state.setFlag(QStyle::State_Selected, selectionModel()->isSelected(index));
    option.state.setFlag(QStyle::State_HasFocus, hasFocus() && index == currentIndex());
    option.state.setFlag(QStyle::State_MouseOver, index == m_hovered);
    option.state.setFlag(QStyle::State_Enabled, isEnabled() && (index.flags() & Qt::ItemIsEnabled));
    itemDelegate()->paint(painter, option, index);
}

void InstanceView::paintHeader(QPainter* painter, const VisualGroup& group, const QRect& rect, bool hovered) const
{
    const auto c = UiKit::colors(palette());
    const auto alignment = Qt::AlignVCenter | (isRightToLeft() ? Qt::AlignRight : Qt::AlignLeft);
    const auto place = [&](int from, int width) {
        return QStyle::visualRect(layoutDirection(), rect, QRect(rect.left() + from, rect.top(), width, rect.height()));
    };

    int x = 10;
    if (!group.iconKey.isEmpty()) {
        APPLICATION->icons()->getIcon(group.iconKey).paint(painter, place(x, 16));
        x += 23;
    }

    QFont font = this->font();
    font.setWeight(QFont::DemiBold);
    font.setPointSizeF(font.pointSizeF() - 1);
    const QFontMetrics metrics(font);
    const QString title = metrics.elidedText(group.text.isEmpty() ? tr("Ungrouped") : group.text, Qt::ElideRight, rect.width() - x - 60);
    const int titleWidth = metrics.horizontalAdvance(title) + 2;
    painter->setFont(font);
    painter->setPen(hovered ? c.text : c.muted);
    painter->drawText(place(x, titleWidth), alignment, title);
    x += titleWidth + 4;

    // It's always there for collapsed groups, otherwise it would only be a distraction
    if (hovered || isCollapsed(group)) {
        const auto chevron = isCollapsed(group) ? QStringLiteral("chevron-right") : QStringLiteral("chevron-down");
        QRect arrow(0, 0, 14, 14);
        arrow.moveCenter(place(x, 14).center() + QPoint(0, 1));
        UiKit::icon(chevron, hovered ? c.text : c.muted).paint(painter, arrow);
        x += 20;
    }
    if (isCollapsed(group)) {
        painter->setPen(c.muted);
        painter->drawText(place(x, 60), alignment, QLocale().toString(group.items.size()));
    }
}

void InstanceView::paintPlaceholder(QPainter* painter) const
{
    if (m_placeholderTitle.isEmpty()) {
        return;
    }
    const auto c = UiKit::colors(palette());
    const QRect area = viewport()->rect().adjusted(40, 0, -40, 0);
    QFont font = this->font();
    font.setPointSizeF(font.pointSizeF() * 1.5);
    font.setWeight(QFont::DemiBold);
    const int middle = area.center().y();
    painter->setFont(font);
    painter->setPen(c.text);
    painter->drawText(QRect(area.left(), 0, area.width(), middle), Qt::AlignHCenter | Qt::AlignBottom | Qt::TextWordWrap,
                      m_placeholderTitle);
    painter->setFont(this->font());
    painter->setPen(c.muted);
    painter->drawText(QRect(area.left(), middle + 8, area.width(), area.height() - middle - 8),
                      Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap, m_placeholderText);
}

void InstanceView::resizeEvent([[maybe_unused]] QResizeEvent* event)
{
    m_cursorColumn = -1;
    ensureLayout();
    layoutGroups();
}

/* ---- drag and drop ---- */

void InstanceView::setDropTarget(int group)
{
    if (m_dropTarget != group) {
        m_dropTarget = group;
        viewport()->update();
    }
}

void InstanceView::dragEnterEvent(QDragEnterEvent* event)
{
    event->accept();
}

void InstanceView::dragMoveEvent(QDragMoveEvent* event)
{
    ensureLayout();
    if (event->source() == this) {
        const int group = groupAt(event->position().toPoint() + offset());
        setDropTarget(group);
        event->setAccepted(group >= 0);
        if (group >= 0) {
            event->setDropAction(Qt::MoveAction);
        }
        return;
    }
    event->accept();
}

void InstanceView::dragLeaveEvent([[maybe_unused]] QDragLeaveEvent* event)
{
    setDropTarget(-1);
}

void InstanceView::dropEvent(QDropEvent* event)
{
    ensureLayout();
    setDropTarget(-1);
    stopAutoScroll();
    setState(NoState);

    const auto* mimeData = event->mimeData();
    if (!mimeData) {
        return;
    }

    if (event->source() == this) {
        const int group = groupAt(event->position().toPoint() + offset());
        if (group < 0 || !(event->possibleActions() & Qt::MoveAction)) {
            return;
        }
        const QString name = m_groups.at(group).text;
        event->setDropAction(Qt::MoveAction);
        event->accept();
        APPLICATION->instances()->setInstanceGroup(QString::fromUtf8(mimeData->data("application/x-instanceid")), name);
        return;
    }

    // files dropped from outside?
    if (mimeData->hasUrls()) {
        event->accept();
        emit droppedURLs(mimeData->urls());
    }
}

void InstanceView::startDrag(Qt::DropActions supportedActions)
{
    const QModelIndex index = m_pressedIndex;
    if (!index.isValid()) {
        return;
    }
    QMimeData* mimeData = model()->mimeData({ index });
    if (!mimeData) {
        return;
    }

    const QRect rect = geometryRect(index);
    QPixmap pixmap(rect.size() * devicePixelRatio());
    pixmap.setDevicePixelRatio(devicePixelRatio());
    pixmap.fill(Qt::transparent);
    {
        QPainter painter(&pixmap);
        painter.setOpacity(0.85);
        QStyleOptionViewItem option;
        initViewItemOption(&option);
        option.rect = QRect({}, rect.size());
        option.state |= QStyle::State_Selected;
        itemDelegate()->paint(&painter, option, index);
    }

    auto* drag = new QDrag(this);
    drag->setPixmap(pixmap);
    drag->setMimeData(mimeData);
    drag->setHotSpot(m_pressedPosition - rect.topLeft());
    drag->exec(supportedActions, Qt::MoveAction);
}

/* ---- keyboard ---- */

QModelIndex InstanceView::firstIndex() const
{
    ensureLayout();
    const auto first = std::ranges::find_if(m_groups, [](const VisualGroup& g) { return g.bodyHeight > 0; });
    return first != m_groups.end() ? model()->index(first->items.first(), 0) : QModelIndex();
}

QModelIndex InstanceView::moveCursor(QAbstractItemView::CursorAction cursorAction, [[maybe_unused]] Qt::KeyboardModifiers modifiers)
{
    const auto current = currentIndex();
    auto [group, item] = positionOf(current);
    if (group < 0) {
        return firstIndex();
    }

    const auto at = [this](int groupIndex, int itemIndex) { return model()->index(m_groups.at(groupIndex).items.at(itemIndex), 0); };
    // closest group in the given direction that has visible items
    const auto neighbor = [this](int from, int step) {
        int i = from + step;
        while (i >= 0 && i < m_groups.size() && m_groups.at(i).bodyHeight == 0) {
            i += step;
        }
        return i >= 0 && i < m_groups.size() ? i : -1;
    };
    const auto lastOf = [this](int groupIndex) { return static_cast<int>(m_groups.at(groupIndex).items.size()) - 1; };

    if (isRightToLeft() && (cursorAction == MoveLeft || cursorAction == MoveRight)) {
        cursorAction = cursorAction == MoveLeft ? MoveRight : MoveLeft;
    }
    if (m_cursorColumn < 0) {
        m_cursorColumn = item % m_columns;
    }

    switch (cursorAction) {
        case MoveUp:
        case MoveDown:
        case MovePageUp:
        case MovePageDown: {
            const bool down = cursorAction == MoveDown || cursorAction == MovePageDown;
            const bool page = cursorAction == MovePageUp || cursorAction == MovePageDown;
            int steps = page ? qMax(1, viewport()->height() / (m_itemSize.height() + s_spacing) - 1) : 1;
            for (; steps > 0; steps--) {
                const int row = item / m_columns;
                if (down) {
                    if (row < lastOf(group) / m_columns) {
                        item = qMin((row + 1) * m_columns + m_cursorColumn, lastOf(group));
                    } else if (const int next = neighbor(group, 1); next >= 0) {
                        group = next;
                        item = qMin(m_cursorColumn, lastOf(group));
                    } else {
                        break;
                    }
                } else {
                    if (row > 0) {
                        item = (row - 1) * m_columns + m_cursorColumn;
                    } else if (const int previous = neighbor(group, -1); previous >= 0) {
                        group = previous;
                        item = qMin(lastOf(group) / m_columns * m_columns + m_cursorColumn, lastOf(group));
                    } else {
                        break;
                    }
                }
            }
            return at(group, item);
        }
        case MoveLeft:
        case MovePrevious:
            if (item > 0) {
                item--;
            } else if (const int previous = neighbor(group, -1); previous >= 0) {
                group = previous;
                item = lastOf(group);
            }
            break;
        case MoveRight:
        case MoveNext:
            if (item < lastOf(group)) {
                item++;
            } else if (const int next = neighbor(group, 1); next >= 0) {
                group = next;
                item = 0;
            }
            break;
        case MoveHome:
            item -= item % m_columns;
            break;
        case MoveEnd:
            item = qMin(item - item % m_columns + m_columns - 1, lastOf(group));
            break;
    }
    m_cursorColumn = item % m_columns;
    return at(group, item);
}
