#include "taskwidget.h"
#include <QMouseEvent>
#include <QInputDialog>
#include <QDateTime> // deadline date/time

// a bunch of stuff for the deadline ui
#include <QDialog>
#include <QVBoxLayout>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QMenu>
#include <QCursor>

static const qint64 DAY_SECONDS = 86400;

void TaskWidget::updatePriorityStyle(){
    QString text;
    QString bg;

    switch (priority)
    {
    case High:
        text = "HIGH";
        bg = "#ff6b6b";
        break;
    case Medium:
        text = "MED";
        bg = "#ffd166";
        break;
    case Low:
        text = "LOW";
        bg = "#4cc9f0";
        break;
    }

    priorityLabel->setText(text);

    priorityLabel->setStyleSheet(
        "QLabel {"
        "color: black;"
        "background-color: " + bg + ";"
               "border-radius: 8px;"
               "padding: 4px 10px;"
               "font-weight: bold;"
               "}"
        );

    setMinimumHeight(35);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

TaskWidget::TaskWidget(const QString &text, Priority p, QWidget *parent) : QWidget(parent), priority(p){
    // constructor

    setObjectName("TaskWidget");
    setAttribute(Qt::WA_StyledBackground, true);

    // base card styling (rounded + hover-safe)
    setStyleSheet(
        "TaskWidget {"
        "border-radius: 12px;"
        "padding: 6px;"
        "}"
        "TaskWidget:hover {"
        "background-color: rgba(255,255,255,0.08);"
        "}"
        );

    checkBox = new QCheckBox; // checkbox to mark the task complete
    label = new QLabel(text); // shows the task text
    priorityLabel = new QLabel; // label that's showing the LOW/MED/HIGH piority
    deleteBtn = new QPushButton("Delete"); // delete button that's hidden until the task is completed

    deadlineLabel = new QLabel("No Deadline"); // placeholder for the deadline
    QPushButton *resetDeadlineBtn = new QPushButton("Reset");
    resetDeadlineBtn->setFixedWidth(60);

    this->setObjectName("TaskWidget");
    this->setAttribute(Qt::WA_StyledBackground, true);

    setAttribute(Qt::WA_StyledBackground, true);
    setMouseTracking(true);

    deleteBtn->setVisible(false); // hide delete button initially, show only when completed

    switch (priority){
    case High:   priorityLabel->setStyleSheet("color:white;" "background-color:#ff6b6b;" "border-radius:6px;" "padding:2px 6px;"); break;   // soft red
    case Medium: priorityLabel->setStyleSheet("color:white;" "background-color:#ffd166;" "border-radius:6px;" "padding:2px 6px;"); break;   // warm yellow
    case Low:    priorityLabel->setStyleSheet("color:white;" "background-color:#4cc9f0;" "border-radius:6px;" "padding:2px 6px;"); break;   // cyan (NOT green)
    }

    priorityBox = new QComboBox; // sets the piorities
    priorityBox->addItem("Low", Low);
    priorityBox->addItem("Medium", Medium);
    priorityBox->addItem("High", High);
    priorityBox->setCurrentIndex(static_cast<int>(priority)); // sets initial selection (med)

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(10, 8, 10, 8);  // LEFT, TOP, RIGHT, BOTTOM
    layout->setSpacing(10);   // setting the layout up horizontally, managing the positions in a row
    layout->addWidget(checkBox);            // checkbox first
    layout->addWidget(label);               // task text next
    layout->addWidget(priorityLabel);       // piority indicator LOW/MED/HIGH
    layout->addWidget(priorityBox);

    layout->addWidget(deadlineLabel); // deadline should display in the UI row
    layout->addWidget(resetDeadlineBtn);

    layout->addStretch();                   // pushes the delete button to the far right
    layout->addWidget(deleteBtn);           // delete button at the end
    updatePriorityStyle();

    connect(checkBox, &QCheckBox::toggled, this, &TaskWidget::updateState); // when checkbox is ticked, update how the task looks
    connect(deleteBtn, &QPushButton::clicked, this, [this](){ // when the delete button is clicked, delete it
        emit requestDelete(this); // tells the main window to delete the current task
    });

    connect(priorityBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index){ // lets the piority be changed
                priority = static_cast<Priority>(index); // updates the enum value

                // update color label
                updatePriorityStyle();
            });

    // reset the deadline
    connect(resetDeadlineBtn, &QPushButton::clicked, this, [this](){
                clearDeadline();
            });

    // rename tasks via double-click
    label->setTextInteractionFlags(Qt::TextSelectableByMouse);
    label->setCursor(Qt::IBeamCursor); // shows the text edit cursor
    label->setToolTip("Double-click to edit");
    label->installEventFilter(this);

    // allows to click on the deadline
    deadlineLabel->setCursor(Qt::PointingHandCursor);
    deadlineLabel->installEventFilter(this);

    // deadline to refresh the deadline automatically
    deadlineTimer = new QTimer(this);
    connect(deadlineTimer, &QTimer::timeout, this, [this](){
        if (hasDeadline) updateDeadlineUI(); // update the display if the deadline exists
    });
    deadlineTimer->start(60000); // every minute
}

