#include "ProjectDescriptionPage.h"

#include "VariableSizedImageObject.h"

#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>

#include "ui/themes/UiKit.h"

ProjectDescriptionPage::ProjectDescriptionPage(QWidget* parent) : QTextBrowser(parent), m_image_text_object(new VariableSizedImageObject)
{
    m_image_text_object->setParent(this);
    document()->documentLayout()->registerHandler(QTextFormat::ImageObject, m_image_text_object.get());
    document()->setDocumentMargin(14);
    document()->setIndentWidth(20);
}

void ProjectDescriptionPage::setContent(const QString& html)
{
    setHtml(html);
    const auto c = UiKit::colors(palette());
    QTextCursor edit(document());
    edit.beginEditBlock();
    for (auto block = document()->begin(); block.isValid(); block = block.next()) {
        QTextCursor cursor(block);
        QTextBlockFormat format;
        if (block.blockFormat().hasProperty(QTextFormat::BlockTrailingHorizontalRulerWidth)) {
            format.setBackground(c.border);  // horizontal lines are white in dark mode otherwise
        } else if (!block.textList() && !cursor.currentTable()) {
            format.setLineHeight(120, QTextBlockFormat::ProportionalHeight);
        }
        cursor.mergeBlockFormat(format);
    }
    edit.endEditBlock();
    moveCursor(QTextCursor::Start);
    verticalScrollBar()->setValue(0);
}

void ProjectDescriptionPage::setMetaEntry(QString entry)
{
    if (m_image_text_object)
        m_image_text_object->setMetaEntry(entry);
}

void ProjectDescriptionPage::flush()
{
    if (m_image_text_object)
        m_image_text_object->flush();
}
