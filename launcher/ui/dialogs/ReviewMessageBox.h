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

#include <QDialog>
#include <QIcon>
#include <functional>

class QCheckBox;
class QLabel;
class QListView;
class QPushButton;
class ProjectDescriptionPage;
class ReviewModel;

/// List of things that are about to be downloaded, where each of them can be left out
class ReviewMessageBox : public QDialog {
    Q_OBJECT

   public:
    struct Item {
        QString name;
        QIcon icon;
        QString detail;          ///< second line, such as the versions
        QString badge;           ///< short note next to the name, such as "Beta"
        QStringList requiredBy;  ///< set if it's a dependency
        QString toolTip;
        QString provider;
        QString changelog;  ///< HTML or Markdown
        bool markdown = false;
        /// Gets the changelog once it's needed, and passes it to the function
        std::function<void(const std::function<void(const QString&)>&)> loadChangelog;
        bool changelogLoading = false;
        QString imageCache;  ///< cache for the images in the changelog
        bool enabled = true;
    };

    explicit ReviewMessageBox(QWidget* parent);

    /// Returns an ID for isChecked()
    int addItem(Item item);
    void setItemIcon(int id, const QIcon& icon);
    int count() const;
    bool isChecked(int id) const;
    QStringList deselectedResources() const;

    int exec() override;

   protected:
    /// Next to the list, for whatever is selected in it
    void showChangelogs();
    /// Gets the number of items, or of checked ones for the button
    virtual QString headline(int count) const;
    virtual QString acceptText(int checked) const;

    void keyPressEvent(QKeyEvent* event) override;

   private:
    void updateChecked();
    void updateDetails();

    ReviewModel* m_model;
    QLabel* m_headline;
    QCheckBox* m_all;
    QCheckBox* m_dependencies;
    QListView* m_list;
    QWidget* m_details;
    QLabel* m_detailsTitle;
    QLabel* m_detailsText;
    ProjectDescriptionPage* m_changelog;
    QPushButton* m_accept;
    bool m_hasChangelogs = false;
};