void TaskWidget::updateState(){ // update appearance when the checkbox changes
    bool done = checkBox->isChecked(); // checks if the task is completed

    // if done, it should be grey and striked through, if not it should be white
    label->setStyleSheet(done ? "color:gray; text-decoration: line-through;" : "");
    deleteBtn->setVisible(done); // only show delete button when the task is completed
}

// deadline functions

void TaskWidget::setDeadline(const QDateTime &dt){ // set deadline
    deadline = dt;
    hasDeadline = true;
    updateDeadlineUI();
    deadlineLabel->setText(dt.toString("dd MMM yyyy hh:mm"));
}

QDateTime TaskWidget::getDeadline() const{ // get deadline
    return deadline;
}

bool TaskWidget::deadlineExists() const{ // check if the deadline exists
    return hasDeadline;
}

void TaskWidget::clearDeadline(){ // clear the deadline
    hasDeadline = false;
    deadlineLabel->setText("No Deadline");
    updateDeadlineUI();
}

void TaskWidget::updateDeadlineUI(){ // update deadline display/colour
    if (!hasDeadline){ // if there is no deadline
        deadlineLabel->setText("No Deadline");
        deadlineLabel->setStyleSheet("color: white;");
        return;
    }

    QDateTime now = QDateTime::currentDateTime(); // current time
    qint64 secsTo = now.secsTo(deadline); // time difference

    deadlineLabel->setText(deadline.toString("dd MMM yyyy hh:mm"));

    if (secsTo < 0){
        // overdue
        deadlineLabel->setStyleSheet("color: red; font-weight: bold;");
    } else if (secsTo < DAY_SECONDS) {
        // under 24h
        deadlineLabel->setStyleSheet("color: orange;");
    } else {
        // normal
        deadlineLabel->setStyleSheet("color: lightgray;");
    }
}

bool TaskWidget::eventFilter(QObject *obj, QEvent *event){ // edit task section
    if (obj == label && event->type() == QEvent::MouseButtonDblClick){
        bool ok;
        QString newText = QInputDialog::getText(
            this,
            "Edit Task",
            "Task:",
            QLineEdit::Normal,
            label->text(),
            &ok
            );

        if (ok && !newText.isEmpty()){
            label->setText(newText); // update texr
        }
    }

    // click on the deadline to open the dialog
    if (obj == deadlineLabel && event->type() == QEvent::MouseButtonRelease){
        QDialog dialog(this);
        dialog.setWindowTitle("Set Deadline");

        QVBoxLayout layout(&dialog);

        QDateTimeEdit edit;
        edit.setCalendarPopup(true); // allows the calendar popup to show up

        if (hasDeadline)
            edit.setDateTime(deadline);
        else
            edit.setDateTime(QDateTime::currentDateTime());

        layout.addWidget(&edit);

        QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout.addWidget(&buttons);

        QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

        if (dialog.exec() == QDialog::Accepted){
            setDeadline(edit.dateTime()); // apply the selected deadline date
        }

        return true;
    }

    // deadline right-click reset
    if (obj == deadlineLabel && event->type() == QEvent::ContextMenu){
        QMenu menu(this);

        QAction *setAction = menu.addAction("Set deadline");
        QAction *clearAction = menu.addAction("Remove deadline");

        QAction *chosen = menu.exec(QCursor::pos()); // show the menu

        if (chosen == setAction){
            QDateTimeEdit edit;
            edit.setCalendarPopup(true);
            edit.setDateTime(hasDeadline ? deadline : QDateTime::currentDateTime());

            QDialog dialog(this);
            QVBoxLayout layout(&dialog);
            layout.addWidget(&edit);

            QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
            layout.addWidget(&buttons);

            QObject::connect(&buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
            QObject::connect(&buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

            if (dialog.exec() == QDialog::Accepted)
            {
                setDeadline(edit.dateTime());
            }
        }
        else if (chosen == clearAction){
            clearDeadline(); // remove deadline
        }

        return true;
    }

    return QWidget::eventFilter(obj, event); // handles the default
}

// returns these values
QString TaskWidget::getText() const { return label->text(); }
bool TaskWidget::isCompleted() const { return checkBox->isChecked(); }
TaskWidget::Priority TaskWidget::getPriority() const { return priority; }