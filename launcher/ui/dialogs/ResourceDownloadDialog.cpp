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
 */

#include "ResourceDownloadDialog.h"
#include <QList>

#include <QLabel>
#include <QPixmapCache>
#include <QPushButton>
#include <QTabBar>
#include <algorithm>
#include <utility>

#include "Application.h"
#include "BaseInstance.h"
#include "ResourceDownloadTask.h"

#include "minecraft/PackProfile.h"
#include "minecraft/mod/DataPackFolderModel.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ResourcePackFolderModel.h"
#include "minecraft/mod/ShaderPackFolderModel.h"
#include "minecraft/mod/TexturePackFolderModel.h"

#include "minecraft/mod/tasks/GetModDependenciesTask.h"
#include "modplatform/ModIndex.h"
#include "ui/dialogs/CustomMessageBox.h"
#include "ui/dialogs/ProgressDialog.h"
#include "ui/dialogs/ReviewMessageBox.h"

#include "ui/pages/modplatform/ResourcePage.h"

#include "ui/pages/modplatform/flame/FlameResourcePages.h"
#include "ui/pages/modplatform/modrinth/ModrinthResourcePages.h"

#include "modplatform/flame/FlameAPI.h"
#include "modplatform/modrinth/ModrinthAPI.h"
#include "ui/widgets/FlatButton.h"
#include "ui/widgets/PageContainer.h"

namespace ResourceDownload {

ResourceDownloadDialog::ResourceDownloadDialog(QWidget* parent,
                                               ResourceFolderModel* baseModel,
                                               MinecraftInstance* instance,
                                               QString resourcesString,
                                               QString geometrySaveKey,
                                               bool suppressInitialSearch)
    : QDialog(parent)
    , m_baseModel(baseModel)
    , m_buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel)
    , m_verticalLayout(this)
    , m_suppressInitialSearch(suppressInitialSearch)
    , m_instance(instance)
    , m_resourcesString(std::move(resourcesString))
    , m_geometrySaveKey(std::move(geometrySaveKey))
{
    setObjectName(QStringLiteral("ResourceDownloadDialog"));

    resize(static_cast<int>(std::max(0.85 * parent->width(), 1020.0)), static_cast<int>(std::max(0.9 * parent->height(), 700.0)));

    setWindowIcon(QIcon::fromTheme("new"));

    // Bonk Qt over its stupid head and make sure it understands which button is the default one...
    // See: https://stackoverflow.com/questions/24556831/qbuttonbox-set-default-button
    auto* okButton = m_buttons.button(QDialogButtonBox::Ok);
    okButton->setEnabled(false);
    okButton->setDefault(true);
    okButton->setAutoDefault(true);
    okButton->setText(tr("Review and Download"));
    okButton->setShortcut(tr("Ctrl+Return"));

    auto* cancelButton = m_buttons.button(QDialogButtonBox::Cancel);
    cancelButton->setDefault(false);
    cancelButton->setAutoDefault(false);

    setWindowModality(Qt::WindowModal);

    setWindowTitle(dialogTitle());
}

void ResourceDownloadDialog::accept()
{
    if (!geometrySaveKey().isEmpty()) {
        APPLICATION->settings()->set(geometrySaveKey(), QString::fromUtf8(saveGeometry().toBase64()));
    }

    QDialog::accept();
}

void ResourceDownloadDialog::reject()
{
    auto selected = getTasks();
    if (selected.count() > 0) {
        auto reply = CustomMessageBox::selectable(this, tr("Confirmation Needed"),
                                                  tr("You have %n selected resources.\n"
                                                     "Are you sure you want to close this dialog?",
                                                     "", selected.count()),
                                                  QMessageBox::Question, QMessageBox::Yes | QMessageBox::No, QMessageBox::No)
                         ->exec();
        if (reply != QMessageBox::Yes) {
            return;
        }
    }

    if (!geometrySaveKey().isEmpty()) {
        APPLICATION->settings()->set(geometrySaveKey(), QString::fromUtf8(saveGeometry().toBase64()));
    }

    QDialog::reject();
}

