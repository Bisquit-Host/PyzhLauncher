#pragma once

#include <QAction>
#include <QMap>
#include <QMenu>
#include <QSet>
#include <QTimer>
#include <QToolBar>
#include <cstdint>

class FlatButton;
class QHBoxLayout;
class QLineEdit;

/// Bar at the top of a page. Actions that don't fit are moved to a menu at the end.
class WideBar : public QToolBar {
    Q_OBJECT
    // still set by the forms
    Q_PROPERTY(bool useDefaultAction MEMBER m_useDefaultAction)

   public:
    explicit WideBar(const QString& title, QWidget* parent = nullptr);
    explicit WideBar(QWidget* parent = nullptr);
    ~WideBar() override = default;

    /// Actions that come first and are emphasized. They have to be part of the bar.
    void setPrimaryActions(const QList<QAction*>& actions);
    void setSearchField(QLineEdit* field);

    void addAction(QAction* action);
    void addSeparator();

    void insertSpacer(QAction* action);
    void insertSeparator(QAction* before);
    void insertActionBefore(QAction* before, QAction* action);
    void insertActionAfter(QAction* after, QAction* action);

    /// Menu with all of the actions
    QMenu* createContextMenu(QWidget* parent = nullptr, const QString& title = QString());

    void removeAction(QAction* action);

    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    struct BarEntry {
        enum class Type : std::uint8_t { None, Action, Separator, Spacer } type = Type::None;
        QAction* action = nullptr;
    };

    auto getMatching(QAction* act) -> QList<BarEntry>::iterator;
    void rebuild();
    void registerAction(QAction* action);
    void updateOverflow();
    /// @param only The actions to add, null for all of them
    void fillMenu(QMenu* menu, const QSet<QAction*>* only) const;

    QList<BarEntry> m_entries;
    QList<QAction*> m_primary;
    struct Button {
        QAction* action;
        FlatButton* button;
    };
    QList<Button> m_buttons;
    QLineEdit* m_search = nullptr;

    QWidget* m_content;
    QHBoxLayout* m_layout;
    FlatButton* m_more;
    QMenu* m_moreMenu;
    /// actions are usually added one after another
    QTimer m_updateTimer;

    bool m_useDefaultAction = false;
};
