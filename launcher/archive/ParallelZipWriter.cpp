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

#include "ParallelZipWriter.h"

#include <zlib.h>

#include <QDateTime>
#include <QFileInfo>
#include <QSet>
#include <QtConcurrentRun>
#include <QtEndian>

namespace MMCZip {

namespace {
/// Larger files are never kept in memory
constexpr qint64 s_largeFile = 8 * 1024 * 1024;
constexpr quint64 s_max32 = 0xFFFFFFFF;
constexpr quint32 s_regularFile = 0100000;
constexpr quint32 s_symbolicLink = 0120000;

/// 0 means that compressing it isn't worth it
int compressionLevel(const QString& fileName)
{
    static const QSet<QString> compressed = { "jar", "zip", "litemod", "mrpack", "png", "jpg",  "jpeg", "webp",
                                              "gif", "ogg", "mp3",     "flac",   "mp4", "webm", "gz",   "xz",
                                              "zst", "bz2", "7z",      "rar",    "lz4", "br",   "woff2" };
    const auto suffix = QFileInfo(fileName).suffix().toLower();
    if (compressed.contains(suffix)) {
        return 0;
    }
    // The worlds are compressed as well, but with empty space in between
    return suffix == "mca" || suffix == "mcr" ? 1 : 6;
}

template <typename T>
void append(QByteArray& out, T value)
{
    const T little = qToLittleEndian(value);
    out.append(reinterpret_cast<const char*>(&little), sizeof(T));
}

std::pair<quint16, quint16> dosTime(qint64 secondsSinceEpoch)
{
    const auto local = QDateTime::fromSecsSinceEpoch(secondsSinceEpoch);
    const auto date = local.date();
    const auto time = local.time();
    if (date.year() < 1980 || date.year() > 2107) {
        return { 0, (1 << 5) | 1 };
    }
    return { static_cast<quint16>(time.hour() << 11 | time.minute() << 5 | time.second() / 2),
             static_cast<quint16>((date.year() - 1980) << 9 | date.month() << 5 | date.day()) };
}

/// The regular time has no time zone and is only accurate to two seconds
QByteArray timeField(qint64 modified)
{
    QByteArray out;
    append<quint16>(out, 0x5455);
    append<quint16>(out, 5);
    append<quint8>(out, 1);
    append<quint32>(out, static_cast<quint32>(modified));
    return out;
}

quint32 checksum(quint32 crc, const QByteArray& data)
{
    return static_cast<quint32>(crc32(crc, reinterpret_cast<const Bytef*>(data.constData()), static_cast<uInt>(data.size())));
}
}  // namespace

ParallelZipWriter::ParallelZipWriter(const QString& fileName) : m_file(fileName)
{
    m_pool.setMaxThreadCount(qBound(1, QThread::idealThreadCount() - 2, 8));
}

ParallelZipWriter::~ParallelZipWriter()
{
    cancel();
}

void ParallelZipWriter::cancel()
{
    m_pool.clear();
    m_pool.waitForDone();
    m_prepared.clear();
    m_file.close();
}

Result<> ParallelZipWriter::open()
{
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return std::unexpected{ m_file.errorString() };
    }
    return {};
}

Result<> ParallelZipWriter::writeBytes(const QByteArray& bytes)
{
    if (m_file.write(bytes) != bytes.size()) {
        return std::unexpected{ QString("Could not write to the archive: %1").arg(m_file.errorString()) };
    }
    return {};
}

void ParallelZipWriter::setContent(Entry& entry, QByteArray content, int level)
{
    entry.size = static_cast<quint64>(content.size());
    entry.crc = checksum(0, content);
    if (level > 0 && !content.isEmpty()) {
        z_stream stream{};
        if (deflateInit2(&stream, level, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) == Z_OK) {
            QByteArray out(static_cast<qsizetype>(deflateBound(&stream, static_cast<uLong>(content.size()))), Qt::Uninitialized);
            stream.next_in = reinterpret_cast<Bytef*>(content.data());
            stream.avail_in = static_cast<uInt>(content.size());
            stream.next_out = reinterpret_cast<Bytef*>(out.data());
            stream.avail_out = static_cast<uInt>(out.size());
            const bool complete = deflate(&stream, Z_FINISH) == Z_STREAM_END;
            out.truncate(static_cast<qsizetype>(stream.total_out));
            deflateEnd(&stream);
            if (complete && out.size() < content.size()) {
                entry.deflated = true;
                content = std::move(out);
            }
        }
    }
    entry.compressedSize = static_cast<quint64>(content.size());
    entry.data = std::move(content);
}

ParallelZipWriter::Entry ParallelZipWriter::prepare(const QString& fileName, Entry entry, int level)
{
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) {
        entry.error = QString("Failed to open file: %1").arg(file.errorString());
        return entry;
    }
    QByteArray content = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        entry.error = QString("Error reading file: %1").arg(file.errorString());
        return entry;
    }
    setContent(entry, std::move(content), level);
    return entry;
}

