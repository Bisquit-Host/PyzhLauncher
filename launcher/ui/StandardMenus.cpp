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

#include "StandardMenus.h"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QKeyEvent>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>

#include "MacWindow.h"

namespace {

QString trMenu(const char* text)
{
    return QCoreApplication::translate("StandardMenus", text);
}

void addEditAction(QMenu* menu, const char* text, QKeySequence::StandardKey key, const char* slot)
{
    auto* action = menu->addAction(trMenu(text));
    action->setShortcut(key);
    QObject::connect(action, &QAction::triggered, menu, [key, slot] {
        auto* target = QApplication::focusWidget();
        if (!target) {
            return;
        }
        const auto* meta = target->metaObject();
        if (meta->indexOfMethod(QByteArray(slot) + "()") >= 0) {
            QMetaObject::invokeMethod(target, slot);
            return;
        }
        // Item views and the like handle the keys themselves
        const auto combination = QKeySequence(key)[0];
        for (const auto type : { QEvent::KeyPress, QEvent::KeyRelease }) {
            QKeyEvent event(type, combination.key(), combination.keyboardModifiers());
            QCoreApplication::sendEvent(target, &event);
        }
    });
}

}  // namespace

void StandardMenus::addEditActions(QMenu* menu)
{
    addEditAction(menu, QT_TRANSLATE_NOOP("StandardMenus", "&Undo"), QKeySequence::Undo, "undo");
    addEditAction(menu, QT_TRANSLATE_NOOP("StandardMenus", "&Redo"), QKeySequence::Redo, "redo");
    menu->addSeparator();
    addEditAction(menu, QT_TRANSLATE_NOOP("StandardMenus", "Cu&t"), QKeySequence::Cut, "cut");
    addEditAction(menu, QT_TRANSLATE_NOOP("StandardMenus", "&Copy"), QKeySequence::Copy, "copy");
    addEditAction(menu, QT_TRANSLATE_NOOP("StandardMenus", "&Paste"), QKeySequence::Paste, "paste");
    addEditAction(menu, QT_TRANSLATE_NOOP("StandardMenus", "Select &All"), QKeySequence::SelectAll, "selectAll");
}

QMenu* StandardMenus::createWindowMenu(QMainWindow* window)
{
    auto* menu = new QMenu(trMenu(QT_TRANSLATE_NOOP("StandardMenus", "&Window")), window);

    auto* minimize = menu->addAction(trMenu(QT_TRANSLATE_NOOP("StandardMenus", "&Minimize")));
    auto* zoom = menu->addAction(trMenu(QT_TRANSLATE_NOOP("StandardMenus", "&Zoom")));
    QObject::connect(minimize, &QAction::triggered, window, &QWidget::showMinimized);
    QObject::connect(zoom, &QAction::triggered, window,
                     [window] { window->isMaximized() ? window->showNormal() : window->showMaximized(); });

    auto* fullScreen = menu->addAction(trMenu(QT_TRANSLATE_NOOP("StandardMenus", "Toggle &Full Screen")));
    fullScreen->setShortcut(QKeySequence::FullScreen);
    QObject::connect(fullScreen, &QAction::triggered, window,
                     [window] { window->setWindowState(window->windowState() ^ Qt::WindowFullScreen); });

#ifdef Q_OS_MACOS
    minimize->setShortcut(QKeySequence("Ctrl+M"));
    menu->addSeparator();
    QObject::connect(menu->addAction(trMenu(QT_TRANSLATE_NOOP("StandardMenus", "Bring All to Front"))), &QAction::triggered, window,
                     [] { MacWindow::bringAllToFront(); });
    // There's one list of windows for the application, so it moves to the menu of the active window
    QObject::connect(qApp, &QApplication::focusWindowChanged, menu, [window, menu] {
        if (window->isActiveWindow()) {
            MacWindow::setWindowMenu(menu);
        }
    });
#endif
    return menu;
}

QMenu* StandardMenus::install(QMainWindow* window, const char* fileMenuTitle)
{
#ifdef Q_OS_MACOS
    auto* bar = new QMenuBar(window);
    window->setMenuBar(bar);

    auto* fileMenu = bar->addMenu(QCoreApplication::translate("StandardMenus", fileMenuTitle));
    fileMenu->addSeparator();
    auto* close = fileMenu->addAction(trMenu(QT_TRANSLATE_NOOP("StandardMenus", "&Close Window")));
    close->setShortcut(QKeySequence::Close);
    QObject::connect(close, &QAction::triggered, window, &QWidget::close);

    addEditActions(bar->addMenu(trMenu(QT_TRANSLATE_NOOP("StandardMenus", "&Edit"))));
    bar->addMenu(createWindowMenu(window));
    return fileMenu;
#else
    Q_UNUSED(fileMenuTitle)
    auto* close = new QAction(window);
    close->setShortcut(QKeySequence::Close);
    QObject::connect(close, &QAction::triggered, window, &QWidget::close);
    window->addAction(close);
    return nullptr;
#endif
}
