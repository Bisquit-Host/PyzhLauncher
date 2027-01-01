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

#include <QIcon>
#include <QWidget>

class QLabel;

namespace ModPlatform {
struct IndexedPack;
}

/// Icon, name, authors and links of a project from one of the mod platforms
class ProjectHeader : public QWidget {
    Q_OBJECT
   public:
    struct Link {
        QString text;
        QString url;  ///< only shown as text if it's empty
    };
    struct Info {
        QString name;
        QList<Link> authors;
        QList<Link> links;
    };

    explicit ProjectHeader(QWidget* parent = nullptr);

    static Info infoFor(const ModPlatform::IndexedPack& pack, const QString& platform);

    void setInfo(const Info& info);
    void setIcon(const QIcon& icon);

   private:
    QLabel* m_icon;
    QLabel* m_name;
    QLabel* m_links;
};