QByteArray ParallelZipWriter::localHeader(const Entry& entry, bool large)
{
    const auto [time, date] = dosTime(entry.modified);
    QByteArray extra = timeField(entry.modified);
    if (large) {
        append<quint16>(extra, 1);
        append<quint16>(extra, 16);
        append<quint64>(extra, entry.size);
        append<quint64>(extra, entry.compressedSize);
    }
    QByteArray out;
    append<quint32>(out, 0x04034b50);
    append<quint16>(out, large ? 45 : 20);
    append<quint16>(out, 1 << 11);  // the name is UTF-8
    append<quint16>(out, entry.deflated ? 8 : 0);
    append<quint16>(out, time);
    append<quint16>(out, date);
    append<quint32>(out, entry.crc);
    append<quint32>(out, static_cast<quint32>(large ? s_max32 : entry.compressedSize));
    append<quint32>(out, static_cast<quint32>(large ? s_max32 : entry.size));
    append<quint16>(out, static_cast<quint16>(entry.name.size()));
    append<quint16>(out, static_cast<quint16>(extra.size()));
    return out + entry.name + extra;
}

Result<> ParallelZipWriter::write(Entry entry)
{
    if (!entry.error.isEmpty()) {
        return std::unexpected{ entry.error };
    }
    entry.offset = static_cast<quint64>(m_file.pos());
    TRY(writeBytes(localHeader(entry, false)))
    TRY(writeBytes(entry.data))
    entry.data.clear();
    m_entries.append(std::move(entry));
    return {};
}

Result<> ParallelZipWriter::writePrepared(qsizetype maxWaiting)
{
    while (!m_prepared.isEmpty() && (m_prepared.size() > maxWaiting || m_prepared.head().isFinished())) {
        TRY(write(m_prepared.dequeue().takeResult()))
    }
    return {};
}

Result<> ParallelZipWriter::writeLargeFile(const QString& fileName, Entry entry, int level)
{
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly)) {
        return std::unexpected{ QString("Failed to open file: %1").arg(file.errorString()) };
    }
    // The header is written again once the sizes are known. Leave some space for data that gets larger by compressing it.
    const bool large = static_cast<quint64>(file.size()) > s_max32 - 64 * 1024 * 1024;
    const bool compress = level > 0;
    entry.deflated = compress;
    entry.offset = static_cast<quint64>(m_file.pos());
    TRY(writeBytes(localHeader(entry, large)))

    z_stream stream{};
    if (compress && deflateInit2(&stream, level, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) {
        return std::unexpected{ "Could not start compressing" };
    }
    constexpr qsizetype chunkSize = 1024 * 1024;
    QByteArray out(chunkSize, Qt::Uninitialized);
    Result<> result;
    bool finished = false;
    while (result && !finished) {
        QByteArray chunk = file.read(chunkSize);
        if (chunk.isEmpty() && file.error() != QFileDevice::NoError) {
            result = std::unexpected{ QString("Error reading file: %1").arg(file.errorString()) };
            break;
        }
        finished = chunk.isEmpty();
        entry.size += static_cast<quint64>(chunk.size());
        entry.crc = checksum(entry.crc, chunk);
        if (!compress) {
            entry.compressedSize += static_cast<quint64>(chunk.size());
            result = writeBytes(chunk);
            continue;
        }
        stream.next_in = reinterpret_cast<Bytef*>(chunk.data());
        stream.avail_in = static_cast<uInt>(chunk.size());
        do {
            stream.next_out = reinterpret_cast<Bytef*>(out.data());
            stream.avail_out = static_cast<uInt>(out.size());
            deflate(&stream, finished ? Z_FINISH : Z_NO_FLUSH);
            const auto written = out.size() - static_cast<qsizetype>(stream.avail_out);
            entry.compressedSize += static_cast<quint64>(written);
            result = writeBytes(out.first(written));
        } while (result && stream.avail_out == 0);
    }
    if (compress) {
        deflateEnd(&stream);
    }
    TRY(result)
    if (!large && (entry.size > s_max32 || entry.compressedSize > s_max32)) {
        return std::unexpected{ "The file has been changed while it was being read" };
    }

    const auto end = m_file.pos();
    if (!m_file.seek(static_cast<qint64>(entry.offset))) {
        return std::unexpected{ m_file.errorString() };
    }
    TRY(writeBytes(localHeader(entry, large)))
    if (!m_file.seek(end)) {
        return std::unexpected{ m_file.errorString() };
    }
    m_entries.append(std::move(entry));
    return {};
}

