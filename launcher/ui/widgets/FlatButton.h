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

#include <QAbstractButton>
#include <cstdint>

class QMenu;

/// Self-painted button for the main window. Looks the same in every theme, only the colors are different.
class FlatButton : public QAbstractButton {
    Q_OBJECT
   public:
    enum class Kind : std::uint8_t {
        Primary,    ///< the most important action
        Secondary,  ///< has an outline
        Ghost,      ///< only has a background while hovered
        Nav,        ///< left-aligned sidebar entry
    };

    explicit FlatButton(Kind kind, QWidget* parent = nullptr);
    FlatButton(Kind kind, const QString& iconName, const QString& text = {}, QWidget* parent = nullptr);

    /// Use a UiKit icon, which is painted in the same color as the text
    void setIconName(const QString& name);
    /// Secondary text on the right side
    void setTrailingText(const QString& text);
    /// With split, the menu gets a separate section at the end of the button. Otherwise clicking anywhere opens it.
    void setMenu(QMenu* menu, bool split = false);
    QMenu* menu() const { return m_menu; }
    void setDanger(bool danger);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

   public slots:
    void showMenu();

   protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void changeEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

   private:
    QRect menuRect() const;
    bool filled() const { return m_kind == Kind::Primary; }

    Kind m_kind;
    QString m_iconName;
    QString m_trailingText;
    QMenu* m_menu = nullptr;
    bool m_split = false;
    bool m_menuHovered = false;
    bool m_danger = false;
};
