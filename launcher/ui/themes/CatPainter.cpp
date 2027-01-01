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

#include "ui/themes/CatPainter.h"
#include <QPixmap>
#include "Application.h"
#include "settings/SettingsObject.h"

CatPainter::CatPainter(const QString& path, QObject* parent) : QObject(parent)
{
    // Attempt to load as a movie
    m_movie = new QMovie(path, QByteArray(), this);
    if (m_movie->isValid()) {
        // Start the animation if it's a valid movie file
        connect(m_movie, &QMovie::frameChanged, this, &CatPainter::updateFrame);
        m_movie->start();
    } else {
        // Otherwise, load it as a static image
        delete m_movie;
        m_movie = nullptr;

        m_image = QPixmap(path);
    }
}

void CatPainter::setPaused(bool paused)
{
    if (m_movie) {
        m_movie->setPaused(paused);
    }
}

void CatPainter::paint(QPainter* painter, const QRect& viewport)
{
    const QPixmap frame = m_movie && m_movie->isValid() ? m_movie->currentPixmap() : m_image;
    if (frame.isNull() || viewport.isEmpty()) {
        return;
    }

    const auto fit = APPLICATION->settings()->get("CatFit").toString();
    QSize size = viewport.size();
    if (fit == "fill") {
        size = frame.size().scaled(viewport.size(), Qt::KeepAspectRatio);
    } else if (fit == "fit") {
        size = frame.size().scaled(viewport.size().boundedTo(frame.size()), Qt::KeepAspectRatio);
    }

    // Smooth scaling is expensive, so only do it when something is different
    const qreal ratio = painter->device()->devicePixelRatio();
    const QSize pixelSize = size * ratio;
    if (m_scaledFrom != frame.cacheKey() || m_scaled.size() != pixelSize) {
        m_scaled = frame.scaled(pixelSize, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        m_scaled.setDevicePixelRatio(ratio);
        m_scaledFrom = frame.cacheKey();
    }

    m_lastRect = QRect({}, size);
    m_lastRect.moveBottomRight(viewport.bottomRight());
    painter->setOpacity(APPLICATION->settings()->get("CatOpacity").toFloat() / 100);
    painter->drawPixmap(m_lastRect.topLeft(), m_scaled);
    painter->setOpacity(1.0);
}