// NOTE: We can't have this in the ctor because PageContainer calls a virtual function, and so
// won't work with subclasses if we put it in this ctor.
void ResourceDownloadDialog::initializeContainer()
{
    m_verticalLayout.setContentsMargins(20, 18, 20, 18);
    m_verticalLayout.setSpacing(12);

    auto* header = new QHBoxLayout();
    m_title = new QLabel(windowTitle(), this);
    QFont font = m_title->font();
    font.setWeight(QFont::DemiBold);
    font.setPointSizeF(font.pointSizeF() + 4);
    m_title->setFont(font);
    m_title->setTextFormat(Qt::PlainText);
    m_title->setContentsMargins(0, 0, 0, 8);  // the tabs have the same space below them
    header->addWidget(m_title, 1);
    m_providers = new QTabBar(this);
    m_providers->setDrawBase(false);
    m_providers->setExpanding(false);
    for (auto* page : std::as_const(m_pages)) {
        m_providers->setTabData(m_providers->addTab(page->displayName()), page->id());
    }
    m_providers->setVisible(m_pages.size() > 1);
    header->addWidget(m_providers);
    m_verticalLayout.addLayout(header);

    m_container = new PageContainer(this, {}, this);
    m_container->setSizePolicy(QSizePolicy::Policy::Preferred, QSizePolicy::Policy::Expanding);
    m_container->layout()->setContentsMargins(0, 0, 0, 0);
    m_container->hideNavigation();
    m_verticalLayout.addWidget(m_container, 1);

    m_footer = new QWidget(this);
    auto* footer = new QHBoxLayout(m_footer);
    footer->setContentsMargins(0, 0, 0, 0);
    footer->setSpacing(12);
    auto* help = new FlatButton(FlatButton::Kind::Ghost, "help", {}, m_footer);
    help->setToolTip(tr("Help"));
    help->setAccessibleName(help->toolTip());
    connect(help, &FlatButton::clicked, m_container, &PageContainer::help);
    m_selection = new QLabel(m_footer);
    m_selection->setForegroundRole(QPalette::PlaceholderText);
    footer->addWidget(help);
    footer->addWidget(m_selection, 1);
    footer->addWidget(&m_buttons);
    m_verticalLayout.addWidget(m_footer);

    connect(m_providers, &QTabBar::currentChanged, this,
            [this](int index) { m_container->selectPage(m_providers->tabData(index).toString()); });
    connect(m_container, &PageContainer::selectedPageChanged, this, &ResourceDownloadDialog::selectedPageChanged);
}

void ResourceDownloadDialog::connectButtons()
{
    auto* okButton = m_buttons.button(QDialogButtonBox::Ok);
    okButton->setToolTip(
        tr("Opens a new popup to review your selected %1 and confirm your selection. Shortcut: Ctrl+Return").arg(resourcesString()));
    connect(okButton, &QPushButton::clicked, this, &ResourceDownloadDialog::confirm);

    auto* cancelButton = m_buttons.button(QDialogButtonBox::Cancel);
    connect(cancelButton, &QPushButton::clicked, this, &ResourceDownloadDialog::reject);
}

