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

#include <QCheckBox>
#include <QPointer>
#include <QVariantAnimation>
#include <QWidget>

class QButtonGroup;
class QGroupBox;
class QBoxLayout;
class QLabel;
class QVBoxLayout;
class SettingsSection;

/// Check box that looks like a switch. The text is only painted while it isn't part of a SettingsRow, which has its own label for it.
class Switch : public QCheckBox {
    Q_OBJECT
   public:
    explicit Switch(QWidget* parent = nullptr);

    void setTextVisible(bool visible);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

   protected:
    void paintEvent(QPaintEvent* event) override;
    bool hitButton(const QPoint& pos) const override;

   private:
    bool m_textVisible = true;
    qreal m_position = 0;
    QVariantAnimation m_animation;
};

/// One setting: a title with an optional explanation on the left and controls on the right
class SettingsRow : public QWidget {
    Q_OBJECT
   public:
    /// The label's text and tool tip become the title and explanation. It can also be a check box.
    SettingsRow(QWidget* source, const QList<QWidget*>& controls, bool wide, SettingsSection* parent);

    bool matches(const QString& term) const;
    void setFilteredOut(bool filteredOut);
    /// Whether it's supposed to be shown, no matter if the page itself is currently visible
    bool isShown() const { return m_shown && !m_filteredOut; }

   protected:
    void changeEvent(QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void updateText();
    void updateShown();
    void updateLabelState();

    QPointer<QWidget> m_source;
    QList<QWidget*> m_controls;
    QLabel* m_title = nullptr;
    QLabel* m_description = nullptr;
    QBoxLayout* m_layout;
    bool m_wide;
    bool m_shown = true;
    bool m_filteredOut = false;
};

/// Group of related settings
class SettingsSection : public QWidget {
    Q_OBJECT
   public:
    /// Takes the title from a group box. If that's checkable, the section gets a switch that does the same.
    SettingsSection(QGroupBox* source, const QString& title, QWidget* parent);

    SettingsRow* addSwitch(QCheckBox* check);
    SettingsRow* addRow(QWidget* label, const QList<QWidget*>& controls);
    /// The control gets a line of its own, below the label if there's one
    SettingsRow* addWide(QWidget* label, QWidget* control);
    /// Shows radio buttons as a single combo box
    SettingsRow* addChoice(QWidget* label, QButtonGroup* group);
    /// Text below the section
    void addNote(QLabel* label);

    const QList<SettingsRow*>& rows() const { return m_rows; }
    void updateShown();
    bool isShown() const;

   protected:
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void updateText();
    SettingsRow* add(SettingsRow* row);

    QPointer<QGroupBox> m_source;
    QString m_fixedTitle;
    QLabel* m_title;
    Switch* m_override = nullptr;
    QWidget* m_card;
    QVBoxLayout* m_cardLayout;
    QVBoxLayout* m_layout;
    QList<SettingsRow*> m_rows;
};

/// Arranges the widgets of a settings page in sections.
///
/// The pages are still designed as regular forms, which provide the widgets and their translations. This replaces their layout, so that
/// all of them look the same and adapt to the available space.
class SettingsForm : public QWidget {
    Q_OBJECT
   public:
    /// Takes over the page. Everything that isn't added to a section stays hidden.
    explicit SettingsForm(QWidget* page);

    SettingsSection* addSection(QGroupBox* source);
    SettingsSection* addSection(const QString& title);
    void addWidget(QWidget* widget);

    /// Only show settings containing the text. Returns whether there are any.
    bool filter(const QString& term);

   private:
    QVBoxLayout* m_layout;
    QList<SettingsSection*> m_sections;
};
