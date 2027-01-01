#include "WideBar.h"

#include <QContextMenuEvent>
#include <QHBoxLayout>
#include <QLineEdit>
#include <algorithm>

#include "FlatButton.h"
#include "ui/themes/UiKit.h"

WideBar::WideBar(const QString& title, QWidget* parent) : WideBar(parent)
{
    setWindowTitle(title);
}

WideBar::WideBar(QWidget* parent) : QToolBar(parent), m_content(new QWidget(this)), m_layout(new QHBoxLayout(m_content))
{
    setFloatable(false);
    setMovable(false);
    setContextMenuPolicy(Qt::PreventContextMenu);

    m_layout->setContentsMargins(0, 0, 0, 10);
    m_layout->setSpacing(8);
    m_layout->addStretch();
    m_more = new FlatButton(FlatButton::Kind::Ghost, "more", {}, m_content);
    m_more->setToolTip(tr("More actions"));
    m_more->setAccessibleName(m_more->toolTip());
    m_moreMenu = new QMenu(this);
    m_more->setMenu(m_moreMenu);
    m_layout->addWidget(m_more);
    m_content->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_content->installEventFilter(this);
    addWidget(m_content);

    m_updateTimer.setSingleShot(true);
    m_updateTimer.setInterval(0);
    connect(&m_updateTimer, &QTimer::timeout, this, &WideBar::rebuild);
}

void WideBar::setPrimaryActions(const QList<QAction*>& actions)
{
    m_primary = actions;
    m_updateTimer.start();
}

void WideBar::setSearchField(QLineEdit* field)
{
    field->setParent(m_content);
    field->setClearButtonEnabled(true);
    field->setMaximumWidth(220);
    field->setMinimumWidth(150);
    field->addAction(UiKit::icon("search", UiKit::colors(palette()).muted), QLineEdit::LeadingPosition);
    m_layout->insertWidget(m_layout->count() - 1, field, 1);
    field->show();
    m_search = field;
}

void WideBar::rebuild()
{
    for (const auto& item : std::as_const(m_buttons)) {
        delete item.button;
    }
    m_buttons.clear();

    // the important ones first, they stay visible the longest
    QList<QAction*> actions;
    for (auto* action : std::as_const(m_primary)) {
        if (getMatching(action) != m_entries.end()) {
            actions.append(action);
        }
    }
    for (const auto& entry : std::as_const(m_entries)) {
        if (entry.type == BarEntry::Type::Action && !actions.contains(entry.action)) {
            actions.append(entry.action);
        }
    }

    int position = 0;
    for (auto* action : std::as_const(actions)) {
        auto* button = new FlatButton(m_primary.contains(action) ? FlatButton::Kind::Secondary : FlatButton::Kind::Ghost, m_content);
        const auto update = [button, action] {
            button->setText(action->text());
            button->setToolTip(action->toolTip());
            button->setEnabled(action->isEnabled());
            button->setMenu(action->menu(), true);
        };
        update();
        connect(action, &QAction::changed, button, [this, update] {
            update();
            updateOverflow();
        });
        connect(button, &FlatButton::clicked, action, &QAction::trigger);
        m_layout->insertWidget(position++, button);
        m_buttons.append({ action, button });
    }
    updateOverflow();
}

void WideBar::updateOverflow()
{
    const int spacing = m_layout->spacing();
    int available = m_content->width();
    if (m_search) {
        available -= m_search->minimumWidth() + spacing;
    }

    int total = 0;
    for (const auto& item : std::as_const(m_buttons)) {
        total += item.action->isVisible() ? item.button->sizeHint().width() + spacing : 0;
    }
    const bool everythingFits = total <= available;
    if (!everythingFits) {
        available -= m_more->sizeHint().width() + spacing;
    }

    QSet<QAction*> hidden;
    bool full = false;
    for (const auto& item : std::as_const(m_buttons)) {
        const int width = item.button->sizeHint().width() + spacing;
        // Once there's one that doesn't fit, the ones after it aren't shown either. Skipping some would be confusing.
        full |= item.action->isVisible() && width > available;
        const bool show = item.action->isVisible() && !full;
        if (show) {
            available -= width;
        } else if (item.action->isVisible()) {
            hidden.insert(item.action);
        }
        item.button->setVisible(show);
    }

    m_more->setVisible(!hidden.isEmpty());
    m_moreMenu->clear();
    fillMenu(m_moreMenu, &hidden);
}

bool WideBar::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_content && event->type() == QEvent::Resize) {
        updateOverflow();
    }
    return QToolBar::eventFilter(watched, event);
}

void WideBar::fillMenu(QMenu* menu, const QSet<QAction*>* only) const
{
    for (const auto& item : m_entries) {
        switch (item.type) {
            case BarEntry::Type::None:
                break;
            case BarEntry::Type::Separator:
            case BarEntry::Type::Spacer:
                if (!menu->isEmpty()) {
                    menu->addSeparator();
                }
                break;
            case BarEntry::Type::Action:
                if (!only || only->contains(item.action)) {
                    menu->addAction(item.action);
                }
                break;
        }
    }
}

void WideBar::addAction(QAction* action)
{
    m_entries.append({ BarEntry::Type::Action, action });
    registerAction(action);
    m_updateTimer.start();
}

void WideBar::registerAction(QAction* action)
{
    // They're not part of a visible widget all the time, but their shortcuts should always work
    QWidget* target = parentWidget() ? parentWidget() : this;
    target->QWidget::addAction(action);
}

void WideBar::addSeparator()
{
    m_entries.append({ BarEntry::Type::Separator, nullptr });
    m_updateTimer.start();
}

auto WideBar::getMatching(QAction* act) -> QList<BarEntry>::iterator
{
    return std::ranges::find_if(m_entries, [act](const BarEntry& entry) { return entry.action == act; });
}

void WideBar::insertActionBefore(QAction* before, QAction* action)
{
    if (auto iter = getMatching(before); iter != m_entries.end()) {
        m_entries.insert(iter, { BarEntry::Type::Action, action });
        registerAction(action);
        m_updateTimer.start();
    }
}

void WideBar::insertActionAfter(QAction* after, QAction* action)
{
    if (auto iter = getMatching(after); iter != m_entries.end()) {
        m_entries.insert(++iter, { BarEntry::Type::Action, action });
        registerAction(action);
        m_updateTimer.start();
    }
}

void WideBar::insertSpacer(QAction* action)
{
    insertSeparator(action);
}

void WideBar::insertSeparator(QAction* before)
{
    if (auto iter = getMatching(before); iter != m_entries.end()) {
        m_entries.insert(iter, { BarEntry::Type::Separator, nullptr });
        m_updateTimer.start();
    }
}

QMenu* WideBar::createContextMenu(QWidget* parent, const QString& title)
{
    auto* contextMenu = new QMenu(title, parent);
    fillMenu(contextMenu, nullptr);
    return contextMenu;
}

void WideBar::removeAction(QAction* action)
{
    if (auto iter = getMatching(action); iter != m_entries.end()) {
        m_entries.erase(iter);
        m_updateTimer.start();
    }
}
