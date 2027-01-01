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
 *      Authors: Andrew Okin
 *               Peterix
 *               Orochimarufan <orochimarufan.x3@gmail.com>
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

#include "Application.h"
#include "BuildConfig.h"
#include "FileSystem.h"

#include "MainWindow.h"
#include "ui/GuiUtil.h"
#include "ui_MainWindow.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <QVariant>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QScrollBar>
#include <QShortcut>
#include <QWidget>
#include <memory>

#include <BaseInstance.h>
#include <BuildConfig.h>
#include <DesktopServices.h>
#include <InstanceList.h>
#include <MMCZip.h>
#include <icons/IconList.h>
#include <java/JavaInstallList.h>
#include <java/JavaUtils.h>
#include <launch/LaunchTask.h>
#include <minecraft/MinecraftInstance.h>
#include <minecraft/auth/AccountList.h>
#include <net/ApiRequest.h>
#include <net/NetJob.h>
#include <news/NewsChecker.h>
#include <tools/BaseProfiler.h>
#include <updater/ExternalUpdater.h>
#include "InstanceWindow.h"

#include "ui/MacWindow.h"
#include "ui/StandardMenus.h"
#include "ui/dialogs/AboutDialog.h"
#include "ui/dialogs/CopyInstanceDialog.h"
#include "ui/dialogs/CreateShortcutDialog.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ExportInstanceDialog.h"
#include "ui/dialogs/ExportPackDialog.h"
#include "ui/dialogs/IconPickerDialog.h"
#include "ui/dialogs/ImportResourceDialog.h"
#include "ui/dialogs/NewInstanceDialog.h"
#include "ui/dialogs/NewsDialog.h"
#include "ui/dialogs/ProgressDialog.h"
#include "ui/dialogs/skins/SkinManageDialog.h"
#include "ui/instanceview/InstanceCardDelegate.h"
#include "ui/instanceview/InstanceProxyModel.h"
#include "ui/instanceview/InstanceView.h"
#include "ui/themes/ThemeManager.h"
#include "ui/themes/UiKit.h"
#include "ui/widgets/AppBar.h"
#include "ui/widgets/FlatButton.h"
#include "ui/widgets/InstanceDetailsPanel.h"
#include "ui/widgets/LibrarySidebar.h"

#include "settings/Setting.h"

#include "minecraft/PackProfile.h"
#include "minecraft/VersionFile.h"
#include "minecraft/WorldList.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ResourcePackFolderModel.h"
#include "minecraft/mod/ShaderPackFolderModel.h"
#include "minecraft/mod/TexturePackFolderModel.h"
#include "minecraft/mod/tasks/LocalResourceParse.h"

#include "modplatform/ModIndex.h"
#include "modplatform/flame/FlameAPI.h"
#include "modplatform/flame/FlameModIndex.h"
#include "modplatform/modrinth/ModrinthAPI.h"

#include "KonamiCode.h"

#include "InstanceCopyTask.h"
#include "InstanceDirUpdate.h"

#include "Json.h"

#include "MMCTime.h"

namespace {
QString profileInUseFilter(const QString& profile, bool used)
{
    if (used) {
        return QObject::tr("%1 (in use)").arg(profile);
    } else {
        return profile;
    }
}
}  // namespace

namespace {
// The panels are hidden in windows that are smaller than this
constexpr int s_sidebarMinWidth = 720;
constexpr int s_detailsMinWidth = 900;
}  // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent), ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    MacWindow::setUnifiedTitleBar(this);
    ui->centralWidget->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
    setMinimumSize(480, 360);

    setWindowIcon(APPLICATION->logo());
    setWindowTitle(APPLICATION->applicationDisplayName());
#ifndef QT_NO_ACCESSIBILITY
    setAccessibleName(BuildConfig.LAUNCHER_DISPLAYNAME);
#endif

    m_newsChecker.reset(new NewsChecker(APPLICATION->network(), BuildConfig.NEWS_RSS_URL));

    m_sidebar = new LibrarySidebar(APPLICATION->instances(), ui->centralWidget);
    m_details = new InstanceDetailsPanel(ui->centralWidget);
    ui->horizontalLayout->addWidget(m_sidebar);
    ui->horizontalLayout->addWidget(createLibrary(), 1);

    createMenus();
    createShortcuts();

    // Panels
    {
        ui->actionToggleSidebar->setChecked(APPLICATION->settings()->get("SidebarVisible").toBool());
        ui->actionToggleDetails->setChecked(APPLICATION->settings()->get("DetailsPanelVisible").toBool());
        connect(ui->actionToggleSidebar, &QAction::triggered, this, [this] { togglePanel(m_sidebar, "SidebarVisible", m_forceSidebar); });
        connect(ui->actionToggleDetails, &QAction::triggered, this,
                [this] { togglePanel(m_details, "DetailsPanelVisible", m_forceDetails); });
        updatePanels();

        connect(m_sidebar, &LibrarySidebar::groupSelected, this, &MainWindow::filterByGroup);
        connect(m_sidebar->settingsButton(), &FlatButton::clicked, ui->actionSettings, &QAction::trigger);
        connect(m_sidebar, &LibrarySidebar::newsClicked, this, &MainWindow::newsButtonClicked);
        connect(m_sidebar, &LibrarySidebar::newsDismissed, this, &MainWindow::dismissNews);

        connect(m_details, &InstanceDetailsPanel::launchClicked, this, &MainWindow::on_actionLaunchInstance_triggered);
        connect(m_details, &InstanceDetailsPanel::stopClicked, this, &MainWindow::on_actionKillInstance_triggered);
        connect(m_details, &InstanceDetailsPanel::editClicked, this, &MainWindow::on_actionEditInstance_triggered);
        connect(m_details, &InstanceDetailsPanel::iconClicked, this, &MainWindow::on_actionChangeInstIcon_triggered);
        connect(m_details, &InstanceDetailsPanel::pageRequested, this, &MainWindow::showInstancePage);
        connect(m_details, &InstanceDetailsPanel::renamed, this, [this](const QString& newName) {
            if (m_selectedInstance == nullptr) {
                return;
            }
            auto* instances = APPLICATION->instances();
            const auto oldName = m_selectedInstance->name();
            const bool ok = instances->setData(instances->index(instances->getInstIndex(m_selectedInstance)), newName, Qt::EditRole);
            m_details->refresh();
            if (ok) {
                handleInstanceRename(oldName, m_selectedInstance->name());
            }
        });
    }

    // Moving through the list quickly shouldn't write the settings and parse version files for every step
    m_selectionTimer.setSingleShot(true);
    m_selectionTimer.setInterval(250);
    connect(&m_selectionTimer, &QTimer::timeout, this, [this] {
        storeSelection();
        ensureComponentsLoaded();
    });

    // hide, disable and show stuff
    {
        ui->actionReportBug->setVisible(!BuildConfig.BUG_TRACKER_URL.isEmpty());
        ui->actionMATRIX->setVisible(!BuildConfig.MATRIX_URL.isEmpty());
        ui->actionDISCORD->setVisible(!BuildConfig.DISCORD_URL.isEmpty());
        ui->actionREDDIT->setVisible(!BuildConfig.SUBREDDIT_URL.isEmpty());

        ui->actionCheckUpdate->setVisible(APPLICATION->updaterEnabled());

#ifndef Q_OS_MACOS
        ui->actionAddToPATH->setVisible(false);
#endif

        // disabled until we have an instance selected
        setInstanceActionsEnabled(false);

        // add a close button when running on gamescope / steam deck
        // this is only needed on gamescope because it defaults to an X11/XWayland session and
        // does not implement decorations
        if (qgetenv("XDG_CURRENT_DESKTOP") == "gamescope") {
            m_sidebar->addCloseButton(ui->actionCloseWindow);
        }

        ui->actionViewJavaFolder->setEnabled(BuildConfig.JAVA_DOWNLOADER_ENABLED);
    }

    updateThemeMenu();
    updateMenuBar();

    // Konami Code
    {
        secretEventFilter = new KonamiCode(this);
        connect(secretEventFilter, &KonamiCode::triggered, this, &MainWindow::konamiTriggered);
    }

    // The cat background
    {
        connect(ui->actionCAT, &QAction::toggled, this, &MainWindow::onCatToggled);
        connect(m_catButton, &FlatButton::clicked, ui->actionCAT, &QAction::trigger);
        connect(ui->actionCAT, &QAction::toggled, m_catButton, &FlatButton::setChecked);
        connect(APPLICATION, &Application::currentCatChanged, this, &MainWindow::onCatChanged);
        updateCatState();
    }

    // track icon changes
    connect(APPLICATION->icons(), &IconList::iconUpdated, this, &MainWindow::iconUpdated);

    // handle newly added instances
    connect(APPLICATION->instances(), &InstanceList::instanceSelectRequest, this, &MainWindow::instanceSelectRequest);

    // When the global settings page closes, we want to know about it and update our state
    connect(APPLICATION, &Application::globalSettingsApplied, this, &MainWindow::globalSettingsClosed);

    // Update the menu when the active account changes.
    // Shouldn't have to use lambdas here like this, but if I don't, the compiler throws a fit.
    // Template hell sucks...
    connect(ui->actionNoDefaultAccount, &QAction::triggered, this, &MainWindow::changeActiveAccount);
    connect(APPLICATION->accounts(), &AccountList::defaultAccountChanged, this, [this] { defaultAccountChanged(); });
    connect(APPLICATION->accounts(), &AccountList::listActivityChanged, this, [this] { defaultAccountChanged(); });
    connect(APPLICATION->accounts(), &AccountList::listChanged, this, [this] { defaultAccountChanged(); });

    // Show initial account
    defaultAccountChanged();

    // TODO: refresh accounts here?
    // auto accounts = APPLICATION->accounts();

    // load the news
    connect(m_newsChecker.get(), &NewsChecker::newsLoaded, this, &MainWindow::updateNews);
    m_newsChecker->reloadNews();
    updateNews();

    if (APPLICATION->updaterEnabled()) {
        bool updatesAllowed = APPLICATION->updatesAreAllowed();
        updatesAllowedChanged(updatesAllowed);

        connect(ui->actionCheckUpdate, &QAction::triggered, this, &MainWindow::checkForUpdates);

        // set up the updater object.
        auto updater = APPLICATION->updater();

        if (updater) {
            connect(updater, &ExternalUpdater::canCheckForUpdatesChanged, this, &MainWindow::updatesAllowedChanged);
        }
    }

    connect(ui->actionUndoTrashInstance, &QAction::triggered, this, &MainWindow::undoTrashInstance);

    setSelectedInstanceById(APPLICATION->settings()->get("SelectedInstance").toString());

    // removing this looks stupid
    view->setFocus();

    retranslateUi();
}

