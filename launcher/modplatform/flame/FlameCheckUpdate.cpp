#include "FlameCheckUpdate.h"
#include "Application.h"
#include "FlameAPI.h"
#include "FlameModIndex.h"

#include <QHash>
#include <memory>

#include "Json.h"

#include "QObjectPtr.h"
#include "ResourceDownloadTask.h"

#include "minecraft/mod/tasks/GetModDependenciesTask.h"

#include "modplatform/ModIndex.h"
#include "modplatform/flame/FlamePackIndex.h"
#include "net/ApiRequest.h"
#include "net/NetJob.h"
#include "tasks/Task.h"

bool FlameCheckUpdate::abort()
{
    bool result = false;
    if (m_task && m_task->canAbort()) {
        result = m_task->abort();
    }
    Task::abort();
    return result;
}

/* Check for update:
 * - Get the latest files of all projects for this version of the game, which takes two requests for many of them at once
 * - Get the complete list of files for the projects where that doesn't say anything
 * - Compare hash of the latest version with the current hash
 * - If equal, no updates, else, there's updates, so add to the list
 * */
void FlameCheckUpdate::executeTask()
{
    setStatus(tr("Preparing resources for CurseForge..."));

    m_unknown = m_resources;
    QStringList projectIds;
    for (auto* resource : m_resources) {
        projectIds.append(resource->metadata()->projectId.toString());
    }
    projectIds.removeDuplicates();
    if (m_gameVersions.empty() || projectIds.size() < 2) {
        checkOneByOne();
        return;
    }

    for (qsizetype i = 0; i < projectIds.size(); i += s_batchSize) {
        auto [task, response] = FlameAPI::get().getProjects(projectIds.mid(i, s_batchSize));
        connect(task.get(), &Task::succeeded, this, [this, response] { findLatestFiles(*response); });
        m_batches.append(task);
    }
    runBatches(&FlameCheckUpdate::getLatestFiles);
}

void FlameCheckUpdate::runBatches(void (FlameCheckUpdate::*next)())
{
    auto batches = makeShared<ConcurrentTask>("CurseForge batches", 4);
    for (const auto& batch : std::exchange(m_batches, {})) {
        if (auto* job = qobject_cast<NetJob*>(batch.get())) {
            job->setAskRetry(false);  // the other way still works
        }
        batches->addTask(batch);
    }
    connect(batches.get(), &Task::progress, this, &FlameCheckUpdate::setProgress);
    connect(batches.get(), &Task::stepProgress, this, &FlameCheckUpdate::propagateStepProgress);
    connect(batches.get(), &Task::finished, this, [this, next] {
        if (isRunning()) {
            (this->*next)();
        }
    });
    m_task = batches;
    m_task->start();
}

void FlameCheckUpdate::findLatestFiles(const QByteArray& response)
{
    const auto gameVersion = m_gameVersions.front().toString();
    const auto projects = Json::requireObject(response).and_then([](const auto& v) { return Json::requireArray(v, "data"); });
    if (!projects) {
        qWarning() << "Error while parsing JSON response from Flame projects task:" << projects.error();
        return;
    }
    for (const auto& project : projects.value()) {
        // the latest one for every combination of game version, loader and release type
        const auto indexes = project.toObject().value("latestFilesIndexes").toArray();
        for (const auto& index : indexes) {
            if (index.toObject().value("gameVersion").toString() == gameVersion) {
                m_latestFiles.append(QString::number(index.toObject().value("fileId").toInteger()));
            }
        }
    }
}

void FlameCheckUpdate::getLatestFiles()
{
    m_latestFiles.removeDuplicates();
    if (m_latestFiles.isEmpty()) {
        checkOneByOne();
        return;
    }
    for (qsizetype i = 0; i < m_latestFiles.size(); i += s_batchSize) {
        auto [task, response] = FlameAPI::getFiles(m_latestFiles.mid(i, s_batchSize));
        connect(task.get(), &Task::succeeded, this, [this, response] {
            const auto files = Json::requireObject(*response).and_then([](const auto& v) { return Json::requireArray(v, "data"); });
            if (!files) {
                qWarning() << "Error while parsing JSON response from Flame files task:" << files.error();
                return;
            }
            for (const auto& file : files.value()) {
                m_filesByProject[QString::number(file.toObject().value("modId").toInteger())].append(file);
            }
        });
        m_batches.append(task);
    }
    m_requestedFiles = m_latestFiles.size();
    runBatches(&FlameCheckUpdate::checkLatestFiles);
}

