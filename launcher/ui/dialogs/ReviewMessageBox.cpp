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

#include "ReviewMessageBox.h"

#include <QAbstractListModel>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QShortcut>
#include <QSplitter>
#include <QStyledItemDelegate>
#include <QVBoxLayout>
#include <algorithm>

#include "Markdown.h"
#include "StringUtils.h"
#include "ui/themes/UiKit.h"
#include "ui/widgets/ProjectDescriptionPage.h"

class ReviewModel : public QAbstractListModel {
    Q_OBJECT
   public:
    struct Entry {
        ReviewMessageBox::Item item;
        int id;
        bool checked;
    };

    using QAbstractListModel::QAbstractListModel;

    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : static_cast<int>(entries.size()); }

    Qt::ItemFlags flags(const QModelIndex& index) const override { return QAbstractListModel::flags(index) | Qt::ItemIsUserCheckable; }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid()) {
            return {};
        }
        const auto& entry = entries.at(index.row());
        switch (role) {
            case Qt::DisplayRole:
                return entry.item.name;
            case Qt::ToolTipRole:
                return entry.item.toolTip;
            case Qt::CheckStateRole:
                return entry.checked ? Qt::Checked : Qt::Unchecked;
            case Qt::AccessibleDescriptionRole:
                return entry.item.detail;
            default:
                return {};
        }
    }

    bool setData(const QModelIndex& index, const QVariant& value, int role) override
    {
        if (!index.isValid() || role != Qt::CheckStateRole) {
            return false;
        }
        entries[index.row()].checked = value.toInt() == Qt::Checked;
        emit dataChanged(index, index);
        return true;
    }

    template <typename F>
    void setChecked(bool checked, F&& matches)
    {
        for (auto& entry : entries) {
            if (matches(entry)) {
                entry.checked = checked;
            }
        }
        if (!entries.isEmpty()) {
            emit dataChanged(index(0), index(static_cast<int>(entries.size()) - 1));
        }
    }

    void sortEntries()
    {
        beginResetModel();
        // dependencies come last, they weren't chosen by the user
        std::ranges::stable_sort(entries, [](const Entry& a, const Entry& b) {
            if (a.item.requiredBy.isEmpty() != b.item.requiredBy.isEmpty()) {
                return a.item.requiredBy.isEmpty();
            }
            return QString::localeAwareCompare(a.item.name, b.item.name) < 0;
        });
        endResetModel();
    }

    QList<Entry> entries;
};