QWidget* MainWindow::createLibrary()
{
    auto* library = new QWidget(ui->centralWidget);
    library->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
    library->setAutoFillBackground(true);
    auto* layout = new QVBoxLayout(library);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // app bar
    {
        m_appBar = new AppBar(library);
        m_appBar->setSideMargins(12, 14);

        m_sidebarButton = new FlatButton(FlatButton::Kind::Ghost, "sidebar", {}, m_appBar);
        connect(m_sidebarButton, &FlatButton::clicked, ui->actionToggleSidebar, &QAction::trigger);
        m_appBar->addLeadingWidget(m_sidebarButton);
        m_appBar->setTitle({});

        m_search = new QLineEdit(m_appBar);
        m_search->setClearButtonEnabled(true);
        m_search->setFixedWidth(190);
        m_search->addAction(UiKit::icon("search", UiKit::colors(palette()).muted), QLineEdit::LeadingPosition);
        m_search->installEventFilter(this);
        m_appBar->addWidget(m_search);

        m_sortButton = new FlatButton(FlatButton::Kind::Ghost, "sort-by", {}, m_appBar);
        auto* sortMenu = new QMenu(this);
        m_sortButton->setMenu(sortMenu);
        m_sortActions = new QActionGroup(this);
        for (const auto* mode : { "Name", "LastLaunch", "Playtime" }) {
            auto* action = sortMenu->addAction(QString());
            action->setData(mode);
            action->setCheckable(true);
            m_sortActions->addAction(action);
        }
        m_appBar->addWidget(m_sortButton);

        m_catButton = new FlatButton(FlatButton::Kind::Ghost, "cat", {}, m_appBar);
        m_catButton->setCheckable(true);
        m_appBar->addWidget(m_catButton);

        m_newButton = new FlatButton(FlatButton::Kind::Ghost, "new", {}, m_appBar);
        m_appBar->addWidget(m_newButton);
        connect(m_newButton, &FlatButton::clicked, ui->actionAddInstance, &QAction::trigger);

        m_detailsButton = new FlatButton(FlatButton::Kind::Ghost, "panel", {}, m_appBar);
        connect(m_detailsButton, &FlatButton::clicked, ui->actionToggleDetails, &QAction::trigger);
        m_appBar->addWidget(m_detailsButton);
        for (auto* button : { m_sidebarButton, m_sortButton, m_catButton, m_newButton, m_detailsButton }) {
            button->setIconSize({ 20, 20 });
            button->setFixedSize(36, 32);
        }
        layout->addWidget(m_appBar);
    }

    auto* body = new QHBoxLayout();
    body->setSpacing(0);
    layout->addLayout(body, 1);

    // instances
    {
        view = new InstanceView(library);

        view->setSelectionMode(QAbstractItemView::SingleSelection);
        auto* delegate = new InstanceCardDelegate(view);
        view->setItemDelegate(delegate);
        view->setFrameShape(QFrame::NoFrame);
        // do not show ugly blue border on the mac
        view->setAttribute(Qt::WA_MacShowFocusRect, false);
        connect(delegate, &InstanceCardDelegate::textChanged, this, &MainWindow::handleInstanceRename);

        view->installEventFilter(this);
        view->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(view, &QWidget::customContextMenuRequested, this, &MainWindow::showInstanceContextMenu);
        connect(view, &InstanceView::droppedURLs, this, &MainWindow::processURLs, Qt::QueuedConnection);

        proxymodel = new InstanceProxyModel(this);
        proxymodel->setSourceModel(APPLICATION->instances());
        proxymodel->sort(0);
        connect(proxymodel, &InstanceProxyModel::dataChanged, this, &MainWindow::instanceDataChanged);

        view->setModel(proxymodel);
        view->setSourceOfGroupCollapseStatus(
            [](const QString& groupName) -> bool { return APPLICATION->instances()->isGroupCollapsed(groupName); });
        connect(view, &InstanceView::groupStateChanged, APPLICATION->instances(), &InstanceList::on_GroupStateChanged);

        // start instance when double-clicked
        connect(view, &InstanceView::activated, this, &MainWindow::instanceActivated);
        connect(view, &InstanceView::launchRequested, this, [](const QModelIndex& index) {
            APPLICATION->launch(APPLICATION->instances()->getInstanceById(index.data(InstanceList::InstanceIDRole).toString()));
        });

        // track the selection
        connect(view->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::instanceChanged);
        body->addWidget(view, 1);
        body->addWidget(m_details);
    }

    connect(m_search, &QLineEdit::textChanged, this, &MainWindow::searchChanged);

    // The setting can also be changed from the settings dialog
    {
        auto setting = APPLICATION->settings()->getSetting("InstSortMode");
        const auto update = [this](const QVariant& mode) {
            for (auto* action : m_sortActions->actions()) {
                action->setChecked(action->data().toString() == mode.toString());
            }
        };
        update(setting->get());
        connect(setting.get(), &Setting::SettingChanged, m_sortActions, [update](const Setting&, const QVariant& value) { update(value); });
        connect(m_sortActions, &QActionGroup::triggered, this,
                [](const QAction* action) { APPLICATION->settings()->set("InstSortMode", action->data().toString()); });
    }

    const auto updateLibrary = [this] {
        updateSummary();
        updatePlaceholder();
    };
    connect(APPLICATION->instances(), &QAbstractItemModel::rowsInserted, this, updateLibrary);
    connect(APPLICATION->instances(), &QAbstractItemModel::rowsRemoved, this, updateLibrary);
    return library;
}

void MainWindow::createMenus()
{
    m_sidebar->foldersButton()->setMenu(ui->foldersMenu);

    auto* helpMenu = new QMenu(this);
    helpMenu->addActions(ui->helpMenu->actions());
    m_sidebar->helpButton()->setMenu(helpMenu);

    m_accountMenu = new QMenu(this);
    m_sidebar->accountButton()->setMenu(m_accountMenu);
    // Use undocumented property... https://stackoverflow.com/questions/7121718/create-a-scrollbar-in-a-submenu-qt
    ui->accountsMenu->setStyleSheet("QMenu { menu-scrollable: 1; }");

    // Checking for profilers and accounts takes a moment, so this gets filled when it's opened
    m_launchMenu = new QMenu(tr("Launch &Options"), this);
    connect(m_launchMenu, &QMenu::aboutToShow, this, &MainWindow::populateLaunchMenu);
    populateLaunchMenu();
    m_details->setLaunchMenu(m_launchMenu);
    ui->fileMenu->insertMenu(ui->actionKillInstance, m_launchMenu);

    auto* instanceFolderMenu = new QMenu(this);
    instanceFolderMenu->addAction(ui->actionViewInstanceDataFolder);
    instanceFolderMenu->addAction(ui->actionViewInstanceDotMinecraftFolder);
    instanceFolderMenu->addAction(ui->actionViewInstanceModsFolder);
    instanceFolderMenu->addAction(ui->actionViewInstanceModConfigsFolder);
    instanceFolderMenu->addAction(ui->actionViewInstanceScreenshotsFolder);
    ui->actionViewSelectedInstFolder->setMenu(instanceFolderMenu);
    m_details->setFolderMenu(instanceFolderMenu);

    auto* exportInstanceMenu = new QMenu(this);
    exportInstanceMenu->addAction(ui->actionExportInstanceZip);
    exportInstanceMenu->addAction(ui->actionExportInstanceMrPack);
    exportInstanceMenu->addAction(ui->actionExportInstanceFlamePack);
    ui->actionExportInstance->setMenu(exportInstanceMenu);

    m_details->setActions({
        { ui->actionRenameInstance, "rename" },
        { ui->actionChangeInstGroup, "tag" },
        { ui->actionExportInstance, "export" },
        { ui->actionCopyInstance, "copy" },
        { ui->actionCreateInstanceShortcut, "shortcut" },
        { ui->actionDeleteInstance, "delete" },
    });

    // Undoing the deletion of an instance has to coexist with undoing changes to text
    ui->editMenu->clear();
    StandardMenus::addEditActions(ui->editMenu);
    ui->editMenu->addSeparator();
    ui->editMenu->addAction(ui->actionUndoTrashInstance);
    ui->menuBar->insertMenu(ui->helpMenu->menuAction(), StandardMenus::createWindowMenu(this));
    auto* find = ui->editMenu->addAction(tr("&Find"));
    find->setShortcut(QKeySequence::Find);
    connect(find, &QAction::triggered, this, [this] {
        m_search->setFocus(Qt::ShortcutFocusReason);
        m_search->selectAll();
    });
    addAction(find);

    connect(ui->actionViewLog, &QAction::triggered, this, [] { APPLICATION->showLogWindow(); });
}

