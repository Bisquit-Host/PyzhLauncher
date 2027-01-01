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

#include "ProjectHeader.h"

#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QUrl>

#include "modplatform/ModIndex.h"
#include "ui/themes/UiKit.h"

namespace {
constexpr int s_iconSize = 56;

QString toHtml(const ProjectHeader::Link& link)
{
    if (link.url.isEmpty()) {
        return link.text.toHtmlEscaped();
    }
    return QString("<a style=\"text-decoration:none\" href=\"%1\">%2</a>").arg(link.url.toHtmlEscaped(), link.text.toHtmlEscaped());
}
}  // namespace

ProjectHeader::ProjectHeader(QWidget* parent)
    : QWidget(parent), m_icon(new QLabel(this)), m_name(new QLabel(this)), m_links(new QLabel(this))
{
    m_icon->setFixedSize(s_iconSize, s_iconSize);

    QFont font = m_name->font();
    font.setWeight(QFont::DemiBold);
    font.setPointSizeF(font.pointSizeF() + 4);
    m_name->setFont(font);
    m_name->setTextFormat(Qt::PlainText);
    m_name->setWordWrap(true);

    m_links->setTextFormat(Qt::RichText);
    m_links->setWordWrap(true);
    m_links->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    connect(m_links, &QLabel::linkActivated, this, [](const QString& link) {
        // do not allow other url schemes for security reasons
        if (const QUrl url(link); url.scheme() == "http" || url.scheme() == "https") {
            QDesktopServices::openUrl(url);
        }
    });

    auto* text = new QVBoxLayout();
    text->setSpacing(2);
    text->addStretch();
    text->addWidget(m_name);
    text->addWidget(m_links);
    text->addStretch();

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(14);
    layout->addWidget(m_icon, 0, Qt::AlignTop);
    layout->addLayout(text, 1);
}

ProjectHeader::Info ProjectHeader::infoFor(const ModPlatform::IndexedPack& pack, const QString& platform)
{
    Info info{ .name = pack.name, .authors = {}, .links = {} };
    for (const auto& author : pack.authors) {
        info.authors.append({ .text = author.name, .url = author.url });
    }

    const auto add = [&info](const QString& text, const QString& url) {
        if (!url.isEmpty()) {
            info.links.append({ .text = text, .url = url });
        }
    };
    add(platform, pack.websiteUrl);
    if (pack.extraDataLoaded) {
        add(tr("Source"), pack.extraData.sourceUrl);
        add(tr("Issues"), pack.extraData.issuesUrl);
        add(tr("Wiki"), pack.extraData.wikiUrl);
        add(tr("Discord"), pack.extraData.discordUrl);
        for (const auto& donation : pack.extraData.donate) {
            // some platforms don't say what it is
            add(donation.platform.compare("other", Qt::CaseInsensitive) == 0 ? tr("Donate") : donation.platform, donation.url);
        }
    }
    return info;
}

void ProjectHeader::setInfo(const Info& info)
{
    m_name->setText(info.name);

    QStringList lines;
    if (!info.authors.isEmpty()) {
        QStringList authors;
        for (const auto& author : info.authors) {
            authors.append(toHtml(author));
        }
        //: %1 is a list of authors
        lines.append(
            QString("<font color=\"%1\">%2</font>").arg(UiKit::colors(palette()).muted.name(), tr("by %1").arg(authors.join(", "))));
    }
    if (!info.links.isEmpty()) {
        QStringList links;
        for (const auto& link : info.links) {
            links.append(toHtml(link));
        }
        lines.append(links.join("&nbsp;&nbsp;·&nbsp; "));
    }
    m_links->setText(lines.join("<br>"));
    m_links->setVisible(!lines.isEmpty());
}

void ProjectHeader::setIcon(const QIcon& icon)
{
    QPixmap pixmap(QSize(s_iconSize, s_iconSize) * devicePixelRatio());
    pixmap.setDevicePixelRatio(devicePixelRatio());
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    UiKit::drawProjectIcon(&painter, { 0, 0, s_iconSize, s_iconSize }, icon, UiKit::s_cardRadius, palette());
    painter.end();
    m_icon->setPixmap(pixmap);
}
