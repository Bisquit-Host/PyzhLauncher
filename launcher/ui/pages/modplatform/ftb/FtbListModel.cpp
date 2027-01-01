/*
 * Copyright 2020-2021 Jamie Mansfield <jmansfield@cadixdev.org>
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

#include "FtbListModel.h"

#include "Application.h"
#include "BuildConfig.h"
#include "Json.h"

#include <QPainter>

#include "ui/widgets/ProjectItem.h"

namespace Ftb {

ListModel::ListModel(QObject* parent) : QAbstractListModel(parent) {}

ListModel::~ListModel() {}

int ListModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : m_modpacks.size();
}

int ListModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : 1;
}

QVariant ListModel::data(const QModelIndex& index, int role) const
{
    int pos = index.row();
    if (pos >= m_modpacks.size() || pos < 0 || !index.isValid()) {
        return QString("INVALID INDEX %1").arg(pos);
    }

    FTB::Modpack pack = m_modpacks.at(pos);
    if (role == Qt::DisplayRole) {
        return pack.name;
    } else if (role == Qt::ToolTipRole) {
        return pack.synopsis;
    } else if (role == Qt::DecorationRole) {
        QIcon placeholder = QIcon::fromTheme("screenshot-placeholder");

        auto iter = m_logoMap.find(pack.safeName);
        if (iter != m_logoMap.end()) {
            auto& logo = *iter;
            if (!logo.result.isNull()) {
                return logo.result;
            }
            return placeholder;
        }

        for (auto art : pack.art) {
            if (art.type == "square") {
                ((ListModel*)this)->requestLogo(pack.safeName, art.url);
            }
        }
        return placeholder;
    } else if (role == Qt::UserRole) {
        QVariant v;
        v.setValue(pack);
        return v;
    } else if (role == UserDataTypes::TITLE) {
        return pack.name;
    } else if (role == UserDataTypes::DESCRIPTION) {
        return pack.synopsis;
    } else if (role == UserDataTypes::INSTALLED) {
        return false;
    }

    return QVariant();
}

void ListModel::getLogo(const QString& logo, const QString& logoUrl, LogoCallback callback)
{
    if (const auto iter = m_logoMap.constFind(logo); iter != m_logoMap.constEnd() && !iter->result.isNull()) {
        callback(iter->fullpath);
    } else {
        m_waitingCallbacks.insert(logo, std::move(callback));
        requestLogo(logo, logoUrl);
    }
}

void ListModel::request()
{
    m_aborted = false;
    if (!m_remainingPacks.isEmpty()) {
        requestPacks();  // continue where it was aborted
        return;
    }

    beginResetModel();
    m_modpacks.clear();
    endResetModel();

    auto netJob = makeShared<NetJob>("Ftb::Request", APPLICATION->network());
    auto url = QString(BuildConfig.FTB_API_BASE_URL + "/modpack/all");
    auto [action, response] = Net::Request::makeByteArray(QUrl(url));
    netJob->addNetAction(action);
    QObject::connect(netJob.get(), &NetJob::succeeded, this, [this, response] { requestFinished(response); });
    QObject::connect(netJob.get(), &NetJob::failed, this, &ListModel::requestFailed);
    m_jobPtr = netJob;
    m_jobPtr->start();
}

void ListModel::abortRequest()
{
    m_aborted = true;
    if (m_jobPtr) {
        m_jobPtr->disconnect(this);
        m_jobPtr->abort();
        m_jobPtr.reset();
    }
    const auto jobs = std::exchange(m_packJobs, {});
    for (auto it = jobs.begin(); it != jobs.end(); ++it) {
        it.value()->disconnect(this);
        it.value()->abort();
        m_remainingPacks.prepend(it.key());
    }
}

void ListModel::requestFinished(QByteArray* responsePtr)
{
    // NOTE(TheKodeToad): moving the response out to avoid it from being destroyed by m_jobPtr.reset()
    QByteArray response = std::move(*responsePtr);
    m_jobPtr.reset();
    m_remainingPacks.clear();

    auto doc = Json::requireDocument(response);
    if (!doc) {
        qWarning() << "Error while parsing JSON response from FTB: " << doc.error();
        qWarning() << response;
        emit requestEnded();
        return;
    }

    const auto packs = doc->object().value("packs").toArray();
    for (const auto& pack : packs) {
        m_remainingPacks.append(pack.toInt());
    }
    requestPacks();
}

void ListModel::requestFailed(QString)
{
    m_jobPtr.reset();
    m_remainingPacks.clear();
    emit requestEnded();
}

void ListModel::requestPacks()
{
    constexpr int maxRequests = 6;
    while (m_packJobs.size() < maxRequests && !m_remainingPacks.isEmpty()) {
        const int id = m_remainingPacks.takeFirst();
        auto netJob = makeShared<NetJob>("Ftb::Search", APPLICATION->network());
        auto searchUrl = QString(BuildConfig.FTB_API_BASE_URL + "/modpack/%1").arg(id);
        auto [action, response] = Net::Request::makeByteArray(QUrl(searchUrl));
        netJob->addNetAction(action);
        netJob->setAskRetry(false);
        QObject::connect(netJob.get(), &NetJob::succeeded, this, [this, id, response] { packRequestFinished(id, response); });
        // the other ones can still work
        QObject::connect(netJob.get(), &NetJob::failed, this, [this, id] {
            m_packJobs.remove(id);
            requestPacks();
        });
        m_packJobs.insert(id, netJob);
        netJob->start();
    }
    if (m_packJobs.isEmpty() && !m_aborted) {
        emit requestEnded();
    }
}

void ListModel::packRequestFinished(int id, QByteArray* responsePtr)
{
    // NOTE(TheKodeToad): moving the response out to avoid it from being destroyed together with the job
    QByteArray response = std::move(*responsePtr);
    m_packJobs.remove(id);

    FTB::Modpack pack;
    auto doc = Json::requireDocument(response).and_then([&pack](const auto& v) {
        auto obj = v.object();
        return FTB::loadModpack(pack, obj);
    });

    // Since there is no guarantee that packs have a version, this will just
    // ignore those "dud" packs.
    if (!doc) {
        qWarning() << "Error while parsing JSON response from FTB: " << doc.error();
        qWarning() << response;
    } else if (pack.versions.empty()) {
        qWarning() << "FTB Pack " << pack.id << " ignored. reason: lacking any versions";
    } else {
        beginInsertRows(QModelIndex(), m_modpacks.size(), m_modpacks.size());
        m_modpacks.append(pack);
        endInsertRows();
    }

    requestPacks();
}

void ListModel::logoLoaded(QString logo)
{
    auto& logoObj = m_logoMap[logo];
    logoObj.downloadJob.reset();
    logoObj.result = QIcon(logoObj.fullpath);
    if (const auto callback = m_waitingCallbacks.take(logo); callback && !logoObj.result.isNull()) {
        callback(logoObj.fullpath);
    }
    for (int i = 0; i < m_modpacks.size(); i++) {
        if (m_modpacks[i].safeName == logo) {
            emit dataChanged(createIndex(i, 0), createIndex(i, 0), { Qt::DecorationRole });
        }
    }
}

void ListModel::logoFailed(QString logo)
{
    m_logoMap[logo].failed = true;
    m_logoMap[logo].downloadJob.reset();
}

void ListModel::requestLogo(QString logo, QString url)
{
    if (m_logoMap.contains(logo)) {
        return;
    }

    MetaEntryPtr entry = APPLICATION->metacache()->resolveEntry("FTBPacks", QString("logos/%1").arg(logo));

    auto job = makeShared<NetJob>(QString("FTB Icon Download %1").arg(logo), APPLICATION->network());
    job->setAskRetry(false);
    job->addNetAction(Net::Request::makeCached(QUrl(url), entry));

    auto fullPath = entry->getFullPath();
    QObject::connect(job.get(), &NetJob::finished, this, [this, logo, fullPath] { logoLoaded(logo); });

    QObject::connect(job.get(), &NetJob::failed, this, [this, logo] { logoFailed(logo); });

    auto& newLogoEntry = m_logoMap[logo];
    newLogoEntry.downloadJob = job;
    newLogoEntry.fullpath = fullPath;
    job->start();
}

}  // namespace Ftb
