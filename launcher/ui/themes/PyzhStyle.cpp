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

#include "PyzhStyle.h"

#include <QAbstractItemView>
#include <QAbstractScrollArea>
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyleFactory>
#include <QStyleOption>
#include <QTimer>
#include <QToolBar>

#include "UiKit.h"
#include "ui/MacWindow.h"
#include "ui/widgets/ScrollBarFader.h"

namespace {

constexpr int s_controlHeight = 32;
constexpr const char* s_roundedArea = "_pyzh_rounded_area";
constexpr const char* s_busyPending = "_pyzh_busy_pending";

enum class Direction { Up, Down, Left, Right };

void drawChevron(QPainter* painter, const QRectF& rect, Direction direction, const QColor& color)
{
    const QPointF c = rect.center();
    const qreal s = 3.5;
    QPolygonF line;
    switch (direction) {
        case Direction::Up:
            line << c + QPointF(-s, s / 2) << c + QPointF(0, -s / 2) << c + QPointF(s, s / 2);
            break;
        case Direction::Down:
            line << c + QPointF(-s, -s / 2) << c + QPointF(0, s / 2) << c + QPointF(s, -s / 2);
            break;
        case Direction::Left:
            line << c + QPointF(s / 2, -s) << c + QPointF(-s / 2, 0) << c + QPointF(s / 2, s);
            break;
        case Direction::Right:
            line << c + QPointF(-s / 2, -s) << c + QPointF(s / 2, 0) << c + QPointF(-s / 2, s);
            break;
    }
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(QPen(color, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(Qt::NoBrush);
    painter->drawPolyline(line);
    painter->restore();
}

void drawCheck(QPainter* painter, const QRectF& rect, const QColor& color)
{
    painter->setPen(QPen(color, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter->setBrush(Qt::NoBrush);
    const QPointF points[] = { { rect.left() + rect.width() * 0.28, rect.top() + rect.height() * 0.52 },
                               { rect.left() + rect.width() * 0.44, rect.top() + rect.height() * 0.68 },
                               { rect.left() + rect.width() * 0.73, rect.top() + rect.height() * 0.35 } };
    painter->drawPolyline(points, 3);
}

/// Rounds only the outer corners of a row made up of multiple cells
QPainterPath cellPath(const QRectF& rect, QStyleOptionViewItem::ViewItemPosition position, qreal radius)
{
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);
    path.addRoundedRect(rect, radius, radius);
    const bool squareLeft = position == QStyleOptionViewItem::Middle || position == QStyleOptionViewItem::End;
    const bool squareRight = position == QStyleOptionViewItem::Middle || position == QStyleOptionViewItem::Beginning;
    if (squareLeft) {
        path.addRect(rect.adjusted(0, 0, -rect.width() / 2, 0));
    }
    if (squareRight) {
        path.addRect(rect.adjusted(rect.width() / 2, 0, 0, 0));
    }
    return path;
}

void drawFieldPanel(QPainter* painter, const QStyleOption* option, const QRect& rect)
{
    const auto c = UiKit::colors(option->palette);
    const bool enabled = option->state & QStyle::State_Enabled;
    const bool focus = enabled && (option->state & QStyle::State_HasFocus);
    const bool hover = enabled && (option->state & QStyle::State_MouseOver);
    QColor border = c.border;
    if (focus) {
        border = c.accent;
    } else if (hover) {
        border = UiKit::mix(c.border, c.text, 0.15);
    }
    UiKit::drawPanel(painter, rect, UiKit::s_radius, enabled ? option->palette.color(QPalette::Base) : c.window, border);
}

bool isComboBox(const QWidget* widget)
{
    return widget && (qobject_cast<const QComboBox*>(widget) || widget->inherits("QComboBoxListView"));
}

/// Menus only have a column for icons and check marks if at least one of the items needs it
int menuTextLeft(const QStyleOptionMenuItem* item, const QWidget* widget)
{
    if (isComboBox(widget)) {
        return item->icon.isNull() ? 10 : 36;
    }
    return item->menuHasCheckableItems || item->maxIconWidth > 0 ? 36 : 12;
}

int menuTextRight(const QStyleOptionMenuItem* item, const QWidget* widget)
{
    if (isComboBox(widget)) {
        return 32;
    }
    if (item->menuItemType == QStyleOptionMenuItem::SubMenu || item->text.contains(u'\t')) {
        return 32;
    }
    return 14;
}

}  // namespace

PyzhStyle::PyzhStyle() : HintOverrideProxyStyle(QStyleFactory::create("Fusion")), m_overlayScrollBars(MacWindow::overlayScrollBars()) {}

void PyzhStyle::polish(QWidget* widget)
{
    HintOverrideProxyStyle::polish(widget);

    if (widget->focusPolicy() == Qt::WheelFocus) {
        widget->setFocusPolicy(Qt::StrongFocus);  // scrolling over something isn't supposed to focus it
    }
    if (auto* bar = qobject_cast<QScrollBar*>(widget); bar && m_overlayScrollBars) {
        if (!ScrollBarFader::of(bar)) {
            new ScrollBarFader(bar);
        }
        bar->setAttribute(Qt::WA_OpaquePaintEvent, false);
    }
    if (auto* view = qobject_cast<QAbstractItemView*>(widget)) {
        // Selected rows are tinted instead of being filled with the accent color. Doing this through the palette covers all delegates.
        const auto app = QApplication::palette();
        const auto subtle = UiKit::mix(UiKit::colors(app).group, app.color(QPalette::Accent), UiKit::isDark(app) ? 0.30 : 0.16);
        QPalette palette;
        palette.setColor(QPalette::Highlight, subtle);
        palette.setColor(QPalette::HighlightedText, app.color(QPalette::Text));
        view->setPalette(palette);
    }
    if (auto* area = qobject_cast<QAbstractScrollArea*>(widget)) {
        // Let the frame paint the background, otherwise the viewport's square corners would stick out of it
        if (qobject_cast<QHeaderView*>(area)) {
            area->viewport()->setAutoFillBackground(false);
        }
        if (!qobject_cast<QScrollArea*>(area) && area->frameShape() == QFrame::StyledPanel && area->viewport() &&
            area->viewport()->autoFillBackground()) {
            area->viewport()->setAutoFillBackground(false);
            area->setProperty(s_roundedArea, true);
        } else if (qobject_cast<QAbstractItemView*>(area) && area->frameShape() == QFrame::NoFrame && !area->inherits("QHeaderView")) {
            // Blend in with the window. Only an opaque viewport can reuse its pixels while scrolling, everything is painted again otherwise.
            bool onWindow = true;
            for (const auto* parent = area->parentWidget(); parent && onWindow; parent = parent->parentWidget()) {
                onWindow = !parent->inherits("SidebarPane");
            }
            area->viewport()->setAutoFillBackground(onWindow);
            area->viewport()->setBackgroundRole(QPalette::Window);
        }
    }
    if (qobject_cast<QMenu*>(widget) || widget->inherits("QComboBoxPrivateContainer")) {
        widget->setWindowFlag(Qt::FramelessWindowHint);
        widget->setWindowFlag(Qt::NoDropShadowWindowHint, false);
        widget->setAttribute(Qt::WA_TranslucentBackground);
    }
    if (qobject_cast<QAbstractButton*>(widget) || qobject_cast<QComboBox*>(widget) || qobject_cast<QLineEdit*>(widget) ||
        widget->inherits("QAbstractSpinBox") || widget->inherits("QTabBar") || widget->inherits("QHeaderView")) {
        widget->setAttribute(Qt::WA_Hover);
    }
}

void PyzhStyle::unpolish(QWidget* widget)
{
    if (auto* view = qobject_cast<QAbstractItemView*>(widget)) {
        view->setPalette(QPalette());
    }
    if (auto* area = qobject_cast<QAbstractScrollArea*>(widget); area && area->property(s_roundedArea).toBool()) {
        area->viewport()->setAutoFillBackground(true);
        area->setProperty(s_roundedArea, QVariant());
    }
    if (qobject_cast<QMenu*>(widget) || widget->inherits("QComboBoxPrivateContainer")) {
        widget->setAttribute(Qt::WA_TranslucentBackground, false);
    }
    HintOverrideProxyStyle::unpolish(widget);
}

int PyzhStyle::pixelMetric(PixelMetric metric, const QStyleOption* option, const QWidget* widget) const
{
    switch (metric) {
        case PM_ScrollBarExtent:
            return 12;
        case PM_ScrollBarSliderMin:
            return 36;
        case PM_ScrollView_ScrollBarSpacing:
            return 0;
        case PM_ScrollView_ScrollBarOverlap:
            return m_overlayScrollBars ? pixelMetric(PM_ScrollBarExtent, option, widget) : 0;
        case PM_IndicatorWidth:
        case PM_IndicatorHeight:
        case PM_ExclusiveIndicatorWidth:
        case PM_ExclusiveIndicatorHeight:
            return 18;
        case PM_CheckBoxLabelSpacing:
        case PM_RadioButtonLabelSpacing:
            return 8;
        case PM_LayoutHorizontalSpacing:
        case PM_LayoutVerticalSpacing:
            return 8;
        case PM_LayoutLeftMargin:
        case PM_LayoutTopMargin:
        case PM_LayoutRightMargin:
        case PM_LayoutBottomMargin:
            return 12;
        case PM_MenuHMargin:
        case PM_MenuVMargin:
            return 5;
        case PM_MenuPanelWidth:
            return 1;
        case PM_FocusFrameHMargin:
            return 6;
        case PM_ButtonShiftHorizontal:
        case PM_ButtonShiftVertical:
            return 0;
        case PM_SplitterWidth:
            return 8;
        case PM_TabBarTabHSpace:
            return 28;
        case PM_TabBarTabVSpace:
            return 22;  // includes the space below the tabs
        case PM_TabBarBaseOverlap:
        case PM_TabBarTabShiftVertical:
        case PM_TabBarTabShiftHorizontal:
            return 0;
        case PM_SliderThickness:
        case PM_SliderControlThickness:
        case PM_SliderLength:
            return 18;
        case PM_ToolTipLabelFrameWidth:
            return 6;
        case PM_ToolBarItemSpacing:
        case PM_ToolBarItemMargin:
        case PM_ToolBarFrameWidth:
        case PM_ToolBarExtensionExtent:
            return 0;
        default:
            return HintOverrideProxyStyle::pixelMetric(metric, option, widget);
    }
}

int PyzhStyle::styleHint(StyleHint hint, const QStyleOption* option, const QWidget* widget, QStyleHintReturn* returnData) const
{
    switch (hint) {
        case SH_ScrollBar_Transient:
        case SH_TitleBar_NoBorder:
            return 0;
        case SH_Menu_MouseTracking:
        case SH_MenuBar_MouseTracking:
        case SH_ComboBox_ListMouseTracking:
            return 1;
        case SH_ItemView_ScrollMode:
            return QAbstractItemView::ScrollPerPixel;
        case SH_TabBar_Alignment:
            return Qt::AlignHCenter;
        case SH_ComboBox_PopupFrameStyle:
            return static_cast<int>(QFrame::StyledPanel) | static_cast<int>(QFrame::Plain);
        case SH_ItemView_ShowDecorationSelected:
            return 1;
        default:
            break;
    }
    return HintOverrideProxyStyle::styleHint(hint, option, widget, returnData);
}

QSize PyzhStyle::sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& contents, const QWidget* widget) const
{
    QSize size = HintOverrideProxyStyle::sizeFromContents(type, option, contents, widget);
    switch (type) {
        case CT_PushButton:
            if (const auto* button = qstyleoption_cast<const QStyleOptionButton*>(option)) {
                size.setHeight(qMax(contents.height() + 8, s_controlHeight));
                size.setWidth(button->text.isEmpty() ? qMax(size.width(), size.height()) : qMax(contents.width() + 28, 74));
            }
            break;
        case CT_ToolButton:
            size = contents + QSize(12, 10);
            if (!(option->state & State_AutoRaise)) {
                size.setHeight(qMax(size.height(), s_controlHeight));
            }
            if (const auto* button = qstyleoption_cast<const QStyleOptionToolButton*>(option)) {
                if (button->features & QStyleOptionToolButton::MenuButtonPopup) {
                    size.rwidth() += 20;
                } else if (button->features & QStyleOptionToolButton::HasMenu) {
                    size.rwidth() += 12;
                }
            }
            break;
        case CT_LineEdit:
        case CT_ComboBox:
        case CT_SpinBox:
            size.setHeight(qMax(size.height(), s_controlHeight));
            if (type != CT_LineEdit) {
                size.rwidth() += 16;
            }
            break;
        case CT_ItemViewItem:
            size.setHeight(qMax(size.height() + 8, 32));
            break;
        case CT_HeaderSection:
            size.setHeight(qMax(size.height(), s_controlHeight));
            break;
        case CT_MenuItem:
            if (const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option)) {
                if (item->menuItemType == QStyleOptionMenuItem::Separator) {
                    size.setHeight(item->text.isEmpty() ? 9 : 28);
                } else {
                    size.setHeight(qMax(contents.height() + 10, 29));
                    size.setWidth(menuTextLeft(item, widget) + contents.width() + menuTextRight(item, widget));
                }
            }
            break;
        case CT_MenuBarItem:
            size = contents + QSize(18, 10);
            break;
        default:
            break;
    }
    return size;
}

QRect PyzhStyle::subElementRect(SubElement element, const QStyleOption* option, const QWidget* widget) const
{
    const QRect rect = HintOverrideProxyStyle::subElementRect(element, option, widget);
    switch (element) {
        case SE_LineEditContents:
            // not for the ones that are part of combo or spin boxes
            if (const auto* frame = qstyleoption_cast<const QStyleOptionFrame*>(option); frame && frame->lineWidth > 0) {
                return rect.adjusted(6, 0, -6, 0);
            }
            break;
        default:
            break;
    }
    return rect;
}

QRect PyzhStyle::subControlRect(ComplexControl control, const QStyleOptionComplex* option, SubControl sub, const QWidget* widget) const
{
    if (control == CC_ComboBox) {
        const QRect r = option->rect;
        switch (sub) {
            case SC_ComboBoxArrow:
                return visualRect(option->direction, r, QRect(r.right() - 27, r.top(), 28, r.height()));
            case SC_ComboBoxEditField:
                return visualRect(option->direction, r, r.adjusted(9, 2, -28, -2));
            default:
                break;
        }
    } else if (control == CC_SpinBox) {
        const QRect r = option->rect;
        const auto* spin = qstyleoption_cast<const QStyleOptionSpinBox*>(option);
        const int width = spin && spin->buttonSymbols == QAbstractSpinBox::NoButtons ? 0 : 24;
        const int half = r.height() / 2;
        switch (sub) {
            case SC_SpinBoxUp:
                return visualRect(option->direction, r, QRect(r.right() - width, r.top() + 2, width, half - 2));
            case SC_SpinBoxDown:
                return visualRect(option->direction, r, QRect(r.right() - width, r.top() + half, width, half - 2));
            case SC_SpinBoxEditField:
                return visualRect(option->direction, r, r.adjusted(7, 2, -width - 2, -2));
            case SC_SpinBoxFrame:
                return r;
            default:
                break;
        }
    } else if (control == CC_ScrollBar) {
        const auto* bar = qstyleoption_cast<const QStyleOptionSlider*>(option);
        if (bar) {
            // no arrow buttons, so the groove takes up everything
            const bool horizontal = bar->orientation == Qt::Horizontal;
            const int length = horizontal ? bar->rect.width() : bar->rect.height();
            const qint64 range = static_cast<qint64>(bar->maximum) - bar->minimum;
            int slider = length;
            if (range > 0) {
                slider = static_cast<int>(static_cast<qint64>(length) * bar->pageStep / (range + bar->pageStep));
                slider = qBound(qMin(36, length), slider, length);
            }
            const int start = sliderPositionFromValue(bar->minimum, bar->maximum, bar->sliderPosition, length - slider, bar->upsideDown);
            const auto make = [&](int from, int size) {
                return visualRect(bar->direction, bar->rect,
                                  horizontal ? QRect(bar->rect.left() + from, bar->rect.top(), size, bar->rect.height())
                                             : QRect(bar->rect.left(), bar->rect.top() + from, bar->rect.width(), size));
            };
            switch (sub) {
                case SC_ScrollBarAddLine:
                case SC_ScrollBarSubLine:
                    return {};
                case SC_ScrollBarSubPage:
                    return make(0, start);
                case SC_ScrollBarAddPage:
                    return make(start + slider, length - start - slider);
                case SC_ScrollBarGroove:
                    return bar->rect;
                case SC_ScrollBarSlider:
                    return make(start, slider);
                default:
                    break;
            }
        }
    }
    return HintOverrideProxyStyle::subControlRect(control, option, sub, widget);
}

QIcon PyzhStyle::standardIcon(StandardPixmap icon, const QStyleOption* option, const QWidget* widget) const
{
    switch (icon) {
        case SP_CommandLink:
            return UiKit::icon(QStringLiteral("chevron-right"));
        case SP_LineEditClearButton:
            return UiKit::icon(QStringLiteral("close"));
        case SP_MessageBoxInformation:
            return UiKit::icon(QStringLiteral("about"), QApplication::palette().color(QPalette::Accent));
        case SP_MessageBoxQuestion:
            return UiKit::icon(QStringLiteral("help"), QApplication::palette().color(QPalette::Accent));
        case SP_MessageBoxWarning:
            return UiKit::icon(QStringLiteral("crash"), QColor(0xe0, 0xa5, 0x2e));
        case SP_MessageBoxCritical:
            return UiKit::icon(QStringLiteral("crash"), UiKit::colors(QApplication::palette()).danger);
        default:
            return HintOverrideProxyStyle::standardIcon(icon, option, widget);
    }
}

void PyzhStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const
{
    const auto c = UiKit::colors(option->palette);
    const bool enabled = option->state & State_Enabled;
    const bool hover = enabled && (option->state & State_MouseOver);
    const bool pressed = enabled && (option->state & (State_Sunken | State_On));

    switch (element) {
        case PE_PanelButtonCommand: {
            const auto* button = qstyleoption_cast<const QStyleOptionButton*>(option);
            const auto features = button ? button->features : QStyleOptionButton::ButtonFeatures();
            if ((features & QStyleOptionButton::Flat) && !hover && !pressed) {
                return;
            }
            const bool primary = enabled && (features & QStyleOptionButton::DefaultButton);
            QColor fill = c.surface;
            QColor border;
            if (primary) {
                fill = c.accent;
                if (pressed) {
                    fill = UiKit::mix(fill, Qt::black, 0.12);
                } else if (hover) {
                    fill = UiKit::mix(fill, Qt::white, 0.10);
                }
            } else if (pressed) {
                fill = c.surfacePress;
            } else if (hover || (option->state & State_On)) {
                fill = c.surfaceHover;
            } else if (!enabled) {
                fill = c.window;
            }
            if (option->state & State_On) {
                border = c.accent;
            }
            UiKit::drawPanel(painter, option->rect, UiKit::s_radius, fill, border);
            return;
        }
        case PE_PanelButtonTool:
        case PE_IndicatorButtonDropDown: {
            if (pressed || hover) {
                UiKit::drawPanel(painter, option->rect, UiKit::s_radius, UiKit::withAlpha(c.text, pressed ? 0.12 : 0.07));
            }
            return;
        }
        case PE_FrameDefaultButton:
        case PE_FrameTabBarBase:
        case PE_FrameTabWidget:
        case PE_FrameStatusBarItem:
        case PE_FrameButtonTool:
        case PE_IndicatorToolBarHandle:
        case PE_PanelItemViewRow:  // no alternating rows, selection is painted per item
            return;
        case PE_FrameFocusRect: {
            const auto* focus = qstyleoption_cast<const QStyleOptionFocusRect*>(option);
            // The tint is enough for selected items
            const bool selectedItem = qobject_cast<const QAbstractItemView*>(widget) && focus && (focus->state & State_Selected);
            if ((option->state & State_KeyboardFocusChange) && !selectedItem) {
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing);
                painter->setPen(QPen(UiKit::withAlpha(c.accent, 0.8), 1.5));
                painter->setBrush(Qt::NoBrush);
                painter->drawRoundedRect(QRectF(option->rect).adjusted(0.75, 0.75, -0.75, -0.75), 5, 5);
                painter->restore();
            }
            return;
        }
        case PE_PanelLineEdit: {
            const auto* frame = qstyleoption_cast<const QStyleOptionFrame*>(option);
            if (frame && frame->lineWidth > 0) {
                drawFieldPanel(painter, option, option->rect);
            }
            return;
        }
        case PE_FrameLineEdit:
            return;
        case PE_Frame: {
            if (qobject_cast<const QScrollArea*>(widget)) {
                return;  // these contain whole pages, a frame around them is just noise
            }
            if (widget && widget->inherits("QComboBoxPrivateContainer")) {
                proxy()->drawPrimitive(PE_PanelMenu, option, painter, widget);
                return;
            }
            if (qobject_cast<const QAbstractItemView*>(widget)) {
                // lists look like the groups in settings
                UiKit::drawPanel(painter, option->rect, 8, c.group, c.dark ? QColor() : c.border);
                return;
            }
            const bool ownsBackground = widget && widget->property(s_roundedArea).toBool();
            UiKit::drawPanel(painter, option->rect, UiKit::s_radius, ownsBackground ? option->palette.color(QPalette::Base) : QColor(),
                             c.border);
            return;
        }
        case PE_FrameGroupBox: {
            const auto* frame = qstyleoption_cast<const QStyleOptionFrame*>(option);
            if (frame && (frame->features & QStyleOptionFrame::Flat)) {
                return;
            }
            UiKit::drawPanel(painter, option->rect, 10, UiKit::mix(c.window, c.surface, 0.5), c.border);
            return;
        }
        case PE_IndicatorCheckBox:
        case PE_IndicatorItemViewItemCheck:
        case PE_IndicatorRadioButton: {
            const bool on = option->state & State_On;
            const bool partial = option->state & State_NoChange;
            const bool radio = element == PE_IndicatorRadioButton;
            QRectF r(option->rect);
            const qreal side = qMin(r.width(), r.height()) - 2;
            r = QRectF(r.center().x() - side / 2, r.center().y() - side / 2, side, side);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            if (!enabled) {
                painter->setOpacity(0.45);
            }
            const qreal radius = radio ? side / 2 : 4.5;
            if (on || partial) {
                painter->setPen(Qt::NoPen);
                painter->setBrush(c.accent);
                painter->drawRoundedRect(r, radius, radius);
                if (radio) {
                    painter->setBrush(c.onAccent);
                    painter->drawEllipse(r.center(), side * 0.2, side * 0.2);
                } else if (partial) {
                    painter->setBrush(c.onAccent);
                    painter->drawRoundedRect(QRectF(r.left() + side * 0.25, r.center().y() - 1, side * 0.5, 2), 1, 1);
                } else {
                    drawCheck(painter, r, c.onAccent);
                }
            } else {
                painter->setPen(QPen(hover ? c.accent : UiKit::mix(c.border, c.text, 0.25), 1.4));
                painter->setBrush(option->palette.color(QPalette::Base));
                painter->drawRoundedRect(r.adjusted(0.7, 0.7, -0.7, -0.7), radius, radius);
            }
            painter->restore();
            return;
        }
        case PE_PanelItemViewItem: {
            const auto* item = qstyleoption_cast<const QStyleOptionViewItem*>(option);
            if (!item) {
                return;
            }
            const bool selected = item->state & State_Selected;
            if (item->backgroundBrush.style() != Qt::NoBrush) {
                painter->fillRect(item->rect, item->backgroundBrush);
            }
            if (selected || hover) {
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing);
                painter->fillPath(cellPath(QRectF(item->rect).adjusted(0, 1, 0, -1), item->viewItemPosition, 6),
                                  selected ? item->palette.color(QPalette::Highlight) : UiKit::withAlpha(c.text, 0.055));
                painter->restore();
            }
            return;
        }
        case PE_PanelMenu:
        case PE_FrameMenu:
            if (element == PE_PanelMenu || !qobject_cast<const QMenu*>(widget)) {
                painter->save();
                painter->setCompositionMode(QPainter::CompositionMode_Source);
                painter->fillRect(option->rect, Qt::transparent);
                painter->restore();
                UiKit::drawPanel(painter, option->rect, 9, c.surface, c.border);
            }
            return;
        case PE_PanelTipLabel:
            painter->fillRect(option->rect, option->palette.color(QPalette::ToolTipBase));
            painter->setPen(c.border);
            painter->drawRect(option->rect.adjusted(0, 0, -1, -1));
            return;
        case PE_IndicatorArrowUp:
            drawChevron(painter, option->rect, Direction::Up, enabled ? c.muted : c.border);
            return;
        case PE_IndicatorArrowDown:
            drawChevron(painter, option->rect, Direction::Down, enabled ? c.muted : c.border);
            return;
        case PE_IndicatorArrowLeft:
            drawChevron(painter, option->rect, Direction::Left, enabled ? c.muted : c.border);
            return;
        case PE_IndicatorArrowRight:
            drawChevron(painter, option->rect, Direction::Right, enabled ? c.muted : c.border);
            return;
        case PE_IndicatorHeaderArrow: {
            const auto* header = qstyleoption_cast<const QStyleOptionHeader*>(option);
            if (header && header->sortIndicator != QStyleOptionHeader::None) {
                drawChevron(painter, option->rect, header->sortIndicator == QStyleOptionHeader::SortUp ? Direction::Up : Direction::Down,
                            c.muted);
            }
            return;
        }
        case PE_IndicatorBranch:
            if (option->state & State_Children) {
                const bool right = option->direction == Qt::LeftToRight;
                drawChevron(painter, option->rect,
                            option->state & State_Open ? Direction::Down : (right ? Direction::Right : Direction::Left), c.muted);
            }
            return;
        case PE_IndicatorToolBarSeparator: {
            const QRect r = option->rect;
            painter->setPen(c.border);
            if (option->state & State_Horizontal) {
                painter->drawLine(r.center().x(), r.top() + 6, r.center().x(), r.bottom() - 6);
            } else {
                painter->drawLine(r.left() + 6, r.center().y(), r.right() - 6, r.center().y());
            }
            return;
        }
        default:
            HintOverrideProxyStyle::drawPrimitive(element, option, painter, widget);
    }
}

