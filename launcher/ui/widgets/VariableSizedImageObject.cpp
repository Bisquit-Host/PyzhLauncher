// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2022 flowln <flowlnlnln@gmail.com>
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

#include "VariableSizedImageObject.h"

#include <QAbstractTextDocumentLayout>
#include <QDebug>
#include <QImageReader>
#include <QMovie>
#include <QPainter>
#include <QTextCursor>
#include <QTextObject>
#include <QTimer>
#include <QtConcurrentRun>
#include <QFutureWatcher>
#include <memory>

#include "Application.h"

#include "net/ApiRequest.h"
#include "net/NetJob.h"

enum FormatProperties {
    ImageData = QTextFormat::UserProperty + 1,
    ImageSize,  ///< the image itself is smaller if it was too large to be shown completely
};

namespace {
/// Larger than any description will ever be shown, even on displays with a high resolution
constexpr int s_maxWidth = 2400;
}  // namespace

VariableSizedImageObject::~VariableSizedImageObject()
{
    flush();
}

QSizeF VariableSizedImageObject::intrinsicSize(QTextDocument* doc, int posInDocument, const QTextFormat& format)
{
    Q_UNUSED(posInDocument);

    auto size = format.property(ImageSize).toSize();
    if (size.isEmpty())  // can't resize an empty image
        return { size };

    // calculate the new image size based on the properties
    int width = 0;
    int height = 0;
    auto widthVar = format.property(QTextFormat::ImageWidth);
    if (widthVar.isValid()) {
        width = widthVar.toInt();
    }
    auto heigthVar = format.property(QTextFormat::ImageHeight);
    if (heigthVar.isValid()) {
        height = heigthVar.toInt();
    }
    if (width != 0 && height != 0) {
        size.setWidth(width);
        size.setHeight(height);
    } else if (width != 0) {
        size.setHeight((width * size.height()) / size.width());
        size.setWidth(width);
    } else if (height != 0) {
        size.setWidth((height * size.width()) / size.height());
        size.setHeight(height);
    }

    // Get the width of the text content to make the image similar sized.
    // doc->textWidth() includes the margin, so we need to remove it.
    auto doc_width = doc->textWidth() - 2 * doc->documentMargin();

    if (size.width() > doc_width)
        size *= doc_width / (double)size.width();

    return { size };
}

void VariableSizedImageObject::drawObject(QPainter* painter,
                                          const QRectF& rect,
                                          QTextDocument* doc,
                                          int posInDocument,
                                          const QTextFormat& format)
{
    if (!format.hasProperty(ImageData)) {
        QUrl image_url{ qvariant_cast<QString>(format.property(QTextFormat::ImageName)) };
        if (m_fetching_images.contains(image_url) || image_url.isEmpty())
            return;

        auto meta = std::make_shared<ImageMetadata>();
        meta->posInDocument = posInDocument;
        meta->url = image_url;

        auto widthVar = format.property(QTextFormat::ImageWidth);
        if (widthVar.isValid()) {
            meta->width = widthVar.toInt();
        }
        auto heigthVar = format.property(QTextFormat::ImageHeight);
        if (heigthVar.isValid()) {
            meta->height = heigthVar.toInt();
        }

        loadImage(doc, meta);
        return;
    }

    auto image = qvariant_cast<QImage>(format.property(ImageData));

    painter->setRenderHint(QPainter::RenderHint::SmoothPixmapTransform);

    auto animated = m_animatedImages.find(format.stringProperty(QTextFormat::ImageName));
    if (animated != m_animatedImages.end()) {
        animated->dirtyRect |= rect;
        animated->movie->start();

        auto frame = animated->movie->currentPixmap();
        painter->drawPixmap(rect, frame, frame.rect());
        return;
    }

    // Scaling takes a while, so remember the result for the next time
    const qreal ratio = painter->device()->devicePixelRatio();
    const QSize target = (rect.size() * ratio).toSize();
    if (image.isNull() || target.isEmpty()) {
        return;
    }
    auto* scaled = m_scaledImages.object(image.cacheKey());
    if (!scaled || scaled->size() != target) {
        scaled = new QPixmap(QPixmap::fromImage(image.size() == target ? image : image.scaled(target, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)));
        if (!m_scaledImages.insert(image.cacheKey(), scaled, qMax(1, target.width() * target.height() / 256))) {
            painter->drawImage(rect, image);
            return;
        }
    }
    painter->drawPixmap(rect, *scaled, scaled->rect());
}

void VariableSizedImageObject::flush()
{
    m_fetching_images.clear();
    m_loadedImages.clear();
    m_scaledImages.clear();
    m_generation++;

    for (const auto& animated : std::as_const(m_animatedImages)) {
        delete animated.movie;
    }
    m_animatedImages.clear();
}