void MainWindow::createShortcuts()
{
    // you can't set QKeySequence::StandardKey shortcuts in qt designer >:(
    ui->actionAddInstance->setShortcut(QKeySequence::New);
    ui->actionSettings->setShortcut(QKeySequence::Preferences);
    ui->actionCloseWindow->setShortcut(QKeySequence::Close);
    ui->actionLaunchInstance->setShortcuts({ QKeySequence::Open, QKeySequence(tr("Ctrl+Return")) });
    ui->actionToggleDetails->setShortcut(QKeySequence(tr("Ctrl+Alt+I")));
#ifdef Q_OS_MACOS
    ui->actionToggleSidebar->setShortcut(QKeySequence("Ctrl+Meta+S"));
    // same as in Finder, a single key would be too easy to press by accident
    ui->actionDeleteInstance->setShortcut(QKeySequence("Ctrl+Backspace"));
    ui->actionUndoTrashInstance->setShortcut(QKeySequence("Ctrl+Shift+Backspace"));
#else
    ui->actionToggleSidebar->setShortcut(QKeySequence(tr("Ctrl+B")));
    ui->actionDeleteInstance->setShortcuts({ QKeySequence(tr("Backspace")), QKeySequence::Delete });
    ui->actionUndoTrashInstance->setShortcut(QKeySequence(tr("Ctrl+Shift+Z")));
#endif
    connect(new QShortcut(QKeySequence::Refresh, this), &QShortcut::activated, this, &MainWindow::refreshInstances);
    connect(ui->actionCloseWindow, &QAction::triggered, APPLICATION, &Application::closeCurrentWindow);

    // Actions that are only in menus of buttons aren't known to the window yet, so their shortcuts wouldn't work
    addActions({ ui->actionAddInstance, ui->actionSettings, ui->actionUndoTrashInstance, ui->actionDeleteInstance, ui->actionCloseWindow,
                 ui->actionLaunchInstance, ui->actionKillInstance, ui->actionEditInstance, ui->actionChangeInstGroup,
                 ui->actionViewSelectedInstFolder, ui->actionCopyInstance, ui->actionCreateInstanceShortcut, ui->actionToggleSidebar,
                 ui->actionToggleDetails });

    connect(new QShortcut(QKeySequence(tr("Ctrl+Shift+O")), this), &QShortcut::activated, this,
            [this] { launchSelected(LaunchMode::Offline); });
    connect(new QShortcut(QKeySequence(tr("Ctrl+Alt+O")), this), &QShortcut::activated, this, [this] {
        ensureComponentsLoaded();
        if (m_selectedInstance && m_selectedInstance->supportsDemo()) {
            launchSelected(LaunchMode::Demo);
        }
    });
    // FIXME: This is kinda weird. and bad. We need some kind of managed shutdown.
    auto q = new QShortcut(QKeySequence::Quit, this);
    connect(q, &QShortcut::activated, APPLICATION, &Application::quit);
}

void MainWindow::togglePanel(QWidget* panel, const QString& setting, bool& force)
{
    const bool show = panel->isHidden();
    // In a small window it's only temporary
    const bool fits = panel == m_sidebar ? width() >= s_sidebarMinWidth : width() >= s_detailsMinWidth;
    force = show && !fits;
    if (fits || !show) {
        APPLICATION->settings()->set(setting, show);
    }
    updatePanels();
}

void MainWindow::updatePanels()
{
    // Make room for the instances when the window gets smaller
    if (width() >= s_sidebarMinWidth) {
        m_forceSidebar = false;
    }
    if (width() >= s_detailsMinWidth) {
        m_forceDetails = false;
    }
    const auto* settings = APPLICATION->settings();
    const bool sidebar = m_forceSidebar || (settings->getSetting("SidebarVisible")->get().toBool() && width() >= s_sidebarMinWidth);
    const bool details = m_forceDetails || (settings->getSetting("DetailsPanelVisible")->get().toBool() && width() >= s_detailsMinWidth);
    if (m_sidebar->isHidden() == sidebar) {
        m_sidebar->setVisible(sidebar);
    }
    if (m_details->isHidden() == details) {
        m_details->setVisible(details);
    }
    m_appBar->setHasWindowButtons(!sidebar);
    ui->actionToggleSidebar->setChecked(sidebar);
    ui->actionToggleDetails->setChecked(details);
    m_search->setFixedWidth(qBound(110, width() - 520, 210));
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    if (m_appBar) {
        updatePanels();
    }
}

void MainWindow::ensureComponentsLoaded()
{
    if (!m_selectedInstance || m_selectedInstance->getPackProfile()->rowCount() > 0) {
        return;
    }
    if (auto res = m_selectedInstance->getPackProfile()->reload(Net::Mode::Offline); !res) {
        qWarning() << "Failed to reload components:" << res.error();
    }
}

void MainWindow::launchSelected(LaunchMode mode)
{
    if (m_selectedInstance && m_selectedInstance->canLaunch()) {
        APPLICATION->launch(m_selectedInstance, mode);
    }
}

void MainWindow::showInstancePage(const QString& page)
{
    if (m_selectedInstance && m_selectedInstance->canEdit()) {
        APPLICATION->showInstanceWindow(m_selectedInstance, page);
    }
}

void MainWindow::storeSelection()
{
    m_selectionTimer.stop();
    if (APPLICATION->settings()->get("SelectedInstance").toString() != m_selectedId) {
        APPLICATION->settings()->set("SelectedInstance", m_selectedId);
    }
}

void MainWindow::filterByGroup(std::optional<QString> group)
{
    proxymodel->setGroupFilter(std::move(group));
    view->setForceExpanded(proxymodel->isSearching() || proxymodel->groupFilter().has_value());
    view->verticalScrollBar()->setValue(0);
    if (!view->currentIndex().isValid()) {
        setSelectedInstanceById(m_selectedId);
    }
    updateSummary();
    updatePlaceholder();
}

void MainWindow::searchChanged(const QString& text)
{
    proxymodel->setSearchTerm(text.trimmed());
    view->setForceExpanded(proxymodel->isSearching() || proxymodel->groupFilter().has_value());
    view->verticalScrollBar()->setValue(0);
    if (!view->currentIndex().isValid()) {
        // everything was filtered out before
        setSelectedInstanceById(m_selectedId);
        if (!view->currentIndex().isValid() && proxymodel->rowCount() > 0) {
            view->setCurrentIndex(view->firstIndex());
        }
    }
    updatePlaceholder();
}

void MainWindow::updatePlaceholder()
{
    if (APPLICATION->instances()->count() == 0) {
        view->setPlaceholder(tr("Welcome!"), tr("Click \"New Instance\" to get started, or drop a modpack here."));
    } else {
        view->setPlaceholder(tr("Nothing found"), tr("No instance matches your search."));
    }
}

// macOS always has a native menu bar, so these fixes are not applicable
// Other systems may or may not have a native menu bar (most do not - it seems like only Ubuntu Unity does)
#ifndef Q_OS_MACOS
void MainWindow::keyReleaseEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Alt && !APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool())
        ui->menuBar->setVisible(!ui->menuBar->isVisible());
    else
        QMainWindow::keyReleaseEvent(event);
}
#endif

