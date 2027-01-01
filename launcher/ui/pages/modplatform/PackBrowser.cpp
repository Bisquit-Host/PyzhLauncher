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

#include "PackBrowser.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStackedWidget>
#include <QTreeView>

#include "tasks/Task.h"
#include "ui/widgets/EmptyHint.h"
#include "ui/widgets/ProjectDescriptionPage.h"
#include "ui/widgets/ProjectItem.h"

PackBrowser::PackBrowser(QWidget* page, const Parts& parts) : QObject(page), m_page(page), m_parts(parts)
{
    const auto oldWidgets = page->findChildren<QWidget*>(Qt::FindDirectChildrenOnly);
    delete page->layout();

    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    QList<QWidget*> used;
    auto* top = new QHBoxLayout();
    top->setSpacing(8);
    parts.search->setClearButtonEnabled(true);
    top->addWidget(parts.search, 1);
    used.append(parts.search);
    for (auto* action : parts.actions) {
        top->addWidget(action);
        used.append(action);
        if (auto* button = qobject_cast<QPushButton*>(action)) {
            button->setAutoDefault(false);
        }
    }
    if (parts.filterButton) {
        parts.filterButton->setCheckable(true);
        parts.filterButton->setAutoDefault(false);
        top->addWidget(parts.filterButton);
        used.append(parts.filterButton);
        connect(parts.filterButton, &QPushButton::toggled, parts.filters, &QWidget::setVisible);
    }
    layout->addLayout(top);

    auto* splitter = new QSplitter(page);
    splitter->setChildrenCollapsible(false);
    layout->addWidget(splitter, 1);
    used.append(splitter);
    if (parts.filters) {
        const bool visible = !parts.filters->isHidden();
        splitter->addWidget(parts.filters);
        parts.filters->setVisible(visible);
    }

    for (auto* view : parts.views) {
        view->setFrameShape(QFrame::NoFrame);
        view->setAlternatingRowColors(false);
        view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        view->setMouseTracking(true);
        view->setItemDelegate(new ProjectItemDelegate(view));
        if (auto* tree = qobject_cast<QTreeView*>(view)) {
            tree->setHeaderHidden(true);
            tree->setIndentation(0);
            tree->setRootIsDecorated(false);
        }
        m_hints.append(new EmptyHint(view, {}));

        connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& current) {
            if (!current.isValid()) {
                showNothing();
            }
        });
        // the selection is lost without a signal
        connect(view->model(), &QAbstractItemModel::modelReset, this, &PackBrowser::showNothing);
        // icons are loaded when they're needed
        connect(view->model(), &QAbstractItemModel::dataChanged, this, &PackBrowser::updateIcon);
    }
    auto* list = parts.viewContainer ? parts.viewContainer : parts.views.first();
    list->setMinimumWidth(230);
    splitter->addWidget(list);
    list->show();

    // On top of the list, so that nothing moves when it's shown
    m_progress = new ProgressWidget(list, false);
    m_progress->layout()->setContentsMargins(0, 0, 0, 0);
    m_progress->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_progress->progressFormat("");
    m_progress->hideIfInactive(true);
    m_progress->hide();
    list->installEventFilter(this);

    if (parts.description) {
        m_details = new QStackedWidget(splitter);
        m_details->setMinimumWidth(270);
        auto* hint = new QLabel(tr("Select a modpack to see more about it"), m_details);
        hint->setAlignment(Qt::AlignCenter);
        hint->setWordWrap(true);
        hint->setForegroundRole(QPalette::PlaceholderText);
        m_details->addWidget(hint);

        auto* details = new QWidget(m_details);
        auto* detailsLayout = new QVBoxLayout(details);
        detailsLayout->setContentsMargins(8, 3, 0, 0);
        detailsLayout->setSpacing(12);
        m_header = new ProjectHeader(details);
        detailsLayout->addWidget(m_header);
        if (parts.version) {
            // The names of some versions are very long, they mustn't make the window wider
            parts.version->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            parts.version->setMinimumContentsLength(12);
            parts.version->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            parts.version->setAccessibleName(tr("Version"));
            detailsLayout->addWidget(parts.version);
        }
        detailsLayout->addWidget(parts.description, 1);
        m_details->addWidget(details);
    }
    const int listIndex = splitter->indexOf(list);
    splitter->setStretchFactor(listIndex, 4);
    if (m_details) {
        splitter->setStretchFactor(listIndex + 1, 5);
        splitter->setSizes(parts.filters ? QList<int>{ 210, 340, 420 } : QList<int>{ 340, 420 });
    }

    if (parts.note) {
        QFont font = m_page->font();
        parts.note->setFont(font);
        parts.note->setWordWrap(true);
        parts.note->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        parts.note->setForegroundRole(QPalette::PlaceholderText);
        layout->addWidget(parts.note);
        used.append(parts.note);
    }

    // What's left belonged to the old layout. It can't be deleted, the form still translates it.
    for (auto* widget : oldWidgets) {
        if (widget->parentWidget() == page && !used.contains(widget)) {
            widget->hide();
        }
    }
    setSearching(false);
}

void PackBrowser::watch(Task* task)
{
    if (!task) {
        return;
    }
    setSearching(true);
    connect(task, &Task::finished, this, [this] { setSearching(false); });
    m_progress->watch(task);
}

void PackBrowser::setSearching(bool searching)
{
    for (auto* hint : std::as_const(m_hints)) {
        if (searching) {
            hint->setText(tr("Searching…"));
        } else {
            hint->setText(tr("No modpacks found"));
        }
    }
}

void PackBrowser::showProject(const ProjectHeader::Info& info, const QString& html)
{
    m_header->setInfo(info);
    m_parts.description->flush();
    m_parts.description->setContent(html);
    m_details->setCurrentIndex(1);
    updateIcon();
}

void PackBrowser::showNothing()
{
    if (m_details) {
        m_details->setCurrentIndex(0);
    }
}

void PackBrowser::updateIcon()
{
    if (!m_details || m_details->currentIndex() != 1) {
        return;
    }
    for (const auto* view : std::as_const(m_parts.views)) {
        if (view->isVisibleTo(m_page) && view->currentIndex().isValid()) {
            m_header->setIcon(view->currentIndex().data(Qt::DecorationRole).value<QIcon>());
        }
    }
}

bool PackBrowser::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Resize) {
        m_progress->setGeometry(2, 0, static_cast<QWidget*>(watched)->width() - 4, 4);
    }
    return QObject::eventFilter(watched, event);
}
