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

#include "InstanceDetailsPanel.h"

#include <QAction>
#include <QDateTime>
#include <QGridLayout>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QScrollArea>
#include <QVBoxLayout>

#include "Application.h"
#include "EditableLabel.h"
#include "FlatButton.h"
#include "MMCTime.h"
#include "minecraft/MinecraftInstance.h"
#include "settings/SettingsObject.h"
#include "ui/themes/UiKit.h"

namespace {
QString relativeDate(const QDateTime& time)
{
    const qint64 days = time.date().daysTo(QDate::currentDate());
    if (days <= 0) {
        return InstanceDetailsPanel::tr("Today, %1").arg(QLocale().toString(time.time(), QLocale::ShortFormat));
    }
    if (days == 1) {
        return InstanceDetailsPanel::tr("Yesterday");
    }
    if (days < 14) {
        return InstanceDetailsPanel::tr("%1 days ago").arg(days);
    }
    return QLocale().toString(time.date(), QLocale::ShortFormat);
}
}  // namespace

InstanceDetailsPanel::InstanceDetailsPanel(QWidget* parent) : QWidget(parent)
{
    using Kind = FlatButton::Kind;
    setFixedWidth(252);

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(1, 0, 0, 0);
    m_scroll = new QScrollArea(this);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_scroll->setFocusPolicy(Qt::NoFocus);
    outer->addWidget(m_scroll);
    m_content = new QWidget(m_scroll);
    m_content->setContentsMargins(16, 8, 16, 16);
    m_scroll->setWidget(m_content);
    m_scroll->viewport()->setAutoFillBackground(false);
    m_content->setAutoFillBackground(false);
    auto* layout = new QVBoxLayout(m_content);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(7);

    m_icon = new FlatButton(Kind::Ghost, m_content);
    m_icon->setIconSize({ 72, 72 });
    m_icon->setFixedSize(88, 88);
    layout->addWidget(m_icon, 0, Qt::AlignHCenter);

    m_name = new EditableLabel(m_content);
    QFont font = m_name->font();
    font.setPointSizeF(font.pointSizeF() + 2);
    font.setWeight(QFont::DemiBold);
    m_name->setFont(font);
    layout->addWidget(m_name);

    m_version = new QLabel(m_content);
    m_version->setAlignment(Qt::AlignHCenter);
    m_version->setForegroundRole(QPalette::PlaceholderText);
    m_version->setWordWrap(true);
    layout->addWidget(m_version);
    layout->addSpacing(6);

    m_launch = new FlatButton(Kind::Primary, "launch", {}, m_content);
    m_stop = new FlatButton(Kind::Secondary, "stop", {}, m_content);
    m_stop->setDanger(true);
    layout->addWidget(m_launch);
    layout->addWidget(m_stop);

    m_edit = new FlatButton(Kind::Secondary, "instance-settings", {}, m_content);
    layout->addWidget(m_edit);
    layout->addSpacing(8);

    m_mods = new FlatButton(Kind::Nav, "loadermods", {}, m_content);
    m_worlds = new FlatButton(Kind::Nav, "worlds", {}, m_content);
    m_screenshots = new FlatButton(Kind::Nav, "screenshots", {}, m_content);
    m_logs = new FlatButton(Kind::Nav, "log", {}, m_content);
    m_folder = new FlatButton(Kind::Nav, "viewfolder", {}, m_content);
    m_more = new FlatButton(Kind::Nav, "more", {}, m_content);
    auto* links = new QVBoxLayout();
    links->setSpacing(1);
    for (auto* button : { m_mods, m_worlds, m_screenshots, m_logs, m_folder }) {
        links->addWidget(button);
    }
    layout->addLayout(links);
    layout->addSpacing(8);
    m_actionsLayout = new QVBoxLayout();
    m_actionsLayout->setSpacing(1);
    m_actionsLayout->addWidget(m_more);
    layout->addLayout(m_actionsLayout);
    layout->addStretch();

    m_stats = new QWidget(m_content);
    auto* stats = new QGridLayout(m_stats);
    stats->setContentsMargins(10, 0, 10, 0);
    stats->setVerticalSpacing(4);
    stats->setColumnStretch(1, 1);
    const auto addRow = [&](int row, QLabel*& label, QLabel*& value) {
        label = new QLabel(m_stats);
        label->setForegroundRole(QPalette::PlaceholderText);
        value = new QLabel(m_stats);
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        for (auto* text : { label, value }) {
            QFont small = text->font();
            small.setPointSizeF(small.pointSizeF() - 1);
            text->setFont(small);
        }
        stats->addWidget(label, row, 0);
        stats->addWidget(value, row, 1);
    };
    addRow(0, m_lastPlayedLabel, m_lastPlayed);
    addRow(1, m_playtimeLabel, m_playtime);
    layout->addWidget(m_stats);

    connect(m_icon, &FlatButton::clicked, this, &InstanceDetailsPanel::iconClicked);
    connect(m_name, &EditableLabel::textChanged, this, &InstanceDetailsPanel::renamed);
    connect(m_launch, &FlatButton::clicked, this, &InstanceDetailsPanel::launchClicked);
    connect(m_stop, &FlatButton::clicked, this, &InstanceDetailsPanel::stopClicked);
    connect(m_edit, &FlatButton::clicked, this, &InstanceDetailsPanel::editClicked);
    connect(m_mods, &FlatButton::clicked, this, [this] { emit pageRequested("mods"); });
    connect(m_worlds, &FlatButton::clicked, this, [this] { emit pageRequested("worlds"); });
    connect(m_screenshots, &FlatButton::clicked, this, [this] { emit pageRequested("screenshots"); });
    connect(m_logs, &FlatButton::clicked, this, [this] { emit pageRequested("console"); });

    retranslate();
    refresh();
}

