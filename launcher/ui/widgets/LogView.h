#pragma once
#include <QAbstractItemView>
#include <QPlainTextEdit>
#include <QQueue>
#include <QTimer>

class QAbstractItemModel;

class LogView : public QPlainTextEdit {
    Q_OBJECT
   public:
    explicit LogView(QWidget* parent = nullptr);
    virtual ~LogView();

    virtual void setModel(QAbstractItemModel* model);
    QAbstractItemModel* model() const;

   public slots:
    void setWordWrap(bool wrapping);
    void setColorLines(bool colorLines);
    void findNext(const QString& what, bool reverse);
    void scrollToBottom();

   public:
    /// New lines are added a few times per second, and only while this is visible. This adds all of them now.
    void flush();

   protected:
    void showEvent(QShowEvent* event) override;

   protected slots:
    void repopulate();
    // note: this supports only appending
    void rowsInserted(const QModelIndex& parent, int first, int last);
    // note: this supports only removing from front
    void rowsRemoved(const QModelIndex& parent, int first, int last);
    void modelDestroyed(QObject* model);

   private:
    void addLines(int maxLines);
    void removeStaleLines();
    void schedule(int delay);

    QAbstractItemModel* m_model = nullptr;
    QTextCharFormat m_defaultFormat;
    bool m_colorLines = true;

    QTimer m_timer;
    /// The number of blocks of every row in the document, as a row can have several lines
    QQueue<int> m_blocks;
    /// The rows at the start of the document that aren't in the model any more. They're followed by the first rows of the model.
    int m_stale = 0;
};
