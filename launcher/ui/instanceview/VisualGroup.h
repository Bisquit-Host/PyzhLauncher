// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2023 Tayou <git@tayou.org>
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

#include <QList>
#include <QString>

/// One group of instances, laid out as a uniform grid below a header.
/// All coordinates are content coordinates, i.e. independent of the scroll position.
struct VisualGroup {
    QString text;
    QString iconKey;
    bool collapsed = false;

    /// rows of the model that belong to this group, in display order
    QList<int> items;

    int top = 0;
    int headerHeight = 0;  ///< 0 if the header is hidden
    int bodyHeight = 0;    ///< 0 if collapsed

    int bodyTop() const { return top + headerHeight; }
    int bottom() const { return top + headerHeight + bodyHeight; }
    int rowCount(int columns) const { return static_cast<int>((items.size() + columns - 1) / columns); }
};