Result<> ParallelZipWriter::addFile(const QString& fileName, const QString& destination)
{
    const QFileInfo info(fileName);
    Entry entry;
    entry.name = destination.toUtf8();
    if (entry.name.size() > 0xFFFF) {
        return std::unexpected{ "The name is too long" };
    }
    if (info.isSymLink()) {
        entry.mode = s_symbolicLink | 0777;
        entry.modified = info.lastModified().toSecsSinceEpoch();
        setContent(entry, info.symLinkTarget().toUtf8(), 0);
        TRY(writePrepared(0))
        return write(std::move(entry));
    }
    if (!info.exists()) {
        return std::unexpected{ QString("File does not exist: %1").arg(info.filePath()) };
    }
    if (!info.isFile()) {
        return std::unexpected{ QString("Unsupported file type: %1").arg(info.filePath()) };
    }

    const auto permissions = info.permissions();
    for (const auto& [permission, bit] :
         { std::pair{ QFile::ReadOwner, 0400U }, std::pair{ QFile::WriteOwner, 0200U }, std::pair{ QFile::ExeOwner, 0100U },
           std::pair{ QFile::ReadGroup, 0040U }, std::pair{ QFile::WriteGroup, 0020U }, std::pair{ QFile::ExeGroup, 0010U },
           std::pair{ QFile::ReadOther, 0004U }, std::pair{ QFile::WriteOther, 0002U }, std::pair{ QFile::ExeOther, 0001U } }) {
        entry.mode |= permissions.testFlag(permission) ? bit : 0;
    }
    entry.mode |= s_regularFile;
    entry.modified = info.lastModified().toSecsSinceEpoch();

    const int level = compressionLevel(fileName);
    if (info.size() > s_largeFile) {
        TRY(writePrepared(0))
        return writeLargeFile(info.absoluteFilePath(), std::move(entry), level);
    }
    m_prepared.enqueue(
        QtConcurrent::run(&m_pool, [fileName = info.absoluteFilePath(), entry, level] { return prepare(fileName, entry, level); }));
    return writePrepared(static_cast<qsizetype>(m_pool.maxThreadCount()) * 4);
}

Result<> ParallelZipWriter::addData(const QString& destination, const QByteArray& data)
{
    Entry entry;
    entry.name = destination.toUtf8();
    entry.mode = s_regularFile | 0644;
    entry.modified = QDateTime::currentSecsSinceEpoch();
    setContent(entry, data, 6);
    TRY(writePrepared(0))
    return write(std::move(entry));
}

Result<> ParallelZipWriter::close()
{
    TRY(writePrepared(0))

    const auto start = static_cast<quint64>(m_file.pos());
    QByteArray index;
    for (const auto& entry : std::as_const(m_entries)) {
        const auto [time, date] = dosTime(entry.modified);
        QByteArray large;
        for (const auto value : { entry.size, entry.compressedSize, entry.offset }) {
            if (value >= s_max32) {
                append<quint64>(large, value);
            }
        }
        QByteArray extra = timeField(entry.modified);
        if (!large.isEmpty()) {
            append<quint16>(extra, 1);
            append<quint16>(extra, static_cast<quint16>(large.size()));
            extra += large;
        }
        const quint16 version = large.isEmpty() ? 20 : 45;
        append<quint32>(index, 0x02014b50);
        append<quint16>(index, static_cast<quint16>(3 << 8 | version));  // made on Unix, which defines what the mode means
        append<quint16>(index, version);
        append<quint16>(index, 1 << 11);
        append<quint16>(index, entry.deflated ? 8 : 0);
        append<quint16>(index, time);
        append<quint16>(index, date);
        append<quint32>(index, entry.crc);
        append<quint32>(index, static_cast<quint32>(qMin(entry.compressedSize, s_max32)));
        append<quint32>(index, static_cast<quint32>(qMin(entry.size, s_max32)));
        append<quint16>(index, static_cast<quint16>(entry.name.size()));
        append<quint16>(index, static_cast<quint16>(extra.size()));
        append<quint16>(index, 0);  // comment
        append<quint16>(index, 0);  // disk
        append<quint16>(index, 0);  // internal attributes
        append<quint32>(index, entry.mode << 16);
        append<quint32>(index, static_cast<quint32>(qMin(entry.offset, s_max32)));
        index += entry.name + extra;
    }

    const auto count = static_cast<quint64>(m_entries.size());
    const auto size = static_cast<quint64>(index.size());
    if (count >= 0xFFFF || size >= s_max32 || start >= s_max32) {
        const auto position = start + size;
        append<quint32>(index, 0x06064b50);
        append<quint64>(index, 44);
        append<quint16>(index, 3 << 8 | 45);
        append<quint16>(index, 45);
        append<quint32>(index, 0);
        append<quint32>(index, 0);
        append<quint64>(index, count);
        append<quint64>(index, count);
        append<quint64>(index, size);
        append<quint64>(index, start);
        append<quint32>(index, 0x07064b50);
        append<quint32>(index, 0);
        append<quint64>(index, position);
        append<quint32>(index, 1);
    }
    append<quint32>(index, 0x06054b50);
    append<quint16>(index, 0);
    append<quint16>(index, 0);
    append<quint16>(index, static_cast<quint16>(qMin<quint64>(count, 0xFFFF)));
    append<quint16>(index, static_cast<quint16>(qMin<quint64>(count, 0xFFFF)));
    append<quint32>(index, static_cast<quint32>(qMin(size, s_max32)));
    append<quint32>(index, static_cast<quint32>(qMin(start, s_max32)));
    append<quint16>(index, 0);
    TRY(writeBytes(index))
    if (!m_file.flush()) {
        return std::unexpected{ m_file.errorString() };
    }
    m_file.close();
    return {};
}

}  // namespace MMCZip