void FlameCheckUpdate::checkLatestFiles()
{
    qsizetype received = 0;
    for (const auto& files : std::as_const(m_filesByProject)) {
        received += files.size();
    }
    if (received == m_requestedFiles) {  // it could be about older ones otherwise
        m_unknown.removeIf([this](Resource* resource) {
            const auto files = m_filesByProject.constFind(resource->metadata()->projectId.toString());
            if (files == m_filesByProject.constEnd()) {
                return false;
            }
            checkFiles(resource, *files);
            return true;
        });
    }
    checkOneByOne();
}

void FlameCheckUpdate::checkOneByOne()
{
    auto netJob = makeShared<NetJob>("Get latest versions", APPLICATION->network());
    connect(netJob.get(), &Task::finished, this, &FlameCheckUpdate::collectBlockedMods);

    connect(netJob.get(), &Task::progress, this, &FlameCheckUpdate::setProgress);
    connect(netJob.get(), &Task::stepProgress, this, &FlameCheckUpdate::propagateStepProgress);
    connect(netJob.get(), &Task::details, this, &FlameCheckUpdate::setDetails);
    for (auto* resource : std::as_const(m_unknown)) {
        auto project = std::make_shared<ModPlatform::IndexedPack>();
        project->addonId = resource->metadata()->projectId.toString();
        auto versionsUrlOptional = FlameAPI::get().getVersionsURL({ .pack = project, .mcVersions = m_gameVersions });
        if (!versionsUrlOptional.has_value()) {
            continue;
        }

        auto [task, response] = Net::ApiRequest::makeByteArray(versionsUrlOptional.value());

        connect(task.get(), &Task::succeeded, this, [this, resource, response] {
            const auto files = Json::requireObject(*response).and_then([](const auto& v) { return Json::requireArray(v, "data"); });
            if (!files) {
                qWarning() << "Error while parsing JSON response from latest mod version:" << files.error();
                qWarning() << *response;
                return;
            }
            checkFiles(resource, files.value());
        });
        netJob->addNetAction(task);
    }
    if (netJob->size() == 0) {
        netJob->disconnect(this);
        collectBlockedMods();
        return;
    }
    m_task = netJob;
    m_task->start();
}

void FlameCheckUpdate::checkFiles(Resource* resource, const QJsonArray& files)
{
    // Fake pack with the necessary info to pass to the download task :)
    auto pack = std::make_shared<ModPlatform::IndexedPack>();
    pack->name = resource->name();
    pack->slug = resource->metadata()->slug;
    pack->addonId = resource->metadata()->projectId;
    pack->provider = ModPlatform::ResourceProvider::FLAME;
    if (auto res = FlameMod::loadIndexedPackVersions(*pack, files); !res) {
        qWarning() << "Error while parsing JSON response from latest mod version:" << res.error();
        return;
    }

    auto latestVer =
        FlameAPI::getLatestVersion(pack->versions, m_loadersList, resource->metadata()->loaders, !m_loadersList.isEmpty(), m_releaseTypes);

    setStatus(tr("Parsing the API response from CurseForge for '%1'...").arg(resource->name()));

    if (!latestVer.has_value() || !latestVer->addonId.isValid()) {
        QString reason;
        if (dynamic_cast<Mod*>(resource) != nullptr) {
            reason =
                tr("No valid version found for this resource. It's probably unavailable for the current game "
                   "version / mod loader.");
        } else {
            reason = tr("No valid version found for this resource. It's probably unavailable for the current game version.");
        }

        emit checkFailed(resource, reason);
        return;
    }

    if (latestVer->downloadUrl.isEmpty() && latestVer->fileId != resource->metadata()->fileId) {
        m_blocked[resource] = latestVer->fileId.toString();
        return;
    }

    if (!latestVer->hash.isEmpty() &&
        (resource->metadata()->hash != latestVer->hash || resource->status() == ResourceStatus::NotInstalled)) {
        auto oldVersion = resource->metadata()->versionNumber;
        if (oldVersion.isEmpty()) {
            if (resource->status() == ResourceStatus::NotInstalled) {
                oldVersion = tr("Not installed");
            } else {
                oldVersion = tr("Unknown");
            }
        }

        auto downloadTask = makeShared<ResourceDownloadTask>(pack, latestVer.value(), m_resourceModel, true, "update");
        m_updates.emplace_back(pack->name, resource->metadata()->hash, oldVersion, latestVer->version, latestVer->versionType,
                               QString(),  // loaded when it's looked at
                               ModPlatform::ResourceProvider::FLAME, downloadTask, resource->enabled());
    }
    m_deps.append(std::make_shared<GetModDependenciesTask::PackDependency>(pack, latestVer.value()));
}

