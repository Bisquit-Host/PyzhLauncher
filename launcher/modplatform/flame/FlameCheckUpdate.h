#pragma once

#include <QHash>
#include <QJsonArray>

#include "minecraft/ModLoaderType.h"
#include "modplatform/CheckUpdateTask.h"

class FlameCheckUpdate : public CheckUpdateTask {
    Q_OBJECT

   public:
    FlameCheckUpdate(QList<Resource*>& resources,
                     std::vector<Version>& mcVersions,
                     QSet<ModLoaderType> loadersList,
                     ResourceFolderModel* resourceModel,
                     std::vector<ModPlatform::IndexedVersionType> releaseTypes = {})
        : CheckUpdateTask(resources, mcVersions, std::move(loadersList), resourceModel, std::move(releaseTypes))
    {}

   public slots:
    bool abort() override;

   protected slots:
    void executeTask() override;
   private slots:
    void collectBlockedMods();

   private:
    void runBatches(void (FlameCheckUpdate::*next)());
    void findLatestFiles(const QByteArray& response);
    void getLatestFiles();
    void checkLatestFiles();
    void checkOneByOne();
    void checkFiles(Resource* resource, const QJsonArray& files);

    static constexpr qsizetype s_batchSize = 200;

    Task::Ptr m_task = nullptr;
    QList<Task::Ptr> m_batches;

    QStringList m_latestFiles;
    qsizetype m_requestedFiles = 0;
    QHash<QString, QJsonArray> m_filesByProject;
    QList<Resource*> m_unknown;  ///< it isn't known what the latest version is yet

    QHash<Resource*, QString> m_blocked;
};