void PyzhStyle::drawControl(ControlElement element, const QStyleOption* option, QPainter* painter, const QWidget* widget) const
{
    const auto c = UiKit::colors(option->palette);
    const bool enabled = option->state & State_Enabled;
    const bool selected = option->state & State_Selected;
    const bool hover = enabled && (option->state & State_MouseOver);

    switch (element) {
        case CE_PushButtonLabel:
            if (const auto* button = qstyleoption_cast<const QStyleOptionButton*>(option)) {
                QStyleOptionButton label(*button);
                if (enabled && (label.features & QStyleOptionButton::DefaultButton)) {
                    label.palette.setColor(QPalette::ButtonText, c.onAccent);
                }
                HintOverrideProxyStyle::drawControl(element, &label, painter, widget);
            }
            return;
        case CE_MenuItem:
            drawMenuItem(option, painter, widget);
            return;
        case CE_MenuEmptyArea:
        case CE_ToolBar:
        case CE_HeaderEmptyArea:
        case CE_SizeGrip:
            return;
        case CE_MenuBarEmptyArea:
            painter->fillRect(option->rect, c.window);
            return;
        case CE_MenuBarItem:
            if (const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option)) {
                painter->fillRect(option->rect, c.window);
                if (selected) {
                    UiKit::drawPanel(painter, option->rect.adjusted(1, 2, -1, -2), 6, UiKit::withAlpha(c.text, 0.09));
                }
                proxy()->drawItemText(painter, option->rect, Qt::AlignCenter | Qt::TextShowMnemonic | Qt::TextSingleLine, option->palette,
                                      enabled, item->text, QPalette::WindowText);
            }
            return;
        case CE_ProgressBarGroove: {
            QRectF r(option->rect);
            const qreal height = qMin<qreal>(r.height(), 6);
            r = QRectF(r.left(), r.center().y() - height / 2, r.width(), height);
            UiKit::drawPanel(painter, r, height / 2, UiKit::withAlpha(c.text, 0.12));
            return;
        }
        case CE_ProgressBarContents:
            if (const auto* bar = qstyleoption_cast<const QStyleOptionProgressBar*>(option)) {
                QRectF r(option->rect);
                const qreal height = qMin<qreal>(r.height(), 6);
                r = QRectF(r.left(), r.center().y() - height / 2, r.width(), height);
                if (bar->maximum <= bar->minimum) {
                    // Busy. The position comes from the time, each frame requests the next one.
                    const qreal phase = static_cast<qreal>(QDateTime::currentMSecsSinceEpoch() % 1400) / 1400.0;
                    const qreal width = r.width() * 0.3;
                    r = QRectF(r.left() + (r.width() + width) * phase - width, r.top(), width, r.height()).intersected(r);
                    if (widget && !widget->property(s_busyPending).toBool()) {
                        auto* target = const_cast<QWidget*>(widget);
                        target->setProperty(s_busyPending, true);
                        QTimer::singleShot(33, target, [target] {
                            target->setProperty(s_busyPending, false);
                            target->update();
                        });
                    }
                } else {
                    const qreal progress = static_cast<qreal>(static_cast<qint64>(bar->progress) - bar->minimum) /
                                           static_cast<qreal>(static_cast<qint64>(bar->maximum) - bar->minimum);
                    const qreal width = r.width() * qBound(0.0, progress, 1.0);
                    if (width < 1) {
                        return;
                    }
                    if (bar->invertedAppearance != (bar->direction == Qt::RightToLeft)) {
                        r.setLeft(r.right() - width);
                    } else {
                        r.setWidth(width);
                    }
                }
                UiKit::drawPanel(painter, r, qMin(height, r.width()) / 2, c.accent);
            }
            return;
        case CE_ProgressBarLabel:
            return;  // doesn't fit on the thin bar, SE_ProgressBarLabel places the text next to it if needed
        case CE_TabBarTabShape:
            if (const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(option)) {
                // Segmented control: one background for all tabs, with the selected one raised
                auto position = QStyleOptionViewItem::OnlyOne;
                switch (tab->position) {
                    case QStyleOptionTab::Beginning:
                        position = QStyleOptionViewItem::Beginning;
                        break;
                    case QStyleOptionTab::Middle:
                        position = QStyleOptionViewItem::Middle;
                        break;
                    case QStyleOptionTab::End:
                        position = QStyleOptionViewItem::End;
                        break;
                    default:
                        break;
                }
                const QRectF r = QRectF(option->rect).adjusted(0, 0, 0, -8);
                painter->save();
                painter->setRenderHint(QPainter::Antialiasing);
                painter->fillPath(cellPath(r, position, 7), UiKit::mix(c.window, c.text, c.dark ? 0.07 : 0.06));
                painter->restore();
                if (selected) {
                    UiKit::drawPanel(painter, r.adjusted(2, 2, -2, -2), 5, c.dark ? UiKit::mix(c.window, c.text, 0.24) : QColor(Qt::white),
                                     c.dark ? QColor() : UiKit::withAlpha(Qt::black, 0.08));
                }
            }
            return;
        case CE_TabBarTabLabel:
            if (const auto* tab = qstyleoption_cast<const QStyleOptionTab*>(option)) {
                // painted here because the default doesn't know about the space below the tabs
                proxy()->drawItemText(painter, option->rect.adjusted(0, 0, 0, -8),
                                      Qt::AlignCenter | Qt::TextShowMnemonic | Qt::TextHideMnemonic, option->palette, enabled, tab->text,
                                      QPalette::WindowText);
            }
            return;
        case CE_HeaderSection:
            painter->setPen(c.border);
            painter->drawLine(option->rect.bottomLeft(), option->rect.bottomRight());
            return;
        case CE_HeaderLabel:
            if (const auto* header = qstyleoption_cast<const QStyleOptionHeader*>(option)) {
                QStyleOptionHeaderV2 label;
                if (const auto* v2 = qstyleoption_cast<const QStyleOptionHeaderV2*>(option)) {
                    label = *v2;
                } else {
                    label.QStyleOptionHeader::operator=(*header);
                }
                label.palette.setColor(QPalette::ButtonText, c.muted);
                label.rect = visualRect(label.direction, label.rect, label.rect.adjusted(6, 0, 0, 0));
                label.state &= ~State_On;  // Fusion makes the header of the selected column bold
                HintOverrideProxyStyle::drawControl(element, &label, painter, widget);
            }
            return;
        case CE_Splitter:
            if (hover) {
                const QPointF center = QRectF(option->rect).center();
                const bool horizontal = option->state & State_Horizontal;
                const QSizeF handle = horizontal ? QSizeF(3, 36) : QSizeF(36, 3);
                UiKit::drawPanel(painter, QRectF(center - QPointF(handle.width() / 2, handle.height() / 2), handle), 1.5,
                                 UiKit::withAlpha(c.text, 0.25));
            }
            return;
        default:
            HintOverrideProxyStyle::drawControl(element, option, painter, widget);
    }
}

