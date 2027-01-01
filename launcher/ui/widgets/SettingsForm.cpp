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

#include "SettingsForm.h"

#include <QAbstractSpinBox>
#include <QButtonGroup>
#include <QComboBox>
#include <QEvent>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QRadioButton>
#include <QScrollArea>
#include <QTextDocumentFragment>
#include <QTimer>
#include <QVBoxLayout>

#include "ui/MacWindow.h"
#include "ui/themes/UiKit.h"

namespace {

constexpr QSize s_switchSize{ 38, 22 };
constexpr int s_maxWidth = 680;

QString withoutMnemonic(QString text)
{
    // "&&" is an escaped ampersand
    text.replace("&&", QString(QChar(1)));
    text.remove('&');
    text.replace(QChar(1), "&");
    text = text.trimmed();
    if (text.endsWith(':')) {
        text.chop(1);
    }
    return text;
}

QString textOf(const QWidget* widget)
{
    QString text;
    if (const auto* label = qobject_cast<const QLabel*>(widget)) {
        text = label->text();
    } else if (const auto* button = qobject_cast<const QAbstractButton*>(widget)) {
        text = button->text();
    }
    if (Qt::mightBeRichText(text)) {
        text = QTextDocumentFragment::fromHtml(text).toPlainText();
    }
    return withoutMnemonic(text);
}

QString explanationOf(const QWidget* widget)
{
    const auto text = widget ? widget->toolTip() : QString();
    return Qt::mightBeRichText(text) ? QTextDocumentFragment::fromHtml(text).toPlainText().simplified() : text.simplified();
}

bool isExplicitlyHidden(const QWidget* widget)
{
    return widget->testAttribute(Qt::WA_WState_ExplicitShowHide) && widget->testAttribute(Qt::WA_WState_Hidden);
}

/// Changing the parent hides a widget, but it's only supposed to stay hidden if somebody asked for that
void reparent(QWidget* widget, QWidget* parent)
{
    const bool hidden = isExplicitlyHidden(widget);
    widget->setParent(parent);
    widget->setVisible(!hidden);
}

class Card : public QWidget {
   public:
    Card(const SettingsSection* section, QWidget* parent) : QWidget(parent), m_section(section) {}

   protected:
    void paintEvent([[maybe_unused]] QPaintEvent* event) override
    {
        QPainter painter(this);
        const auto c = UiKit::colors(palette());
        UiKit::drawPanel(&painter, rect(), 10, c.group, c.dark ? QColor() : c.border);
        bool first = true;
        for (const auto* row : m_section->rows()) {
            if (!row->isShown()) {
                continue;
            }
            if (!first) {
                painter.fillRect(14, row->y(), width() - 28, 1, c.border);
            }
            first = false;
        }
    }

   private:
    const SettingsSection* m_section;
};

/// Keeps its only child centered at a comfortable reading width
class CenteredColumn : public QWidget {
   public:
    explicit CenteredColumn(QWidget* content) : m_content(content)
    {
        auto* layout = new QHBoxLayout(this);
        layout->setContentsMargins(20, 4, 20, 24);
        content->setMaximumWidth(s_maxWidth);
        layout->addStretch(1);
        layout->addWidget(content, 1000);
        layout->addStretch(1);
    }

   private:
    QWidget* m_content;
};

}  // namespace

/* ---- Switch ---- */

Switch::Switch(QWidget* parent) : QCheckBox(parent)
{
    setAttribute(Qt::WA_Hover);
    m_animation.setDuration(140);
    m_animation.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
        m_position = value.toReal();
        update();
    });
    connect(this, &QCheckBox::toggled, this, [this](bool checked) {
        m_animation.stop();
        if (!isVisible() || MacWindow::reduceMotion()) {
            m_position = checked ? 1 : 0;
            update();
            return;
        }
        m_animation.setStartValue(m_position);
        m_animation.setEndValue(checked ? 1.0 : 0.0);
        m_animation.start();
    });
}

void Switch::setTextVisible(bool visible)
{
    m_textVisible = visible;
    setSizePolicy(visible ? QSizePolicy::Minimum : QSizePolicy::Fixed, QSizePolicy::Fixed);
    updateGeometry();
}

QSize Switch::sizeHint() const
{
    if (!m_textVisible || text().isEmpty()) {
        return s_switchSize;
    }
    const int width = fontMetrics().boundingRect(QRect(), Qt::TextShowMnemonic, text()).width();
    return { s_switchSize.width() + 10 + width, qMax(s_switchSize.height(), fontMetrics().height()) + 4 };
}

QSize Switch::minimumSizeHint() const
{
    return sizeHint();
}

bool Switch::hitButton(const QPoint& pos) const
{
    return rect().contains(pos);
}

