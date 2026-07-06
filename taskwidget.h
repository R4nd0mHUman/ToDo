#ifndef TASKWIDGET_H // if not defined, then define it
#define TASKWIDGET_H

#pragma once // just to make sure it's extra safe (saw this online, think it won't do much but don't wanna get rid of it)

#include <QWidget> // base class for all UI stuff
#include <QCheckBox> // adds check boxes (duh)
#include <QLabel> // text display
#include <QPushButton> // buttons...
#include <QHBoxLayout> // Horizontal Layout Manager!! (arranges the stuff in a row)
#include <QComboBox>
#include <QDateTime> // for the date deadline stuff

#include <QEvent> // needed for the eventFilter
#include <QTimer> // for automatic deadline updates

class TaskWidget : public QWidget { // this is representing ONE task in the ToDo list
    Q_OBJECT // enables the signal/slot system (for piorities and things)

public:
    enum Priority { Low = 0, Medium = 1, High = 2 };

    // constructor (taking the task, piority level, etc.)
    explicit TaskWidget(const QString &text, Priority p, QWidget *parent = nullptr);

    QString getText() const; // returns task text
    bool isCompleted() const; // checks whether the task is completed
    Priority getPriority() const; // returns the task piority

    // for the deadline things
    void setDeadline(const QDateTime &dt);
    QDateTime getDeadline() const;
    bool deadlineExists() const;
    void clearDeadline();

signals:
    void requestDelete(TaskWidget *self); // emitted when the delete button is pressed, "self" lets it know which task to delete

private slots: // called internally when the checkbox changes state (unticked to ticked)
    void updateState(); // updates the visuals

private:
    QCheckBox *checkBox;
    QComboBox *priorityBox;
    QLabel *label; // displays the text
    QLabel *priorityLabel; // low/med/high
    QPushButton *deleteBtn; // for deleting the task when its done

    QLabel *deadlineLabel;

    Priority priority;

    // deadline data
    QDateTime deadline;
    bool hasDeadline = false;
    QTimer *deadlineTimer = nullptr; // keeps deadline colours updated automatically
    void updateDeadlineUI();
    void updatePriorityStyle();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;
};

#endif // TASKWIDGET_H