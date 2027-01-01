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

#include "SettingsWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QMenu>

#include "Application.h"
#include "settings/SettingsObject.h"
#include "ui/MacWindow.h"
#include "ui/StandardMenus.h"
#include "ui/widgets/PageContainer.h"

SettingsWindow::SettingsWindow(BasePageProvider* provider, QWidget* parent) : QMainWindow(parent)
{
    setAttribute(Qt::WA_DeleteOnClose);
    setWindowTitle(tr("Settings"));
    MacWindow::setUnifiedTitleBar(this);
    StandardMenus::install(this, QT_TRANSLATE_NOOP("StandardMenus", "&File"));

    m_container = new PageContainer(provider, {}, this, PageContainer::Style::Window);
    m_container->enableSearch(tr("Search"));
    setCentralWidget(m_container);
    connect(m_container, &PageContainer::selectedPageChanged, this, [this](BasePage* previous) {
        if (previous) {
            applyPages();
        }
    });

    setMinimumSize(560, 400);
    resize(860, 640);
    restoreGeometry(QByteArray::fromBase64(APPLICATION->settings()->get("PagedGeometry").toString().toUtf8()));
}

void SettingsWindow::selectPage(const QString& id)
{
    if (!id.isEmpty()) {
        m_container->selectPage(id);
    }
}

bool SettingsWindow::applyPages()
{
    // Pages can show message boxes, which deactivates the window and would end up here again
    if (m_applying) {
        return true;
    }
    m_applying = true;
    bool success = false;
    {
        SettingsObject::Lock lock(APPLICATION->settings());
        success = m_container->saveAll();
    }
    m_applying = false;
    emit applied();
    return success;
}

bool SettingsWindow::event(QEvent* event)
{
    if (event->type() == QEvent::WindowDeactivate && !m_closed && !QApplication::activePopupWidget()) {
        applyPages();
    }
    return QMainWindow::event(event);
}

void SettingsWindow::closeEvent(QCloseEvent* event)
{
    if (!m_closed) {
        if (!applyPages()) {
            event->ignore();
            return;
        }
        m_closed = true;
        APPLICATION->settings()->set("PagedGeometry", QString::fromUtf8(saveGeometry().toBase64()));
        emit closed();
    }
    event->accept();
}
