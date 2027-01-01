// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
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

#include "InstanceWindow.h"
#include "Application.h"

#include <QActionGroup>
#include <QCloseEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>

#include "DesktopServices.h"
#include "ui/MacWindow.h"
#include "ui/StandardMenus.h"
#include "ui/widgets/AppBar.h"
#include "ui/widgets/FlatButton.h"
#include "ui/widgets/PageContainer.h"

#include "InstancePageProvider.h"

#include "icons/IconList.h"

InstanceWindow::InstanceWindow(MinecraftInstance* instance, QWidget* parent) : QMainWindow(parent), m_instance(instance)
{
    setAttribute(Qt::WA_DeleteOnClose);

    setWindowTitle(m_instance->name());
    MacWindow::setUnifiedTitleBar(this);

    // Add page container
    {
        auto provider = std::make_shared<InstancePageProvider>(m_instance);
        m_container = new PageContainer(provider.get(), "console", this, PageContainer::Style::Window);
        m_container->setParentContainer(this);
        m_container->setSaveOnPageChange(true);
        m_container->setSections({
            { tr("Instance"), { "version", "managed_pack", "settings", "notes" } },
            { tr("Content"), { "mods", "coremods", "nilmods", "resourcepacks", "datapacks", "texturepacks", "shaderpacks" } },
            { tr("Game"), { "worlds", "servers", "screenshots", "gameoptions" } },
            { tr("Logs"), { "console", "logs" } },
        });
        setCentralWidget(m_container);
    }

    // Instance at the top of the sidebar
    {
        auto* header = new QWidget(this);
        auto* layout = new QHBoxLayout(header);
        layout->setContentsMargins(18, 2, 12, 10);
        layout->setSpacing(10);
        m_iconLabel = new QLabel(header);
        m_iconLabel->setFixedSize(36, 36);
        layout->addWidget(m_iconLabel);
        auto* texts = new QVBoxLayout();
        texts->setSpacing(0);
        m_nameLabel = new QLabel(header);
        m_nameLabel->setTextFormat(Qt::PlainText);
        QFont font = m_nameLabel->font();
        font.setWeight(QFont::DemiBold);
        m_nameLabel->setFont(font);
        m_versionLabel = new QLabel(header);
        m_versionLabel->setForegroundRole(QPalette::PlaceholderText);
        font = m_versionLabel->font();
        font.setPointSizeF(font.pointSizeF() - 2);
        m_versionLabel->setFont(font);
        for (auto* label : { m_nameLabel, m_versionLabel }) {
            label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        }
        texts->addStretch();
        texts->addWidget(m_nameLabel);
        texts->addWidget(m_versionLabel);
        texts->addStretch();
        layout->addLayout(texts, 1);
        m_container->setSidebarHeader(header);

        updateHeader();
        connect(m_instance, &BaseInstance::propertiesChanged, this, &InstanceWindow::updateHeader);
        connect(m_instance, &MinecraftInstance::componentSummaryChanged, this, &InstanceWindow::updateHeader);
    }

    // Buttons
    {
        auto* bar = m_container->appBar();
        m_restartButton = new FlatButton(FlatButton::Kind::Ghost, "restart", {}, bar);
        m_restartButton->setToolTip(tr("Restart the running instance"));
        m_restartButton->setAccessibleName(tr("Restart"));
        bar->addWidget(m_restartButton);
        connect(m_restartButton, &FlatButton::clicked, this, &InstanceWindow::restartInstance);

        m_killButton = new FlatButton(FlatButton::Kind::Secondary, "stop", tr("Stop"), bar);
        m_killButton->setToolTip(tr("Kill the running instance"));
        m_killButton->setDanger(true);
        bar->addWidget(m_killButton);
        connect(m_killButton, &FlatButton::clicked, this, [this] { APPLICATION->kill(m_instance); });

        m_launchButton = new FlatButton(FlatButton::Kind::Primary, "launch", tr("Play"), bar);
        m_launchMenu = new QMenu(this);
        m_launchButton->setMenu(m_launchMenu, true);
        bar->addWidget(m_launchButton);
        connect(m_launchButton, &FlatButton::clicked, this, &InstanceWindow::launch);
        connect(m_launchMenu, &QMenu::aboutToShow, this, [this] {
            qDeleteAll(m_launchMenu->findChildren<QMenu*>(Qt::FindDirectChildrenOnly));
            qDeleteAll(m_launchMenu->findChildren<QActionGroup*>(Qt::FindDirectChildrenOnly));
            m_launchMenu->clear();
            m_instance->populateLaunchMenu(m_launchMenu);
            for (auto* action : m_launchMenu->actions()) {
                action->setShortcutContext(Qt::WidgetShortcut);  // handled below
            }
        });

        updateButtons();
        connect(m_instance, &BaseInstance::profilerChanged, this, &InstanceWindow::updateButtons);
        connect(APPLICATION, &Application::globalSettingsApplied, this, &InstanceWindow::updateButtons);
    }

    // Menu bar and shortcuts
    {
        auto* play = new QAction(tr("&Play"), this);
        play->setShortcuts({ QKeySequence(tr("Ctrl+Return")), QKeySequence::Open });
        connect(play, &QAction::triggered, this, &InstanceWindow::launch);
        auto* stop = new QAction(tr("&Stop"), this);
        stop->setShortcut(QKeySequence(tr("Ctrl+K")));
        connect(stop, &QAction::triggered, this, [this] {
            if (m_instance->isRunning()) {
                APPLICATION->kill(m_instance);
            }
        });
        auto* folder = new QAction(tr("Open &Folder"), this);
        folder->setShortcut(QKeySequence(tr("Ctrl+Shift+F")));
        connect(folder, &QAction::triggered, this, [this] { DesktopServices::openPath(QFileInfo(m_instance->gameRoot()), true); });
        auto* help = new QAction(tr("&Help for This Page"), this);
        help->setShortcut(QKeySequence::HelpContents);
        connect(help, &QAction::triggered, m_container, &PageContainer::help);
        const QList<QAction*> actions{ play, stop, folder, help };
        addActions(actions);
        if (auto* fileMenu = StandardMenus::install(this, QT_TRANSLATE_NOOP("StandardMenus", "&Instance"))) {
            fileMenu->insertActions(fileMenu->actions().constFirst(), actions);
        }
    }

    // restore window state
    {
        setMinimumSize(640, 420);
        resize(1000, 700);
        auto base64Geometry = APPLICATION->settings()->get("ConsoleWindowGeometry").toString().toUtf8();
        restoreGeometry(QByteArray::fromBase64(base64Geometry));
    }

    // set up instance and launch process recognition
    {
        auto launchTask = m_instance->getLaunchTask();
        instanceLaunchTaskChanged(launchTask);
        connect(m_instance, &BaseInstance::launchTaskChanged, this, &InstanceWindow::instanceLaunchTaskChanged);
        connect(m_instance, &BaseInstance::runningStatusChanged, this, &InstanceWindow::runningStateChanged);
    }

    // set up instance destruction detection
    {
        connect(m_instance, &BaseInstance::statusChanged, this, &InstanceWindow::on_instanceStatusChanged);
    }

    // add ourself as the modpack page's instance window
    {
        static_cast<ManagedPackPage*>(m_container->getPage("managed_pack"))->setInstanceWindow(this);
    }

    show();
}