void FlameCheckUpdate::collectBlockedMods()
{
    QStringList addonIds;
    QHash<QString, Resource*> quickSearch;
    for (const auto& resource : m_blocked.keys()) {
        auto addonId = resource->metadata()->projectId.toString();
        addonIds.append(addonId);
        quickSearch[addonId] = resource;
    }

    Task::Ptr projTask;

    if (addonIds.isEmpty()) {
        emitSucceeded();
        return;
    }
    if (addonIds.size() == 1) {
        auto [task, response] = FlameAPI::get().getProjectTask(*addonIds.begin());
        projTask = task;
        connect(task.get(), &Task::succeeded, this, [this, response, quickSearch] {
            auto* resource = quickSearch.find(response->addonId.toString()).value();

            setStatus(tr("Parsing API response from CurseForge for '%1'...").arg(resource->name()));

            auto recoverUrl = QString("%1/download/%2").arg(response->websiteUrl, m_blocked[resource]);
            emit checkFailed(resource, tr("Resource has a new update available, but is not downloadable using CurseForge."), recoverUrl);
        });
    } else {
        QByteArray* response = nullptr;
        std::tie(projTask, response) = FlameAPI::get().getProjects(addonIds);
        connect(projTask.get(), &Task::succeeded, this, [this, response, addonIds, quickSearch] {
            auto doc = Json::requireObject(*response).and_then([addonIds](const auto& v) { return Json::requireArray(v, "data"); });
            if (!doc) {
                qWarning() << "Error while parsing JSON response from Flame projects task:" << doc.error();
                qWarning() << *response;
                return;
            }

            for (auto entry : doc.value()) {
                auto parse = [this, &entry, &quickSearch] -> Result<> {
                    TRY_INTO(const auto& entryObj, Json::requireObject(entry))

                    TRY_INTO(const auto& idRes, Json::requireInteger(entryObj, "id"))
                    auto id = QString::number(idRes);

                    auto* resource = quickSearch.find(id).value();

                    setStatus(tr("Parsing API response from CurseForge for '%1'...").arg(resource->name()));

                    ModPlatform::IndexedPack pack;
                    TRY(Flame::Parse::loadIndexedPack(pack, entryObj))
                    auto recoverUrl = QString("%1/download/%2").arg(pack.websiteUrl, m_blocked[resource]);
                    emit checkFailed(resource, tr("Resource has a new update available, but is not downloadable using CurseForge."),
                                     recoverUrl);
                    return {};
                };
                if (auto res = parse(); !res) {
                    qDebug() << res.error();
                    qDebug() << *doc;
                    continue;
                }
            }
        });
    }

    connect(projTask.get(), &Task::finished, this, &FlameCheckUpdate::emitSucceeded);  // do not care much about error
    connect(projTask.get(), &Task::progress, this, &FlameCheckUpdate::setProgress);
    connect(projTask.get(), &Task::stepProgress, this, &FlameCheckUpdate::propagateStepProgress);
    connect(projTask.get(), &Task::details, this, &FlameCheckUpdate::setDetails);
    m_task.reset(projTask);
    m_task->start();
}
