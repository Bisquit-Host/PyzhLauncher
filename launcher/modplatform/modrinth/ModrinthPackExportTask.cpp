// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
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

#include "ModrinthPackExportTask.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QMessageBox>
#include <QtConcurrentMap>
#include <algorithm>
#include <memory>
#include <utility>
#include "Json.h"
#include "MMCZip.h"
#include "archive/ExportToZipTask.h"
#include "minecraft/PackProfile.h"
#include "minecraft/mod/ModFolderModel.h"
#include "modplatform/ModIndex.h"
#include "modplatform/helpers/HashUtils.h"
#include "tasks/Task.h"

const QStringList ModrinthPackExportTask::PREFIXES({ "mods/", "coremods/", "resourcepacks/", "texturepacks/", "shaderpacks/" });
const QStringList ModrinthPackExportTask::FILE_EXTENSIONS({ "jar", "litemod", "zip" });

ModrinthPackExportTask::ModrinthPackExportTask(const QString& name,
                                               const QString& version,
                                               const QString& summary,
                                               bool optionalFiles,
                                               MinecraftInstance* instance,
                                               const QString& output,
                                               MMCZip::FilterFileFunction filter,
                                               MMCZip::FilterFileFunction directoryFilter)
    : name(name)
    , version(version)
    , summary(summary)
    , optionalFiles(optionalFiles)
    , instance(instance)
    , gameRoot(instance->gameRoot())
    , output(output)
    , filter(std::move(filter))
    , directoryFilter(std::move(directoryFilter))
{}

void ModrinthPackExportTask::executeTask()
{
    setStatus(tr("Searching for files..."));
    setProgress(0, 0);
    collectFiles();
}

bool ModrinthPackExportTask::abort()
{
    if (task) {
        task->abort();
        return true;
    }
    return false;
}

void ModrinthPackExportTask::collectFiles()
{
    setAbortable(false);
    QCoreApplication::processEvents();

    files.clear();
    if (!MMCZip::collectFileListRecursively(instance->gameRoot(), nullptr, &files, filter, directoryFilter)) {
        emitFailed(tr("Could not search for files"));
        return;
    }

    pendingHashes.clear();
    resolvedFiles.clear();

    instance->loaderModList()->update();
    connect(instance->loaderModList(), &ModFolderModel::updateFinished, this, &ModrinthPackExportTask::collectHashes);
}

namespace {
struct HashedFile {
    QString relative;
    QFileInfo file;
    // from the metadata
    QUrl url;
    ModPlatform::SideType side;

    QString sha1;
    QString sha512;
    qint64 size = -1;
};

/// Runs in multiple threads at once
void calculateHashes(HashedFile& file)
{
    QFile openFile(file.file.absoluteFilePath());
    if (!openFile.open(QFile::ReadOnly)) {
        qWarning() << "Could not open" << file.file << "for hashing:" << openFile.errorString();
        return;
    }
    QCryptographicHash sha1(QCryptographicHash::Sha1);
    QCryptographicHash sha512(QCryptographicHash::Sha512);
    QByteArray buffer(1024 * 1024, Qt::Uninitialized);
    qint64 size = 0;
    while (true) {
        const auto read = openFile.read(buffer.data(), buffer.size());
        if (read < 0) {
            qWarning() << "Could not read" << file.file << "error:" << openFile.errorString();
            return;
        }
        if (read == 0) {
            break;
        }
        const QByteArrayView data(buffer.constData(), read);
        sha512.addData(data);
        if (!file.url.isEmpty()) {
            sha1.addData(data);
        }
        size += read;
    }
    file.sha1 = sha1.result().toHex();
    file.sha512 = sha512.result().toHex();
    file.size = size;
}
}  // namespace

