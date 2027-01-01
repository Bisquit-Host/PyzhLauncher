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

#include <QObject>
#include <QPointer>

#include "ui/widgets/ProgressWidget.h"
#include "ui/widgets/ProjectHeader.h"

class EmptyHint;
class ProjectDescriptionPage;
class QAbstractItemView;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QStackedWidget;
class Task;

/// Arranges a page that offers modpacks: search on top, the packs on the left and more about the selected one on the right.
///
/// The pages are still designed as regular forms, which provide the widgets and their translations. This replaces their layout, so that all
/// of them look the same.
class PackBrowser : public QObject {
    Q_OBJECT
   public:
    struct Parts {
        QLineEdit* search = nullptr;
        QList<QWidget*> actions = {};  ///< next to the search field
        QPushButton* filterButton = nullptr;
        QWidget* filters = nullptr;
        QList<QAbstractItemView*> views;
        QWidget* viewContainer = nullptr;  ///< if there's more than one view
        QComboBox* version = nullptr;
        ProjectDescriptionPage* description = nullptr;  ///< there are no details without it
        QLabel* note = nullptr;
    };

    /// The views need to have a model already
    PackBrowser(QWidget* page, const Parts& parts);

    /// Shows that it's searching until the task is done. Does nothing without one.
    void watch(Task* task);
    void setSearching(bool searching);

    void showProject(const ProjectHeader::Info& info, const QString& html);
    void showNothing();

    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void updateIcon();

    QWidget* m_page;
    Parts m_parts;
    QList<EmptyHint*> m_hints;
    ProgressWidget* m_progress;
    QStackedWidget* m_details = nullptr;
    ProjectHeader* m_header = nullptr;
};