void ResourceDownloadDialog::confirm()
{
    ReviewMessageBox confirmDialog(this);

    QHash<QString, GetModDependenciesTask::PackDependencyExtraInfo> dependencyExtraInfo;
    QStringList depNames;
    if (auto task = getModDependenciesTask(); task) {
        connect(task.get(), &Task::failed, this,
                [this](const QString& reason) { CustomMessageBox::selectable(this, tr("Error"), reason, QMessageBox::Critical)->exec(); });

        auto weak = task.toWeakRef();
        connect(task.get(), &Task::succeeded, this, [this, weak]() {
            QStringList warnings;
            if (auto task = weak.lock()) {
                warnings = task->warnings();
            }
            if (warnings.count()) {
                CustomMessageBox::selectable(this, tr("Warnings"), warnings.join('\n') + "\nThe mod may not work correctly without it.",
                                             QMessageBox::Warning)
                    ->exec();
            }
        });

        // Check for updates
        ProgressDialog progressDialog(this);
        progressDialog.showSkipButton();
        progressDialog.setWindowTitle(tr("Checking for dependencies..."));
        auto ret = progressDialog.execWithTask(task.get());

        // If it was aborted or failed, go back to the selection instead of losing it
        if (ret == QDialog::DialogCode::Rejected) {
            return;
        }
        dependencyExtraInfo = task->getExtraInfo();
        for (const auto& dep : task->getDependecies()) {
            auto depExtra = dependencyExtraInfo.value(dep->pack->addonId.toString());
            addResource(dep->pack, dep->version, "dependency", depExtra.requiredByIds.first());
            depNames << dep->pack->name;
        }
    }

    auto selected = getTasks();
    std::ranges::sort(selected, [](const DownloadTaskPtr& a, const DownloadTaskPtr& b) {
        return QString::compare(a->getName(), b->getName(), Qt::CaseInsensitive) < 0;
    });
    for (auto& task : selected) {
        auto extraInfo = dependencyExtraInfo.value(task->getPack()->addonId.toString());
        const auto pack = task->getPack();
        ReviewMessageBox::Item item;
        item.name = task->getName();
        item.detail =
            extraInfo.requiredByNames.isEmpty() ? task->getFilename() : tr("Required by %1").arg(extraInfo.requiredByNames.join(", "));
        item.toolTip = task->getFilename();
        item.requiredBy = extraInfo.requiredByNames;
        if (const auto type = task->getVersion().versionType; type.isValid() && type != ModPlatform::IndexedVersionType::Release) {
            item.badge = type.toString();
        }
        if (extraInfo.maybeInstalled) {
            item.enabled = false;
            item.toolTip = tr("Not selected because it may be installed already.");
        }
        // it's still there if it was visible in the list
        if (QPixmap pixmap; QPixmapCache::find(pack->logoUrl, &pixmap)) {
            item.icon = QIcon(pixmap);
        }
        confirmDialog.addItem(std::move(item));
    }

    if (confirmDialog.exec() != 0) {
        auto deselected = confirmDialog.deselectedResources();
        for (auto* page : m_container->getPages()) {
            auto* res = static_cast<ResourcePage*>(page);
            for (const auto& name : deselected) {
                res->removeResourceFromPage(name);
            }
        }

        this->accept();
    } else {
        for (const auto& name : depNames) {
            removeResource(name);
        }
    }
}

bool ResourceDownloadDialog::selectPage(QString pageId)
{
    return m_container->selectPage(std::move(pageId));
}

ResourcePage* ResourceDownloadDialog::selectedPage()
{
    auto* result = dynamic_cast<ResourcePage*>(m_container->selectedPage());
    Q_ASSERT(result != nullptr);
    return result;
}

void ResourceDownloadDialog::addResource(const ModPlatform::IndexedPack::Ptr& pack,
                                         ModPlatform::IndexedVersion& ver,
                                         QString downloadReason,
                                         QString dependentOn)
{
    removeResource(pack->name);
    auto* model = getBaseModel();
    auto* instance = dynamic_cast<MinecraftInstance*>(m_instance);
    if (instance) {
        ResourceFolderModel* targetModel = nullptr;
        switch (pack->resourceType) {
            case ModPlatform::ResourceType::Mod:
                targetModel = instance->loaderModList();
                break;
            case ModPlatform::ResourceType::ResourcePack:
                targetModel = instance->resourcePackList();
                break;
            case ModPlatform::ResourceType::ShaderPack:
                targetModel = instance->shaderPackList();
                break;
            case ModPlatform::ResourceType::DataPack:
                targetModel = instance->dataPackList();
                break;
                // case ModPlatform::ResourceType::World:
                // targetModel = instance->worldList();
            case ModPlatform::ResourceType::TexturePack:
                targetModel = instance->texturePackList();
                break;
            default:
                break;
        }
        if (targetModel != nullptr && targetModel->id() != model->id()) {
            model = targetModel;
        }
    }
    selectedPage()->addResourceToPage(pack, ver, model, std::move(downloadReason), std::move(dependentOn));
    setButtonStatus();
}

void ResourceDownloadDialog::removeResource(const QString& packName)
{
    for (auto* page : m_container->getPages()) {
        static_cast<ResourcePage*>(page)->removeResourceFromPage(packName);
    }
    setButtonStatus();
}