void MainWindow::retranslateUi()
{
    ui->retranslateUi(this);
    m_sidebar->retranslate();
    m_details->retranslate();
    m_details->refresh();

    m_search->setPlaceholderText(tr("Search instances"));
    m_search->setAccessibleName(m_search->placeholderText());
    const QStringList sortNames{ tr("Name"), tr("Last Played"), tr("Playtime") };
    for (int i = 0; i < sortNames.size(); i++) {
        m_sortActions->actions().at(i)->setText(sortNames.at(i));
    }
    const auto describe = [](FlatButton* button, const QString& text) {
        button->setToolTip(text);
        button->setAccessibleName(text);
    };
    describe(m_sortButton, tr("Sort by"));
    describe(m_sidebarButton, tr("Toggle sidebar"));
    describe(m_detailsButton, tr("Toggle instance details"));
    describe(m_newButton, tr("New instance"));
    m_catButton->setToolTip(ui->actionCAT->toolTip());
    m_catButton->setAccessibleName(tr("Meow"));
    m_launchMenu->setTitle(tr("Launch &Options"));

    updateSummary();
    updatePlaceholder();
    defaultAccountChanged();

    // replace the %1 with the launcher display name in some actions
    for (auto action : ui->helpMenu->actions()) {
        if (action->text().contains("%1"))
            action->setText(action->text().arg(BuildConfig.LAUNCHER_DISPLAYNAME));
        if (action->toolTip().contains("%1"))
            action->setToolTip(action->toolTip().arg(BuildConfig.LAUNCHER_DISPLAYNAME));
    }
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::konamiTriggered()
{
    QString gradient =
        " stop:0 rgba(125, 0, 0, 255), stop:0.166 rgba(125, 125, 0, 255), stop:0.333 rgba(0, 125, 0, 255), stop:0.5 rgba(0, 125, 125, "
        "255), stop:0.666 rgba(0, 0, 125, 255), stop:0.833 rgba(125, 0, 125, 255), stop:1 rgba(125, 0, 0, 255));";
    const QString stylesheet = "#centralWidget { background-color: qlineargradient(spread:pad, x1:0, y1:0, x2:1, y2:1," + gradient + " }";
    const bool activate = ui->centralWidget->styleSheet().isEmpty();
    ui->centralWidget->setStyleSheet(activate ? stylesheet : QString());
    qDebug() << "Super Secret Mode" << (activate ? "ACTIVATED!" : "DEACTIVATED!");
}

void MainWindow::showInstanceContextMenu(const QPoint& pos)
{
    auto* menu = new QMenu(this);
    menu->setAttribute(Qt::WA_DeleteOnClose);
    QList<QAction*> actions;

    auto* actionSep = new QAction("", menu);
    actionSep->setSeparator(true);

    bool onInstance = view->indexAt(pos).isValid();
    if (onInstance && m_selectedInstance) {
        // reuse the file menu actions
        actions = ui->fileMenu->actions();

        // remove the add instance action, launcher settings action and close action
        actions.removeFirst();
        actions.removeLast();
        actions.removeLast();

        actions.prepend(ui->actionChangeInstIcon);
        actions.prepend(ui->actionRenameInstance);

        // add header
        actions.prepend(actionSep);
        auto* actionVoid = new QAction(m_selectedInstance->name(), menu);
        actionVoid->setEnabled(false);
        actions.prepend(actionVoid);
    } else {
        auto group = view->groupNameAt(pos);

        auto* actionVoid = new QAction(group.isNull() ? BuildConfig.LAUNCHER_DISPLAYNAME : group, menu);
        actionVoid->setEnabled(false);

        auto* actionCreateInstance = new QAction(tr("&Create instance"), menu);
        actionCreateInstance->setToolTip(ui->actionAddInstance->toolTip());
        if (!group.isNull()) {
            QVariantMap instanceActionData;
            instanceActionData["group"] = group;
            actionCreateInstance->setData(instanceActionData);
        }

        connect(actionCreateInstance, &QAction::triggered, this, &MainWindow::on_actionAddInstance_triggered);

        actions.prepend(actionSep);
        actions.prepend(actionVoid);
        actions.append(actionCreateInstance);
        if (!group.isNull()) {
            auto* actionDeleteGroup = new QAction(tr("&Delete group"), menu);
            connect(actionDeleteGroup, &QAction::triggered, this, [this, group] { deleteGroup(group); });
            actions.append(actionDeleteGroup);

            auto* actionRenameGroup = new QAction(tr("&Rename group"), menu);
            connect(actionRenameGroup, &QAction::triggered, this, [this, group] { renameGroup(group); });
            actions.append(actionRenameGroup);

            QAction* actionChangeGroupIcon = new QAction(tr("Change group &icon"), menu);
            connect(actionChangeGroupIcon, &QAction::triggered, this, [this, group] { setGroupIcon(group); });
            actions.append(actionChangeGroupIcon);

            if (!APPLICATION->instances()->getGroupIconKey(group).isEmpty()) {
                QAction* actionRemoveGroupIcon = new QAction(tr("Delete &group icon"), menu);
                connect(actionRemoveGroupIcon, &QAction::triggered, this, [this, group] { removeGroupIcon(group); });
                actions.append(actionRemoveGroupIcon);
            }
        }
    }
    menu->addActions(actions);
    if (!onInstance) {
        menu->addSeparator();
        menu->addAction(ui->actionToggleSidebar);
        menu->addAction(ui->actionToggleDetails);
    }
    menu->popup(view->viewport()->mapToGlobal(pos));
}

void MainWindow::updateMenuBar()
{
    // native menu bars are always visible
    ui->menuBar->setVisible(APPLICATION->settings()->get("MenuBarInsteadOfToolBar").toBool());
}

void MainWindow::populateLaunchMenu()
{
    // clear() only deletes the actions themselves
    qDeleteAll(m_launchMenu->findChildren<QMenu*>(Qt::FindDirectChildrenOnly));
    qDeleteAll(m_launchMenu->findChildren<QActionGroup*>(Qt::FindDirectChildrenOnly));
    m_launchMenu->clear();
    if (!m_selectedInstance) {
        // some platforms don't open menus that are empty
        m_launchMenu->addAction(tr("No instance selected"))->setEnabled(false);
        return;
    }
    ensureComponentsLoaded();
    m_selectedInstance->populateLaunchMenu(m_launchMenu);
    for (auto* action : m_launchMenu->actions()) {
        // The window handles these itself, here they're only for show
        action->setShortcutContext(Qt::WidgetShortcut);
    }
}

void MainWindow::updateThemeMenu()
{
    auto* themeMenu = ui->actionChangeTheme->menu();

    if (themeMenu) {
        themeMenu->deleteLater();
    }
    themeMenu = new QMenu(this);

    using PyzhTheme::Appearance;
    auto* manager = APPLICATION->themeManager();
    auto* group = new QActionGroup(themeMenu);
    const auto add = [&](const QString& text, Appearance appearance) {
        auto* action = themeMenu->addAction(text);
        action->setCheckable(true);
        action->setChecked(manager->appearance() == appearance);
        group->addAction(action);
        connect(action, &QAction::triggered, themeMenu, [manager, appearance] { manager->setAppearance(appearance); });
    };
    add(tr("System"), Appearance::System);
    add(tr("Light"), Appearance::Light);
    add(tr("Dark"), Appearance::Dark);

    ui->actionChangeTheme->setMenu(themeMenu);
}

void MainWindow::repopulateAccountsMenu()
{
    ui->accountsMenu->clear();
    qDeleteAll(ui->accountsMenu->findChildren<QActionGroup*>(Qt::FindDirectChildrenOnly));

    auto* accounts = APPLICATION->accounts();
    auto defaultAccount = accounts->defaultAccount();

    bool canChangeSkin = defaultAccount && (defaultAccount->accountType() == AccountType::MSA) && !defaultAccount->isActive();
    ui->actionManageSkins->setEnabled(canChangeSkin);

    auto* accountsGroup = new QActionGroup(ui->accountsMenu);

    if (accounts->count() <= 0) {
        ui->actionNoAccountsAdded->setEnabled(false);
        ui->accountsMenu->addAction(ui->actionNoAccountsAdded);
    } else {
        // TODO: Nicer way to iterate?
        for (int i = 0; i < accounts->count(); i++) {
            auto account = accounts->at(i);
            auto profileLabel = profileInUseFilter(account->displayName(), account->isInUse());
            auto* action = new QAction(profileLabel, accountsGroup);
            action->setData(i);
            action->setCheckable(true);
            if (defaultAccount == account) {
                action->setChecked(true);
            }

            auto face = account->getFace();
            if (!face.isNull()) {
                action->setIcon(face);
            } else {
                action->setIcon(QIcon::fromTheme("noaccount"));
            }

            const int highestNumberKey = 9;
            if (i < highestNumberKey) {
                action->setShortcut(QKeySequence(tr("Ctrl+%1").arg(i + 1)));
            }

            ui->accountsMenu->addAction(action);
            connect(action, &QAction::triggered, this, &MainWindow::changeActiveAccount);
        }
    }

    ui->accountsMenu->addSeparator();

    ui->actionNoDefaultAccount->setData(-1);
    ui->actionNoDefaultAccount->setChecked(!defaultAccount);
    ui->actionNoDefaultAccount->setActionGroup(accountsGroup);

    ui->accountsMenu->addAction(ui->actionNoDefaultAccount);

    ui->accountsMenu->addSeparator();
    ui->accountsMenu->addAction(ui->actionManageSkins);
    ui->accountsMenu->addAction(ui->actionManageAccounts);

    m_accountMenu->clear();
    m_accountMenu->addActions(ui->accountsMenu->actions());
}

void MainWindow::updatesAllowedChanged(bool allowed)
{
    if (!APPLICATION->updaterEnabled()) {
        return;
    }
    ui->actionCheckUpdate->setEnabled(allowed);
}

/*
 * Assumes the sender is a QAction
 */
void MainWindow::changeActiveAccount()
{
    QAction* sAction = (QAction*)sender();

    // Profile's associated Mojang username
    if (sAction->data().typeId() != QMetaType::Int)
        return;

    QVariant action_data = sAction->data();
    bool valid = false;
    int index = action_data.toInt(&valid);
    if (!valid) {
        index = -1;
    }
    auto accounts = APPLICATION->accounts();
    accounts->setDefaultAccount(index == -1 ? nullptr : accounts->at(index));
    defaultAccountChanged();
}

void MainWindow::defaultAccountChanged()
{
    repopulateAccountsMenu();

    MinecraftAccountPtr account = APPLICATION->accounts()->defaultAccount();

    auto* button = m_sidebar->accountButton();
    QIcon face;
    // FIXME: this needs adjustment for MSA
    if (account && account->profileName() != "") {
        button->setText(profileInUseFilter(account->displayName(), account->isInUse()).replace('&', "&&"));
        face = account->getFace();
    } else {
        button->setText(tr("Accounts"));
    }
    if (face.isNull()) {
        button->setIconName("noaccount");
    } else {
        button->setIconName({});
        button->setIcon(face);
    }
}

bool MainWindow::eventFilter(QObject* obj, QEvent* ev)
{
    if (obj == view) {
        if (ev->type() == QEvent::KeyPress) {
            secretEventFilter->input(ev);
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(ev);
            switch (keyEvent->key()) {
                    /*
                case Qt::Key_Enter:
                case Qt::Key_Return:
                    activateInstance(m_selectedInstance);
                    return true;
                    */
#ifndef Q_OS_MACOS
                    case Qt::Key_Delete:
                        on_actionDeleteInstance_triggered();
                        return true;
#endif
                    case Qt::Key_F5:
                        refreshInstances();
                        return true;
                    case Qt::Key_F2:
                        on_actionRenameInstance_triggered();
                        return true;
                    default:
                        break;
            }
        }
    }
    if (obj == m_search && ev->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent*>(ev)->key();
        if (key == Qt::Key_Escape) {
            m_search->clear();
        }
        if (key == Qt::Key_Escape || key == Qt::Key_Down || key == Qt::Key_Return || key == Qt::Key_Enter) {
            view->setFocus(Qt::OtherFocusReason);
            return true;
        }
    }
    return QMainWindow::eventFilter(obj, ev);
}

void MainWindow::updateNews()
{
    const auto entries = m_newsChecker->getNewsEntries();
    const bool show = !entries.isEmpty() && entries.first()->link != APPLICATION->settings()->get("DismissedNews").toString();
    m_sidebar->setNews(show ? entries.first()->title : QString());
    ui->actionMoreNews->setEnabled(!entries.isEmpty());
}

void MainWindow::dismissNews()
{
    if (const auto entries = m_newsChecker->getNewsEntries(); !entries.isEmpty()) {
        APPLICATION->settings()->set("DismissedNews", entries.first()->link);
    }
}

void MainWindow::onCatToggled(bool state)
{
    setCatBackground(state);
    APPLICATION->settings()->set("TheCat", state);
}

void MainWindow::setCatBackground(bool enabled)
{
    view->setPaintCat(enabled);
}

void MainWindow::updateCatState()
{
    SettingsObject* settings = APPLICATION->settings();
    const bool catEnabled = settings->get("EnableCat").toBool();
    bool catVisible = settings->get("TheCat").toBool();
    if (!catEnabled && catVisible) {
        settings->set("TheCat", false);
        catVisible = false;
    }

    ui->actionCAT->setVisible(catEnabled);
    m_catButton->setVisible(catEnabled);
    m_catButton->setChecked(catVisible);
    ui->actionCAT->setChecked(catVisible);
    setCatBackground(catVisible);
}

void MainWindow::runModalTask(Task* task)
{
    connect(task, &Task::failed, this,
            [this](QString reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
    connect(task, &Task::succeeded, this, [this, task]() {
        QStringList warnings = task->warnings();
        if (warnings.count()) {
            CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n'), QMessageBox::Warning)->show();
        }
    });
    ProgressDialog loadDialog(this);
    loadDialog.showSkipButton();
    loadDialog.execWithTask(task);
}

void MainWindow::instanceFromInstanceTask(InstanceTask* rawTask)
{
    unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(rawTask));
    runModalTask(task.get());
}

void MainWindow::on_actionCopyInstance_triggered()
{
    if (!m_selectedInstance)
        return;

    CopyInstanceDialog copyInstDlg(m_selectedInstance, this);
    if (!copyInstDlg.exec())
        return;

    auto copyTask = new InstanceCopyTask(m_selectedInstance, copyInstDlg.getChosenOptions());
    copyTask->setName(copyInstDlg.instName());
    copyTask->setGroup(copyInstDlg.instGroup());
    copyTask->setIcon(copyInstDlg.iconKey());
    unique_qobject_ptr<Task> task(APPLICATION->instances()->wrapInstanceTask(copyTask));
    runModalTask(task.get());
}

void MainWindow::addInstance(const QString& url, const QMap<QString, QString>& extra_info)
{
    QString groupName;
    do {
        QObject* obj = sender();
        if (!obj)
            break;
        QAction* action = qobject_cast<QAction*>(obj);
        if (!action)
            break;
        auto map = action->data().toMap();
        if (!map.contains("group"))
            break;
        groupName = map["group"].toString();
    } while (0);

    if (groupName.isEmpty()) {
        groupName = proxymodel->groupFilter().value_or(QString());
    }
    if (groupName.isEmpty()) {
        groupName = APPLICATION->settings()->get("LastUsedGroupForNewInstance").toString();
    }

    NewInstanceDialog newInstDlg(groupName, url, extra_info, this);
    if (!newInstDlg.exec())
        return;

    APPLICATION->settings()->set("LastUsedGroupForNewInstance", newInstDlg.instGroup());
    APPLICATION->settings()->set("LastUsedInstDirForNewInstance", newInstDlg.instDir());

    InstanceTask* creationTask = newInstDlg.extractTask();
    if (creationTask) {
        instanceFromInstanceTask(creationTask);
    }
}

void MainWindow::on_actionAddInstance_triggered()
{
    addInstance();
}

void MainWindow::processURLs(QList<QUrl> urls)
{
    // NOTE: This loop only processes one dropped file!
    for (auto& url : urls) {
        if (url.isEmpty() || url.toString().trimmed().isEmpty())
            continue;

        qDebug() << "Processing" << url;

        // The isLocalFile() check below doesn't work as intended without an explicit scheme.
        if (url.scheme().isEmpty())
            url.setScheme("file");

        ModPlatform::IndexedVersion version;
        QMap<QString, QString> extra_info;
        QUrl local_url;
        if (!url.isLocalFile()) {  // download the remote resource and identify
            if (url.scheme().compare("modrinth", Qt::CaseInsensitive) == 0) {
                const auto packId = ModrinthAPI::getModpackIdFromUrl(url);
                if (!packId.isEmpty()) {
                    extra_info.insert("pack_id", packId);
                    addInstance(url.toString(), extra_info);
                } else {
                    CustomMessageBox::selectable(
                        this, tr("Error"),
                        tr("Unsupported Modrinth link.\n\nPyzh Launcher currently only supports modpack links such as "
                           "modrinth://modpack/fabulously-optimized."),
                        QMessageBox::Critical)
                        ->show();
                }
                continue;
            }

            const bool isExternalURLImport = (url.host().toLower() == "import") || (url.path().startsWith("/import", Qt::CaseInsensitive));

            QUrl dl_url;
            if (url.scheme() == "curseforge" || (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME && url.host() == "install")) {
                // need to find the download link for the modpack / resource
                // format of url curseforge://install?addonId=IDHERE&fileId=IDHERE
                // format of url binaryname://install?platform=curseforge&addonId=IDHERE&fileId=IDHERE
                QUrlQuery query(url);

                // check if this is a binaryname:// url
                if (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME) {
                    // check this is an curseforge platform request
                    if (query.queryItemValue("platform").toLower() != "curseforge") {
                        qDebug() << "Invalid mod distribution platform:" << query.queryItemValue("platform");
                        continue;
                    }
                }

                if (query.allQueryItemValues("addonId").isEmpty() || query.allQueryItemValues("fileId").isEmpty()) {
                    qDebug() << "Invalid curseforge link:" << url;
                    continue;
                }

                auto addonId = query.allQueryItemValues("addonId")[0];
                auto fileId = query.allQueryItemValues("fileId")[0];

                extra_info.insert("pack_id", addonId);
                extra_info.insert("pack_version_id", fileId);

                auto [job, array] = FlameAPI::getFile(addonId, fileId);

                connect(job.get(), &Task::failed, this, [this](const QString& reason) {
                    CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show();
                });
                connect(job.get(), &Task::succeeded, this, [this, array, addonId, fileId, &dl_url, &version] {
                    qDebug() << "Returned CFURL Json:\n" << array->toStdString().c_str();
                    auto doc = Json::requireDocument(*array);
                    if (!doc) {
                        CustomMessageBox::selectable(this, tr("Error"), doc.error(), QMessageBox::Critical)->show();
                        return;
                    }
                    auto data = doc->object()["data"].toObject();
                    // No way to find out if it's a mod or a modpack before here
                    // And also we need to check if it ends with .zip, instead of any better way
                    auto versionRes = FlameMod::loadIndexedPackVersion(data);
                    if (!versionRes) {
                        CustomMessageBox::selectable(this, tr("Error"), versionRes.error(), QMessageBox::Critical)->show();
                        return;
                    }
                    version = versionRes.value();
                    auto fileName = version.fileName;

                    // Have to use ensureString then use QUrl to get proper url encoding
                    dl_url = QUrl(version.downloadUrl);
                    if (!dl_url.isValid()) {
                        CustomMessageBox::selectable(
                            this, tr("Error"),
                            tr("The modpack, mod, or resource %1 is blocked for third-parties! Please download it manually.").arg(fileName),
                            QMessageBox::Critical)
                            ->show();
                        return;
                    }
                });

                {  // drop stack
                    ProgressDialog dlUrlDialod(this);
                    dlUrlDialod.showSkipButton();
                    dlUrlDialod.execWithTask(job.get());
                }

            } else if (url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME && !isExternalURLImport) {
                QVariantMap receivedData;
                const QUrlQuery query(url.query());
                const auto items = query.queryItems();
                for (auto it = items.begin(), end = items.end(); it != end; ++it)
                    receivedData.insert(it->first, it->second);
                emit APPLICATION->oauthReplyRecieved(receivedData);
                continue;
            } else if ((url.scheme() == "prismlauncher" || url.scheme() == BuildConfig.LAUNCHER_APP_BINARY_NAME) && isExternalURLImport) {
                // PrismLauncher URL protocol modpack import
                // works for any prism fork
                // preferred import format: prismlauncher://import?url=ENCODED
                const auto host = url.host().toLower();
                const auto path = url.path();

                QString encodedTarget;

                {
                    QUrlQuery query(url);
                    const auto values = query.allQueryItemValues("url");
                    if (!values.isEmpty()) {
                        encodedTarget = values.first();
                    }
                }

                // alternative import format: prismlauncher://import/ENCODED
                if (encodedTarget.isEmpty()) {
                    QString p = path;

                    if (p.startsWith("/import/", Qt::CaseInsensitive)) {
                        p = p.mid(QString("/import/").size());
                    } else if (host == "import" && p.startsWith("/")) {
                        p = p.mid(1);
                    }

                    if (!p.isEmpty() && p != "/import") {
                        encodedTarget = p;
                    }
                }

                if (encodedTarget.isEmpty()) {
                    CustomMessageBox::selectable(this, tr("Error"), tr("Invalid import link: missing 'url' parameter."),
                                                 QMessageBox::Critical)
                        ->show();
                    continue;
                }

                const QString decodedStr = QUrl::fromPercentEncoding(encodedTarget.toUtf8()).trimmed();

                QUrl target = QUrl::fromUserInput(decodedStr);

                // Validate: only allow http(s)
                if (!target.isValid() || (target.scheme() != "https" && target.scheme() != "http")) {
                    CustomMessageBox::selectable(this, tr("Error"), tr("Invalid import link: URL must be http(s)."), QMessageBox::Critical)
                        ->show();
                    continue;
                }

                const auto res = QMessageBox::question(
                    this, tr("Install modpack"),
                    tr("Do you want to download and import a modpack from:\n%1\n\nURL:\n%2").arg(target.host(), target.toString()),
                    QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
                if (res != QMessageBox::Yes) {
                    continue;
                }

                dl_url = target;
            } else {
                dl_url = url;
            }

            if (!dl_url.isValid()) {
                continue;  // no valid url to download this resource
            }

            const QString path = dl_url.host() + '/' + dl_url.path();
            auto entry = APPLICATION->metacache()->resolveEntry("general", path);
            entry->setStale(true);
            auto dl_job = unique_qobject_ptr<NetJob>(new NetJob(tr("Modpack download"), APPLICATION->network()));
            dl_job->addNetAction(Net::ApiRequest::makeCached(dl_url, entry));
            auto archivePath = entry->getFullPath();

            bool dl_success = false;
            connect(dl_job.get(), &Task::failed, this,
                    [this](QString reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->show(); });
            connect(dl_job.get(), &Task::succeeded, this, [&dl_success] { dl_success = true; });

            {  // drop stack
                ProgressDialog dlUrlDialod(this);
                dlUrlDialod.showSkipButton();
                dlUrlDialod.execWithTask(dl_job.get());
            }

            if (!dl_success) {
                continue;  // no local file to identify
            }
            local_url = QUrl::fromLocalFile(archivePath);

        } else {
            local_url = url;
        }

        auto localFileName = QDir::toNativeSeparators(local_url.toLocalFile());
        QFileInfo localFileInfo(localFileName);

        if (localFileName.isEmpty() || !localFileInfo.exists()) {
            qDebug() << "Ignoring invalid path" << localFileName;
            continue;
        }

        auto type = ResourceUtils::identify(localFileInfo);

        if (ModPlatform::ResourceTypeUtils::g_VALID_RESOURCES.count(type) == 0) {  // probably instance/modpack
            addInstance(localFileName, extra_info);
            continue;
        }

        if (APPLICATION->instances()->count() <= 0) {
            CustomMessageBox::selectable(this, tr("No instance!"),
                                         tr("No instance available to add the resource to.\nPlease create a new instance before "
                                            "attempting to install this resource again."),
                                         QMessageBox::Critical)
                ->show();
            continue;
        }
        ImportResourceDialog dlg(localFileName, type, this);

        dlg.filterBy(version.mcVersion, version.loaders);
        if (dlg.exec() != QDialog::Accepted) {
            continue;
        }

        qDebug() << "Adding resource" << localFileName << "to" << dlg.selectedInstanceKey;

        auto inst = APPLICATION->instances()->getInstanceById(dlg.selectedInstanceKey);
        auto minecraftInst = inst;

        switch (type) {
            case ModPlatform::ResourceType::ResourcePack:
                minecraftInst->resourcePackList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::TexturePack:
                minecraftInst->texturePackList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::DataPack:
                qWarning() << "Importing of Data Packs not supported at this time. Ignoring" << localFileName;
                break;
            case ModPlatform::ResourceType::Mod:
                minecraftInst->loaderModList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::ShaderPack:
                minecraftInst->shaderPackList()->installResourceWithFlameMetadata(localFileName, version);
                break;
            case ModPlatform::ResourceType::World:
                minecraftInst->worldList()->installWorld(localFileInfo);
                break;
            case ModPlatform::ResourceType::Unknown:
            default:
                qDebug() << "Can't Identify" << localFileName << "Ignoring it.";
                break;
        }
    }
}

void MainWindow::on_actionREDDIT_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.SUBREDDIT_URL));
}

