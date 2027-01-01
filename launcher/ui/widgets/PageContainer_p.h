/* Copyright 2013-2021 MultiMC Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <QEvent>
#include <QHash>
#include <QListView>
#include <QPainter>
#include <QScrollBar>
#include <QStyledItemDelegate>

#include "ui/themes/UiKit.h"

class BasePage;
const int pageIconSize = 18;
const int pageRowHeight = 32;
const int pageSectionHeight = 30;

/// Heading above the item, empty if there's none
enum { PageSectionRole = Qt::UserRole + 1 };

class PageViewDelegate : public QStyledItemDelegate {
   public:
    PageViewDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

    static QString headingOf(const QModelIndex& index)
    {
        const auto section = index.data(PageSectionRole).toString();
        // pages can be hidden, so it's not always above the same one
        return index.row() > 0 && index.siblingAtRow(index.row() - 1).data(PageSectionRole).toString() == section ? QString() : section;
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QSize size = QStyledItemDelegate::sizeHint(option, index);
        size.setHeight(pageRowHeight + (headingOf(index).isEmpty() ? 0 : pageSectionHeight));
        size.rwidth() += 16;
        return size;
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        const auto c = UiKit::colors(opt.palette);
        const bool ltr = opt.direction == Qt::LeftToRight;
        const auto alignment = Qt::AlignVCenter | (ltr ? Qt::AlignLeft : Qt::AlignRight);
        painter->save();

        QRect rect = opt.rect;
        if (const auto heading = headingOf(index); !heading.isEmpty()) {
            QFont font = opt.font;
            font.setPointSizeF(font.pointSizeF() - 2);
            font.setWeight(QFont::DemiBold);
            painter->setFont(font);
            painter->setPen(c.muted);
            painter->drawText(QRect(rect.left() + 10, rect.top() + 8, rect.width() - 20, pageSectionHeight - 8), alignment, heading);
            rect.setTop(rect.top() + pageSectionHeight);
        }

        const bool selected = opt.state & QStyle::State_Selected;
        const bool hovered = opt.state & QStyle::State_MouseOver;
        if (selected || hovered) {
            UiKit::drawPanel(painter, rect, UiKit::s_radius, UiKit::withAlpha(c.text, selected ? 0.12 : 0.05));
        }
        const QRect icon(rect.left() + 10, rect.center().y() - pageIconSize / 2 + 1, pageIconSize, pageIconSize);
        opt.icon.paint(painter, QStyle::visualRect(opt.direction, rect, icon));
        painter->setFont(opt.font);
        painter->setPen(c.text);
        const QRect text = QStyle::visualRect(opt.direction, rect, rect.adjusted(10 + pageIconSize + 9, 0, -8, 0));
        painter->drawText(text, alignment, opt.fontMetrics.elidedText(opt.text, Qt::ElideRight, text.width()));
        painter->restore();
    }
};

class PageModel : public QAbstractListModel {
   public:
    PageModel(QObject* parent = 0) : QAbstractListModel(parent)
    {
        QPixmap empty(pageIconSize, pageIconSize);
        empty.fill(Qt::transparent);
        m_emptyIcon = QIcon(empty);
    }
    virtual ~PageModel() {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const { return parent.isValid() ? 0 : m_pages.size(); }
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const
    {
        switch (role) {
            case Qt::DisplayRole:
                return m_pages.at(index.row())->displayName();
            case PageSectionRole:
                return m_sections.value(m_pages.at(index.row())->id());
            case Qt::DecorationRole: {
                QIcon icon = m_pages.at(index.row())->icon();
                if (icon.isNull())
                    icon = m_emptyIcon;
#ifdef Q_OS_WIN
                // HACK: fixes icon stretching on windows. TODO: report Qt bug for this
                return QIcon(icon.pixmap(QSize(48, 48)));
#else
                return icon;
#endif
            }
        }
        return QVariant();
    }

    void setPages(const QList<BasePage*>& pages)
    {
        beginResetModel();
        m_pages = pages;
        endResetModel();
    }
    const QList<BasePage*>& pages() const { return m_pages; }

    BasePage* findPageEntryById(QString id)
    {
        for (auto page : m_pages) {
            if (page->id() == id)
                return page;
        }
        return nullptr;
    }

    QList<BasePage*> m_pages;
    QHash<QString, QString> m_sections;  // page id -> heading
    QIcon m_emptyIcon;
};

class PageView : public QListView {
   public:
    PageView(QWidget* parent = 0) : QListView(parent)
    {
        setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Expanding);
        setItemDelegate(new PageViewDelegate(this));
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setFrameShape(QFrame::NoFrame);
        viewport()->setAutoFillBackground(false);
        setSpacing(0);
        setMouseTracking(true);
    }

    virtual QSize sizeHint() const
    {
        int width = qMax(sizeHintForColumn(0) + frameWidth() * 2 + 12, 170);
        if (verticalScrollBar()->isVisible())
            width += verticalScrollBar()->width();
        return QSize(width, 100);
    }

    virtual bool eventFilter(QObject* obj, QEvent* event)
    {
        if (obj == verticalScrollBar() && (event->type() == QEvent::Show || event->type() == QEvent::Hide))
            updateGeometry();
        return QListView::eventFilter(obj, event);
    }
};