void Switch::paintEvent([[maybe_unused]] QPaintEvent* event)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const auto c = UiKit::colors(palette());
    if (!isEnabled()) {
        painter.setOpacity(0.45);
    }
    const bool ltr = layoutDirection() == Qt::LeftToRight;
    QRectF track(QPointF(ltr ? 0 : width() - s_switchSize.width(), (height() - s_switchSize.height()) / 2.0), QSizeF(s_switchSize));
    const QColor off = UiKit::withAlpha(c.text, c.dark ? 0.20 : 0.16);
    painter.setPen(Qt::NoPen);
    painter.setBrush(UiKit::mix(off, c.accent, m_position));
    painter.drawRoundedRect(track, track.height() / 2, track.height() / 2);
    if (hasFocus()) {
        painter.setPen(QPen(UiKit::withAlpha(c.accent, 0.5), 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(track.adjusted(1, 1, -1, -1), track.height() / 2, track.height() / 2);
        painter.setPen(Qt::NoPen);
    }
    const qreal knob = track.height() - 4;
    const qreal travel = track.width() - knob - 4;
    const qreal position = ltr ? m_position : 1 - m_position;
    const QRectF knobRect(track.left() + 2 + travel * position, track.top() + 2, knob, knob);
    painter.setBrush(QColor(0, 0, 0, 40));
    painter.drawEllipse(knobRect.translated(0, 0.8));
    painter.setBrush(Qt::white);
    painter.drawEllipse(knobRect);

    if (m_textVisible && !text().isEmpty()) {
        const int offset = s_switchSize.width() + 10;
        const QRect textRect = ltr ? rect().adjusted(offset, 0, 0, 0) : rect().adjusted(0, 0, -offset, 0);
        painter.setPen(c.text);
        painter.drawText(textRect, Qt::AlignVCenter | Qt::TextShowMnemonic | Qt::TextHideMnemonic | (ltr ? Qt::AlignLeft : Qt::AlignRight),
                         text());
    }
}

/* ---- SettingsRow ---- */

SettingsRow::SettingsRow(QWidget* source, const QList<QWidget*>& controls, bool wide, SettingsSection* parent)
    : QWidget(parent), m_source(source), m_controls(controls), m_layout(new QBoxLayout(QBoxLayout::LeftToRight, this)), m_wide(wide)
{
    m_layout->setContentsMargins(14, 10, 14, 10);
    m_layout->setSpacing(wide ? 8 : 16);
    if (wide) {
        m_layout->setDirection(QBoxLayout::TopToBottom);
    }

    if (source) {
        auto* labels = new QWidget(this);
        auto* labelLayout = new QVBoxLayout(labels);
        labelLayout->setContentsMargins(0, 0, 0, 0);
        labelLayout->setSpacing(2);
        m_title = new QLabel(labels);
        m_title->setTextFormat(Qt::PlainText);
        m_title->setWordWrap(true);
        m_description = new QLabel(labels);
        m_description->setTextFormat(Qt::PlainText);
        m_description->setWordWrap(true);
        m_description->setForegroundRole(QPalette::PlaceholderText);
        QFont font = m_description->font();
        font.setPointSizeF(font.pointSizeF() - 1.5);
        m_description->setFont(font);
        labelLayout->addStretch();
        labelLayout->addWidget(m_title);
        labelLayout->addWidget(m_description);
        labelLayout->addStretch();
        m_layout->addWidget(labels, wide ? 0 : 3);
    }

    auto* controlLayout = new QHBoxLayout();
    controlLayout->setSpacing(6);
    bool expands = wide;
    for (auto* control : controls) {
        reparent(control, this);
        control->installEventFilter(this);
        if (auto* toggle = qobject_cast<Switch*>(control)) {
            toggle->setTextVisible(false);
        }
        const bool field = qobject_cast<QLineEdit*>(control) != nullptr;
        expands |= field;
        controlLayout->addWidget(control, field || wide ? 1 : 0);
        if (qobject_cast<QAbstractSpinBox*>(control)) {
            control->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        } else if (auto* combo = qobject_cast<QComboBox*>(control)) {
            combo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
            combo->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
        }
    }
    m_layout->addLayout(controlLayout, expands ? 4 : 0);
    if (!source && !expands) {
        m_layout->addStretch();
    }
    if (source && !controls.contains(source)) {
        source->hide();
    }

    updateText();
    m_shown = controls.isEmpty() || !std::ranges::all_of(controls, isExplicitlyHidden);
    setVisible(m_shown);
    updateLabelState();
}

void SettingsRow::updateText()
{
    if (!m_title || !m_source) {
        return;
    }
    m_title->setText(textOf(m_source));
    auto explanation = explanationOf(m_source);
    if (explanation.isEmpty() && !m_controls.isEmpty()) {
        explanation = explanationOf(m_controls.first());
    }
    m_description->setText(explanation);
    m_description->setVisible(!explanation.isEmpty());
}

bool SettingsRow::matches(const QString& term) const
{
    if (!m_title) {
        return false;
    }
    return m_title->text().contains(term, Qt::CaseInsensitive) || m_description->text().contains(term, Qt::CaseInsensitive);
}

void SettingsRow::setFilteredOut(bool filteredOut)
{
    m_filteredOut = filteredOut;
    setVisible(isShown());
}

void SettingsRow::updateShown()
{
    const bool shown = !std::ranges::all_of(m_controls, isExplicitlyHidden);
    if (m_shown != shown) {
        m_shown = shown;
        setVisible(isShown());
        if (auto* section = qobject_cast<SettingsSection*>(parentWidget()->parentWidget())) {
            section->updateShown();
        }
    }
}

void SettingsRow::updateLabelState()
{
    if (m_title && !m_controls.isEmpty()) {
        m_title->setEnabled(m_controls.first()->isEnabledTo(this));
    }
}

void SettingsRow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        // the form is translated after this
        QTimer::singleShot(0, this, &SettingsRow::updateText);
    }
    QWidget::changeEvent(event);
}

