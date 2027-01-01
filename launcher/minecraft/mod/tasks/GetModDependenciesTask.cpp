// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2023 Trial97 <alexandru.tripon97@gmail.com>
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

#include "GetModDependenciesTask.h"

#include <QDebug>
#include <algorithm>
#include <memory>
#include <utility>
#include "Json.h"
#include "QObjectPtr.h"
#include "Result.h"
#include "minecraft/PackProfile.h"
#include "minecraft/mod/MetadataHandler.h"
#include "minecraft/mod/ModFolderModel.h"
#include "minecraft/mod/ResourceFolderModel.h"
#include "modplatform/ModIndex.h"
#include "modplatform/ResourceAPI.h"
#include "tasks/SequentialTask.h"
#include "ui/pages/modplatform/ModModel.h"

namespace {

Version mcVersion(MinecraftInstance* inst)
{
    return inst->getPackProfile()->getComponent("net.minecraft")->getVersion();
}

bool checkDependencies(const std::shared_ptr<GetModDependenciesTask::PackDependency>& sel,
                       const Version& mcVersion,
                       const QSet<ModLoaderType>& loaders)
{
    return (sel->pack->versions.isEmpty() || sel->version.mcVersion.contains(mcVersion.toString())) &&
           (loaders.isEmpty() || sel->version.loaders.isEmpty() || loaders.intersects(sel->version.loaders));
}

// for a super lax comparison (but not fuzzy)
// convert to lowercase
// convert all speratores to whitespace
// simplify sequence of internal whitespace to a single space
// efectivly compare two strings ignoring all separators and case
QString normalized(const QString& filename, bool excludeDigits = false)
{
    QString name = filename.toLower();
    for (auto& c : name) {
        const bool separator = c == '-' || c == '+' || c == '.' || c == '_';
        if (separator || (excludeDigits && c >= '0' && c <= '9')) {
            c = ' ';
        }
    }
    return name.simplified();
}

/// Modrinth has dependencies that are only about a version, without saying which project that's from
QString requirementKey(ModPlatform::ResourceProvider provider, const QString& projectId, const QString& versionId)
{
    if (provider == ModPlatform::ResourceProvider::MODRINTH && projectId.isEmpty()) {
        return "version " + versionId;
    }
    return QString("%1 project %2").arg(static_cast<int>(provider)).arg(projectId);
}
}  // namespace

GetModDependenciesTask::GetModDependenciesTask(MinecraftInstance* instance,
                                               ModFolderModel* folder,
                                               QList<std::shared_ptr<PackDependency>> selected)
    : ConcurrentTask(tr("Get dependencies"), 6)
    , m_selected(std::move(selected))
    , m_version(mcVersion(instance))
    , m_loaderType(instance->getPackProfile()->getSupportedModLoaders())
{
    for (auto* mod : folder->allMods()) {
        if (const auto name = mod->fileinfo().fileName(); !name.isEmpty()) {
            m_modsFileNames.insert(normalized(name));
            m_modsLooseFileNames.insert(normalized(name, true));
        }
        if (auto meta = mod->metadata(); meta) {
            m_mods.append(meta);
        }
    }

    for (auto* model : instance->resourceLists()) {
        if (model) {
            for (auto* mod : model->allResources()) {  // only append meta
                if (auto meta = mod->metadata(); meta) {
                    m_mods.append(meta);
                }
            }
        }
    }

    prepare();
}

void GetModDependenciesTask::prepare()
{
    for (const auto& sel : m_selected) {
        if (checkDependencies(sel, m_version, m_loaderType)) {
            for (const auto& dep : getDependenciesForVersion(sel->version, sel->pack->provider)) {
                addTask(prepareDependencyTask(dep, sel->pack->provider, 20));
            }
        }
    }
}

ModPlatform::Dependency GetModDependenciesTask::getOverride(const ModPlatform::Dependency& dep,
                                                            const ModPlatform::ResourceProvider providerName)
{
    if (auto isQuilt = m_loaderType.contains(ModLoaderType::Quilt); isQuilt || m_loaderType.contains(ModLoaderType::Fabric)) {
        auto overide = ModPlatform::getOverrideDeps();
        auto isOverrideForProvider = [dep, providerName, isQuilt](const auto& o) {
            return o.provider == providerName && dep.addonId == (isQuilt ? o.fabric : o.quilt);
        };
        auto over = std::ranges::find_if(overide, isOverrideForProvider);
        if (over != overide.cend()) {
            return { .addonId = isQuilt ? over->quilt : over->fabric, .type = dep.type, .version = "" };
        }
    }
    return dep;
}

