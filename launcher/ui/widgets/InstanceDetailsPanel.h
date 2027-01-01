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

#include <QPointer>
#include <QWidget>

class EditableLabel;
class FlatButton;
class MinecraftInstance;
class QLabel;
class QAction;
class QMenu;
class QScrollArea;
class QVBoxLayout;

/// Right side of the main window: shows the selected instance and what can be done with it.
class InstanceDetailsPanel : public QWidget {
    Q_OBJECT
   public:
    explicit InstanceDetailsPanel(QWidget* parent = nullptr);

    void setInstance(MinecraftInstance* instance);
    /// Update everything that can change while an instance is selected
    void refresh();
    void setInstanceIcon(const QIcon& icon);

    void setLaunchMenu(QMenu* menu);
    /// Actions and their icons, for the end of the list. Ones that don't fit are moved to a menu.
    void setActions(const QList<std::pair<QAction*, QString>>& actions);
    void setFolderMenu(QMenu* menu);

    void retranslate();

   signals:
    void launchClicked();
    void stopClicked();
    void editClicked();
    void iconClicked();
    /// Open the instance window on a specific page
    void pageRequested(QString page);
    void renamed(QString name);

   protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

   private:
    void updateOverflow();

    QPointer<MinecraftInstance> m_instance;

    QWidget* m_content;
    FlatButton* m_icon;
    EditableLabel* m_name;
    QLabel* m_version;
    FlatButton* m_launch;
    FlatButton* m_stop;
    FlatButton* m_edit;
    FlatButton* m_mods;
    FlatButton* m_worlds;
    FlatButton* m_screenshots;
    FlatButton* m_logs;
    FlatButton* m_folder;
    FlatButton* m_more;
    QMenu* m_moreMenu = nullptr;
    QScrollArea* m_scroll;
    QVBoxLayout* m_actionsLayout;
    QList<std::pair<QAction*, FlatButton*>> m_actions;
    bool m_updating = false;
    QWidget* m_stats;
    QLabel* m_lastPlayedLabel;
    QLabel* m_lastPlayed;
    QLabel* m_playtimeLabel;
    QLabel* m_playtime;
};