void InstanceWindow::on_instanceStatusChanged(BaseInstance::Status, BaseInstance::Status newStatus)
{
    if (newStatus == BaseInstance::Status::Gone) {
        m_doNotSave = true;
        close();
    }
}

void InstanceWindow::updateButtons()
{
    const bool running = m_instance->isRunning();

    m_launchButton->setVisible(!running);
    m_launchButton->setEnabled(m_instance->canLaunch());
    m_restartButton->setVisible(running);
    m_restartButton->setEnabled(running && !m_restartQueued);
    m_killButton->setVisible(running);
}

void InstanceWindow::updateHeader()
{
    const auto icon = APPLICATION->icons()->getIcon(m_instance->iconKey());
    setWindowIcon(icon);
    setWindowTitle(m_instance->name());
    m_iconLabel->setPixmap(icon.pixmap(QSize(36, 36), devicePixelRatio()));
    m_nameLabel->setText(m_instance->name());
    m_nameLabel->setToolTip(m_instance->name());
    m_versionLabel->setText(m_instance->componentSummary().toString());
}

void InstanceWindow::launch()
{
    if (m_instance->canLaunch()) {
        APPLICATION->launch(m_instance);
    }
}

void InstanceWindow::instanceLaunchTaskChanged(LaunchTask* proc)
{
    m_proc = proc;
}

void InstanceWindow::runningStateChanged(bool running)
{
    updateButtons();
    m_container->refreshContainer();
    if (running) {
        selectPage("log");
    } else if (m_restartQueued) {
        m_restartQueued = false;
        // Wait until the current launch controller has handled the stopped instance before launching again.
        QTimer::singleShot(0, this, [this] {
            APPLICATION->launch(m_instance);
            updateButtons();
        });
    }
}

void InstanceWindow::restartInstance()
{
    if (!m_instance->isRunning()) {
        return;
    }

    m_restartQueued = APPLICATION->kill(m_instance);
    updateButtons();
}

bool InstanceWindow::event(QEvent* event)
{
    if (event->type() == QEvent::WindowDeactivate && !m_ignoreDeactivate) {
        m_container->selectedPage()->apply();
    }
    return QMainWindow::event(event);
}

void InstanceWindow::closeEvent(QCloseEvent* event)
{
    bool proceed = true;
    if (!m_doNotSave) {
        proceed &= m_container->prepareToClose();
    }

    if (!proceed) {
        return;
    }

    APPLICATION->settings()->set("ConsoleWindowGeometry", QString::fromUtf8(saveGeometry().toBase64()));
    emit isClosing();
    // HACK: avoid double apply, since closing also causes a deactivate
    m_ignoreDeactivate = true;
    event->accept();
}

bool InstanceWindow::saveAll()
{
    return m_container->saveAll();
}

QString InstanceWindow::instanceId()
{
    return m_instance->id();
}

bool InstanceWindow::selectPage(QString pageId)
{
    return m_container->selectPage(pageId);
}

void InstanceWindow::refreshContainer()
{
    m_container->refreshContainer();
}

BasePage* InstanceWindow::selectedPage() const
{
    return m_container->selectedPage();
}

bool InstanceWindow::requestClose()
{
    if (m_container->prepareToClose()) {
        close();
        return true;
    }
    return false;
}
