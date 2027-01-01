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

#include <QTimer>
#include <optional>

#include "SidebarPane.h"

class FlatButton;
class InstanceList;
class QButtonGroup;
class QLabel;
class QAction;
class QVBoxLayout;

/// Left side of the main window: instance groups, news and everything that isn't about a specific instance.
class LibrarySidebar : public SidebarPane {
    Q_OBJECT
   public:
    explicit LibrarySidebar(InstanceList* instances, QWidget* parent = nullptr);

    FlatButton* foldersButton() const { return m_folders; }
    FlatButton* helpButton() const { return m_help; }
    FlatButton* settingsButton() const { return m_settings; }
    FlatButton* accountButton() const { return m_account; }

    /// Shows a news item. It's hidden if the title is empty.
    void setNews(const QString& title);
    /// Extra button at the bottom, for environments without window decorations
    void addCloseButton(QAction* action);

    /// Go back to showing all instances
    void selectAll();
    void retranslate();

   signals:
    /// nullopt means all instances, an empty string is for ungrouped ones
    void groupSelected(std::optional<QString> group);
    void newsClicked();
    void newsDismissed();

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void updateGroups();

    InstanceList* m_instances;
    QTimer m_updateTimer;
    QList<std::pair<QString, int>> m_shownGroups;
    std::optional<QString> m_selected;

    QButtonGroup* m_navigation;
    FlatButton* m_library;
    QLabel* m_groupsLabel;
    QVBoxLayout* m_groupsLayout;

    QWidget* m_news;
    FlatButton* m_newsButton;
    FlatButton* m_newsClose;
    FlatButton* m_folders;
    FlatButton* m_help;
    FlatButton* m_settings;
    FlatButton* m_account;
    QVBoxLayout* m_bottom;
};
