/* Copyright 2013-2021 MultiMC Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <QCollator>
#include <QSortFilterProxyModel>
#include <cstdint>
#include <optional>
#include "modplatform/ModIndex.h"

class InstanceProxyModel : public QSortFilterProxyModel {
    Q_OBJECT

   public:
    explicit InstanceProxyModel(QObject* parent = nullptr);

    void filterBy(QStringList mcVersions, QSet<ModLoaderType> loader = {});
    void setSearchTerm(QString searchTerm);
    /// Only show instances of one group. An empty string means ungrouped instances, nullopt disables the filter.
    void setGroupFilter(std::optional<QString> group);
    const std::optional<QString>& groupFilter() const { return m_groupFilter; }
    bool isSearching() const { return !m_searchTerm.isEmpty(); }

   protected:
    QVariant data(const QModelIndex& index, int role) const override;
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override;
    bool subSortLessThan(const QModelIndex& left, const QModelIndex& right) const;
    bool filterAcceptsRow(int sourceRow, const QModelIndex& sourceParent) const override;

   private:
    enum class SortMode : std::uint8_t { Name, LastLaunch, Playtime };
    static SortMode parseSortMode(const QString& mode);

    QCollator m_naturalSort;
    SortMode m_sortMode = SortMode::Name;

    QString m_searchTerm;
    std::optional<QString> m_groupFilter;
    QStringList m_mcVersions;
    QSet<ModLoaderType> m_loader;
};