void InstanceDetailsPanel::retranslate()
{
    m_icon->setToolTip(tr("Change the instance's icon."));
    m_icon->setAccessibleName(tr("Change icon"));
    m_launch->setText(tr("Play"));
    m_stop->setText(tr("Stop"));
    m_stop->setToolTip(tr("Kill the running instance."));
    m_edit->setText(tr("Edit"));
    m_mods->setText(tr("Mods"));
    m_worlds->setText(tr("Worlds"));
    m_screenshots->setText(tr("Screenshots"));
    m_logs->setText(tr("Log"));
    m_folder->setText(tr("Folder"));
    m_more->setText(tr("More"));
    m_lastPlayedLabel->setText(tr("Last played"));
    m_playtimeLabel->setText(tr("Playtime"));
}

void InstanceDetailsPanel::setLaunchMenu(QMenu* menu)
{
    m_launch->setMenu(menu, true);
}

void InstanceDetailsPanel::setActions(const QList<std::pair<QAction*, QString>>& actions)
{
    m_moreMenu = new QMenu(this);
    m_more->setMenu(m_moreMenu);
    for (const auto& [action, icon] : actions) {
        auto* button = new FlatButton(FlatButton::Kind::Nav, icon, {}, m_content);
        const auto update = [button, action = action] {
            auto text = action->text();
            text.remove(QStringLiteral("..."));
            button->setText(text);
            button->setToolTip(action->toolTip());
            button->setEnabled(action->isEnabled());
            button->setMenu(action->menu());
        };
        update();
        connect(action, &QAction::changed, button, update);
        connect(button, &FlatButton::clicked, action, &QAction::trigger);
        m_actionsLayout->insertWidget(m_actionsLayout->count() - 1, button);
        m_actions.append({ action, button });
    }
    updateOverflow();
}

void InstanceDetailsPanel::updateOverflow()
{
    if (m_actions.isEmpty() || m_updating) {
        return;
    }
    m_updating = true;
    const auto show = [this](qsizetype count) {
        for (qsizetype i = 0; i < m_actions.size(); i++) {
            m_actions.at(i).second->setVisible(i < count);
        }
        m_more->setVisible(count < m_actions.size());
        m_content->layout()->activate();
        const auto* layout = m_content->layout();
        const auto margins = m_content->contentsMargins();
        const int width = m_scroll->viewport()->width() - margins.left() - margins.right();
        const int height =
            (layout->hasHeightForWidth() ? layout->heightForWidth(width) : layout->sizeHint().height()) + margins.top() + margins.bottom();
        return height <= m_scroll->viewport()->height();
    };
    // Only use the menu for what doesn't fit
    qsizetype count = m_actions.size();
    while (!show(count) && count > 0) {
        count--;
    }
    m_moreMenu->clear();
    for (qsizetype i = count; i < m_actions.size(); i++) {
        m_moreMenu->addAction(m_actions.at(i).first);
    }
    m_updating = false;
}

void InstanceDetailsPanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateOverflow();
}

void InstanceDetailsPanel::setFolderMenu(QMenu* menu)
{
    m_folder->setMenu(menu);
}

void InstanceDetailsPanel::setInstanceIcon(const QIcon& icon)
{
    m_icon->setIcon(icon);
}

void InstanceDetailsPanel::setInstance(MinecraftInstance* instance)
{
    m_instance = instance;
    refresh();
}

void InstanceDetailsPanel::refresh()
{
    m_content->setVisible(m_instance != nullptr);
    if (!m_instance) {
        return;
    }
    m_name->setText(m_instance->name());

    const auto& summary = m_instance->componentSummary();
    QString version = summary.toString();
    if (!summary.loaderVersion.isEmpty()) {
        version += ' ' + summary.loaderVersion;
    }
    if (m_instance->hasCrashed()) {
        version = tr("Crashed");
    } else if (m_instance->hasVersionBroken()) {
        version = tr("Broken");
    }
    m_version->setText(version);
    m_version->setVisible(!version.isEmpty());

    const bool running = m_instance->isRunning();
    m_launch->setVisible(!running);
    m_launch->setEnabled(m_instance->canLaunch());
    m_stop->setVisible(running);
    m_edit->setEnabled(m_instance->canEdit());

    // the text above can take up a different number of lines now
    QMetaObject::invokeMethod(this, &InstanceDetailsPanel::updateOverflow, Qt::QueuedConnection);

    const bool showTime = m_instance->settings()->get("ShowGameTime").toBool();
    m_stats->setVisible(showTime);
    if (showTime) {
        const auto lastLaunch = m_instance->lastLaunch();
        m_lastPlayed->setText(lastLaunch > 0 ? relativeDate(QDateTime::fromMSecsSinceEpoch(lastLaunch)) : tr("Never"));
        const auto total = m_instance->totalTimePlayed();
        const bool noDays = APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool();
        m_playtime->setText(total > 0 ? Time::prettifyDuration(total, noDays) : QStringLiteral("–"));
    }
}

void InstanceDetailsPanel::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    QPainter painter(this);
    const auto c = UiKit::colors(palette());
    const int x = layoutDirection() == Qt::LeftToRight ? 0 : width() - 1;
    painter.fillRect(x, 0, 1, height(), c.border);
}
