// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2024 Tayou <git@tayou.org>
 *  Copyright (C) 2024 TheKodeToad <TheKodeToad@proton.me>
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

#include <QDir>
#include <QLoggingCategory>
#include <QString>
#include <memory>

#include "ui/themes/CatPack.h"
#include "ui/themes/PyzhTheme.h"

inline auto themeDebugLog() {
    return qDebug() << "[Theme]";
}
inline auto themeWarningLog() {
    return qWarning() << "[Theme]";
}

class ThemeManager {
   public:
    ThemeManager();
    ~ThemeManager();

    /// What's configured in the settings
    PyzhTheme::Appearance appearance() const;
    void setAppearance(PyzhTheme::Appearance appearance);
    void applyAppearance();

    QDir getCatPacksFolder();

    /// @brief Returns the background based on selected and with events (Birthday, XMas, etc.)
    /// @param catName Optional, if you need a specific background.
    /// @return
    QString getCatPack(const QString& catName = "");
    QList<CatPack*> getValidCatPacks();

    const LogColors& getLogColors() { return m_logColors; }

    void refreshCatPacks();

   private:
    QDir m_catPacksFolder{"catpacks"};
    std::map<QString, std::unique_ptr<CatPack>> m_catPacks;
    LogColors m_logColors;
    bool m_applied = false;
    QMetaObject::Connection m_colorSchemeConnection;

    void initializeCatPacks();
    QString addCatPack(std::unique_ptr<CatPack> catPack);

    // On non-Mac systems, this is a no-op.
    void setTitlebarColorOnMac(WId windowId, const QColor& color);
    // This also will set the titlebar color of newly opened windows after this method is called.
    // On non-Mac systems, this is a no-op.
    void setTitlebarColorOfAllWindowsOnMac(const QColor& color);
    // On non-Mac systems, this is a no-op.
    void stopSettingNewWindowColorsOnMac();
#ifdef Q_OS_MACOS
    NSObject* m_windowTitlebarObserver = nullptr;
#endif
};