void SettingsRow::resizeEvent(QResizeEvent* event)
{
    if (!m_wide && m_title) {
        // Fields go below the label if there's not enough space next to it
        const bool hasField =
            std::ranges::any_of(m_controls, [](QWidget* control) { return qobject_cast<QLineEdit*>(control) != nullptr; });
        const auto direction = hasField && width() < 420 ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
        if (m_layout->direction() != direction) {
            m_layout->setDirection(direction);
        }
    }
    QWidget::resizeEvent(event);
}

void SettingsRow::mouseReleaseEvent(QMouseEvent* event)
{
    // The label belongs to the switch
    if (event->button() == Qt::LeftButton && rect().contains(event->position().toPoint()) && m_controls.size() == 1) {
        if (auto* toggle = qobject_cast<Switch*>(m_controls.first()); toggle && toggle->isEnabled()) {
            toggle->click();
        }
    }
    QWidget::mouseReleaseEvent(event);
}

bool SettingsRow::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type()) {
        case QEvent::ShowToParent:
        case QEvent::HideToParent:
            updateShown();
            break;
        case QEvent::EnabledChange:
            updateLabelState();
            break;
        default:
            break;
    }
    return QWidget::eventFilter(watched, event);
}

/* ---- SettingsSection ---- */

SettingsSection::SettingsSection(QGroupBox* source, const QString& title, QWidget* parent)
    : QWidget(parent), m_source(source), m_fixedTitle(title), m_layout(new QVBoxLayout(this))
{
    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(6);

    auto* header = new QHBoxLayout();
    header->setContentsMargins(14, 0, 14, 0);
    m_title = new QLabel(this);
    m_title->setTextFormat(Qt::PlainText);
    QFont font = m_title->font();
    font.setWeight(QFont::DemiBold);
    m_title->setFont(font);
    header->addWidget(m_title, 1);
    m_layout->addLayout(header);

    m_card = new Card(this, this);
    m_cardLayout = new QVBoxLayout(m_card);
    m_cardLayout->setContentsMargins(0, 0, 0, 0);
    m_cardLayout->setSpacing(0);
    m_layout->addWidget(m_card);

    if (source) {
        source->installEventFilter(this);
        if (source->isCheckable()) {
            m_override = new Switch(this);
            m_override->setTextVisible(false);
            header->addWidget(m_override);
            const auto update = [this](bool checked) {
                m_override->setChecked(checked);
                m_card->setEnabled(checked);
            };
            update(source->isChecked());
            connect(source, &QGroupBox::toggled, this, update);
            connect(m_override, &QCheckBox::toggled, source, &QGroupBox::setChecked);
        } else {
            m_card->setEnabled(source->isEnabled());
        }
    }
    updateText();
}

void SettingsSection::updateText()
{
    const auto text = m_source ? withoutMnemonic(m_source->title()) : m_fixedTitle;
    m_title->setText(text);
    m_title->setVisible(!text.isEmpty());
    if (m_override) {
        m_override->setAccessibleName(text);
    }
}

SettingsRow* SettingsSection::add(SettingsRow* row)
{
    row->setParent(m_card);
    row->setVisible(row->isShown());
    m_cardLayout->addWidget(row);
    m_rows.append(row);
    updateShown();
    return row;
}

SettingsRow* SettingsSection::addSwitch(QCheckBox* check)
{
    return add(new SettingsRow(check, { check }, false, this));
}

SettingsRow* SettingsSection::addRow(QWidget* label, const QList<QWidget*>& controls)
{
    return add(new SettingsRow(label, controls, false, this));
}