namespace {

constexpr int s_rowHeight = 56;
constexpr int s_iconSize = 32;
constexpr int s_checkSize = 18;

class ReviewDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& /*index*/) const override
    {
        return { 0, qMax(s_rowHeight, 2 * option.fontMetrics.height() + 20) };
    }

    static QRect checkRect(const QStyleOptionViewItem& option)
    {
        const QRect r = option.rect;
        return QStyle::visualRect(option.direction, r,
                                  { r.left() + 12, r.top() + (r.height() - s_checkSize) / 2, s_checkSize, s_checkSize });
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const auto& entry = static_cast<const ReviewModel*>(index.model())->entries.at(index.row());
        const auto& item = entry.item;
        const auto c = UiKit::colors(option.palette);
        const auto alignment = (option.direction == Qt::LeftToRight ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter;
        const auto place = [&option](const QRect& rect) { return QStyle::visualRect(option.direction, option.rect, rect); };
        const auto* style = option.widget ? option.widget->style() : QApplication::style();

        painter->save();
        if (option.state & QStyle::State_Selected) {
            UiKit::drawPanel(painter, option.rect.adjusted(0, 1, 0, -1), UiKit::s_radius, UiKit::withAlpha(c.text, 0.09));
        } else if (option.state & QStyle::State_MouseOver) {
            UiKit::drawPanel(painter, option.rect.adjusted(0, 1, 0, -1), UiKit::s_radius, UiKit::withAlpha(c.text, 0.045));
        }

        QStyleOptionViewItem check(option);
        check.rect = checkRect(option);
        check.state = QStyle::State_Enabled | (entry.checked ? QStyle::State_On : QStyle::State_Off);
        style->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck, &check, painter, option.widget);

        if (!entry.checked) {
            painter->setOpacity(0.55);
        }
        QRect content = option.rect.adjusted(12 + s_checkSize + 12, 0, -12, 0);
        const QRect icon(content.left(), content.top() + (content.height() - s_iconSize) / 2, s_iconSize, s_iconSize);
        UiKit::drawProjectIcon(painter, place(icon), item.icon, 6, option.palette);
        content.setLeft(icon.right() + 13);

        const int line = option.fontMetrics.height();
        const bool twoLines = !item.detail.isEmpty();
        int y = content.top() + (content.height() - (twoLines ? 2 * line + 3 : line)) / 2;

        const QString badge = item.requiredBy.isEmpty() ? item.badge : ReviewMessageBox::tr("Dependency");
        int nameWidth = content.width();
        if (!badge.isEmpty()) {
            const int width = option.fontMetrics.horizontalAdvance(badge) + 16;
            const QRect rect(content.right() - width + 1, y - 1, width, line + 2);
            UiKit::drawPanel(painter, place(rect), rect.height() / 2.0, UiKit::withAlpha(c.text, 0.09));
            painter->setPen(c.muted);
            painter->drawText(place(rect), Qt::AlignCenter, badge);
            nameWidth -= width + 10;
        }

        QFont font = option.font;
        font.setWeight(QFont::Medium);
        painter->setFont(font);
        painter->setPen(c.text);
        painter->drawText(place({ content.left(), y, nameWidth, line }), alignment,
                          QFontMetrics(font).elidedText(item.name, Qt::ElideRight, nameWidth));
        if (twoLines) {
            y += line + 3;
            painter->setFont(option.font);
            painter->setPen(c.muted);
            painter->drawText(place({ content.left(), y, content.width(), line }), alignment,
                              option.fontMetrics.elidedText(item.detail, Qt::ElideMiddle, content.width()));
        }
        painter->restore();
    }

    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override
    {
        bool toggle = false;
        if (event->type() == QEvent::KeyPress) {
            const int key = static_cast<QKeyEvent*>(event)->key();
            toggle = key == Qt::Key_Space || key == Qt::Key_Select;
        } else if (event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::MouseButtonPress ||
                   event->type() == QEvent::MouseButtonDblClick) {
            auto* mouse = static_cast<QMouseEvent*>(event);
            const bool inside = clickAnywhere || checkRect(option).adjusted(-10, -14, 8, 14).contains(mouse->position().toPoint());
            if (!inside || mouse->button() != Qt::LeftButton) {
                return false;
            }
            toggle = event->type() == QEvent::MouseButtonRelease;
        }
        if (!toggle) {
            return false;
        }
        const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;
        return model->setData(index, checked ? Qt::Unchecked : Qt::Checked, Qt::CheckStateRole);
    }

    bool clickAnywhere = true;
};

}  // namespace

