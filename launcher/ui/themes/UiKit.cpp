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

#include "UiKit.h"

#include <QGuiApplication>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPixmapCache>

namespace UiKit {

QColor mix(const QColor& a, const QColor& b, qreal amount)
{
    const auto blend = [amount](float x, float y) { return static_cast<float>(x + (y - x) * amount); };
    return QColor::fromRgbF(blend(a.redF(), b.redF()), blend(a.greenF(), b.greenF()), blend(a.blueF(), b.blueF()),
                            blend(a.alphaF(), b.alphaF()));
}

QColor withAlpha(QColor color, qreal alpha)
{
    color.setAlphaF(static_cast<float>(alpha));
    return color;
}

bool isDark(const QPalette& palette)
{
    return qGray(palette.color(QPalette::Window).rgb()) < qGray(palette.color(QPalette::WindowText).rgb());
}

Colors colors(const QPalette& palette)
{
    Colors c;
    c.dark = isDark(palette);
    c.window = palette.color(QPalette::Window);
    c.text = palette.color(QPalette::WindowText);
    c.surface = mix(c.window, c.text, c.dark ? 0.085 : 0.045);
    c.surfaceHover = mix(c.window, c.text, c.dark ? 0.13 : 0.08);
    c.surfacePress = mix(c.window, c.text, c.dark ? 0.17 : 0.13);
    c.border = mix(c.window, c.text, c.dark ? 0.10 : 0.10);
    c.sidebar = c.dark ? mix(c.window, Qt::black, 0.22) : mix(c.window, c.text, 0.035);
    c.group = mix(c.window, c.text, c.dark ? 0.045 : 0.025);
    c.muted = mix(c.text, c.window, c.dark ? 0.38 : 0.34);
    c.accent = palette.color(QPalette::Accent);
    c.onAccent = qGray(c.accent.rgb()) > 160 ? QColor(0, 0, 0, 220) : QColor(Qt::white);
    c.danger = c.dark ? QColor(0xf0, 0x70, 0x6a) : QColor(0xc0, 0x35, 0x2f);
    return c;
}

void drawProjectIcon(QPainter* painter, const QRect& rect, const QIcon& icon, qreal radius, const QPalette& palette)
{
    // the models use this one while it's still loading
    if (icon.isNull() || icon.name() == QLatin1String("screenshot-placeholder")) {
        const auto c = colors(palette);
        drawPanel(painter, rect, radius, withAlpha(c.text, 0.07));
        const int margin = rect.width() / 4;
        UiKit::icon(QStringLiteral("package"), c.muted).paint(painter, rect.adjusted(margin, margin, -margin, -margin));
        return;
    }
    // QIcon doesn't enlarge small ones
    const qreal ratio = painter->device()->devicePixelRatio();
    const QPixmap source = icon.pixmap(rect.size(), ratio);
    if (source.isNull()) {
        return;
    }
    const QSizeF size = QSizeF(source.size()).scaled(rect.size(), Qt::KeepAspectRatio);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath clip;
    clip.addRoundedRect(rect, radius, radius);
    painter->setClipPath(clip, Qt::IntersectClip);
    const QPointF offset((rect.width() - size.width()) / 2, (rect.height() - size.height()) / 2);
    painter->drawPixmap(QRectF(rect.topLeft() + offset, size), source, source.rect());
    painter->restore();
}

void drawPanel(QPainter* painter, const QRectF& rect, qreal radius, const QColor& fill, const QColor& border)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setBrush(fill.isValid() ? QBrush(fill) : QBrush(Qt::NoBrush));
    if (border.isValid()) {
        painter->setPen(QPen(border, 1));
        painter->drawRoundedRect(rect.adjusted(0.5, 0.5, -0.5, -0.5), radius, radius);
    } else {
        painter->setPen(Qt::NoPen);
        painter->drawRoundedRect(rect, radius, radius);
    }
    painter->restore();
}

namespace {

/// Tints a monochrome SVG when it's painted. Without a fixed color it follows the application palette.
class TintedIconEngine : public QIconEngine {
   public:
    TintedIconEngine(QString name, QColor color)
        : m_name(std::move(name)), m_color(std::move(color)), m_base(QStringLiteral(":/icons/pyzh/scalable/%1.svg").arg(m_name))
    {}

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
    {
        painter->drawPixmap(
            rect, scaledPixmap(rect.size() * painter->device()->devicePixelRatio(), mode, state, painter->device()->devicePixelRatio()));
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override { return scaledPixmap(size, mode, state, 1.0); }

    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, [[maybe_unused]] QIcon::State state, qreal scale) override
    {
        if (size.isEmpty()) {
            return {};
        }
        QColor color = m_color.isValid() ? m_color : QGuiApplication::palette().color(QPalette::WindowText);
        if (mode == QIcon::Disabled) {
            color.setAlphaF(color.alphaF() * 0.4F);
        }
        const QString key =
            QStringLiteral("uikit/%1/%2/%3x%4@%5").arg(m_name).arg(color.rgba(), 0, 16).arg(size.width()).arg(size.height()).arg(scale);
        QPixmap result;
        if (QPixmapCache::find(key, &result)) {
            return result;
        }
        result = QPixmap(size);
        result.fill(Qt::transparent);
        {
            QPainter painter(&result);
            m_base.paint(&painter, QRect({}, size));
            painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
            painter.fillRect(result.rect(), color);
        }
        result.setDevicePixelRatio(scale);
        QPixmapCache::insert(key, result);
        return result;
    }

    QIconEngine* clone() const override { return new TintedIconEngine(m_name, m_color); }

   private:
    QString m_name;
    QColor m_color;
    QIcon m_base;
};

}  // namespace

QIcon icon(const QString& name)
{
    return QIcon(new TintedIconEngine(name, {}));
}

QIcon icon(const QString& name, const QColor& color)
{
    return QIcon(new TintedIconEngine(name, color));
}

}  // namespace UiKit
