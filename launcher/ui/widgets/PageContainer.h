// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (c) 2022 Jamie Mansfield <jmansfield@cadixdev.org>
 *  Copyright (C) 2023 TheKodeToad <TheKodeToad@proton.me>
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
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#pragma once

#include <QListView>
#include <QModelIndex>
#include <QWidget>
#include <cstdint>

#include "ui/pages/BasePageContainer.h"
#include "ui/pages/BasePageProvider.h"

class QLayout;
class IconLabel;
class QSortFilterProxyModel;
class PageModel;
class QLabel;
class QListView;
class QLineEdit;
class QStackedLayout;
class QGridLayout;
class QVBoxLayout;
class AppBar;
class SidebarPane;

class PageContainer : public QWidget, public BasePageContainer {
    Q_OBJECT
   public:
    enum class Style : std::uint8_t {
        Embedded,  ///< part of a dialog
        Window,    ///< fills a window, with a sidebar and an app bar
    };

    explicit PageContainer(BasePageProvider* pageProvider,
                           QString defaultId = QString(),
                           QWidget* parent = nullptr,
                           Style style = Style::Embedded);
    ~PageContainer() override = default;

    /// Only available with Style::Window
    AppBar* appBar() const { return m_appBar; }
    /// Widget above the list of pages. Only available with Style::Window
    void setSidebarHeader(QWidget* header);
    /// Search field that looks for settings on all pages. Only available with Style::Window
    void enableSearch(const QString& placeholder);
    /// Show headings in the list, above the first visible one of the given pages
    void setSections(const QList<std::pair<QString, QStringList>>& sections);
    void selectNextPage(int step);

    void addButtons(QWidget* buttons);
    void addButtons(QLayout* buttons);

    void useSidebarStyle(bool sidebar);

    void setSaveOnPageChange(bool save) { m_saveOnPageChange = save; }

    /*
     * Save any unsaved state and prepare to be closed.
     * @return true if everything can be saved, false if there is something that requires attention
     */
    bool prepareToClose();
    bool saveAll();

    /* request close - used by individual pages */
    bool requestClose() override
    {
        if (m_container) {
            return m_container->requestClose();
        }
        return false;
    }

    bool selectPage(QString pageId) override;
    BasePage* selectedPage() const override;
    BasePage* getPage(QString pageId) override;
    const QList<BasePage*>& getPages() const;

    void refreshContainer() override;
    virtual void setParentContainer(BasePageContainer* container) { m_container = container; };

    void changeEvent(QEvent*) override;

    void hidePageList() { m_pageList->hide(); }
    /// For containers that have their own title and way of switching pages. Only available with Style::Embedded
    void hideNavigation();
    /// The list of pages shows which one it is as well. Only available with Style::Embedded
    void hideHeader();

   private:
    void createUI();
    void createWindowUI();
    void filterSettings(const QString& term);
    void retranslate();

   public slots:
    void help();

   signals:
    /** Emitted when the currently selected page is changed */
    void selectedPageChanged(BasePage* previous, BasePage* selected);

   private slots:
    void currentChanged(const QModelIndex& current);
    void showPage(int row);

   private:
    BasePageContainer* m_container = nullptr;
    BasePage* m_currentPage = 0;
    QSortFilterProxyModel* m_proxyModel;
    PageModel* m_model;
    QStackedLayout* m_pageStack;
    QListView* m_pageList;
    QLabel* m_header;
    Style m_style;
    AppBar* m_appBar = nullptr;
    SidebarPane* m_sidebar = nullptr;
    QVBoxLayout* m_sidebarLayout = nullptr;
    QVBoxLayout* m_contentLayout = nullptr;
    QLineEdit* m_search = nullptr;

    QGridLayout* m_layout;
    bool m_saveOnPageChange = false;
};