void MainWindow::on_actionDISCORD_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.DISCORD_URL));
}

void MainWindow::on_actionMATRIX_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.MATRIX_URL));
}

void MainWindow::on_actionChangeInstIcon_triggered()
{
    if (!m_selectedInstance)
        return;

    IconPickerDialog dlg(this);
    dlg.execWithSelection(m_selectedInstance->iconKey());
    if (dlg.result() == QDialog::Accepted) {
        m_selectedInstance->setIconKey(dlg.selectedIconKey);
        updateInstanceIcon(dlg.selectedIconKey);
    }
}

void MainWindow::iconUpdated(QString icon)
{
    if (icon == m_currentInstIcon) {
        updateInstanceIcon(icon);
    }
}

void MainWindow::updateInstanceIcon(const QString& key)
{
    m_currentInstIcon = key;
    const auto icon = APPLICATION->icons()->getIcon(key);
    ui->actionChangeInstIcon->setIcon(icon);
    m_details->setInstanceIcon(icon);
}

void MainWindow::setSelectedInstanceById(const QString& id)
{
    if (id.isEmpty())
        return;
    const QModelIndex index = APPLICATION->instances()->getInstanceIndexById(id);
    if (index.isValid()) {
        QModelIndex selectionIndex = proxymodel->mapFromSource(index);
        view->selectionModel()->setCurrentIndex(selectionIndex, QItemSelectionModel::ClearAndSelect);
    }
}

