#include "ProjectItem.h"

#include <QApplication>

#include <QDebug>
#include <QIcon>
#include <QPainter>
#include <QRegularExpression>
#include <QTextLayout>
#include "Common.h"
#include "ui/themes/UiKit.h"

ProjectItemDelegate::ProjectItemDelegate(QWidget* parent) : QStyledItemDelegate(parent) {}

namespace {
constexpr int s_margin = 3;
constexpr int s_padding = 12;
constexpr int s_iconSize = 56;
}  // namespace

QSize ProjectItemDelegate::sizeHint(const QStyleOptionViewItem& option, [[maybe_unused]] const QModelIndex& index) const
{
    return { 0, qMax(s_iconSize, option.fontMetrics.lineSpacing() * 3 + 10) + 2 * (s_margin + s_padding) };
}

void ProjectItemDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);

    const auto c = UiKit::colors(opt.palette);
    const QStyle* style = opt.widget == nullptr ? QApplication::style() : opt.widget->style();
    const bool isInstalled = index.data(UserDataTypes::INSTALLED).toBool();
    const bool isSelected = opt.state & QStyle::State_Selected;
    const bool isHovered = opt.state & QStyle::State_MouseOver;
    const bool ltr = opt.direction == Qt::LeftToRight;
    const auto place = [&opt](const QRect& rect) { return QStyle::visualRect(opt.direction, opt.rect, rect); };

    painter->save();

    const QRect card = opt.rect.adjusted(2, s_margin, -4, -s_margin);
    QColor fill = isHovered ? c.surfaceHover : c.surface;
    if (isSelected) {
        fill = UiKit::mix(fill, c.accent, c.dark ? 0.14 : 0.10);
    }
    UiKit::drawPanel(painter, card, UiKit::s_cardRadius, fill, isSelected ? c.accent : c.border);

    QRect content = card.adjusted(s_padding, s_padding, -s_padding, -s_padding);
    if (opt.features & QStyleOptionViewItem::HasCheckIndicator) {
        const QStyleOptionViewItem checkboxOpt = makeCheckboxStyleOption(opt, style);
        style->drawPrimitive(QStyle::PE_IndicatorItemViewItemCheck, &checkboxOpt, painter, opt.widget);
        content.setLeft(content.left() + checkboxOpt.rect.width() + s_padding);
    }

    // icon
    const QRect iconRect(content.left(), content.top() + (content.height() - s_iconSize) / 2, s_iconSize, s_iconSize);
    UiKit::drawProjectIcon(painter, place(iconRect), opt.icon, UiKit::s_radius, opt.palette);
    content.setLeft(iconRect.right() + s_padding + 2);

    // title
    const auto alignment = ltr ? Qt::AlignLeft : Qt::AlignRight;
    QFont titleFont = opt.font;
    titleFont.setWeight(QFont::DemiBold);
    if (titleFont.pointSizeF() > 0) {
        titleFont.setPointSizeF(titleFont.pointSizeF() + 1);
    }
    const QFontMetrics titleMetrics(titleFont);
    const QString installed = isInstalled ? tr("Installed") : QString();
    const int badgeWidth = isInstalled ? opt.fontMetrics.horizontalAdvance(installed) + 16 : 0;
    const QString title = titleMetrics.elidedText(index.data(UserDataTypes::TITLE).toString(), Qt::ElideRight,
                                                  content.width() - (badgeWidth > 0 ? badgeWidth + 8 : 0));
    const int titleWidth = titleMetrics.horizontalAdvance(title);

    auto description = index.data(UserDataTypes::DESCRIPTION).toString();
    if (description.contains(u'<')) {
        static const QRegularExpression tags("<[^>]*>");
        description.replace(tags, " ");
    }
    description = description.simplified();
    QTextLayout layout(description, opt.font);
    qreal height = 0;
    const auto lines = description.isEmpty() ? QList<std::pair<qreal, QString>>() : viewItemTextLayout(layout, content.width(), height);
    const int lineCount = static_cast<int>(qMin<qsizetype>(lines.size(), 2));

    const int textHeight = titleMetrics.height() + (lineCount > 0 ? 4 + lineCount * opt.fontMetrics.lineSpacing() : 0);
    int y = content.top() + (content.height() - textHeight) / 2;

    painter->setFont(titleFont);
    painter->setPen(c.text);
    painter->drawText(place({ content.left(), y, content.width(), titleMetrics.height() }), alignment | Qt::AlignVCenter, title);
    if (isInstalled) {
        const int badgeHeight = opt.fontMetrics.height() + 2;
        const QRect badge =
            place({ content.left() + titleWidth + 8, y + (titleMetrics.height() - badgeHeight) / 2, badgeWidth, badgeHeight });
        UiKit::drawPanel(painter, badge, badgeHeight / 2.0, UiKit::withAlpha(c.accent, 0.18));
        painter->setFont(opt.font);
        painter->setPen(UiKit::mix(c.accent, c.text, c.dark ? 0.45 : 0.35));
        painter->drawText(badge, Qt::AlignCenter, installed);
    }
    y += titleMetrics.height() + 4;

    // description
    painter->setFont(opt.font);
    painter->setPen(c.muted);
    qsizetype start = 0;
    for (int i = 0; i < lineCount; i++) {
        const bool last = i == lineCount - 1;
        const QString line =
            last ? opt.fontMetrics.elidedText(description.mid(start), Qt::ElideRight, content.width()) : lines.at(i).second.trimmed();
        painter->drawText(place({ content.left(), y, content.width(), opt.fontMetrics.height() }), alignment | Qt::AlignVCenter, line);
        start += lines.at(i).second.size();
        y += opt.fontMetrics.lineSpacing();
    }

    painter->restore();
}

bool ProjectItemDelegate::editorEvent(QEvent* event,
                                      QAbstractItemModel* model,
                                      const QStyleOptionViewItem& option,
                                      const QModelIndex& index)
{
    if (!(event->type() == QEvent::MouseButtonRelease || event->type() == QEvent::MouseButtonPress ||
          event->type() == QEvent::MouseButtonDblClick))
        return false;

    auto mouseEvent = (QMouseEvent*)event;

    if (mouseEvent->button() != Qt::LeftButton)
        return false;

    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, index);

    const QStyle* style = opt.widget == nullptr ? QApplication::style() : opt.widget->style();

    const QStyleOptionViewItem checkboxOpt = makeCheckboxStyleOption(opt, style);

    if (!checkboxOpt.rect.contains(mouseEvent->pos().x(), mouseEvent->pos().y()))
        return false;

    // swallow other events
    // (prevents item being selected or double click action triggering)
    if (event->type() != QEvent::MouseButtonRelease)
        return true;

    emit checkboxClicked(index);
    return true;
}

QStyleOptionViewItem ProjectItemDelegate::makeCheckboxStyleOption(const QStyleOptionViewItem& opt, const QStyle* style) const
{
    QStyleOptionViewItem checkboxOpt = opt;

    checkboxOpt.state &= ~QStyle::State_HasFocus;

    if (checkboxOpt.checkState == Qt::Checked)
        checkboxOpt.state |= QStyle::State_On;
    else
        checkboxOpt.state |= QStyle::State_Off;

    QRect checkboxRect = style->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &checkboxOpt, opt.widget);
    checkboxOpt.rect = QRect(opt.rect.x() + 2 + s_padding, opt.rect.y() + (opt.rect.height() / 2 - checkboxRect.height() / 2),
                             checkboxRect.width(), checkboxRect.height());
    checkboxOpt.rect = QStyle::visualRect(opt.direction, opt.rect, checkboxOpt.rect);

    return checkboxOpt;
}
