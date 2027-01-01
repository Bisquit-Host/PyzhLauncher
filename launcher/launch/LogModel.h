#pragma once

#include <QAbstractListModel>
#include <QString>
#include "MessageLevel.h"

class LogModel : public QAbstractListModel {
    Q_OBJECT
   public:
    explicit LogModel(QObject* parent = 0);

    int rowCount(const QModelIndex& parent = QModelIndex()) const;
    QVariant data(const QModelIndex& index, int role) const;

    void append(MessageLevel, QString line);
    void clear();

    void suspend(bool suspend);
    bool suspended();

    QString toPlainText();

    int getMaxLines();
    void setMaxLines(int maxLines);
    void setStopOnOverflow(bool stop);
    void setOverflowMessage(const QString& overflowMessage);
    bool isOverFlow();

    void setLineWrap(bool state);
    bool wrapLines() const;
    void setColorLines(bool state);
    bool colorLines() const;

    MessageLevel previousLevel();

    enum Roles { LevelRole = Qt::UserRole };

    struct Entry {
        MessageLevel level = MessageLevel::Unknown;
        QString line;
    };
    /// Replaces everything at once. If it's too much, the oldest lines are left out.
    void setEntries(QList<Entry> entries);

   private: /* data */
    QList<Entry> m_content;
    int m_maxLines = 1000;
    // first line in the circular buffer
    int m_firstLine = 0;
    // number of lines occupied in the circular buffer
    int m_numLines = 0;
    bool m_stopOnOverflow = false;
    QString m_overflowMessage = "OVERFLOW";
    bool m_suspended = false;
    bool m_lineWrap = true;
    bool m_colorLines = true;

   private:
    Q_DISABLE_COPY(LogModel)
};