void MainWindow::on_actionChangeInstGroup_triggered()
{
    if (!m_selectedInstance)
        return;

    InstanceId instId = m_selectedInstance->id();
    QString src(APPLICATION->instances()->getInstanceGroup(instId));

    QStringList groups = APPLICATION->instances()->getGroups();
    groups.prepend("");
    int index = groups.indexOf(src);
    bool ok = false;
    QString dst = QInputDialog::getItem(this, tr("Group name"), tr("Enter a new group name."), groups, index, true, &ok);
    dst = dst.simplified();

    if (ok) {
        APPLICATION->instances()->setInstanceGroup(instId, dst);
    }
}

void MainWindow::deleteGroup(QString group)
{
    Q_ASSERT(!group.isEmpty());

    const int reply = QMessageBox::question(this, tr("Delete group"), tr("Are you sure you want to delete the group '%1'?").arg(group),
                                            QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes)
        APPLICATION->instances()->deleteGroup(group);
}

void MainWindow::setGroupIcon(QString group)
{
    Q_ASSERT(!group.isEmpty());

    InstanceList* instances = APPLICATION->instances();

    IconPickerDialog dlg(this);
    dlg.execWithSelection(instances->getGroupIconKey(group));

    if (dlg.result() == QDialog::Accepted) {
        instances->setGroupIconKey(group, dlg.selectedIconKey);
        view->updateGeometries();
        view->viewport()->update();
    }
}

void MainWindow::removeGroupIcon(QString group)
{
    Q_ASSERT(!group.isEmpty());

    InstanceList* instances = APPLICATION->instances();
    instances->setGroupIconKey(group, "");
    view->updateGeometries();
    view->viewport()->update();
}

void MainWindow::renameGroup(QString group)
{
    Q_ASSERT(!group.isEmpty());

    QString name = QInputDialog::getText(this, tr("Rename group"), tr("Enter a new group name."), QLineEdit::Normal, group);
    name = name.simplified();
    if (name.isNull() || name == group)
        return;

    const bool empty = name.isEmpty();
    const bool duplicate = APPLICATION->instances()->getGroups().contains(name, Qt::CaseInsensitive) && group.toLower() != name.toLower();

    if (empty || duplicate) {
        QMessageBox::warning(this, tr("Cannot rename group"), empty ? tr("Cannot set empty name.") : tr("Group already exists. :/"));
        return;
    }

    APPLICATION->instances()->renameGroup(group, name);
}