void ResourceDownloadDialog::setButtonStatus()
{
    const int count = static_cast<int>(getTasks().size());
    m_buttons.button(QDialogButtonBox::Ok)->setEnabled(count > 0);
    m_selection->setText(count > 0 ? tr("%n selected", "number of mods that will be downloaded", count) : QString());
}

QList<ResourceDownloadDialog::DownloadTaskPtr> ResourceDownloadDialog::getTasks()
{
    QList<DownloadTaskPtr> selected;
    for (auto* page : m_container->getPages()) {
        auto* res = static_cast<ResourcePage*>(page);
        selected.append(res->selectedPacks());
    }
    return selected;
}

void ResourceDownloadDialog::selectedPageChanged(BasePage* previous, BasePage* selected)
{
    for (int i = 0; i < m_providers->count(); i++) {
        if (m_providers->tabData(i).toString() == selected->id()) {
            m_providers->setCurrentIndex(i);
        }
    }

    // If previous is null (first selection), nothing to sync
    if (!previous) {
        return;
    }

    auto* prevPage = dynamic_cast<ResourcePage*>(previous);
    if (!prevPage) {
        qCritical() << "Page '" << previous->displayName() << "' in ResourceDownloadDialog is not a ResourcePage!";
        return;
    }

    // Same effect as having a global search bar
    auto* result = dynamic_cast<ResourcePage*>(selected);
    Q_ASSERT(result != nullptr);
    result->setSearchTerm(prevPage->getSearchTerm());
}

void ResourceDownloadDialog::setResourceMetadata(const std::shared_ptr<Metadata::ModStruct>& meta)
{
    switch (meta->provider) {
        case ModPlatform::ResourceProvider::MODRINTH:
            selectPage(Modrinth::id());
            break;
        case ModPlatform::ResourceProvider::FLAME:
            selectPage(Flame::id());
            break;
    }

    setWindowTitle(tr("Change %1 version").arg(meta->name));
    m_title->setText(windowTitle());
    m_providers->hide();
    m_footer->hide();
    auto* page = selectedPage();
    page->openProject(meta->projectId);
}

GetModDependenciesTask::Ptr ResourceDownloadDialog::getModDependenciesTask()
{
    if (!APPLICATION->settings()->get("ModDependenciesDisabled").toBool()) {  // dependencies
        if (auto* model = dynamic_cast<ModFolderModel*>(getBaseModel()); model) {
            QList<std::shared_ptr<GetModDependenciesTask::PackDependency>> selectedVers;
            for (auto& selected : getTasks()) {
                selectedVers.append(std::make_shared<GetModDependenciesTask::PackDependency>(selected->getPack(), selected->getVersion()));
            }

            return makeShared<GetModDependenciesTask>(m_instance, model, selectedVers);
        }
    }
    return nullptr;
}

ResourceDownloadDialog* ResourceDownloadDialog::createMod(QWidget* parent,
                                                          ResourceFolderModel* mods,
                                                          MinecraftInstance* instance,
                                                          bool suppressInitialSearch)
{
    auto* dialog = new ResourceDownloadDialog(parent, mods, instance, tr("mods"), "ModDownloadGeometry", suppressInitialSearch);
    QList<BasePage*> pages;

    // need to load all resources for dependency task
    auto* mInstance = instance;
    if (mInstance) {
        for (auto* model : mInstance->resourceLists()) {
            if (model) {
                if (model->empty()) {
                    model->startWatching();
                }
            }
        }
    }

    auto loaders = instance->getPackProfile()->getSupportedModLoaders();

    if (std::ranges::any_of(loaders, [](const ModLoaderType loader) { return ModrinthAPI::get().supportsModLoader(loader); })) {
        auto* page = Modrinth::createModPage(dialog, *instance);
        page->setSuppressInitialSearch(suppressInitialSearch);
        pages.append(page);
    }
    if (APPLICATION->capabilities() & Application::SupportsFlame &&
        std::ranges::any_of(loaders, [](const ModLoaderType loader) { return FlameAPI::get().supportsModLoader(loader); })) {
        auto* flamePage = Flame::createModPage(dialog, *instance);
        flamePage->setSuppressInitialSearch(suppressInitialSearch);
        pages.append(flamePage);
    }
    dialog->initPages(pages);
    return dialog;
}

