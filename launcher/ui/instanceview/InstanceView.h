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

#pragma once

#include <QAbstractItemView>
#include <functional>
#include <optional>

#include "VisualGroup.h"

class CatPainter;

struct InstanceViewRoles {
    enum { GroupRole = Qt::UserRole };
};

/// Grid of instance cards, divided into collapsible groups.
///
/// Every card has the same size, so positions are calculated instead of being stored per item. That keeps painting and
/// hit testing independent of the number of instances.
class InstanceView : public QAbstractItemView {
    Q_OBJECT

   public:
    explicit InstanceView(QWidget* parent = nullptr);
    ~InstanceView() override = default;

    void setModel(QAbstractItemModel* model) override;

    using visibilityFunction = std::function<bool(const QString&)>;
    void setSourceOfGroupCollapseStatus(visibilityFunction f) { m_fVisibility = std::move(f); }

    /// Show the contents of collapsed groups anyway, e.g. to not hide search results
    void setForceExpanded(bool force);

    /// rectangle of an item in content coordinates
    QRect geometryRect(const QModelIndex& index) const;
    /// rectangle of an item in viewport coordinates
    QRect visualRect(const QModelIndex& index) const override;
    QModelIndex indexAt(const QPoint& point) const override;
    QString groupNameAt(const QPoint& point);
    void setSelection(const QRect& rect, QItemSelectionModel::SelectionFlags commands) override;

    int horizontalOffset() const override;
    int verticalOffset() const override;
    void scrollContentsBy(int dx, int dy) override;
    void scrollTo(const QModelIndex& index, ScrollHint hint = EnsureVisible) override;

    QModelIndex moveCursor(CursorAction cursorAction, Qt::KeyboardModifiers modifiers) override;
    QRegion visualRegionForSelection(const QItemSelection& selection) const override;

    /// The first visible item
    QModelIndex firstIndex() const;

    void setPaintCat(bool visible);
    bool isPaintingCat() const { return m_cat != nullptr; }

    /// Text shown when there's nothing in the model
    void setPlaceholder(const QString& title, const QString& text);

    /// Item below the mouse cursor
    QModelIndex hoveredIndex() const { return m_hovered; }
    /// Whether the mouse cursor is over the launch button of the hovered item
    bool isLaunchButtonHovered() const { return m_launchHovered; }

   public slots:
    void updateGeometries() override;

   protected slots:
    void dataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QList<int>& roles) override;
    void rowsInserted(const QModelIndex& parent, int start, int end) override;
    void rowsAboutToBeRemoved(const QModelIndex& parent, int start, int end) override;
    void currentChanged(const QModelIndex& current, const QModelIndex& previous) override;

   signals:
    void droppedURLs(QList<QUrl> urls);
    void groupStateChanged(QString group, bool collapsed);
    /// The launch button on a card was clicked
    void launchRequested(QModelIndex index);

   protected:
    bool isIndexHidden(const QModelIndex& index) const override;
    bool viewportEvent(QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;

    void startDrag(Qt::DropActions supportedActions) override;

   private: /* methods */
    struct ItemPosition {
        int group = -1;
        int index = -1;  ///< position inside of the group
    };

    void ensureLayout() const;
    /// Calculate positions and the scroll range for the current width
    void layoutGroups();
    bool isCollapsed(const VisualGroup& group) const { return group.collapsed && !m_forceExpanded; }

    QPoint offset() const { return { horizontalOffset(), verticalOffset() }; }
    ItemPosition positionOf(const QModelIndex& index) const;
    QRect itemRect(const VisualGroup& group, int index) const;
    /// Part of the viewport that's below a scroll bar
    QRect overlaidArea() const;
    QRect headerRect(const VisualGroup& group) const;
    /// Calls f(row, content rect) for every item that intersects the given content rect
    void forEachItemIn(const QRect& rect, const std::function<void(int, const QRect&)>& f) const;
    /// index of the group at a content position, -1 if there's none
    int groupAt(const QPoint& pos) const;

    void updateHover(const QPoint& viewportPos);
    void setHover(const QModelIndex& index, bool launch, int header);
    void setDropTarget(int group);

    void paintHeader(QPainter* painter, const VisualGroup& group, const QRect& rect, bool hovered) const;
    void paintPlaceholder(QPainter* painter) const;
    void paintItem(QPainter* painter, const QStyleOptionViewItem& base, const QRect& rect, const QModelIndex& index) const;

   private: /* data */
    QList<VisualGroup> m_groups;
    QList<ItemPosition> m_positions;  ///< indexed by model row

    visibilityFunction m_fVisibility;
    bool m_forceExpanded = false;

    int m_columns = 1;
    QSize m_itemSize;

    CatPainter* m_cat = nullptr;
    QString m_placeholderTitle;
    QString m_placeholderText;

    QPersistentModelIndex m_hovered;
    bool m_launchHovered = false;
    int m_hoveredHeader = -1;
    int m_dropTarget = -1;

    /// where the current mouse action started, in content coordinates
    QPoint m_pressedPosition;
    QPersistentModelIndex m_pressedIndex;
    std::optional<QString> m_pressedHeader;
    bool m_pressedLaunch = false;
    int m_cursorColumn = -1;
};