void PyzhStyle::drawMenuItem(const QStyleOption* option, QPainter* painter, const QWidget* widget) const
{
    const auto* item = qstyleoption_cast<const QStyleOptionMenuItem*>(option);
    if (!item) {
        return;
    }
    const auto c = UiKit::colors(option->palette);
    const bool enabled = item->state & State_Enabled;
    const bool active = enabled && (item->state & State_Selected);
    const bool ltr = item->direction == Qt::LeftToRight;
    const QRect r = item->rect;

    if (item->menuItemType == QStyleOptionMenuItem::Separator) {
        if (item->text.isEmpty()) {
            painter->setPen(c.border);
            painter->drawLine(r.left() + 8, r.center().y(), r.right() - 8, r.center().y());
        } else {
            QFont font = item->font;
            font.setBold(true);
            painter->setFont(font);
            painter->setPen(c.muted);
            painter->drawText(r.adjusted(12, 0, -12, 0), Qt::AlignVCenter | (ltr ? Qt::AlignLeft : Qt::AlignRight), item->text);
        }
        return;
    }

    if (active) {
        UiKit::drawPanel(painter, r, 6, UiKit::withAlpha(c.text, 0.09));
    }

    const int left = menuTextLeft(item, widget);
    const int right = menuTextRight(item, widget);
    const QRect iconRect = visualRect(item->direction, r, QRect(r.left() + 10, r.top() + (r.height() - 16) / 2, 16, 16));
    const bool checked = item->checkType != QStyleOptionMenuItem::NotCheckable && item->checked;
    if (checked) {
        // Combo boxes have it at the end, so that the text is where it is while the popup is closed
        const QRect end = visualRect(item->direction, r, QRect(r.right() - 25, iconRect.top(), 16, 16));
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        drawCheck(painter, QRectF(isComboBox(widget) ? end : iconRect).adjusted(-1, -1, 1, 1), c.accent);
        painter->restore();
    }
    if (!item->icon.isNull() && (!checked || isComboBox(widget))) {
        item->icon.paint(painter, iconRect, Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
    }

    const auto parts = item->text.split('\t');
    int flags = Qt::AlignVCenter | Qt::TextShowMnemonic | Qt::TextSingleLine | Qt::TextDontClip;
    if (!proxy()->styleHint(SH_UnderlineShortcut, option, widget, nullptr)) {
        flags |= Qt::TextHideMnemonic;
    }
    const QRect textRect = visualRect(item->direction, r, r.adjusted(left, 0, -right, 0));
    painter->setFont(item->font);
    // the palette's current text color may be the one for disabled widgets already
    painter->setPen(enabled ? c.text : UiKit::mix(option->palette.color(QPalette::Active, QPalette::WindowText), c.window, 0.55));
    const QString text =
        isComboBox(widget) ? QFontMetrics(item->font).elidedText(parts.first(), Qt::ElideRight, textRect.width() + 1) : parts.first();
    painter->drawText(textRect, flags | (ltr ? Qt::AlignLeft : Qt::AlignRight), text);
    if (item->menuItemType == QStyleOptionMenuItem::SubMenu) {
        const QRect arrow = visualRect(item->direction, r, QRect(r.right() - 22, r.top(), 16, r.height()));
        drawChevron(painter, arrow, ltr ? Direction::Right : Direction::Left, c.muted);
    } else if (parts.size() > 1) {
        painter->setPen(UiKit::mix(c.muted, c.window, 0.2));
        const QRect shortcut = visualRect(item->direction, r, r.adjusted(left, 0, -12, 0));
        painter->drawText(shortcut, flags | (ltr ? Qt::AlignRight : Qt::AlignLeft), parts.at(1));
    }
}

void PyzhStyle::drawComboBox(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const
{
    const auto* combo = qstyleoption_cast<const QStyleOptionComboBox*>(option);
    if (!combo) {
        return;
    }
    const auto c = UiKit::colors(option->palette);
    if (combo->frame) {
        if (combo->editable) {
            drawFieldPanel(painter, option, option->rect);
        } else {
            const bool enabled = option->state & State_Enabled;
            const bool active = enabled && (option->state & (State_MouseOver | State_On));
            const bool focus = enabled && (option->state & State_HasFocus) && (option->state & State_KeyboardFocusChange);
            UiKit::drawPanel(painter, option->rect, UiKit::s_radius, enabled ? (active ? c.surfaceHover : c.surface) : c.window,
                             focus ? c.accent : QColor());
        }
    }
    drawChevron(painter, proxy()->subControlRect(CC_ComboBox, option, SC_ComboBoxArrow, widget), Direction::Down,
                option->state & State_Enabled ? c.muted : c.border);
}

void PyzhStyle::drawSpinBox(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const
{
    const auto* spin = qstyleoption_cast<const QStyleOptionSpinBox*>(option);
    if (!spin) {
        return;
    }
    const auto c = UiKit::colors(option->palette);
    if (spin->frame) {
        drawFieldPanel(painter, option, option->rect);
    }
    if (spin->buttonSymbols == QAbstractSpinBox::NoButtons) {
        return;
    }
    const auto button = [&](SubControl sub, QAbstractSpinBox::StepEnabledFlag flag, Direction direction) {
        const bool enabled = (option->state & State_Enabled) && (spin->stepEnabled & flag);
        const bool hover = enabled && option->activeSubControls == sub;
        drawChevron(painter, proxy()->subControlRect(CC_SpinBox, option, sub, widget), direction,
                    enabled ? (hover ? c.text : c.muted) : c.border);
    };
    button(SC_SpinBoxUp, QAbstractSpinBox::StepUpEnabled, Direction::Up);
    button(SC_SpinBoxDown, QAbstractSpinBox::StepDownEnabled, Direction::Down);
}

void PyzhStyle::drawScrollBar(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const
{
    const auto* bar = qstyleoption_cast<const QStyleOptionSlider*>(option);
    if (!bar || bar->maximum <= bar->minimum) {
        return;
    }
    const auto c = UiKit::colors(option->palette);
    const auto* fader = ScrollBarFader::of(widget);
    const qreal opacity = m_overlayScrollBars && fader ? fader->opacity() : 1;
    if (opacity <= 0) {
        return;
    }
    const bool active = option->state & (State_MouseOver | State_Sunken);
    const qreal thickness = active ? 8 : 6;
    QRectF r(proxy()->subControlRect(CC_ScrollBar, option, SC_ScrollBarSlider, widget));
    if (bar->orientation == Qt::Horizontal) {
        r = QRectF(r.left() + 2, r.center().y() - thickness / 2, r.width() - 4, thickness);
    } else {
        r = QRectF(r.center().x() - thickness / 2, r.top() + 2, thickness, r.height() - 4);
    }
    // on top of the content it needs a bit more contrast
    const qreal alpha = (option->state & State_Sunken ? 0.45 : (active ? 0.38 : 0.20)) + (m_overlayScrollBars ? 0.12 : 0);
    UiKit::drawPanel(painter, r, thickness / 2, UiKit::withAlpha(c.text, alpha * opacity));
}

void PyzhStyle::drawSlider(const QStyleOptionComplex* option, QPainter* painter, const QWidget* widget) const
{
    const auto* slider = qstyleoption_cast<const QStyleOptionSlider*>(option);
    if (!slider) {
        return;
    }
    const auto c = UiKit::colors(option->palette);
    const bool enabled = option->state & State_Enabled;
    const bool horizontal = slider->orientation == Qt::Horizontal;
    const QRectF groove(proxy()->subControlRect(CC_Slider, option, SC_SliderGroove, widget));
    const QRectF handle(proxy()->subControlRect(CC_Slider, option, SC_SliderHandle, widget));
    if (option->subControls & SC_SliderTickmarks) {
        QStyleOptionSlider ticks(*slider);
        ticks.subControls = SC_SliderTickmarks;
        HintOverrideProxyStyle::drawComplexControl(CC_Slider, &ticks, painter, widget);
    }

    const QRectF track = horizontal ? QRectF(groove.left(), handle.center().y() - 2, groove.width(), 4)
                                    : QRectF(handle.center().x() - 2, groove.top(), 4, groove.height());
    UiKit::drawPanel(painter, track, 2, UiKit::withAlpha(c.text, 0.15));
    QRectF filled = track;
    if (horizontal) {
        slider->upsideDown ? filled.setLeft(handle.center().x()) : filled.setRight(handle.center().x());
    } else {
        slider->upsideDown ? filled.setTop(handle.center().y()) : filled.setBottom(handle.center().y());
    }
    const QColor accent = enabled ? c.accent : c.muted;
    UiKit::drawPanel(painter, filled, 2, accent);
    const qreal side = option->state & State_MouseOver ? 16 : 14;
    UiKit::drawPanel(painter, QRectF(handle.center() - QPointF(side / 2, side / 2), QSizeF(side, side)), side / 2, accent);
}

void PyzhStyle::drawComplexControl(ComplexControl control,
                                   const QStyleOptionComplex* option,
                                   QPainter* painter,
                                   const QWidget* widget) const
{
    switch (control) {
        case CC_ComboBox:
            drawComboBox(option, painter, widget);
            return;
        case CC_SpinBox:
            drawSpinBox(option, painter, widget);
            return;
        case CC_ScrollBar:
            drawScrollBar(option, painter, widget);
            return;
        case CC_Slider:
            drawSlider(option, painter, widget);
            return;
        case CC_ToolButton:
            if (const auto* button = qstyleoption_cast<const QStyleOptionToolButton*>(option)) {
                // One background for both halves of split buttons
                const bool split = button->features & QStyleOptionToolButton::MenuButtonPopup;
                QStyleOption panel(*option);
                if (!(option->state & State_AutoRaise)) {
                    const auto c = UiKit::colors(option->palette);
                    const bool hover = (option->state & State_MouseOver) && (option->state & State_Enabled);
                    UiKit::drawPanel(painter, option->rect, UiKit::s_radius, hover ? c.surfaceHover : c.surface, c.border);
                } else {
                    proxy()->drawPrimitive(PE_PanelButtonTool, &panel, painter, widget);
                }
                QStyleOptionToolButton label(*button);
                label.rect = proxy()->subControlRect(CC_ToolButton, option, SC_ToolButton, widget);
                if (!split && (button->features & QStyleOptionToolButton::HasMenu)) {
                    label.rect.adjust(0, 0, -12, 0);
                }
                label.state &= ~(State_Sunken | State_On);
                const auto* bar = widget ? qobject_cast<const QToolBar*>(widget->parentWidget()) : nullptr;
                if (bar && bar->orientation() == Qt::Vertical && label.icon.isNull()) {
                    // Lists of actions are easier to read when they're aligned
                    painter->setFont(button->font);
                    proxy()->drawItemText(painter, label.rect.adjusted(10, 0, -4, 0),
                                          Qt::AlignVCenter | Qt::TextShowMnemonic | Qt::TextHideMnemonic | Qt::TextSingleLine |
                                              visualAlignment(option->direction, Qt::AlignLeft),
                                          label.palette, option->state & State_Enabled, label.text, QPalette::ButtonText);
                } else {
                    proxy()->drawControl(CE_ToolButtonLabel, &label, painter, widget);
                }
                if (split || (button->features & QStyleOptionToolButton::HasMenu)) {
                    const QRect arrow = split ? proxy()->subControlRect(CC_ToolButton, option, SC_ToolButtonMenu, widget)
                                              : QRect(option->rect.right() - 18, option->rect.top(), 16, option->rect.height());
                    drawChevron(painter, arrow, Direction::Down, UiKit::colors(option->palette).muted);
                }
            }
            return;
        default:
            HintOverrideProxyStyle::drawComplexControl(control, option, painter, widget);
    }
}