void MainWindow::undoTrashInstance()
{
    if (!APPLICATION->instances()->undoTrashInstance())
        QMessageBox::warning(
            this, tr("Failed to undo trashing instance"),
            tr("Some instances and shortcuts could not be restored.\nPlease check your trashbin to manually restore them."));
    ui->actionUndoTrashInstance->setEnabled(APPLICATION->instances()->trashedSomething());
}

void MainWindow::on_actionViewLauncherRootFolder_triggered()
{
    DesktopServices::openPath(".");
}

void MainWindow::on_actionViewInstanceFolder_triggered()
{
    QString str = APPLICATION->settings()->get("InstanceDir").toString();
    DesktopServices::openPath(str);
}

void MainWindow::on_actionViewCentralModsFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->settings()->get("CentralModsDir").toString(), true);
}

void MainWindow::on_actionViewSkinsFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->settings()->get("SkinsDir").toString(), true);
}

void MainWindow::on_actionViewCatPackFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->themeManager()->getCatPacksFolder().path(), true);
}

void MainWindow::on_actionViewIconsFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->icons()->getDirectory(), true);
}

void MainWindow::on_actionViewLogsFolder_triggered()
{
    DesktopServices::openPath("logs", true);
}

void MainWindow::on_actionViewJavaFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->javaPath(), true);
}

void MainWindow::on_actionViewTemplateFolder_triggered()
{
    DesktopServices::openPath(APPLICATION->settings()->get("TemplateDir").toString(), true);
}

void MainWindow::refreshInstances()
{
    APPLICATION->instances()->loadList();
}

void MainWindow::checkForUpdates()
{
    if (APPLICATION->updaterEnabled()) {
        APPLICATION->triggerUpdateCheck();
    } else {
        qWarning() << "Updater not set up. Cannot check for updates.";
    }
}

void MainWindow::on_actionSettings_triggered()
{
    APPLICATION->ShowGlobalSettings(this);
}

void MainWindow::globalSettingsClosed()
{
    proxymodel->invalidate();
    proxymodel->sort(0);
    updateMenuBar();
    updateThemeMenu();
    updateSummary();
    m_details->refresh();
    updateCatState();
    update();
}

void MainWindow::on_actionEditInstance_triggered()
{
    if (!m_selectedInstance)
        return;

    if (m_selectedInstance->canEdit()) {
        APPLICATION->showInstanceWindow(m_selectedInstance);
    } else {
        CustomMessageBox::selectable(this, tr("Instance not editable"),
                                     tr("This instance is not editable. It may be broken, invalid, or too old. Check logs for details."),
                                     QMessageBox::Critical)
            ->show();
    }
}

void MainWindow::on_actionManageSkins_triggered()
{
    auto account = APPLICATION->accounts()->defaultAccount();

    if (account && (account->accountType() == AccountType::MSA) && !account->isActive()) {
        SkinManageDialog dialog(this, account);
        dialog.exec();
    }
}

void MainWindow::on_actionManageAccounts_triggered()
{
    APPLICATION->ShowGlobalSettings(this, "accounts");
}

void MainWindow::on_actionReportBug_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.BUG_TRACKER_URL));
}

void MainWindow::on_actionClearMetadata_triggered()
{
    // This if contains side effects!
    if (!APPLICATION->metacache()->evictAll()) {
        CustomMessageBox::selectable(this, tr("Error"),
                                     tr("Metadata cache clear Failed!\nTo clear the metadata cache manually, press Folders -> Launcher "
                                        "Data, and after closing the launcher delete the folder named \"meta\"\n"),
                                     QMessageBox::Warning)
            ->show();
    }

    APPLICATION->metacache()->SaveNow();
}

#ifdef Q_OS_MACOS
void MainWindow::on_actionAddToPATH_triggered()
{
    auto binaryPath = APPLICATION->applicationFilePath();
    auto targetPath = QString("/usr/local/bin/%1").arg(BuildConfig.LAUNCHER_APP_BINARY_NAME);
    qDebug() << "Symlinking" << binaryPath << "to" << targetPath;

    QStringList args;
    args << "-e";
    args << QString("do shell script \"mkdir -p /usr/local/bin && ln -sf '%1' '%2'\" with administrator privileges")
                .arg(binaryPath, targetPath);
    auto outcome = QProcess::execute("/usr/bin/osascript", args);
    if (!outcome) {
        QMessageBox::information(this, tr("Successfully added %1 to PATH").arg(BuildConfig.LAUNCHER_DISPLAYNAME),
                                 tr("%1 was successfully added to your PATH. You can now start it by running `%2`.")
                                     .arg(BuildConfig.LAUNCHER_DISPLAYNAME, BuildConfig.LAUNCHER_APP_BINARY_NAME));
    } else {
        QMessageBox::critical(this, tr("Failed to add %1 to PATH").arg(BuildConfig.LAUNCHER_DISPLAYNAME),
                              tr("An error occurred while trying to add %1 to PATH").arg(BuildConfig.LAUNCHER_DISPLAYNAME));
    }
}
#endif

void MainWindow::on_actionOpenWiki_triggered()
{
    DesktopServices::openUrl(QUrl(BuildConfig.WIKI_URL));
}

void MainWindow::on_actionMoreNews_triggered()
{
    auto entries = m_newsChecker->getNewsEntries();
    NewsDialog news_dialog(entries, this);
    news_dialog.exec();
}

void MainWindow::newsButtonClicked()
{
    auto entries = m_newsChecker->getNewsEntries();
    NewsDialog news_dialog(entries, this);
    news_dialog.toggleArticleList();
    news_dialog.exec();
}

void MainWindow::onCatChanged(int)
{
    setCatBackground(APPLICATION->settings()->get("TheCat").toBool());
}

void MainWindow::on_actionAbout_triggered()
{
    AboutDialog dialog(this);
    dialog.exec();
}