SettingsRow* SettingsSection::addWide(QWidget* label, QWidget* control)
{
    return add(new SettingsRow(label, { control }, true, this));
}

SettingsRow* SettingsSection::addChoice(QWidget* label, QButtonGroup* group)
{
    auto* combo = new QComboBox(this);
    const auto buttons = group->buttons();
    const auto fill = [combo, buttons] {
        const QSignalBlocker blocker(combo);
        combo->clear();
        for (auto* button : buttons) {
            combo->addItem(textOf(button));
            combo->setItemData(combo->count() - 1, button->toolTip(), Qt::ToolTipRole);
        }
        combo->setCurrentIndex(static_cast<int>(buttons.indexOf(buttons.first()->group()->checkedButton())));
    };
    fill();
    for (int i = 0; i < buttons.size(); i++) {
        connect(buttons.at(i), &QAbstractButton::toggled, combo, [combo, i](bool checked) {
            if (checked) {
                combo->setCurrentIndex(i);
            }
        });
        buttons.at(i)->hide();
    }
    // click() instead of setChecked(), so that it's the same as if the user had clicked the button
    connect(combo, &QComboBox::activated, this, [buttons](int index) { buttons.at(index)->click(); });

    class Retranslator : public QObject {
       public:
        Retranslator(QObject* parent, std::function<void()> f) : QObject(parent), m_f(std::move(f)) { parent->installEventFilter(this); }
        bool eventFilter(QObject* watched, QEvent* event) override
        {
            if (event->type() == QEvent::LanguageChange) {
                QTimer::singleShot(0, this, m_f);
            }
            return QObject::eventFilter(watched, event);
        }

       private:
        std::function<void()> m_f;
    };
    new Retranslator(combo, fill);
    return addRow(label, { combo });
}

void SettingsSection::addNote(QLabel* label)
{
    reparent(label, this);
    label->setWordWrap(true);
    label->setForegroundRole(QPalette::PlaceholderText);
    label->setContentsMargins(14, 0, 14, 0);
    QFont font = label->font();
    font.setPointSizeF(font.pointSizeF() - 1.5);
    label->setFont(font);
    m_layout->addWidget(label);
}

bool SettingsSection::isShown() const
{
    return !(m_source && isExplicitlyHidden(m_source)) && std::ranges::any_of(m_rows, &SettingsRow::isShown);
}

void SettingsSection::updateShown()
{
    setVisible(isShown());
    m_card->update();
}

void SettingsSection::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::LanguageChange) {
        QTimer::singleShot(0, this, &SettingsSection::updateText);
    }
    QWidget::changeEvent(event);
}

bool SettingsSection::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_source) {
        if (event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent) {
            updateShown();
        } else if (event->type() == QEvent::EnabledChange && !m_override) {
            // the source is part of the hidden form, only look at its own state
            m_card->setEnabled(m_source->isEnabledTo(m_source->parentWidget()));
        }
    }
    return QWidget::eventFilter(watched, event);
}

/* ---- SettingsForm ---- */

SettingsForm::SettingsForm(QWidget* page) : m_layout(new QVBoxLayout(this))
{
    // Keep the original widgets around, the page still works with them
    auto* form = new QWidget(page);
    form->hide();
    for (auto* child : page->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        if (child != form) {
            const bool hidden = isExplicitlyHidden(child);
            child->setParent(form);
            child->setVisible(!hidden);
        }
    }
    delete page->layout();

    m_layout->setContentsMargins(0, 0, 0, 0);
    m_layout->setSpacing(22);
    m_layout->addStretch(1);

    auto* scroll = new QScrollArea(page);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFocusPolicy(Qt::NoFocus);
    scroll->setWidget(new CenteredColumn(this));
    scroll->viewport()->setAutoFillBackground(false);
    scroll->widget()->setAutoFillBackground(false);

    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(scroll);
    page->setProperty("fullBleed", true);
}

SettingsSection* SettingsForm::addSection(QGroupBox* source)
{
    auto* section = new SettingsSection(source, {}, this);
    addWidget(section);
    m_sections.append(section);
    return section;
}

SettingsSection* SettingsForm::addSection(const QString& title)
{
    auto* section = new SettingsSection(nullptr, title, this);
    addWidget(section);
    m_sections.append(section);
    return section;
}

void SettingsForm::addWidget(QWidget* widget)
{
    if (widget->parentWidget() != this) {
        reparent(widget, this);
    }
    m_layout->insertWidget(m_layout->count() - 1, widget);
}

bool SettingsForm::filter(const QString& term)
{
    bool any = false;
    for (auto* section : std::as_const(m_sections)) {
        for (auto* row : section->rows()) {
            row->setFilteredOut(!term.isEmpty() && !row->matches(term));
        }
        section->updateShown();
        any |= section->isShown();
    }
    return any;
}
