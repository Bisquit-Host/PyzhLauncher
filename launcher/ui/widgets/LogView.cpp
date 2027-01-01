// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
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

#include "LogView.h"
#include <QScrollBar>
#include <QTextBlock>
#include <limits>

namespace {
/// Long logs are added in several steps to keep everything responsive
constexpr int s_linesAtOnce = 5000;
constexpr int s_updateInterval = 33;
}  // namespace

LogView::LogView(QWidget* parent) : QPlainTextEdit(parent)
{
    setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    m_defaultFormat = currentCharFormat();
    setUndoRedoEnabled(false);

    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        if (isVisible()) {
            addLines(s_linesAtOnce);
        }
    });
}

LogView::~LogView() = default;

void LogView::setWordWrap(bool wrapping)
{
    if (wrapping) {
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setLineWrapMode(QPlainTextEdit::WidgetWidth);
    } else {
        setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        setLineWrapMode(QPlainTextEdit::NoWrap);
    }
}

void LogView::setColorLines(bool colorLines)
{
    if (m_colorLines == colorLines)
        return;
    m_colorLines = colorLines;
    repopulate();
}

void LogView::setModel(QAbstractItemModel* model)
{
    if (m_model) {
        disconnect(m_model, &QAbstractItemModel::modelReset, this, &LogView::repopulate);
        disconnect(m_model, &QAbstractItemModel::rowsInserted, this, &LogView::rowsInserted);
        disconnect(m_model, &QAbstractItemModel::rowsRemoved, this, &LogView::rowsRemoved);
        disconnect(m_model, &QAbstractItemModel::destroyed, this, &LogView::modelDestroyed);
    }
    m_model = model;
    if (m_model) {
        connect(m_model, &QAbstractItemModel::modelReset, this, &LogView::repopulate);
        connect(m_model, &QAbstractItemModel::rowsInserted, this, &LogView::rowsInserted);
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, &LogView::rowsRemoved);
        connect(m_model, &QAbstractItemModel::destroyed, this, &LogView::modelDestroyed);
    }
    repopulate();
}

QAbstractItemModel* LogView::model() const
{
    return m_model;
}

void LogView::modelDestroyed(QObject* model)
{
    if (m_model == model) {
        setModel(nullptr);
    }
}

void LogView::repopulate()
{
    document()->clear();
    m_blocks.clear();
    m_stale = 0;
    schedule(0);
}

void LogView::schedule(int delay)
{
    if (m_model && isVisible() && !m_timer.isActive()) {
        m_timer.start(delay);
    }
}

void LogView::showEvent(QShowEvent* event)
{
    QPlainTextEdit::showEvent(event);
    addLines(s_linesAtOnce);
}

void LogView::rowsInserted([[maybe_unused]] const QModelIndex& parent, [[maybe_unused]] int first, [[maybe_unused]] int last)
{
    schedule(s_updateInterval);
}

void LogView::rowsRemoved([[maybe_unused]] const QModelIndex& parent, int first, int last)
{
    // Some of them may not have been added yet
    m_stale = qMin(m_stale + last - first + 1, static_cast<int>(m_blocks.size()));
    schedule(s_updateInterval);
}

void LogView::flush()
{
    addLines(std::numeric_limits<int>::max());
}

void LogView::removeStaleLines()
{
    if (m_stale == 0) {
        return;
    }
    if (m_stale == m_blocks.size()) {
        document()->clear();
        m_blocks.clear();
        m_stale = 0;
        return;
    }
    int blocks = 0;
    for (; m_stale > 0; m_stale--) {
        blocks += m_blocks.dequeue();
    }
    const auto firstKept = document()->findBlockByNumber(blocks);
    const int lines = firstKept.firstLineNumber();
    const int position = verticalScrollBar()->value();
    QTextCursor cursor(document());
    cursor.setPosition(firstKept.position(), QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    // What's being read stays where it is
    verticalScrollBar()->setValue(qMax(0, position - lines));
}

void LogView::addLines(int maxLines)
{
    m_timer.stop();
    if (!m_model) {
        return;
    }
    auto* bar = verticalScrollBar();
    const bool atBottom = bar->maximum() - bar->value() <= 1;

    removeStaleLines();

    const int first = static_cast<int>(m_blocks.size());
    const int count = m_model->rowCount();
    const int end = count - first > maxLines ? first + maxLines : count;
    if (first < end) {
        QTextCharFormat format(m_defaultFormat);
        // It's the same for all lines
        if (const auto font = m_model->data(m_model->index(first, 0), Qt::FontRole); font.isValid()) {
            format.setFont(font.value<QFont>());
        }
        QColor foreground;
        QColor background;

        QTextCursor cursor(document());
        cursor.movePosition(QTextCursor::End);
        cursor.beginEditBlock();
        int blocks = document()->blockCount();
        for (int i = first; i < end; i++) {
            const auto index = m_model->index(i, 0);
            if (m_colorLines) {
                const auto newForeground = m_model->data(index, Qt::ForegroundRole).value<QColor>();
                const auto newBackground = m_model->data(index, Qt::BackgroundRole).value<QColor>();
                if (newForeground != foreground || newBackground != background) {
                    foreground = newForeground;
                    background = newBackground;
                    foreground.isValid() ? format.setForeground(foreground) : format.clearForeground();
                    background.isValid() ? format.setBackground(background) : format.clearBackground();
                }
            }
            cursor.insertText(m_model->data(index, Qt::DisplayRole).toString(), format);
            cursor.insertBlock();
            const int newBlocks = document()->blockCount();
            m_blocks.enqueue(newBlocks - blocks);
            blocks = newBlocks;
        }
        cursor.endEditBlock();
    }

    if (atBottom) {
        bar->setValue(bar->maximum());
    }
    if (end < count) {
        schedule(0);
    }
}

void LogView::scrollToBottom()
{
    flush();
    verticalScrollBar()->setValue(verticalScrollBar()->maximum());
}

void LogView::findNext(const QString& what, bool reverse)
{
    if (what.isEmpty())
        return;
    flush();

    const QTextDocument::FindFlags flags(reverse ? QTextDocument::FindBackward : 0);

    if (find(what, flags))
        return;

    QTextCursor cursor = textCursor();

    if (reverse) {
        if (cursor.atEnd())
            return;

        cursor.movePosition(QTextCursor::End);
    } else {
        if (cursor.atStart())
            return;

        cursor.movePosition(QTextCursor::Start);
    }

    cursor = document()->find(what, cursor, flags);

    if (!cursor.isNull())
        setTextCursor(cursor);
}