QList<ModPlatform::Dependency> GetModDependenciesTask::getDependenciesForVersion(const ModPlatform::IndexedVersion& version,
                                                                                 const ModPlatform::ResourceProvider providerName)
{
    QList<ModPlatform::Dependency> cDependencies;
    for (auto verDep : version.dependencies) {
        if (verDep.type != ModPlatform::DependencyType::REQUIRED) {
            continue;
        }
        verDep = getOverride(verDep, providerName);
        auto isOnlyVersion = providerName == ModPlatform::ResourceProvider::MODRINTH && verDep.addonId.toString().isEmpty();
        auto isDuplicateDep = [&verDep, isOnlyVersion](const ModPlatform::Dependency& i) {
            return isOnlyVersion ? i.version == verDep.version : i.addonId == verDep.addonId;
        };
        if (std::ranges::any_of(cDependencies, isDuplicateDep)) {
            continue;  // check the current dependency list
        }

        auto isKnownDependency = [&verDep, providerName, isOnlyVersion](const std::shared_ptr<PackDependency>& i) {
            return i->pack->provider == providerName &&
                   (isOnlyVersion ? i->version.version == verDep.version : i->pack->addonId == verDep.addonId);
        };
        if (std::ranges::any_of(m_selected, isKnownDependency)) {
            continue;  // check the selected versions
        }

        auto isInstalledMod = [&verDep, providerName, isOnlyVersion](const std::shared_ptr<Metadata::ModStruct>& i) {
            return i->provider == providerName && (isOnlyVersion ? i->fileId == verDep.version : i->projectId == verDep.addonId);
        };
        if (std::ranges::any_of(m_mods, isInstalledMod)) {
            continue;  // check the existing mods
        }

        if (std::ranges::any_of(m_packDependencies, isKnownDependency)) {  // check loaded dependencies
            continue;
        }

        cDependencies.append(verDep);
    }
    return cDependencies;
}

Task::Ptr GetModDependenciesTask::getProjectInfoTask(const std::shared_ptr<PackDependency>& pDep)
{
    auto provider = pDep->pack->provider;
    auto [info, responseInfo] = getAPI(provider)->getProjectTask(pDep->pack->addonId.toString(), false, false);
    connect(info.get(), &NetJob::succeeded, this, [responseInfo, pDep] { *pDep->pack = *responseInfo; });
    QObject::connect(info.get(), &NetJob::failed, this, [this, info, pDep] {
        logWarning(tr("Failed to fetch information for dependency %1, it will not be installed.").arg(pDep->pack->addonId.toString()));
        removePack(pDep->pack->addonId);
        m_failed.remove(info.get());
    });
    return info;
}

void GetModDependenciesTask::subTaskFailed(Task::Ptr task, const QString& msg)
{
    ConcurrentTask::subTaskFailed(task, msg);
    m_failed.remove(task.get());
}

Task::Ptr GetModDependenciesTask::prepareDependencyTask(const ModPlatform::Dependency& dep,
                                                        const ModPlatform::ResourceProvider providerName,
                                                        int level)
{
    auto pDep = std::make_shared<PackDependency>();
    pDep->dependency = dep;
    pDep->pack = std::make_shared<ModPlatform::IndexedPack>();
    pDep->pack->addonId = dep.addonId;
    pDep->pack->provider = providerName;

    m_packDependencies.append(pDep);

    auto provider = providerName;

    auto tasks = makeShared<SequentialTask>(
        QString("DependencyInfo: %1").arg(dep.addonId.toString().isEmpty() ? dep.version : dep.addonId.toString()));

    if (!dep.addonId.toString().isEmpty()) {
        tasks->addTask(getProjectInfoTask(pDep));
    }

    ResourceAPI::DependencySearchArgs args = {
        .dependency = dep, .mcVersion = m_version, .loader = m_loaderType, .includeChangelog = true
    };
    ResourceAPI::Callback<ModPlatform::IndexedVersion> callbacks;
    callbacks.onFail = [](const QString& reason, int) {
        qCritical() << tr("A network error occurred. Could not load project dependencies:%1").arg(reason);
    };
    callbacks.onSucceed = [dep, provider, pDep, level, this](auto& pack) {
        pDep->version = pack;
        if (!pDep->version.addonId.isValid()) {
            if (m_loaderType.contains(ModLoaderType::Quilt)) {  // falback for quilt
                auto overide = ModPlatform::getOverrideDeps();
                auto isQuiltFallback = [dep, provider](const auto& o) { return o.provider == provider && dep.addonId == o.quilt; };
                auto over = std::ranges::find_if(overide, isQuiltFallback);
                if (over != overide.cend()) {
                    removePack(dep.addonId);
                    addTask(prepareDependencyTask({ .addonId = over->fabric, .type = dep.type, .version = "" }, provider, level));
                    return;
                }
            }
            logWarning(tr("Dependency %1 could not be resolved to a valid project, it will not be installed.").arg(dep.addonId.toString()));
            removePack(dep.addonId);
            return;
        }
        pDep->version.isCurrentlySelected = true;
        pDep->pack->versions = { pDep->version };
        pDep->pack->versionsLoaded = true;

        if (level == 0) {
            logWarning(tr("Dependency %1 was skipped because the dependency chain is too deep.").arg(dep.addonId.toString()));
            removePack(dep.addonId);
            return;
        }
        if (dep.addonId.toString().isEmpty() && !pDep->version.addonId.toString().isEmpty()) {
            pDep->pack->addonId = pDep->version.addonId;
            auto overrideDep = getOverride({ .addonId = pDep->version.addonId, .type = pDep->dependency.type, .version = "" }, provider);
            if (overrideDep.addonId != pDep->version.addonId) {
                removePack(pDep->version.addonId);
                addTask(prepareDependencyTask(overrideDep, provider, level));
            } else {
                addTask(getProjectInfoTask(pDep));
            }
        }
        if (isLocalyInstalled(pDep)) {
            removePack(pDep->version.addonId);
            return;
        }
        for (const auto& dependency : getDependenciesForVersion(pDep->version, provider)) {
            addTask(prepareDependencyTask(dependency, provider, level - 1));
        }
    };

    auto version = getAPI(provider)->getDependencyVersion(args, callbacks);
    if (auto* netJob = dynamic_cast<NetJob*>(version.get())) {
        netJob->setAskRetry(false);
    }
    QObject::connect(version.get(), &NetJob::failed, this, [this, pDep] {
        logWarning(tr("Failed to resolve dependency %1, it will not be installed. The mod may not work correctly without it.")
                       .arg(pDep->pack->addonId.toString()));
        removePack(pDep->pack->addonId);
    });
    tasks->addTask(version);
    return tasks;
}

