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

#include "LibrarySidebar.h"

#include <QAction>
#include <QButtonGroup>
#include <QDropEvent>
#include <QLabel>
#include <QMap>
#include <QMimeData>
#include <QScrollArea>
#include <QVBoxLayout>

#include "AppBar.h"
#include "FlatButton.h"
#include "InstanceList.h"
#include "ui/MacWindow.h"

namespace {
constexpr const char* s_groupProperty = "instanceGroup";
constexpr auto s_instanceMimeType = "application/x-instanceid";
}  // namespace

LibrarySidebar::LibrarySidebar(InstanceList* instances, QWidget* parent) : SidebarPane(parent), m_instances(instances)
{
    using Kind = FlatButton::Kind;
    setFixedWidth(216);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    if (MacWindow::hasUnifiedTitleBar(window())) {
        auto* bar = new AppBar(this);
        bar->setHasWindowButtons(true);
        outer->addWidget(bar);
    } else {
        outer->addSpacing(12);
    }
    auto* layout = new QVBoxLayout();
    layout->setContentsMargins(10, 0, 11, 10);
    layout->setSpacing(1);
    outer->addLayout(layout, 1);

    m_navigation = new QButtonGroup(this);
    m_library = new FlatButton(Kind::Nav, "library", {}, this);
    m_library->setCheckable(true);
    m_library->setChecked(true);
    m_navigation->addButton(m_library);
    layout->addWidget(m_library);

    m_groupsLabel = new QLabel(this);
    m_groupsLabel->setContentsMargins(10, 14, 0, 4);
    m_groupsLabel->setForegroundRole(QPalette::PlaceholderText);
    QFont font = m_groupsLabel->font();
    font.setPointSizeF(font.pointSizeF() - 2);
    font.setWeight(QFont::DemiBold);
    m_groupsLabel->setFont(font);
    layout->addWidget(m_groupsLabel);

    auto* scroll = new QScrollArea(this);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFocusPolicy(Qt::NoFocus);
    auto* groups = new QWidget(scroll);
    m_groupsLayout = new QVBoxLayout(groups);
    m_groupsLayout->setContentsMargins(0, 0, 0, 0);
    m_groupsLayout->setSpacing(1);
    m_groupsLayout->addStretch();
    scroll->setWidget(groups);
    scroll->viewport()->setAutoFillBackground(false);
    groups->setAutoFillBackground(false);
    layout->addWidget(scroll, 1);

    m_news = new QWidget(this);
    auto* newsLayout = new QHBoxLayout(m_news);
    newsLayout->setContentsMargins(0, 0, 0, 6);
    newsLayout->setSpacing(0);
    m_newsButton = new FlatButton(Kind::Nav, "news", {}, m_news);
    m_newsClose = new FlatButton(Kind::Ghost, "close", {}, m_news);
    m_newsClose->setIconSize({ 14, 14 });
    newsLayout->addWidget(m_newsButton, 1);
    newsLayout->addWidget(m_newsClose);
    m_news->hide();
    layout->addWidget(m_news);

    m_bottom = new QVBoxLayout();
    m_bottom->setSpacing(1);
    m_folders = new FlatButton(Kind::Nav, "folder", {}, this);
    m_help = new FlatButton(Kind::Nav, "help", {}, this);
    m_settings = new FlatButton(Kind::Nav, "settings", {}, this);
    m_account = new FlatButton(Kind::Nav, this);
    for (auto* button : { m_folders, m_help, m_settings, m_account }) {
        m_bottom->addWidget(button);
    }
    layout->addLayout(m_bottom);

    connect(m_navigation, &QButtonGroup::buttonClicked, this, [this](QAbstractButton* button) {
        const auto group = button->property(s_groupProperty);
        m_selected = group.isValid() ? std::optional(group.toString()) : std::nullopt;
        emit groupSelected(m_selected);
    });
    connect(m_newsButton, &FlatButton::clicked, this, &LibrarySidebar::newsClicked);
    connect(m_newsClose, &FlatButton::clicked, this, [this] {
        m_news->hide();
        emit newsDismissed();
    });

    // Changes come in bursts, e.g. one per instance when a group gets renamed
    m_updateTimer.setSingleShot(true);
    m_updateTimer.setInterval(0);
    connect(&m_updateTimer, &QTimer::timeout, this, &LibrarySidebar::updateGroups);
    const auto schedule = [this] { m_updateTimer.start(); };
    connect(instances, &QAbstractItemModel::rowsInserted, this, schedule);
    connect(instances, &QAbstractItemModel::rowsRemoved, this, schedule);
    connect(instances, &QAbstractItemModel::modelReset, this, schedule);
    connect(instances, &QAbstractItemModel::dataChanged, this, [schedule](const QModelIndex&, const QModelIndex&, const QList<int>& roles) {
        if (roles.isEmpty() || roles.contains(InstanceList::GroupRole)) {
            schedule();
        }
    });

    retranslate();
    updateGroups();
}

