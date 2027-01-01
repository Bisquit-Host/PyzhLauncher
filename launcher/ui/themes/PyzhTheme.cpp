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

#include "PyzhTheme.h"

#include <QApplication>
#include <QIcon>
#include <QStyleHints>

#include "PyzhStyle.h"
#include "UiKit.h"
#include "rainbow.h"
#include "ui/MacWindow.h"

namespace PyzhTheme {

bool isDark(Appearance appearance)
{
    return appearance == Appearance::System ? QGuiApplication::styleHints()->colorScheme() != Qt::ColorScheme::Light
                                            : appearance == Appearance::Dark;
}

QPalette palette(bool dark)
{
    struct Scheme {
        QRgb window, base, alternate, button, text, placeholder, accent, onAccent, link, toolTip, light, dark, shadow;
    };
    static constexpr Scheme s_dark = { 0xff1e1e20, 0xff18181a, 0xff232325, 0xff2f2f32, 0xffececee, 0xff8e8e93, 0xff4fae62,
                                       0xffffffff, 0xff6cb6ff, 0xff333336, 0xff3a3a3d, 0xff101011, 0xff000000 };
    static constexpr Scheme s_light = { 0xffffffff, 0xffffffff, 0xfff5f5f7, 0xfff2f2f4, 0xff1d1d1f, 0xff737378, 0xff2f8f43,
                                        0xffffffff, 0xff0a66c2, 0xffffffff, 0xffffffff, 0xffd2d2d7, 0xff8e8e93 };
    const Scheme& s = dark ? s_dark : s_light;
    // Use the color the user picked in the system settings if there is one
    const QColor accent = MacWindow::accentColor().value_or(QColor(s.accent));
    const QColor onAccent = qGray(accent.rgb()) > 160 ? QColor(Qt::black) : QColor(s.onAccent);

    QPalette p;
    p.setColor(QPalette::Window, QColor(s.window));
    p.setColor(QPalette::WindowText, QColor(s.text));
    p.setColor(QPalette::Base, QColor(s.base));
    p.setColor(QPalette::AlternateBase, QColor(s.alternate));
    p.setColor(QPalette::ToolTipBase, QColor(s.toolTip));
    p.setColor(QPalette::ToolTipText, QColor(s.text));
    p.setColor(QPalette::Text, QColor(s.text));
    p.setColor(QPalette::Button, QColor(s.button));
    p.setColor(QPalette::ButtonText, QColor(s.text));
    p.setColor(QPalette::BrightText, QColor(0xf0, 0x60, 0x5a));
    p.setColor(QPalette::Link, QColor(s.link));
    p.setColor(QPalette::Accent, accent);
    p.setColor(QPalette::Highlight, accent);
    p.setColor(QPalette::HighlightedText, onAccent);
    p.setColor(QPalette::PlaceholderText, QColor(s.placeholder));
    p.setColor(QPalette::Light, QColor(s.light));
    p.setColor(QPalette::Midlight, QColor(s.light));
    p.setColor(QPalette::Mid, QColor(s.dark));
    p.setColor(QPalette::Dark, QColor(s.dark));
    p.setColor(QPalette::Shadow, QColor(s.shadow));

    for (const auto role : { QPalette::WindowText, QPalette::Text, QPalette::ButtonText, QPalette::Link, QPalette::PlaceholderText,
                             QPalette::Highlight, QPalette::HighlightedText, QPalette::Accent, QPalette::BrightText }) {
        p.setColor(QPalette::Disabled, role, UiKit::mix(p.color(QPalette::Active, role), QColor(s.window), 0.55));
    }
    return p;
}

LogColors logColors(const QPalette& palette)
{
    const QColor text = palette.color(QPalette::Text);
    const auto readable = [&](const QColor& color) { return UiKit::isDark(palette) ? Rainbow::tint(text, color, 0.5) : color; };

    LogColors result;
    result.background[MessageLevel::Fatal] = Qt::black;
    result.foreground[MessageLevel::Launcher] = readable(QColor("purple"));
    result.foreground[MessageLevel::Debug] = readable(QColor("green"));
    result.foreground[MessageLevel::Warning] = readable(UiKit::isDark(palette) ? QColor("orange") : QColor(0xb3, 0x6b, 0x00));
    result.foreground[MessageLevel::Error] = readable(QColor("red"));
    result.foreground[MessageLevel::Fatal] = Rainbow::tint(Qt::white, QColor("red"), 0.5);
    return result;
}

void apply(Appearance appearance)
{
    // Makes native parts match: title bars, menus and file dialogs
    auto* hints = QGuiApplication::styleHints();
    if (appearance == Appearance::System) {
        hints->unsetColorScheme();
    } else {
        hints->setColorScheme(appearance == Appearance::Dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
    }

    const bool dark = isDark(appearance);
    const auto colors = palette(dark);
    // The palette has to come first, the style takes colors from it when it's attached to existing widgets
    QApplication::setPalette(colors);
    QApplication::setStyle(new PyzhStyle());
    QApplication::setPalette(colors);
    QIcon::setThemeName(dark ? QStringLiteral("pyzh_dark") : QStringLiteral("pyzh"));
}

}  // namespace PyzhTheme