void MainWindow::on_actionDeleteInstance_triggered()
{
    if (!m_selectedInstance) {
        return;
    }

    if (m_selectedInstance->isRunning()) {
        CustomMessageBox::selectable(this, tr("Cannot Delete Running Instance"),
                                     tr("The selected instance is currently running and cannot be deleted. Please stop the instance before "
                                        "attempting to delete it."),
                                     QMessageBox::Warning, QMessageBox::Ok)
            ->exec();
        return;
    }
    auto id = m_selectedInstance->id();

    QString shortcutStr;
    auto shortcuts = m_selectedInstance->shortcuts();
    if (!shortcuts.isEmpty())
        shortcutStr = tr(" and its %n registered shortcut(s)", "", shortcuts.size());
    auto response = CustomMessageBox::selectable(
                        this, tr("Confirm Deletion"),
                        tr("You are about to delete \"%1\"%2.\n"
                           "The instance will be sent to your %3 if possible. If this fails the instance will be permanently deleted!\n\n"
                           "Are you sure?")
                            .arg(m_selectedInstance->name(), shortcutStr, GuiUtil::trashName()),
                        QMessageBox::Warning, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                        ->exec();

    if (response != QMessageBox::Yes)
        return;

    if (!checkLinkedInstances(id, this, tr("Deleting")))
        return;

    if (APPLICATION->instances()->trashInstance(id)) {
        ui->actionUndoTrashInstance->setEnabled(APPLICATION->instances()->trashedSomething());
    } else {
        APPLICATION->instances()->deleteInstance(id);
    }
    m_selectedId.clear();
    storeSelection();
    selectionBad();
}

void MainWindow::on_actionExportInstanceZip_triggered()
{
    if (m_selectedInstance) {
        ensureComponentsLoaded();
        ExportInstanceDialog dlg(m_selectedInstance, this);
        dlg.exec();
    }
}

void MainWindow::on_actionExportInstanceMrPack_triggered()
{
    if (m_selectedInstance) {
        ensureComponentsLoaded();
        ExportPackDialog dlg(m_selectedInstance, this);
        dlg.exec();
    }
}

void MainWindow::on_actionExportInstanceFlamePack_triggered()
{
    if (m_selectedInstance) {
        ensureComponentsLoaded();
        if (auto cmp = m_selectedInstance->getPackProfile()->getComponent("net.minecraft");
            cmp && cmp->getVersionFile() && cmp->getVersionFile()->type == "snapshot") {
            QMessageBox msgBox(this);
            msgBox.setText("Snapshots are currently not supported by CurseForge modpacks.");
            msgBox.exec();
            return;
        }
        ExportPackDialog dlg(m_selectedInstance, this, ModPlatform::ResourceProvider::FLAME);
        dlg.exec();
    }
}

void MainWindow::on_actionRenameInstance_triggered()
{
    if (m_selectedInstance) {
        view->edit(view->currentIndex());
    }
}

void MainWindow::on_actionViewSelectedInstFolder_triggered()
{
    if (m_selectedInstance) {
        QString str = m_selectedInstance->instanceRoot();
        DesktopServices::openPath(QFileInfo(str));
    }
}

void MainWindow::on_actionViewInstanceDataFolder_triggered()
{
    on_actionViewSelectedInstFolder_triggered();
}

void MainWindow::on_actionViewInstanceDotMinecraftFolder_triggered()
{
    if (m_selectedInstance) {
        QString str = m_selectedInstance->gameRoot();
        DesktopServices::openPath(QFileInfo(str), true);
    }
}

void MainWindow::on_actionViewInstanceModsFolder_triggered()
{
    if (m_selectedInstance) {
        QString str = m_selectedInstance->modsRoot();
        DesktopServices::openPath(QFileInfo(str), true);
    }
}

void MainWindow::on_actionViewInstanceModConfigsFolder_triggered()
{
    if (m_selectedInstance) {
        QString str = m_selectedInstance->instanceConfigFolder();
        DesktopServices::openPath(QFileInfo(str), true);
    }
}

void MainWindow::on_actionViewInstanceScreenshotsFolder_triggered()
{
    if (m_selectedInstance) {
        QString str = m_selectedInstance->gameRoot();
        DesktopServices::openPath(QFileInfo(FS::PathCombine(str, "screenshots")), true);
    }
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    storeSelection();
    // Save the window geometry.
    APPLICATION->settings()->set("MainWindowGeometry", QString::fromUtf8(saveGeometry().toBase64()));
    event->accept();
    emit isClosing();
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::instanceActivated(QModelIndex index)
{
    if (!index.isValid())
        return;
    QString id = index.data(InstanceList::InstanceIDRole).toString();
    MinecraftInstance* inst = APPLICATION->instances()->getInstanceById(id);
    if (!inst)
        return;

    if (APPLICATION->settings()->get("EditInstanceOnDoubleClick").toBool()) {
        if (inst->canEdit()) {
            APPLICATION->showInstanceWindow(inst);
        } else {
            CustomMessageBox::selectable(
                this, tr("Instance not editable"),
                tr("This instance is not editable. It may be broken, invalid, or too old. Check logs for details."), QMessageBox::Critical)
                ->show();
        }
        return;
    }
    APPLICATION->launch(inst);
}

void MainWindow::on_actionLaunchInstance_triggered()
{
    if (m_selectedInstance && !m_selectedInstance->isRunning()) {
        APPLICATION->launch(m_selectedInstance);
    }
}

void MainWindow::on_actionKillInstance_triggered()
{
    if (m_selectedInstance && m_selectedInstance->isRunning()) {
        APPLICATION->kill(m_selectedInstance);
    }
}

void MainWindow::on_actionCreateInstanceShortcut_triggered()
{
    if (!m_selectedInstance)
        return;

    ensureComponentsLoaded();
    CreateShortcutDialog shortcutDlg(m_selectedInstance, this);
    if (!shortcutDlg.exec())
        return;
    shortcutDlg.createShortcut();
}

void MainWindow::taskEnd()
{
    QObject* sender = QObject::sender();
    if (sender == m_versionLoadTask)
        m_versionLoadTask = NULL;

    sender->deleteLater();
}

void MainWindow::startTask(Task* task)
{
    connect(task, &Task::succeeded, this, &MainWindow::taskEnd);
    connect(task, &Task::failed, this, &MainWindow::taskEnd);
    task->start();
}

void MainWindow::instanceChanged(const QModelIndex& current, [[maybe_unused]] const QModelIndex& previous)
{
    auto* instance =
        current.isValid() ? APPLICATION->instances()->getInstanceById(current.data(InstanceList::InstanceIDRole).toString()) : nullptr;
    if (!instance) {
        selectionBad();
        return;
    }
    if (m_selectedInstance != instance) {
        if (m_selectedInstance) {
            disconnect(m_selectedInstance, nullptr, this, nullptr);
        }
        m_selectedInstance = instance;
        m_selectedId = instance->id();
        m_selectionTimer.start();
        connect(instance, &BaseInstance::runningStatusChanged, this, &MainWindow::refreshCurrentInstance);
        connect(instance, &BaseInstance::profilerChanged, this, &MainWindow::refreshCurrentInstance);
        connect(instance, &MinecraftInstance::componentSummaryChanged, m_details, &InstanceDetailsPanel::refresh);
        m_details->setInstance(instance);
    } else {
        m_details->refresh();
    }

    setInstanceActionsEnabled(true);
    ui->actionLaunchInstance->setEnabled(instance->canLaunch());
    ui->actionKillInstance->setEnabled(instance->isRunning());
    ui->actionExportInstance->setEnabled(instance->canExport());
    updateInstanceIcon(instance->iconKey());
}

void MainWindow::instanceSelectRequest(QString id)
{
    // it may not match the active filters
    if (const auto index = APPLICATION->instances()->getInstanceIndexById(id);
        index.isValid() && !proxymodel->mapFromSource(index).isValid()) {
        m_search->clear();
        m_sidebar->selectAll();
    }
    setSelectedInstanceById(id);
}

void MainWindow::instanceDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight)
{
    auto current = view->selectionModel()->currentIndex();
    QItemSelection test(topLeft, bottomRight);
    if (test.contains(current)) {
        instanceChanged(current, current);
    }
    // changes often come in bursts, and this needs to look at all of the instances
    if (!m_summaryPending) {
        m_summaryPending = true;
        QTimer::singleShot(0, this, [this] {
            m_summaryPending = false;
            updateSummary();
        });
    }
}

void MainWindow::selectionBad()
{
    if (m_selectedInstance) {
        disconnect(m_selectedInstance, nullptr, this, nullptr);
    }
    m_selectedInstance = nullptr;
    m_details->setInstance(nullptr);
    setInstanceActionsEnabled(false);
    ui->actionLaunchInstance->setEnabled(false);
    ui->actionKillInstance->setEnabled(false);
    updateInstanceIcon("default");
}

void MainWindow::checkInstancePathForProblems()
{
    QString instanceFolder = APPLICATION->settings()->get("InstanceDir").toString();
    if (FS::checkProblemticPathJava(QDir(instanceFolder))) {
        QMessageBox warning(this);
        warning.setText(tr("Your instance folder contains \'!\' and this is known to cause Java problems!"));
        warning.setInformativeText(tr("You have now two options: <br/>"
                                      " - change the instance folder in the settings <br/>"
                                      " - move this installation of %1 to a different folder")
                                       .arg(BuildConfig.LAUNCHER_DISPLAYNAME));
        warning.setDefaultButton(QMessageBox::Ok);
        warning.exec();
    }
    auto tempFolderText =
        tr("This is a problem: <br/>"
           " - The launcher will likely be deleted without warning by the operating system <br/>"
           " - close the launcher now and extract it to a real location, not a temporary folder");
    QString pathfoldername = QDir(instanceFolder).absolutePath();
    if (pathfoldername.contains("Rar$", Qt::CaseInsensitive)) {
        QMessageBox warning(this);
        warning.setText(tr("Your instance folder contains \'Rar$\' - that means you haven't extracted the launcher archive!"));
        warning.setInformativeText(tempFolderText);
        warning.setDefaultButton(QMessageBox::Ok);
        warning.exec();
    } else if (pathfoldername.startsWith(QDir::tempPath()) || pathfoldername.contains("/TempState/")) {
        QMessageBox warning(this);
        warning.setText(tr("Your instance folder is in a temporary folder: \'%1\'!").arg(QDir::tempPath()));
        warning.setInformativeText(tempFolderText);
        warning.setDefaultButton(QMessageBox::Ok);
        warning.exec();
    }
}

void MainWindow::updateSummary()
{
    const auto& group = proxymodel->groupFilter();
    m_appBar->setTitle(!group ? tr("Library") : (group->isEmpty() ? tr("Ungrouped") : *group));

    // the sidebar already shows the number of instances
    QString summary;
    const int64_t timePlayed =
        !group && APPLICATION->settings()->get("ShowGlobalGameTime").toBool() ? APPLICATION->instances()->getTotalPlayTime() : 0;
    if (timePlayed > 0) {
        summary = tr("%1 played", "total playtime")
                      .arg(Time::prettifyDuration(timePlayed, APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool()));
    }
    m_appBar->setSubtitle(summary);
}

// "Instance actions" are actions that require an instance to be selected (i.e. "new instance" is not here)
// Actions that also require other conditions (e.g. a running instance) won't be changed.
void MainWindow::setInstanceActionsEnabled(bool enabled)
{
    ui->actionEditInstance->setEnabled(enabled);
    ui->actionChangeInstGroup->setEnabled(enabled);
    ui->actionViewSelectedInstFolder->setEnabled(enabled);
    ui->actionExportInstance->setEnabled(enabled);
    ui->actionDeleteInstance->setEnabled(enabled);
    ui->actionCopyInstance->setEnabled(enabled);
    ui->actionCreateInstanceShortcut->setEnabled(enabled);
    ui->actionRenameInstance->setEnabled(enabled);
    ui->actionChangeInstIcon->setEnabled(enabled);
}

void MainWindow::refreshCurrentInstance()
{
    auto current = view->selectionModel()->currentIndex();
    instanceChanged(current, current);
}

void MainWindow::handleInstanceRename(const QString& before, const QString& after)
{
    if (!m_selectedInstance) {
        return;
    }
    const auto newRoot = askToUpdateInstanceDirName(m_selectedInstance, before, after, this);
    if (newRoot.isEmpty()) {
        return;
    }

    auto oldID = m_selectedInstance->id();
    auto newID = QFileInfo(newRoot).fileName();
    QString origGroup(APPLICATION->instances()->getInstanceGroup(oldID));
    bool syncGroup = origGroup != GroupId() && oldID != newID;
    if (syncGroup) {
        APPLICATION->instances()->setInstanceGroup(oldID, GroupId());
    }

    refreshInstances();
    setSelectedInstanceById(newID);

    if (syncGroup) {
        APPLICATION->instances()->setInstanceGroup(newID, origGroup);
    }
}