ResourceDownloadDialog* ResourceDownloadDialog::createResourcePack(QWidget* parent,
                                                                   ResourceFolderModel* mods,
                                                                   MinecraftInstance* instance,
                                                                   bool suppressInitialSearch)
{
    auto* dialog = new ResourceDownloadDialog(parent, mods, instance, tr("resource packs"), "RPDownloadGeometry", suppressInitialSearch);
    QList<BasePage*> pages;

    auto* page = Modrinth::createResourcePackResourcePage(dialog, *instance);
    page->setSuppressInitialSearch(suppressInitialSearch);
    pages.append(page);
    if (APPLICATION->capabilities() & Application::SupportsFlame) {
        auto* flamePage = Flame::createResourcePackResourcePage(dialog, *instance);
        flamePage->setSuppressInitialSearch(suppressInitialSearch);
        pages.append(flamePage);
    }
    dialog->initPages(pages);

    return dialog;
}

ResourceDownloadDialog* ResourceDownloadDialog::createTexturePack(QWidget* parent,
                                                                  ResourceFolderModel* mods,
                                                                  MinecraftInstance* instance,
                                                                  bool suppressInitialSearch)
{
    auto* dialog = new ResourceDownloadDialog(parent, mods, instance, tr("texture packs"), "TPDownloadGeometry", suppressInitialSearch);
    QList<BasePage*> pages;

    auto* page = Modrinth::createTexturePackResourcePage(dialog, *instance);
    page->setSuppressInitialSearch(suppressInitialSearch);
    pages.append(page);
    if (APPLICATION->capabilities() & Application::SupportsFlame) {
        auto* flamePage = Flame::createTexturePackResourcePage(dialog, *instance);
        flamePage->setSuppressInitialSearch(suppressInitialSearch);
        pages.append(flamePage);
    }
    dialog->initPages(pages);

    return dialog;
}

ResourceDownloadDialog* ResourceDownloadDialog::createShaderPack(QWidget* parent,
                                                                 ResourceFolderModel* mods,
                                                                 MinecraftInstance* instance,
                                                                 bool suppressInitialSearch)
{
    auto* dialog = new ResourceDownloadDialog(parent, mods, instance, tr("shader packs"), "ShaderDownloadGeometry", suppressInitialSearch);
    QList<BasePage*> pages;

    auto* page = Modrinth::createShaderPackResourcePage(dialog, *instance);
    page->setSuppressInitialSearch(suppressInitialSearch);
    pages.append(page);
    if (APPLICATION->capabilities() & Application::SupportsFlame) {
        auto* flamePage = Flame::createShaderPackResourcePage(dialog, *instance);
        flamePage->setSuppressInitialSearch(suppressInitialSearch);
        pages.append(flamePage);
    }
    dialog->initPages(pages);

    return dialog;
}

ResourceDownloadDialog* ResourceDownloadDialog::createDataPack(QWidget* parent,
                                                               ResourceFolderModel* mods,
                                                               MinecraftInstance* instance,
                                                               bool suppressInitialSearch)
{
    auto* dialog = new ResourceDownloadDialog(parent, mods, instance, tr("data packs"), "DataPackDownloadGeometry", suppressInitialSearch);
    QList<BasePage*> pages;

    auto* page = Modrinth::createDataPackResourcePage(dialog, *instance);
    page->setSuppressInitialSearch(suppressInitialSearch);
    pages.append(page);
    if (APPLICATION->capabilities() & Application::SupportsFlame) {
        auto* flamePage = Flame::createDataPackResourcePage(dialog, *instance);
        flamePage->setSuppressInitialSearch(suppressInitialSearch);
        pages.append(flamePage);
    }
    dialog->initPages(pages);

    return dialog;
}

void ResourceDownloadDialog::initPages(QList<BasePage*> pages)
{
    m_pages = std::move(pages);

    initializeContainer();
    connectButtons();

    if (!geometrySaveKey().isEmpty()) {
        restoreGeometry(QByteArray::fromBase64(APPLICATION->settings()->get(geometrySaveKey()).toString().toUtf8()));
    }
}
}  // namespace ResourceDownload