ReviewMessageBox::ReviewMessageBox(QWidget* parent) : QDialog(parent), m_model(new ReviewModel(this))
{
    setModal(true);
    resize(560, 480);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 18, 20, 18);
    layout->setSpacing(12);

    m_headline = new QLabel(this);
    QFont font = m_headline->font();
    font.setWeight(QFont::DemiBold);
    font.setPointSizeF(font.pointSizeF() + 4);
    m_headline->setFont(font);
    layout->addWidget(m_headline);

    auto* splitter = new QSplitter(this);
    splitter->setChildrenCollapsible(false);
    layout->addWidget(splitter, 1);

    m_list = new QListView(splitter);
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setMouseTracking(true);
    m_list->setUniformItemSizes(true);
    m_list->setItemDelegate(new ReviewDelegate(m_list));
    m_list->setModel(m_model);
    m_list->setMinimumWidth(260);

    m_details = new QWidget(splitter);
    m_details->hide();
    auto* details = new QVBoxLayout(m_details);
    details->setContentsMargins(8, 0, 0, 0);
    details->setSpacing(2);
    m_detailsTitle = new QLabel(m_details);
    font.setPointSizeF(font.pointSizeF() - 2);
    m_detailsTitle->setFont(font);
    m_detailsTitle->setTextFormat(Qt::PlainText);
    m_detailsText = new QLabel(m_details);
    m_detailsText->setWordWrap(true);
    m_detailsText->setTextFormat(Qt::PlainText);
    m_detailsText->setForegroundRole(QPalette::PlaceholderText);
    m_detailsText->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_changelog = new ProjectDescriptionPage(m_details);
    m_changelog->setOpenExternalLinks(true);
    details->addWidget(m_detailsTitle);
    details->addWidget(m_detailsText);
    details->addSpacing(8);
    details->addWidget(m_changelog, 1);

    auto* footer = new QHBoxLayout();
    footer->setSpacing(16);
    // aligned with the check boxes in the list
    footer->setContentsMargins(12, 0, 0, 0);
    m_all = new QCheckBox(tr("Select all"), this);
    m_dependencies = new QCheckBox(tr("Dependencies"), this);
    m_dependencies->setToolTip(tr("Download what the selected items need to work"));
    m_dependencies->hide();
    footer->addWidget(m_all);
    footer->addWidget(m_dependencies);
    footer->addStretch();
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    m_accept = buttons->button(QDialogButtonBox::Ok);
    m_accept->setDefault(true);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Cancel"));
    buttons->button(QDialogButtonBox::Cancel)->setAutoDefault(false);
    footer->addWidget(buttons);
    layout->addLayout(footer);

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(m_all, &QCheckBox::clicked, this, [this] {
        const bool all = std::ranges::all_of(m_model->entries, [](const auto& entry) { return entry.checked; });
        m_model->setChecked(!all, [](const auto&) { return true; });
    });
    connect(m_dependencies, &QCheckBox::clicked, this, [this] {
        const bool all =
            std::ranges::all_of(m_model->entries, [](const auto& entry) { return entry.checked || entry.item.requiredBy.isEmpty(); });
        m_model->setChecked(!all, [](const auto& entry) { return !entry.item.requiredBy.isEmpty(); });
    });
    connect(m_model, &QAbstractItemModel::dataChanged, this, &ReviewMessageBox::updateChecked);
    connect(m_list->selectionModel(), &QItemSelectionModel::currentChanged, this, &ReviewMessageBox::updateDetails);

    auto* copy = new QShortcut(QKeySequence::Copy, m_list);
    copy->setContext(Qt::WidgetShortcut);
    connect(copy, &QShortcut::activated, this, [this] {
        if (const auto index = m_list->currentIndex(); index.isValid()) {
            const auto& item = m_model->entries.at(index.row()).item;
            QApplication::clipboard()->setText(item.detail.isEmpty() ? item.name : item.name + '\n' + item.detail);
        }
    });
}

int ReviewMessageBox::addItem(Item item)
{
    const int id = count();
    const bool checked = item.enabled;
    m_model->entries.append({ std::move(item), id, checked });
    return id;
}

void ReviewMessageBox::setItemIcon(int id, const QIcon& icon)
{
    for (auto& entry : m_model->entries) {
        if (entry.id == id) {
            entry.item.icon = icon;
            m_list->viewport()->update();
        }
    }
}

int ReviewMessageBox::count() const
{
    return static_cast<int>(m_model->entries.size());
}

bool ReviewMessageBox::isChecked(int id) const
{
    return std::ranges::any_of(m_model->entries, [id](const auto& entry) { return entry.id == id && entry.checked; });
}

QStringList ReviewMessageBox::deselectedResources() const
{
    QStringList list;
    for (const auto& entry : std::as_const(m_model->entries)) {
        if (!entry.checked) {
            list.append(entry.item.name);
        }
    }
    return list;
}

