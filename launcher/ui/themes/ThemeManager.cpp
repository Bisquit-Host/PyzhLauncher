// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2024 Tayou <git@tayou.org>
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
 */
#include "ThemeManager.h"

#include <QApplication>
#include <QDir>
#include <QDirListing>
#include <QIcon>
#include <QImageReader>
#include <QStyleHints>
#include "Result.h"
#include "ui/themes/CatPack.h"

#include "Application.h"
#include "settings/SettingsObject.h"

ThemeManager::ThemeManager()
{
    QIcon::setFallbackThemeName(QIcon::themeName());
    auto searchPaths = QIcon::themeSearchPaths();
    searchPaths.removeOne(":/icons");
    searchPaths.prepend(":/icons");
    QIcon::setThemeSearchPaths(searchPaths);

    initializeCatPacks();

    m_colorSchemeConnection = QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, qApp, [this] {
        if (m_applied && appearance() == PyzhTheme::Appearance::System) {
            applyAppearance();
        }
    });
}

ThemeManager::~ThemeManager()
{
    QObject::disconnect(m_colorSchemeConnection);
    stopSettingNewWindowColorsOnMac();
}

PyzhTheme::Appearance ThemeManager::appearance() const
{
    using PyzhTheme::Appearance;
    auto* settings = APPLICATION->settings();
    auto value = settings->get("Appearance").toString();
    if (value.isEmpty()) {
        // Not chosen yet, so go with what fits the theme that was used before. That setting isn't changed because it can be shared with an
        // installation of Prism Launcher, which wouldn't know what to do with it.
        const auto theme = settings->get("ApplicationTheme").toString();
        value = theme.endsWith("dark") ? "dark" : (theme == "bright" || theme.endsWith("light") ? "light" : "system");
    }
    if (value == "dark") {
        return Appearance::Dark;
    }
    return value == "light" ? Appearance::Light : Appearance::System;
}

void ThemeManager::setAppearance(PyzhTheme::Appearance appearance)
{
    using PyzhTheme::Appearance;
    APPLICATION->settings()->set("Appearance",
                                 appearance == Appearance::Dark ? "dark" : (appearance == Appearance::Light ? "light" : "system"));
    applyAppearance();
}

void ThemeManager::applyAppearance()
{
    m_applied = true;
    PyzhTheme::apply(appearance());
    m_logColors = PyzhTheme::logColors(QApplication::palette());
    setTitlebarColorOfAllWindowsOnMac(QApplication::palette().window().color());
}

#ifndef Q_OS_MACOS
void ThemeManager::setTitlebarColorOnMac(WId windowId, const QColor& color) {}
void ThemeManager::setTitlebarColorOfAllWindowsOnMac(const QColor& color) {}
void ThemeManager::stopSettingNewWindowColorsOnMac() {}
#endif

QDir ThemeManager::getCatPacksFolder()
{
    return m_catPacksFolder;
}

QList<CatPack*> ThemeManager::getValidCatPacks()
{
    QList<CatPack*> ret;
    ret.reserve(static_cast<qsizetype>(m_catPacks.size()));
    for (auto&& [id, theme] : m_catPacks) {
        ret.append(theme.get());
    }
    return ret;
}

QString ThemeManager::getCatPack(const QString& catName)
{
    auto catIter = m_catPacks.find(!catName.isEmpty() ? catName : APPLICATION->settings()->get("BackgroundCat").toString());
    if (catIter != m_catPacks.end()) {
        auto& catPack = catIter->second;
        themeDebugLog() << "applying catpack" << catPack->id();
        return catPack->path();
    }
    themeWarningLog() << "Tried to get invalid catPack:" << catName;

    return m_catPacks.begin()->second->path();
}

QString ThemeManager::addCatPack(std::unique_ptr<CatPack> catPack)
{
    QString id = catPack->id();
    if (!m_catPacks.contains(id)) {
        m_catPacks.emplace(id, std::move(catPack));
    } else {
        themeWarningLog() << "CatPack(" << id << ") not added to prevent id duplication";
    }
    return id;
}

void ThemeManager::initializeCatPacks()
{
    QList<std::pair<QString, QString>> defaultCats{ { "kitteh", QObject::tr("Background Cat (from MultiMC)") },
                                                    { "rory", QObject::tr("Rory ID 11 (drawn by Ashtaka)") },
                                                    { "rory-flat", QObject::tr("Rory ID 11 (flat edition, drawn by Ashtaka)") },
                                                    { "teawie", QObject::tr("Teawie (drawn by SympathyTea)") } };
    for (const auto& [id, name] : defaultCats) {
        addCatPack(std::unique_ptr<CatPack>(new BasicCatPack(id, name)));
    }
    if (!m_catPacksFolder.mkpath(".")) {
        themeWarningLog() << "Couldn't create catpacks folder";
    }
    themeDebugLog() << "CatPacks Folder Path:" << m_catPacksFolder.absolutePath();

    QStringList supportedImageFormats;
    for (const auto& format : QImageReader::supportedImageFormats()) {
        supportedImageFormats.append("*." + format);
    }
    auto loadFiles = [this, supportedImageFormats](const QDir& dir) {
        // Load image files directly
        for (const auto& entry : QDirListing(dir.absoluteFilePath(""), supportedImageFormats,
                                             QDirListing::IteratorFlag::FilesOnly | QDirListing::IteratorFlag::ResolveSymlinks)) {
            QFile customCatFile(entry.absoluteFilePath());
            QFileInfo customCatFileInfo(customCatFile);
            themeDebugLog() << "Loading CatPack from:" << customCatFileInfo.absoluteFilePath();
            addCatPack(std::unique_ptr<CatPack>(new FileCatPack(customCatFileInfo)));
        }
    };

    loadFiles(m_catPacksFolder);

    for (const auto& dirEntry :
         QDirListing(m_catPacksFolder.path(), QDirListing::IteratorFlag::DirsOnly | QDirListing::IteratorFlag::ResolveSymlinks)) {
        QDir dir(dirEntry.filePath());
        QFileInfo manifest(dir.absoluteFilePath("catpack.json"));
        if (manifest.isFile()) {
            // Load background manifest
            themeDebugLog() << "Loading background manifest from:" << manifest.absoluteFilePath();
            auto catPack = JsonCatPack::create(manifest);
            if (!catPack) {
                themeWarningLog() << "Couldn't load catpack json:" << catPack.error();
            } else {
                addCatPack(std::move(*catPack));
            }
        } else {
            loadFiles(dir);
        }
    }
}

void ThemeManager::refreshCatPacks()
{
    m_catPacks.clear();
    initializeCatPacks();
}