void LibrarySidebar::retranslate()
{
    m_library->setText(tr("Library"));
    m_groupsLabel->setText(tr("Groups"));
    m_folders->setText(tr("Folders"));
    m_help->setText(tr("Help"));
    m_settings->setText(tr("Settings"));
    m_newsClose->setToolTip(tr("Hide this news item"));
    m_newsClose->setAccessibleName(m_newsClose->toolTip());
    m_shownGroups.clear();  // "Ungrouped" is translated too
    m_updateTimer.start();
}

void LibrarySidebar::selectAll()
{
    m_library->click();
}

void LibrarySidebar::setNews(const QString& title)
{
    m_newsButton->setText(QString(title).replace('&', "&&"));
    m_newsButton->setToolTip(title);
    m_news->setVisible(!title.isEmpty());
}

void LibrarySidebar::addCloseButton(QAction* action)
{
    auto* button = new FlatButton(FlatButton::Kind::Nav, "close", action->text(), this);
    connect(button, &FlatButton::clicked, action, &QAction::trigger);
    m_bottom->addWidget(button);
}

void LibrarySidebar::updateGroups()
{
    QMap<QString, int> counts;
    for (int i = 0; i < m_instances->count(); i++) {
        counts[m_instances->index(i).data(InstanceList::GroupRole).toString()]++;
    }
    m_library->setTrailingText(QLocale().toString(m_instances->count()));

    QList<std::pair<QString, int>> groups(counts.constKeyValueBegin(), counts.constKeyValueEnd());
    std::ranges::sort(groups, [](const auto& a, const auto& b) {
        if (a.first.isEmpty() != b.first.isEmpty()) {
            return b.first.isEmpty();  // ungrouped goes last
        }
        return a.first.localeAwareCompare(b.first) < 0;
    });
    if (groups.size() == 1 && groups.first().first.isEmpty()) {
        groups.clear();
    }
    if (groups == m_shownGroups) {
        return;
    }
    m_shownGroups = groups;

    while (m_groupsLayout->count() > 1) {
        auto* item = m_groupsLayout->takeAt(0);
        m_navigation->removeButton(static_cast<QAbstractButton*>(item->widget()));
        item->widget()->hide();
        item->widget()->deleteLater();
        delete item;
    }
    bool selectedExists = !m_selected.has_value();
    for (const auto& [name, count] : std::as_const(groups)) {
        const QString title = name.isEmpty() ? tr("Ungrouped") : name;
        auto* button = new FlatButton(FlatButton::Kind::Nav, name.isEmpty() ? "ungrouped" : "tag", QString(title).replace('&', "&&"));
        button->setToolTip(title);
        button->setTrailingText(QLocale().toString(count));
        button->setProperty(s_groupProperty, name);
        button->setCheckable(true);
        button->setAcceptDrops(true);
        button->installEventFilter(this);
        m_navigation->addButton(button);
        m_groupsLayout->insertWidget(m_groupsLayout->count() - 1, button);
        if (m_selected == name) {
            button->setChecked(true);
            selectedExists = true;
        }
    }
    m_groupsLabel->setVisible(!groups.isEmpty());

    if (!selectedExists) {
        m_selected.reset();
        m_library->setChecked(true);
        emit groupSelected(m_selected);
    }
}

bool LibrarySidebar::eventFilter(QObject* watched, QEvent* event)
{
    // Instances can be dropped on a group to move them there
    const auto type = event->type();
    if (type == QEvent::DragEnter || type == QEvent::DragMove || type == QEvent::Drop) {
        auto* drop = static_cast<QDropEvent*>(event);
        if (!drop->mimeData()->hasFormat(s_instanceMimeType)) {
            return false;
        }
        drop->setDropAction(Qt::MoveAction);
        drop->accept();
        if (type == QEvent::Drop) {
            m_instances->setInstanceGroup(QString::fromUtf8(drop->mimeData()->data(s_instanceMimeType)),
                                          watched->property(s_groupProperty).toString());
        }
        return true;
    }
    return SidebarPane::eventFilter(watched, event);
}
