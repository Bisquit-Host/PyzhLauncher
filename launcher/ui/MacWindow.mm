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

#include "MacWindow.h"

#include <AppKit/AppKit.h>

#include <QEvent>
#include <QGuiApplication>
#include <QMenu>
#include <QWidget>

#include "ui/themes/UiKit.h"

namespace {

constexpr const char* s_property = "_mac_unified_title_bar";

NSWindow* nativeWindow(const QWidget* widget) {
    if (!widget || !widget->testAttribute(Qt::WA_WState_Created) || !widget->internalWinId()) {
        return nil;
    }
    return [reinterpret_cast<NSView*>(widget->internalWinId()) window];
}

/// Applies the parts that Qt doesn't have an API for, whenever there's a new native window or it changed
class TitleBarHelper : public QObject {
   public:
    explicit TitleBarHelper(QWidget* window) : QObject(window), m_window(window) { window->installEventFilter(this); }

    bool eventFilter(QObject* watched, QEvent* event) override {
        switch (event->type()) {
            case QEvent::Show:
            case QEvent::WinIdChange:
            case QEvent::WindowStateChange:
            case QEvent::PaletteChange:
            case QEvent::ApplicationPaletteChange:
                update();
                break;
            default:
                break;
        }
        return QObject::eventFilter(watched, event);
    }

    void update() {
        NSWindow* window = nativeWindow(m_window);
        if (!window) {
            return;
        }
        // The window buttons have to fit the theme, which can be different from the system
        NSAppearance* appearance =
            [NSAppearance appearanceNamed:UiKit::isDark(m_window->palette()) ? NSAppearanceNameDarkAqua : NSAppearanceNameAqua];
        if (![window.appearance.name isEqualToString:appearance.name]) {
            window.appearance = appearance;
        }

        // An empty toolbar makes the title bar taller and centers the window buttons in it
        const bool fullScreen = (window.styleMask & NSWindowStyleMaskFullScreen) != 0;
        if (!window.toolbar) {
            NSToolbar* toolbar = [[[NSToolbar alloc] initWithIdentifier:@"AppBar"] autorelease];
            toolbar.displayMode = NSToolbarDisplayModeIconOnly;
            toolbar.allowsUserCustomization = NO;
            window.toolbar = toolbar;
            window.toolbarStyle = NSWindowToolbarStyleUnified;
        }
        // it would cover the content in full screen, where there are no window buttons anyway
        if (window.toolbar.visible == fullScreen) {
            window.toolbar.visible = !fullScreen;
        }
        window.titleVisibility = NSWindowTitleHidden;
        window.titlebarSeparatorStyle = NSTitlebarSeparatorStyleNone;
    }

   private:
    QWidget* m_window;
};

}  // namespace

namespace MacWindow {

bool setUnifiedTitleBar(QWidget* window) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 9, 0)
    if (QGuiApplication::platformName() != "cocoa") {
        return false;
    }
    window->setWindowFlag(Qt::ExpandedClientAreaHint);
    window->setWindowFlag(Qt::NoTitleBarBackgroundHint);
    window->setAttribute(Qt::WA_ContentsMarginsRespectsSafeArea, false);
    window->setProperty(s_property, true);
    new TitleBarHelper(window);
    return true;
#else
    Q_UNUSED(window)
    return false;
#endif
}

bool hasUnifiedTitleBar(const QWidget* window) {
    return window && window->property(s_property).toBool();
}

int titleBarHeight(const QWidget* window) {
    if (!hasUnifiedTitleBar(window)) {
        return 0;
    }
    if (NSWindow* native = nativeWindow(window); native && !window->isFullScreen()) {
        const CGFloat height = native.frame.size.height - NSMaxY(native.contentLayoutRect);
        if (height > 20 && height < 100) {
            return qRound(height);
        }
    }
    return 52;
}

int windowButtonsWidth(const QWidget* window) {
    if (!hasUnifiedTitleBar(window) || window->isFullScreen()) {
        return 0;
    }
    if (NSWindow* native = nativeWindow(window)) {
        NSButton* button = [native standardWindowButton:NSWindowZoomButton];
        if (button) {
            const NSRect frame = [button convertRect:button.bounds toView:nil];
            if (NSMaxX(frame) > 20 && NSMaxX(frame) < 160) {
                return qRound(NSMaxX(frame)) + 8;
            }
        }
    }
    return 88;
}

void titleBarDoubleClicked(QWidget* window) {
    NSWindow* native = nativeWindow(window);
    NSString* action = [[NSUserDefaults standardUserDefaults] stringForKey:@"AppleActionOnDoubleClick"];
    if ([action isEqualToString:@"Minimize"]) {
        [native performMiniaturize:nil];
    } else if (![action isEqualToString:@"None"]) {
        [native performZoom:nil];
    }
}

void setWindowMenu(QMenu* menu) {
    NSApp.windowsMenu = menu->toNSMenu();
}

void bringAllToFront() {
    [NSApp arrangeInFront:nil];
}

std::optional<QColor> accentColor() {
    NSColor* color = [[NSColor controlAccentColor] colorUsingColorSpace:[NSColorSpace sRGBColorSpace]];
    if (!color) {
        return {};
    }
    return QColor::fromRgbF(color.redComponent, color.greenComponent, color.blueComponent);
}

bool reduceMotion() {
    return [[NSWorkspace sharedWorkspace] accessibilityDisplayShouldReduceMotion];
}

bool overlayScrollBars() {
    return [NSScroller preferredScrollerStyle] == NSScrollerStyleOverlay;
}

}  // namespace MacWindow
