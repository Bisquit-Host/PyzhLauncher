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

#include <QMainWindow>

#include "ui/pages/BasePageProvider.h"

class PageContainer;

/// Window for the global settings. Changes are applied when switching pages, leaving the window or closing it.
class SettingsWindow : public QMainWindow {
    Q_OBJECT
   public:
    explicit SettingsWindow(BasePageProvider* provider, QWidget* parent = nullptr);

    void selectPage(const QString& id);

   signals:
    void applied();
    void closed();

   protected:
    bool event(QEvent* event) override;
    void closeEvent(QCloseEvent* event) override;

   private:
    bool applyPages();

    PageContainer* m_container;
    bool m_applying = false;
    bool m_closed = false;
};
