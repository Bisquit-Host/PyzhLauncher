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

#include <QEvent>
#include <QMessageBox>
#include <QObject>

/// Makes message boxes use our own widgets instead of native alerts.
///
/// There's an application attribute for that, but it would also replace the file dialogs. Setting the option everywhere isn't practical
/// with the static functions of QMessageBox, so this does it while they're being constructed.
class MessageBoxFilter : public QObject {
    Q_OBJECT
   public:
    explicit MessageBoxFilter(QObject* parent) : QObject(parent) {}

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::ChildAdded) {
            if (auto* box = qobject_cast<QMessageBox*>(watched)) {
                box->setOption(QMessageBox::Option::DontUseNativeDialog);
            }
        }
        return QObject::eventFilter(watched, event);
    }
};