void ModrinthPackExportTask::collectHashes()
{
    disconnect(instance->loaderModList(), &ModFolderModel::updateFinished, this, &ModrinthPackExportTask::collectHashes);
    setStatus(tr("Finding file hashes..."));

    QHash<QString, const Mod*> mods;
    for (const auto* mod : instance->loaderModList()->allMods()) {
        mods.insert(mod->fileinfo().absoluteFilePath(), mod);
    }

    auto hashed = std::make_shared<QList<HashedFile>>();
    for (const QFileInfo& file : files) {
        const QString relative = gameRoot.relativeFilePath(file.absoluteFilePath());
        // require sensible file types
        if (!std::ranges::any_of(PREFIXES, [&relative](const QString& prefix) { return relative.startsWith(prefix); })) {
            continue;
        }
        if (!std::ranges::any_of(FILE_EXTENSIONS, [&relative](const QString& extension) {
                return relative.endsWith('.' + extension) || relative.endsWith('.' + extension + ".disabled");
            })) {
            continue;
        }

        HashedFile entry{ .relative = relative, .file = file, .url = {}, .side = {}, .sha1 = {}, .sha512 = {} };
        if (const auto* mod = mods.value(file.absoluteFilePath()); mod && mod->metadata() != nullptr) {
            const QUrl& url = mod->metadata()->url;
            // ensure the url is permitted on modrinth.com
            if (!url.isEmpty() && BuildConfig.MODRINTH_MRPACK_HOSTS.contains(url.host())) {
                entry.url = url;
                entry.side = mod->metadata()->side;
            }
        }
        hashed->append(entry);
    }

    auto* watcher = new QFutureWatcher<void>(this);
    connect(watcher, &QFutureWatcherBase::progressValueChanged, this,
            [this, watcher](int value) { setProgress(value, watcher->progressMaximum()); });
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher, hashed] {
        watcher->deleteLater();
        for (const auto& file : std::as_const(*hashed)) {
            if (file.size < 0) {
                continue;
            }
            if (!file.url.isEmpty()) {
                qDebug() << "Resolving" << file.relative << "from index";
                // nice! we've managed to resolve based on local metadata!
                // no need to enqueue it
                resolvedFiles[file.relative] = ResolvedFile{ file.sha1, file.sha512, file.url.toEncoded(), file.size, file.side };
            } else {
                qDebug() << "Enqueueing" << file.relative << "for Modrinth query";
                pendingHashes[file.relative] = file.sha512;
            }
        }
        setAbortable(true);
        makeApiRequest();
    });
    watcher->setFuture(QtConcurrent::map(*hashed, calculateHashes));
}

void ModrinthPackExportTask::makeApiRequest()
{
    if (pendingHashes.isEmpty()) {
        buildZip();
    } else {
        setStatus(tr("Finding versions for hashes..."));
        auto [versionsTask, response] = ModrinthAPI::currentVersions(pendingHashes.values(), "sha512");
        task = versionsTask;
        connect(task.get(), &Task::succeeded, this, [this, response]() { parseApiResponse(response); });
        connect(task.get(), &Task::failed, this, &ModrinthPackExportTask::emitFailed);
        connect(task.get(), &Task::aborted, this, &ModrinthPackExportTask::emitAborted);
        task->start();
    }
}

void ModrinthPackExportTask::parseApiResponse(QByteArray* response)
{
    task = nullptr;

    auto doc = Json::requireDocument(*response);
    if (!doc) {
        emitFailed(tr("Failed to parse versions response: %1").arg(doc.error()));
        return;
    }
    QMapIterator<QString, QString> iterator(pendingHashes);
    while (iterator.hasNext()) {
        iterator.next();

        const QJsonObject obj = doc.value()[iterator.value()].toObject();
        if (obj.isEmpty()) {
            continue;
        }

        const QJsonArray filesArray = obj["files"].toArray();
        if (auto fileIter = std::ranges::find_if(
                filesArray, [&iterator](const QJsonValue& file) { return file["hashes"]["sha512"] == iterator.value(); });
            fileIter != filesArray.end()) {
            // map the file to the url
            resolvedFiles[iterator.key()] = ResolvedFile{ .sha1 = fileIter->toObject()["hashes"].toObject()["sha1"].toString(),
                                                          .sha512 = iterator.value(),
                                                          .url = fileIter->toObject()["url"].toString(),
                                                          .size = fileIter->toObject()["size"].toInt() };
        }
    }
    pendingHashes.clear();
    buildZip();
}

