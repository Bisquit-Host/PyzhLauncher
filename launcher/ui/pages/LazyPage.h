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

#include <QVBoxLayout>
#include <QWidget>
#include <functional>

#include "BasePage.h"

/// Stand-in for a page that takes a while to create. The actual page is only created when it's opened for the first time, so that windows
/// with a lot of pages can be shown right away.
class LazyPage : public QWidget, public BasePage {
   public:
    struct Info {
        QString id;
        std::function<QString()> displayName;  ///< called again when the language changes
        QString icon;
        QString helpPage;
    };

    LazyPage(Info info, std::function<BasePage*()> create) : m_info(std::move(info)), m_create(std::move(create))
    {
        setProperty("fullBleed", true);  // the actual page has its own margins
    }

    /// Creates the page if necessary
    BasePage* page()
    {
        if (!m_page) {
            m_page = m_create();
            auto* widget = dynamic_cast<QWidget*>(m_page);
            if (!widget->property("fullBleed").toBool()) {
                widget->setContentsMargins(20, 0, 20, 16);
            }
            auto* layout = new QVBoxLayout(this);
            layout->setContentsMargins(0, 0, 0, 0);
            layout->addWidget(widget);
            m_page->setParentContainer(m_container);
        }
        return m_page;
    }

    QString id() const override { return m_info.id; }
    QString displayName() const override { return m_info.displayName(); }
    QIcon icon() const override { return QIcon::fromTheme(m_info.icon); }
    QString helpPage() const override { return m_info.helpPage; }

    // There can't be any changes if it was never opened
    bool apply() override { return !m_page || m_page->apply(); }
    void openedImpl() override { page()->opened(); }
    void closedImpl() override
    {
        if (m_page) {
            m_page->closed();
        }
    }
    void setParentContainer(BasePageContainer* container) override
    {
        BasePage::setParentContainer(container);
        if (m_page) {
            m_page->setParentContainer(container);
        }
    }
    void retranslate() override
    {
        if (m_page) {
            m_page->retranslate();
        }
    }

   private:
    Info m_info;
    std::function<BasePage*()> m_create;
    BasePage* m_page = nullptr;
};