void VariableSizedImageObject::parseImage(QTextDocument* doc, std::shared_ptr<ImageMetadata> meta)
{
    QTextCursor cursor(doc);
    cursor.setPosition(meta->posInDocument);
    cursor.setKeepPositionOnInsert(true);

    auto image_char_format = cursor.charFormat();

    image_char_format.setObjectType(QTextFormat::ImageObject);
    image_char_format.setProperty(ImageData, meta->image);
    image_char_format.setProperty(ImageSize, meta->originalSize);
    image_char_format.setProperty(QTextFormat::ImageName, meta->url.toDisplayString());
    image_char_format.setProperty(QTextFormat::ImageWidth, meta->width);
    image_char_format.setProperty(QTextFormat::ImageHeight, meta->height);

    // Qt doesn't allow us to modify the properties of an existing object in the document.
    // So we remove the old one and add the new one with the ImageData property set.
    cursor.deleteChar();
    cursor.insertText(QString(QChar::ObjectReplacementCharacter), image_char_format);
}

void VariableSizedImageObject::loadImage(QTextDocument* doc, std::shared_ptr<ImageMetadata> meta)
{
    m_fetching_images.insert(meta->url);

    MetaEntryPtr entry = APPLICATION->metacache()->resolveEntry(
        m_meta_entry,
        QString("images/%1").arg(QString(QCryptographicHash::hash(meta->url.toEncoded(), QCryptographicHash::Algorithm::Sha1).toHex())));

    auto job = new NetJob(QString("Load Image: %1").arg(meta->url.fileName()), APPLICATION->network());
    job->setAskRetry(false);
    job->addNetAction(Net::ApiRequest::makeCached(meta->url, entry));

    auto full_entry_path = entry->getFullPath();
    auto source_url = meta->url;
    const int generation = m_generation;
    connect(job, &NetJob::succeeded, this, [this, doc, full_entry_path, source_url, meta, generation] {
        qDebug() << "Loaded resource at:" << full_entry_path;
        // If we flushed, don't proceed.
        if (generation != m_generation)
            return;

        loadAnimation(doc, source_url.toDisplayString(), full_entry_path);

        // Decoding a large image takes longer than a frame
        auto* watcher = new QFutureWatcher<std::pair<QImage, QSize>>(this);
        connect(watcher, &QFutureWatcherBase::finished, this, [this, doc, meta, generation, watcher] {
            watcher->deleteLater();
            if (generation == m_generation) {
                std::tie(meta->image, meta->originalSize) = watcher->result();
                imageLoaded(doc, meta);
            }
        });
        watcher->setFuture(QtConcurrent::run([full_entry_path]() -> std::pair<QImage, QSize> {
            QImage image(full_entry_path);
            const QSize size = image.size();
            if (size.width() > s_maxWidth) {
                image = image.scaledToWidth(s_maxWidth, Qt::SmoothTransformation);
            }
            return { image, size };
        }));
    });
    connect(job, &NetJob::failed, this, [this, doc, full_entry_path, meta, generation](QString reason) {
        qWarning() << "Failed resource at:" << full_entry_path << "because:" << reason;
        // If we flushed, don't proceed.
        if (generation == m_generation)
            imageLoaded(doc, meta);
    });
    connect(job, &NetJob::finished, job, &NetJob::deleteLater);

    job->start();
}

void VariableSizedImageObject::imageLoaded(QTextDocument* doc, std::shared_ptr<ImageMetadata> meta)
{
    m_loadedImages.append(std::move(meta));
    if (m_loadedImages.size() > 1) {
        return;  // already waiting
    }
    // Every change means a new layout for all of the text, so apply the ones that are ready at about the same time together
    QTimer::singleShot(30, this, [this, doc, generation = m_generation] {
        if (generation != m_generation) {
            return;
        }
        QTextCursor edit(doc);
        edit.beginEditBlock();
        for (const auto& loaded : std::as_const(m_loadedImages)) {
            doc->addResource(QTextDocument::ImageResource, loaded->url, loaded->image);
            parseImage(doc, loaded);
            m_fetching_images.remove(loaded->url);
        }
        edit.endEditBlock();
        m_loadedImages.clear();

        // This size hack is needed to prevent the content from being laid out in an area smaller
        // than the total width available (weird).
        auto size = doc->pageSize();
        doc->adjustSize();
        doc->setPageSize(size);
    });
}

void VariableSizedImageObject::loadAnimation(QTextDocument* doc, const QString& imageName, const QString& path)
{
    if (m_animatedImages.contains(imageName)) {
        return;
    }

    const QImageReader reader(path);
    if (!reader.supportsAnimation() || reader.imageCount() <= 1) {
        return;
    }

    auto* movie = new QMovie(path, QByteArray(), this);
    m_animatedImages.insert(imageName, { .movie = movie, .dirtyRect = QRectF() });

    connect(movie, &QMovie::frameChanged, doc, [this, doc, movie, imageName] {
        auto animated = m_animatedImages.find(imageName);
        if (animated == m_animatedImages.end()) {
            return;
        }

        if (animated->dirtyRect.isNull()) {
            movie->stop();
            return;
        }

        emit doc->documentLayout()->update(animated->dirtyRect);
        animated->dirtyRect = QRectF();
    });

    movie->start();
}