void GetModDependenciesTask::removePack(const QVariant& addonId)
{
    auto pred = [addonId](const std::shared_ptr<PackDependency>& v) { return v->pack->addonId == addonId; };
    m_packDependencies.removeIf(pred);
}

auto GetModDependenciesTask::getExtraInfo() -> QHash<QString, PackDependencyExtraInfo>
{
    const auto fullList = m_selected + m_packDependencies;

    QHash<QString, QList<PackDependency*>> requiredBy;
    for (const auto& mod : fullList) {
        QSet<QString> keys;
        for (const auto& dependency : std::as_const(mod->version.dependencies)) {
            if (dependency.type == ModPlatform::DependencyType::REQUIRED) {
                keys.insert(requirementKey(mod->pack->provider, dependency.addonId.toString(), dependency.version));
            }
        }
        for (const auto& key : std::as_const(keys)) {
            requiredBy[key].append(mod.get());
        }
    }

    QHash<QString, PackDependencyExtraInfo> rby;
    for (const auto& mod : fullList) {
        const auto provider = mod->pack->provider;
        const auto addonId = mod->pack->addonId.toString();
        auto others = requiredBy.value(requirementKey(provider, addonId, {}));
        if (provider == ModPlatform::ResourceProvider::MODRINTH && !addonId.isEmpty()) {
            for (auto* other : requiredBy.value(requirementKey(provider, {}, mod->version.fileId.toString()))) {
                if (!others.contains(other)) {
                    others.append(other);
                }
            }
        }
        PackDependencyExtraInfo info{ .maybeInstalled = maybeInstalled(mod), .requiredByNames = {}, .requiredByIds = {} };
        for (const auto* other : std::as_const(others)) {
            info.requiredByNames.append(other->pack->name);
            info.requiredByIds.append(other->version.fileId.toString());
        }
        rby[addonId] = info;
    }
    return rby;
}

bool GetModDependenciesTask::isLocalyInstalled(const std::shared_ptr<PackDependency>& pDep)
{
    if (pDep->version.fileName.isEmpty()) {
        return true;
    }
    const auto name = normalized(pDep->version.fileName);
    auto isAlreadySelected = [&name](const std::shared_ptr<PackDependency>& i) {
        return !i->version.fileName.isEmpty() && normalized(i->version.fileName) == name;
    };
    auto isKnownFile = [&pDep, &isAlreadySelected](const std::shared_ptr<PackDependency>& i) {
        return pDep->pack->addonId != i->pack->addonId && isAlreadySelected(i);
    };

    return std::ranges::any_of(m_selected, isAlreadySelected) ||  // check the selected versions
           m_modsFileNames.contains(name) ||                      // check the existing mods
           std::ranges::any_of(m_packDependencies, isKnownFile);  // check loaded dependencies
}

bool GetModDependenciesTask::maybeInstalled(const std::shared_ptr<PackDependency>& pDep)
{
    return m_modsLooseFileNames.contains(normalized(pDep->version.fileName, true));  // check the existing mods
}
