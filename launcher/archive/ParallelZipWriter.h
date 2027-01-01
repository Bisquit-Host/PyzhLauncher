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

#pragma once

#include <QByteArray>
#include <QFile>
#include <QFuture>
#include <QQueue>
#include <QString>
#include <QThreadPool>

#include "Result.h"

namespace MMCZip {

/// Creates ZIP files, compressing several files at the same time.
///
/// Files that are compressed already, like mods, pictures and sounds, are stored as they are. Compressing them again takes most of the
/// time and doesn't make them smaller. All sizes are written in front of the content, so that the result can be read as a stream as well,
/// which is what some Java programs do.
class ParallelZipWriter {
   public:
    explicit ParallelZipWriter(const QString& fileName);
    ~ParallelZipWriter();

    Result<> open();
    /// Adds a file, or a symbolic link if that's what it is
    Result<> addFile(const QString& fileName, const QString& destination);
    Result<> addData(const QString& destination, const QByteArray& data);
    /// Writes the index. The file isn't valid without it.
    Result<> close();
    /// Stops writing. What's left isn't a valid file.
    void cancel();

   private:
    struct Entry {
        QByteArray name;
        quint64 offset = 0;
        quint64 size = 0;
        quint64 compressedSize = 0;
        quint32 crc = 0;
        quint32 mode = 0;
        qint64 modified = 0;
        bool deflated = false;
        QByteArray data;  ///< only until it's written
        QString error;
    };

    static Entry prepare(const QString& fileName, Entry entry, int level);
    static void setContent(Entry& entry, QByteArray content, int level);
    static QByteArray localHeader(const Entry& entry, bool large);

    Result<> write(Entry entry);
    Result<> writeLargeFile(const QString& fileName, Entry entry, int level);
    /// Writes finished entries, and waits for them if too many are in memory
    Result<> writePrepared(qsizetype maxWaiting);
    Result<> writeBytes(const QByteArray& bytes);

    QFile m_file;
    QThreadPool m_pool;
    QQueue<QFuture<Entry>> m_prepared;
    QList<Entry> m_entries;
};

}  // namespace MMCZip