int ReviewMessageBox::exec()
{
    m_model->sortEntries();
    m_headline->setText(headline(count()));
    setWindowTitle(m_headline->text());
    m_dependencies->setVisible(std::ranges::any_of(m_model->entries, [](const auto& entry) { return !entry.item.requiredBy.isEmpty(); }));
    updateChecked();
    m_list->setFocus();
    m_list->setCurrentIndex(m_model->index(0));
    return QDialog::exec();
}

void ReviewMessageBox::showChangelogs()
{
    m_hasChangelogs = true;
    static_cast<ReviewDelegate*>(m_list->itemDelegate())->clickAnywhere = false;
    m_details->show();
    auto* splitter = static_cast<QSplitter*>(m_details->parentWidget());
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    resize(920, 600);
    splitter->setSizes({ 380, 520 });
}

QString ReviewMessageBox::headline(int count) const
{
    return count == 1 ? tr("Download 1 item") : tr("Download %n items", "", count);
}

QString ReviewMessageBox::acceptText(int checked) const
{
    return checked > 0 ? tr("Download %1").arg(checked) : tr("Download");
}

void ReviewMessageBox::updateChecked()
{
    const auto stateOf = [this](bool onlyDependencies) {
        int total = 0;
        int checked = 0;
        for (const auto& entry : std::as_const(m_model->entries)) {
            if (!onlyDependencies || !entry.item.requiredBy.isEmpty()) {
                total++;
                checked += entry.checked ? 1 : 0;
            }
        }
        if (checked == 0) {
            return Qt::Unchecked;
        }
        return checked == total ? Qt::Checked : Qt::PartiallyChecked;
    };
    m_all->setCheckState(stateOf(false));
    m_dependencies->setCheckState(stateOf(true));

    const int checked = static_cast<int>(std::ranges::count_if(m_model->entries, [](const auto& entry) { return entry.checked; }));
    m_accept->setText(acceptText(checked));
    m_accept->setEnabled(checked > 0);
}

void ReviewMessageBox::updateDetails()
{
    const auto index = m_list->currentIndex();
    if (!m_hasChangelogs || !index.isValid()) {
        return;
    }
    const auto& item = m_model->entries.at(index.row()).item;
    m_detailsTitle->setText(item.name);
    QStringList text{ item.detail };
    if (!item.provider.isEmpty()) {
        text.last() += QStringLiteral(" · ") + item.provider;
    }
    if (!item.requiredBy.isEmpty()) {
        text.append(tr("Required by %1").arg(item.requiredBy.join(", ")));
    }
    m_detailsText->setText(text.join('\n'));

    if (const auto load = std::exchange(m_model->entries[index.row()].item.loadChangelog, nullptr); load) {
        load([this, id = m_model->entries.at(index.row()).id](const QString& changelog) {
            for (auto& entry : m_model->entries) {
                if (entry.id == id) {
                    entry.item.changelog = changelog;
                    entry.item.changelogLoading = false;
                }
            }
            if (const auto current = m_list->currentIndex(); current.isValid() && m_model->entries.at(current.row()).id == id) {
                updateDetails();
            }
        });
        m_model->entries[index.row()].item.changelogLoading = true;
    }

    m_changelog->flush();
    m_changelog->setMetaEntry(item.imageCache);
    if (item.changelog.trimmed().isEmpty()) {
        m_changelog->setContent(QStringLiteral("<p><font color=\"%1\">%2</font></p>")
                                    .arg(UiKit::colors(palette()).muted.name(),
                                         item.changelogLoading ? tr("Loading…") : tr("There's no changelog.")));
    } else {
        m_changelog->setContent(StringUtils::htmlListPatch(item.markdown ? markdownToHTML(item.changelog.toUtf8()) : item.changelog));
    }
}

void ReviewMessageBox::keyPressEvent(QKeyEvent* event)
{
    if (event->matches(QKeySequence::SelectAll)) {
        m_model->setChecked(true, [](const auto&) { return true; });
        return;
    }
    QDialog::keyPressEvent(event);
}

#include "ReviewMessageBox.moc"
