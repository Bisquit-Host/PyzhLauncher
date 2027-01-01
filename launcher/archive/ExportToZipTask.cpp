// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2025 Trial97 <alexandru.tripon97@gmail.com>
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
#include "ExportToZipTask.h"

#include <QElapsedTimer>
#include <QSet>
#include <QtConcurrent>

#include "FileSystem.h"

namespace MMCZip {
void ExportToZipTask::executeTask()
{
    setStatus("Adding files...");
    setProgress(0, m_files.length());
    m_buildZipFuture = QtConcurrent::run(QThreadPool::globalInstance(), [this]() { return exportZip(); });
    connect(&m_buildZipWatcher, &QFutureWatcher<Result<>>::finished, this, &ExportToZipTask::finish);
    m_buildZipWatcher.setFuture(m_buildZipFuture);
}

auto ExportToZipTask::exportZip() -> Result<>
{
    if (!m_dir.exists()) {
        return std::unexpected(tr("Folder doesn't exist"));
    }
    if (const auto result = m_output.open(); !result) {
        return std::unexpected(tr("Failed to open output file: %1").arg(result.error()));
    }

    for (auto fileName : m_extraFiles.keys()) {
        if (m_buildZipFuture.isCanceled())
            return {};
        if (const auto result = m_output.addData(fileName, m_extraFiles[fileName]); !result) {
            return std::unexpected(tr("Could not add %1: %2").arg(fileName, result.error()));
        }
    }

    const QSet<QString> excluded(m_excludeFiles.cbegin(), m_excludeFiles.cend());
    QElapsedTimer lastUpdate;
    lastUpdate.start();
    int done = 0;
    for (const QFileInfo& file : m_files) {
        if (m_buildZipFuture.isCanceled())
            return {};

        auto absolute = file.absoluteFilePath();
        auto relative = m_dir.relativeFilePath(absolute);
        done++;
        if (lastUpdate.elapsed() > 30 || done == m_files.size()) {
            lastUpdate.restart();
            setStatus("Compressing: " + relative);
            setProgress(done, m_files.size());
        }
        if (m_followSymlinks) {
            if (file.isSymLink())
                absolute = file.symLinkTarget();
            else
                absolute = file.canonicalFilePath();
        }

        if (!excluded.contains(relative)) {
            if (const auto result = m_output.addFile(absolute, m_destinationPrefix + relative); !result) {
                return std::unexpected(tr("Could not read and compress %1: %2").arg(relative, result.error()));
            }
        }
    }

    if (const auto result = m_output.close(); !result) {
        return std::unexpected(tr("Failed to close output file: %1").arg(result.error()));
    }
    return {};
}

void ExportToZipTask::finish()
{
    if (m_buildZipFuture.isCanceled()) {
        m_output.cancel();
        FS::deletePath(m_outputPath);
        emitAborted();
    } else if (auto result = m_buildZipFuture.result(); !result) {
        m_output.cancel();
        FS::deletePath(m_outputPath);
        emitFailed(result.error());
    } else {
        emitSucceeded();
    }
}

bool ExportToZipTask::abort()
{
    if (m_buildZipFuture.isRunning()) {
        m_buildZipFuture.cancel();
        // NOTE: Here we don't do `emitAborted()` because it will be done when `m_build_zip_future` actually cancels, which may not occur
        // immediately.
        return true;
    }
    return false;
}
}  // namespace MMCZip