void ModrinthPackExportTask::buildZip()
{
    setStatus(tr("Adding files..."));

    auto zipTask = makeShared<MMCZip::ExportToZipTask>(output, gameRoot, files, "overrides/", true);
    zipTask->addExtraFile("modrinth.index.json", generateIndex());

    zipTask->setExcludeFiles(resolvedFiles.keys());

    auto progressStep = std::make_shared<TaskStepProgress>();
    connect(zipTask.get(), &Task::finished, this, [this, progressStep] {
        progressStep->state = TaskStepState::Succeeded;
        stepProgress(*progressStep);
    });

    connect(zipTask.get(), &Task::succeeded, this, &ModrinthPackExportTask::emitSucceeded);
    connect(zipTask.get(), &Task::aborted, this, &ModrinthPackExportTask::emitAborted);
    connect(zipTask.get(), &Task::failed, this, [this, progressStep](QString reason) {
        progressStep->state = TaskStepState::Failed;
        stepProgress(*progressStep);
        emitFailed(std::move(reason));
    });
    connect(zipTask.get(), &Task::stepProgress, this, &ModrinthPackExportTask::propagateStepProgress);

    connect(zipTask.get(), &Task::progress, this, [this, progressStep](qint64 current, qint64 total) {
        progressStep->update(current, total);
        stepProgress(*progressStep);
    });
    connect(zipTask.get(), &Task::status, this, [this, progressStep](QString status) {
        progressStep->status = std::move(status);
        stepProgress(*progressStep);
    });
    task.reset(zipTask);
    zipTask->start();
}

QByteArray ModrinthPackExportTask::generateIndex()
{
    QJsonObject out;
    out["formatVersion"] = 1;
    out["game"] = "minecraft";
    out["name"] = name;
    out["versionId"] = version;
    if (!summary.isEmpty()) {
        out["summary"] = summary;
    }

    if (instance) {
        auto* profile = instance->getPackProfile();
        // collect all supported components
        const ComponentPtr minecraft = profile->getComponent("net.minecraft");

        // convert all available components to mrpack dependencies
        QJsonObject dependencies;
        if (minecraft != nullptr) {
            dependencies["minecraft"] = minecraft->m_version;
        }

        const auto modLoaders = profile->getModLoaders();
        for (const auto loader : ModLoaderType::all()) {
            if (!modLoaders.contains(loader)) {
                continue;
            }

            QString id;
            switch (loader.value()) {
                case ModLoaderType::Quilt:
                    id = "quilt-loader";
                    break;
                case ModLoaderType::Fabric:
                    id = "fabric-loader";
                    break;
                case ModLoaderType::Forge:
                    id = "forge";
                    break;
                case ModLoaderType::NeoForge:
                    id = "neoforge";
                    break;
                default:
                    logWarning(tr("Modrinth packs do not support %1").arg(loader.displayName()));
                    continue;
            }

            const auto loaderVersion = profile->getComponentVersion(loader.componentId().value());
            dependencies[id] = loaderVersion;
        }

        out["dependencies"] = dependencies;
    }

    QJsonArray filesOut;
    for (auto iterator = resolvedFiles.constBegin(); iterator != resolvedFiles.constEnd(); iterator++) {
        QJsonObject fileOut;

        QString path = iterator.key();
        const ResolvedFile& value = iterator.value();

        QJsonObject env;

        // detect disabled mod
        const QFileInfo pathInfo(path);
        if (optionalFiles && pathInfo.suffix() == "disabled") {
            // rename it
            path = pathInfo.dir().filePath(pathInfo.completeBaseName());
            env["client"] = "optional";
            env["server"] = "optional";
        } else {
            env["client"] = "required";
            env["server"] = "required";
        }

        // a server side mod does not imply that the mod does not work on the client
        // however, if a mrpack mod is marked as server-only it will not install on the client
        if (iterator->side == ModPlatform::SideType::ClientSide) {
            env["server"] = "unsupported";
        }

        fileOut["env"] = env;

        fileOut["path"] = path;
        fileOut["downloads"] = QJsonArray{ iterator->url };

        QJsonObject hashes;
        hashes["sha1"] = value.sha1;
        hashes["sha512"] = value.sha512;
        fileOut["hashes"] = hashes;

        fileOut["fileSize"] = value.size;
        filesOut << fileOut;
    }
    out["files"] = filesOut;

    return QJsonDocument(out).toJson(QJsonDocument::Compact);
}
