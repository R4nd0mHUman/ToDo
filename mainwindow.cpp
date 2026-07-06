// header + ui
#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "taskwidget.h" // represents a singular task

#include <QTime> // current system time
#include <QTimer> // timer functionality
#include <QElapsedTimer> // stopwatch timing

#include <QListWidgetItem> // items inside the task widget (each row of tasks)
#include <QAbstractItemView> // allows the drag/drop options for the list

// Saving/Loading tasks with JSON
#include <QJsonArray> // list of objects
#include <QJsonObject> // key-value
#include <QJsonDocument> // converts JSON <--> bytes
#include <QFile> // reading/writing for the file
#include <QCloseEvent> // intercepts window closing to save

// backgrounds
#include <QFileDialog> // picks the files
#include <QDir>        // handles the directories

// menu
#include <QMenuBar>
#include <QMenu>
#include <QAction> // actions inside menus
#include <QImage>
#include <QColor>
#include <QMap>
#include <QPixmap>
#include <QPalette>
#include <QColorDialog>
#include <QInputDialog>

// pomodoro
#include <QApplication>
#include <QMessageBox>

QVector<SavedTheme> customThemes;
int activeCustomThemeIndex = -1;
QVector<Theme> themeHistory;
int themeHistoryIndex = -1;

static const Theme FOREST = {
    QColor("#2B2F2A"), // base (deep muted green-grey)
    QColor("#3A3F38"), // surface
    QColor("#4A5147"), // surface2
    QColor("#E9EEE6"), // text (soft off-white)
    QColor("#8FAF7A"), // accent (muted sage green)
    QColor("#5C6B57")  // hover
};

static const Theme PINK = {
    QColor("#2A1F24"), // base
    QColor("#3A2A33"), // surface
    QColor("#4A363F"), // surface2
    QColor("#F7EEF3"), // text
    QColor("#E6A9C2"), // accent (muted pink)
    QColor("#6A4A5A")  // hover
};

static const Theme OCEAN = {
    QColor("#1E2A2E"), // base
    QColor("#2C3E44"), // surface
    QColor("#3A5159"), // surface2
    QColor("#EAF4F6"), // text
    QColor("#7FBCC5"), // accent (soft aqua)
    QColor("#4C6F75")  // hover
};

static const Theme FIRE = {
    QColor("#2A1B1B"), // base
    QColor("#3A2323"), // surface
    QColor("#4A2D2D"), // surface2
    QColor("#F6ECEC"), // text
    QColor("#D77A6A"), // accent (soft burnt coral)
    QColor("#6B3A3A")  // hover
};

static const Theme BEIGE = {
    QColor("#E6DBC9"), // base
    QColor("#DCCDB8"), // surface (soft sand)
    QColor("#CDBAA3"), // surface2 (muted beige-tan)
    QColor("#2F2A25"), // text (warm dark brown)
    QColor("#B59E86"), // accent (soft beige)
    QColor("#8F7A65")  // hover (deeper cream-taupe)
};

static const Theme LAVENDER = {
    QColor("#221D2A"), // base (deep muted purple-black)
    QColor("#2F2A3C"), // surface
    QColor("#3D3650"), // surface2
    QColor("#F3F0FA"), // text (lavender-white)
    QColor("#B9A7E6"), // accent (soft lavender)
    QColor("#5A4D78")  // hover (muted violet)
};

static bool isLightColor(const QColor &c)
{
    double luminance =
        0.2126 * c.redF() +
        0.7152 * c.greenF() +
        0.0722 * c.blueF();

    return luminance > 0.6;
}

static QColor dominantColorFromImage(const QImage &image)
{
    QMap<QRgb, int> buckets;

    for (int y = 0; y < image.height(); y += 6) {
        for (int x = 0; x < image.width(); x += 6) {

            QColor c = image.pixelColor(x, y);

            if (c.alpha() < 200)
                continue;

            QRgb key = qRgb(
                c.red() / 32 * 32,
                c.green() / 32 * 32,
                c.blue() / 32 * 32
                );

            buckets[key]++;
        }
    }

    QRgb best = 0;
    int bestCount = 0;

    for (auto it = buckets.begin(); it != buckets.end(); ++it) {
        if (it.value() > bestCount) {
            bestCount = it.value();
            best = it.key();
        }
    }

    return QColor(best);
}

// constructor
MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent), ui(new Ui::MainWindow){
    ui->setupUi(this); // loads UI from .ui file

    connect(ui->timerTypeComboBox, &QComboBox::currentIndexChanged, ui->timerStack, &QStackedWidget::setCurrentIndex);

    ui->timerStack->setCurrentIndex(0); // Stopwatch default

    countdownSecondsRemaining = ui->countdownSpinBox->value() * 60;

    ui->countdownLabel->setText(QString("%1:00")
            .arg(ui->countdownSpinBox->value(), 2, 10, QChar('0')));

    connect(ui->countdownSpinBox, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int value){
                if (!countdownRunning){
                    countdownSecondsRemaining = value * 60;

                    ui->countdownLabel->setText(QString("%1:00")
                            .arg(value, 2, 10, QChar('0'))
                        );
                }
            });

    ui->taskInput->setPlaceholderText("Enter task...");
    ui->taskInput->clear();

    connect(ui->taskInput, &QLineEdit::returnPressed, this, &MainWindow::on_addTaskButton_clicked);

    ui->taskList->setDragDropMode(QAbstractItemView::InternalMove);
    ui->taskList->setDragEnabled(true);
    ui->taskList->setAcceptDrops(true);
    ui->taskList->setDropIndicatorShown(true);
    ui->taskList->setDefaultDropAction(Qt::MoveAction);
    ui->taskList->setSelectionMode(QAbstractItemView::SingleSelection);

    // pomodoro
    pomodoroTimer = new QTimer(this);
    connect(pomodoroTimer, &QTimer::timeout, this, &MainWindow::updatePomodoro);

    // countdown
    countdownTimer = new QTimer(this);
    connect(countdownTimer, &QTimer::timeout, this, &MainWindow::updateCountdown);

    ui->countdownLabel->setText("10:00");

    // time settings
    QMenu *settingsMenu = menuBar()->addMenu("Settings");

    QAction *clock12hAction = settingsMenu->addAction("12 Hour Clock");
    clock12hAction->setCheckable(true);

    QAction *clock24hAction = settingsMenu->addAction("24 Hour Clock");
    clock24hAction->setCheckable(true);
    clock24hAction->setChecked(true); // default

    connect(clock12hAction, &QAction::triggered, this, [this, clock12hAction, clock24hAction]() {
        clockFormat = "12h";
        clock12hAction->setChecked(true);
        clock24hAction->setChecked(false);
    });

    connect(clock24hAction, &QAction::triggered, this, [this, clock12hAction, clock24hAction]() {
        clockFormat = "24h";
        clock24hAction->setChecked(true);
        clock12hAction->setChecked(false);
    });

    /*----------------*
    | FILE MENU       |
    *----------------*/
    QMenu *fileMenu = menuBar()->addMenu("File"); // creates the actual file menu

    QAction *setBackgroundAction = fileMenu->addAction("Set Background"); // adds the action to set the background
    QAction *resetBackgroundAction = fileMenu->addAction("Reset Background"); // reset background action

    // connecting the re/set background actions
    connect(setBackgroundAction, &QAction::triggered, this, &MainWindow::on_actionSet_Background_triggered);
    connect(resetBackgroundAction, &QAction::triggered, this, &MainWindow::on_actionReset_Background_triggered);

    // Theme menu
    QMenu *themeMenu = menuBar()->addMenu("Theme");
    themeMenu->setObjectName("Theme");

    QAction *extractThemeAction = themeMenu->addAction("Extract From Background");
    connect(extractThemeAction, &QAction::triggered, this, &MainWindow::extractThemeFromBackground);

    QAction *darkThemeAction = themeMenu->addAction("Dark Theme"); // dark theme option
    connect(darkThemeAction, &QAction::triggered, this, [this]() {
        backgroundPath.clear();
        applyBaseTheme(true);
    });

    QAction *lightThemeAction = themeMenu->addAction("Light Theme"); // light theme option
    connect(lightThemeAction, &QAction::triggered, this, [this]() {
        backgroundPath.clear();
        applyBaseTheme(false);
    });

    QAction *customColorAction = themeMenu->addAction("Custom Color Theme");

    connect(customColorAction, &QAction::triggered, this, [this]() {

        Theme t;

        t.base = QColorDialog::getColor(Qt::white, this, "Pick BASE color");
        if (!t.base.isValid()) return;

        t.surface = QColorDialog::getColor(Qt::white, this, "Pick SURFACE color");
        if (!t.surface.isValid()) return;

        t.surface2 = QColorDialog::getColor(Qt::white, this, "Pick SURFACE 2 color");
        if (!t.surface2.isValid()) return;

        t.text = QColorDialog::getColor(Qt::white, this, "Pick TEXT color");
        if (!t.text.isValid()) return;

        t.accent = QColorDialog::getColor(Qt::white, this, "Pick ACCENT color");
        if (!t.accent.isValid()) return;

        t.hover = QColorDialog::getColor(Qt::white, this, "Pick HOVER color");
        if (!t.hover.isValid()) return;

        bool ok;
        QString name = QInputDialog::getText(
            this,
            "Theme Name",
            "Enter a name for this theme:",
            QLineEdit::Normal,
            "",
            &ok
            );

        if (!ok || name.isEmpty())
            name = QString("Custom %1").arg(customThemes.size() + 1);

        themeHistory.push_back(t);
        themeHistoryIndex = themeHistory.size() - 1;

        customThemes.push_back({name, t});
        activeCustomThemeIndex = customThemes.size() - 1;

        rebuildCustomThemesMenu();
        applyTheme(t);
    });

    QAction *prevThemeAction = themeMenu->addAction("Previous Custom Theme");
    QAction *nextThemeAction = themeMenu->addAction("Next Custom Theme");

    connect(prevThemeAction, &QAction::triggered, this, [this]() {
        if (customThemes.isEmpty()) return;

        activeCustomThemeIndex =
            (activeCustomThemeIndex - 1 + customThemes.size()) % customThemes.size();

        applyTheme(customThemes[activeCustomThemeIndex].theme);
    });

    connect(nextThemeAction, &QAction::triggered, this, [this]() {
        if (customThemes.isEmpty()) return;

        activeCustomThemeIndex =
            (activeCustomThemeIndex + 1) % customThemes.size();

        applyTheme(customThemes[activeCustomThemeIndex].theme);
    });

    QMenu *customListMenu = themeMenu->addMenu("My Custom Themes");
    customListMenu->setObjectName("MyCustomThemes");

    QAction *resetCustomTheme = themeMenu->addAction("Reset Custom Theme");
    connect(resetCustomTheme, &QAction::triggered, this, [this]() {
        themeActive = false;
        themeColor = QColor();

        applyBaseTheme(true);
    });

    /*----------------------*
    | COLOUR THEME SUBMENU  | (PLEASE FIX THIS)
    *----------------------*/
    QMenu *colorMenu = themeMenu->addMenu("Colour Themes");

    // Forest Green
    QAction *forestAction = colorMenu->addAction("Forest Green");
    connect(forestAction, &QAction::triggered, this, [this]() {
        backgroundPath.clear();
        applyTheme(FOREST);
    });

    // Bubblegum Pink
    QAction *pinkAction = colorMenu->addAction("Bubblegum Pink");
    connect(pinkAction, &QAction::triggered, this, [this]() {
        backgroundPath.clear();
        applyTheme(PINK);
    });

    // Ocean Blue
    QAction *blueAction = colorMenu->addAction("Ocean Blue");
    connect(blueAction, &QAction::triggered, this, [this]() {
        backgroundPath.clear();
        applyTheme(OCEAN);
    });

    // Fiery Red
    QAction *redAction = colorMenu->addAction("Fiery Red");
    connect(redAction, &QAction::triggered, this, [this]() {
        backgroundPath.clear();
        applyTheme(FIRE);
    });

    // Beige Theme
    QAction *beigeAction = colorMenu->addAction("Beige");
    connect(beigeAction, &QAction::triggered, this, [this]() {
        backgroundPath.clear();
        applyTheme(BEIGE);
    });

    // Lavender Theme
    QAction *lavenderAction = colorMenu->addAction("Lavender");
    connect(lavenderAction, &QAction::triggered, this, [this]() {
        backgroundPath.clear();
        applyTheme(LAVENDER);
    });

    applyBaseTheme(true); // DEFAULT DARK THEME

    /*------------*
    | CLOCK TIMER |
    *------------*/

    // create timer for digital clock
    timer = new QTimer(this);

    // connect timeout signal to update clock every second
    connect(timer, &QTimer::timeout, this, [this]() { // lambda function ([this]()) runs every timeout
        // get current system time and display it in hh:mm:ss format
        QTime now = QTime::currentTime();

        if (clockFormat == "12h") {
            ui->clockLabel->setText(now.toString("hh:mm:ss AP"));
        } else {
            ui->clockLabel->setText(now.toString("HH:mm:ss"));
        }
    });

    timer->start(1000);


    /*----------------*
    | STOPWATCH TIMER |
    *----------------*/
    // create stopwatch update timer (UI refresh timer)
    stopwatchTimer = new QTimer(this);

    // connect timeout signal to update stopwatch display
    connect(stopwatchTimer, &QTimer::timeout, this, [this](){
        // get elapsed time from stopwatch (in milliseconds)
        qint64 ms = totalElapsed;

        if (running) {
            ms += stopwatch.elapsed(); // adds the current running time
        }

        int secs = ms / 1000; // ms to s
        int hours = secs / 3600;
        int mins  = (secs % 3600) / 60;

        secs      = secs % 60; // the remaining seconds

        ui->stopwatchLabel->setText(QString("%1:%2:%3") // formatting as HH:MM:SS
                                        .arg(hours, 2, 10, QChar('0'))
                                        .arg(mins,  2, 10, QChar('0'))
                                        .arg(secs,  2, 10, QChar('0'))
                                    );
    });

    stopwatchTimer->start(1000); // FIXED: no need for 100ms updates
    loadTasks(); // loads saved tasks from file
}

// destructor
MainWindow::~MainWindow(){
    saveTasks(); // save tasks when app closes
    delete ui; // cleans the ui memory
}


// when STOPWATCH buttons are clicked:
void MainWindow::on_startButton_clicked(){
    if (!running){
        stopwatch.start(); // start measuring time + mark as running
        running = true;
    }

    stopwatchTimer->start(1000); // make sure the ui updates
}

void MainWindow::on_pauseButton_clicked(){
    if (running){
        totalElapsed += stopwatch.elapsed(); // add elapsed time to total
        running = false; // stop running
    }

    stopwatchTimer->stop(); // stop the ui updates
}

void MainWindow::on_resetButton_clicked(){
    running = false;        // stop stopwatch
    totalElapsed = 0;       // reset time
    stopwatchTimer->stop(); // stop updates

    ui->stopwatchLabel->setText("00:00:00"); // reset display
}

void MainWindow::on_countdownStartButton_clicked(){
    if (countdownRunning)
        return;

    if (countdownSecondsRemaining <= 0){
        countdownSecondsRemaining =
            ui->countdownSpinBox->value() * 60;
    }

    countdownRunning = true;
    countdownTimer->start(1000);
}

void MainWindow::on_countdownPauseButton_clicked(){
    countdownRunning = false;
    countdownTimer->stop();
}

void MainWindow::on_countdownResetButton_clicked(){
    countdownRunning = false;
    countdownTimer->stop();

    countdownSecondsRemaining = ui->countdownSpinBox->value() * 60;

    int mins = countdownSecondsRemaining / 60;
    int secs = countdownSecondsRemaining % 60;

    ui->countdownLabel->setText(QString("%1:%2")
            .arg(mins, 2, 10, QChar('0'))
            .arg(secs, 2, 10, QChar('0'))
        );
}

void MainWindow::updateCountdown()
{
    if (!countdownRunning)
        return;

    countdownSecondsRemaining--;

    int mins = countdownSecondsRemaining / 60;
    int secs = countdownSecondsRemaining % 60;

    ui->countdownLabel->setText(QString("%1:%2")
            .arg(mins, 2, 10, QChar('0'))
            .arg(secs, 2, 10, QChar('0'))
        );

    if (countdownSecondsRemaining > 0)
        return;

    countdownRunning = false;

    countdownTimer->stop();

    QApplication::beep();
    QMessageBox::information(
        this,
        "Countdown Complete",
        "The countdown timer has finished!"
        );
}

void MainWindow::on_pomodoroStartButton_clicked()
{
    if (pomodoroRunning)
        return;

    if (completedSessions == 0){
        totalSessions = ui->sessionSpinBox->value();
        pomodoroSecondsRemaining = ui->workSpinBox->value() * 60;

        workSession = true;
    }

    pomodoroRunning = true;
    pomodoroTimer->start(1000);
}

void MainWindow::on_pomodoroPauseButton_clicked(){
    pomodoroRunning = false;
    pomodoroTimer->stop();
}

void MainWindow::on_pomodoroResetButton_clicked(){
    pomodoroRunning = false;
    pomodoroTimer->stop();

    completedSessions = 0;
    workSession = true;

    pomodoroSecondsRemaining = ui->workSpinBox->value() * 60;

    ui->pomodoroLabel->setText(QString("%1:%2")
            .arg(pomodoroSecondsRemaining / 60, 2, 10, QChar('0'))
            .arg(pomodoroSecondsRemaining % 60, 2, 10, QChar('0'))
            .arg(completedSessions)
            .arg(totalSessions)
        );
}

void MainWindow::updatePomodoro()
{
    if (!pomodoroRunning)
        return;

    pomodoroSecondsRemaining--;

    int mins = pomodoroSecondsRemaining / 60;
    int secs = pomodoroSecondsRemaining % 60;

    QString mode = workSession
                       ? "FOCUS"
                       : "BREAK";

    ui->pomodoroLabel->setText(QString("%1 %2:%3 (%4/%5)")
            .arg(mode)
            .arg(mins, 2, 10, QChar('0'))
            .arg(secs, 2, 10, QChar('0'))
            .arg(completedSessions)
            .arg(totalSessions)
        );

    if (pomodoroSecondsRemaining > 0)
        return;

    QApplication::beep();

    if (workSession){
        completedSessions++;

        if (completedSessions >= totalSessions){
            pomodoroRunning = false;
            pomodoroTimer->stop();

            ui->pomodoroLabel->setText("Completed!");

            QMessageBox::information(this, "Pomodoro Complete", "All Pomodoro sessions completed!");
            return;
        }

        QMessageBox::information(this, "Pomodoro", "Focus session complete.\nTime for a break!");
        workSession = false;

        pomodoroSecondsRemaining = ui->breakSpinBox->value() * 60;
    } else {
        QMessageBox::information(this, "Pomodoro", "Break finished.\nBack to work!");
        workSession = true;

        ui->pomodoroLabel->setText(QString("%1:%2  (%3/%4)")
                .arg(pomodoroSecondsRemaining / 60, 2, 10, QChar('0'))
                .arg(pomodoroSecondsRemaining % 60, 2, 10, QChar('0'))
                .arg(completedSessions)
                .arg(totalSessions)
            );

        pomodoroSecondsRemaining = ui->workSpinBox->value() * 60;
    }
}

// Task Buttons!!
void MainWindow::on_addTaskButton_clicked(){
    // get input text while ignoring the empty output
    QString text = ui->taskInput->text();
    if (text.isEmpty()) return;

    // create a list item and its piority widget
    auto *item = new QListWidgetItem;
    auto *task = new TaskWidget(text, TaskWidget::Medium, ui->taskList);

    item->setSizeHint(task->sizeHint()); // matches the item size to the widget

    // add to list and add the widget to the item
    ui->taskList->addItem(item);
    ui->taskList->setItemWidget(item, task);

    // remove item and delete the widget
    connect(task, &TaskWidget::requestDelete, this, [this, task]() {
        for (int i = 0; i < ui->taskList->count(); i++) {
            QListWidgetItem *item = ui->taskList->item(i);

            if (ui->taskList->itemWidget(item) == task) {
                delete ui->taskList->takeItem(i);
                delete task;
                break;
            }
        }
    });
    ui->taskInput->clear(); // clears the input field
    ui->taskInput->setFocus();
}

// save tasks to JSON file
void MainWindow::saveTasks(){
    QJsonObject root; // root JSON object

    root["background"] = backgroundPath; // save background path
    root["clockFormat"] = clockFormat;
    root["themeActive"] = themeActive;
    if (themeActive)
        root["themeColor"] = themeColor.name();
    else
        root["themeColor"] = "";
    QJsonArray arr; // task array

    QJsonArray themesArr;

    for (const auto &t : customThemes) {
        QJsonObject obj;
        obj["name"] = t.name;
        obj["base"] = t.theme.base.name();
        obj["surface"] = t.theme.surface.name();
        obj["surface2"] = t.theme.surface2.name();
        obj["text"] = t.theme.text.name();
        obj["accent"] = t.theme.accent.name();
        obj["hover"] = t.theme.hover.name();

        themesArr.append(obj);
    }

    root["customThemes"] = themesArr;
    root["activeCustomThemeIndex"] = activeCustomThemeIndex;

    for (int i = 0; i < ui->taskList->count(); i++) {
        // get item and widget
        QListWidgetItem *item = ui->taskList->item(i);
        TaskWidget *task = qobject_cast<TaskWidget*>(ui->taskList->itemWidget(item));

        if (!task) continue; // skip if invalid

        QJsonObject obj;
        // save text, completion status and piority
        obj["text"] = task->getText();
        obj["done"] = task->isCompleted();
        obj["priority"] = task->getPriority();

        if (task->deadlineExists()) {
            obj["deadline"] = task->getDeadline().toString(Qt::ISODate);
        }

        arr.append(obj); // add it to the array
    }

    root["tasks"] = arr; // attach the array to the root

    QFile file("tasks.json"); // file name
    if (!file.open(QIODevice::WriteOnly)) return; // open for writing
    file.write(QJsonDocument(root).toJson()); // write into the JSON file
    file.close(); // close it
}

// load tasks from JSON
void MainWindow::loadTasks(){
    QFile file("tasks.json"); // open file (again)
    if (!file.open(QIODevice::ReadOnly)) return;

    QByteArray data = file.readAll(); // only reads the entire thing once

    QJsonObject root = QJsonDocument::fromJson(data).object();
    clockFormat = root["clockFormat"].toString("24h");

    backgroundPath = root["background"].toString(); // load the background path

    themeActive = root["themeActive"].toBool(false);

    QString colorStr = root["themeColor"].toString();
    if (themeActive && !colorStr.isEmpty()) {
        themeColor = QColor(colorStr);
        applyColorTheme(themeColor);
    }

    if (!backgroundPath.isEmpty()) {
        resetUI(); // reset styles

        applyBackground(backgroundPath); // applies the background
    }

    QJsonArray themesArr = root["customThemes"].toArray();
    customThemes.clear();

    for (const auto &v : themesArr) {
        auto obj = v.toObject();

        Theme t;
        t.base    = QColor(obj["base"].toString());
        t.surface = QColor(obj["surface"].toString());
        t.surface2 = QColor(obj["surface2"].toString());
        t.text    = QColor(obj["text"].toString());
        t.accent  = QColor(obj["accent"].toString());
        t.hover   = QColor(obj["hover"].toString());

        customThemes.push_back({obj["name"].toString(), t});
    }

    activeCustomThemeIndex = root["activeCustomThemeIndex"].toInt(-1);

    rebuildCustomThemesMenu();

    QJsonArray arr = root["tasks"].toArray(); // load tasks array

    for (const QJsonValue &v : std::as_const(arr)) {
        auto obj = v.toObject(); // convert to object

        auto *item = new QListWidgetItem;
        auto *task = new TaskWidget(obj["text"].toString(), static_cast<TaskWidget::Priority>(obj["priority"].toInt()));


        item->setSizeHint(task->sizeHint());

        ui->taskList->addItem(item);
        ui->taskList->setItemWidget(item, task);

        connect(task, &TaskWidget::requestDelete, this, [this, task]() {
            for (int i = 0; i < ui->taskList->count(); i++) {
                QListWidgetItem *item = ui->taskList->item(i);

                if (ui->taskList->itemWidget(item) == task) {
                    delete ui->taskList->takeItem(i);
                    delete task;
                    break;
                }
            }
        });

        if (obj["done"].toBool()) {
            auto *check = task->findChild<QCheckBox*>(); // find checkbox
            if (check) check->setChecked(true); // restore completion
        }

        if (obj.contains("deadline")) {
            task->setDeadline(QDateTime::fromString(obj["deadline"].toString(), Qt::ISODate));
        }
    }

    if (activeCustomThemeIndex >= 0 && activeCustomThemeIndex < customThemes.size()) {
        applyTheme(customThemes[activeCustomThemeIndex].theme);
    }
}


void MainWindow::applyBackground(const QString &path)
{
    if (path.isEmpty())
        return;

    backgroundPixmap = QPixmap(path);
    if (backgroundPixmap.isNull())
        return;

    QPalette palette;
    palette.setBrush(QPalette::Window, backgroundPixmap.scaled(
                                           size(),
                                           Qt::KeepAspectRatio,   // IMPORTANT: no cropping
                                           Qt::SmoothTransformation
                                           ));

    setAutoFillBackground(true);
    setPalette(palette);
}

// background functions
void MainWindow::on_actionSet_Background_triggered(){
    QString file = QFileDialog::getOpenFileName(this, "Select Background Image", "", "Images (*.png *.jpg *.jpeg)");

    if (file.isEmpty()) return; // cancel if none selected

    backgroundPath = file; // store path
    resetUI(); // reset styles

    applyBackground(backgroundPath); // apply background
}

// extract the theme from the image
void MainWindow::extractThemeFromBackground()
{
    if (backgroundPixmap.isNull())
        return;

    QImage image = backgroundPixmap.toImage();
    if (image.isNull())
        return;

    QColor base = dominantColorFromImage(image);

    applyExtractedTheme(base);
}

void MainWindow::on_actionReset_Background_triggered(){
    backgroundPath.clear(); // remove stored path
    applyBaseTheme(true); // FIXED: default to dark
}

void MainWindow::resetUI(){
    this->setStyleSheet(""); // clear window styles

    ui->clockLabel->setStyleSheet("");
    ui->stopwatchLabel->setStyleSheet("");
    ui->taskInput->setStyleSheet("");

    ui->addTaskButton->setStyleSheet("");
    ui->startButton->setStyleSheet("");
    ui->pauseButton->setStyleSheet("");
    ui->resetButton->setStyleSheet("");
}

void MainWindow::applyColorTheme(const QColor &color)
{
    themeActive = true;
    themeColor = color;

    applyExtractedTheme(color);
}

// different colour themes
void MainWindow::applyTheme(const Theme &t)
{
    themeActive = true;

    resetUI();

    QString base = t.base.name();
    QString surface = t.surface.name();
    QString surface2 = t.surface2.name();
    QString text = t.text.name();
    QString accent = t.accent.name();
    QString hover = t.hover.name();

    this->setStyleSheet(QString(
                            "QMainWindow { background-color: %1; }"

                            "QLabel { color: %4; }"

                            "QLineEdit, QSpinBox, QComboBox {"
                            "background-color: %2;"
                            "color: %4;"
                            "border: 1px solid %3;"
                            "}"

                            "QPushButton {"
                            "background-color: %3;"
                            "color: %4;"
                            "border-radius: 6px;"
                            "padding: 6px;"
                            "}"

                            "QPushButton:hover { background-color: %6; }"

                            "QMenuBar { background-color: %1; color: %4; }"
                            "QMenu { background-color: %2; color: %4; }"
                            "QMenu::item:selected { background-color: %3; }"

                            "QListWidget { background-color: %2; border: none; }"

                            "TaskWidget {"
                            "background-color: %2;"
                            "border-radius: 10px;"
                            "padding: 6px;"
                            "}"

                            "TaskWidget:hover { background-color: %6; }"
                            )
                            .arg(base, surface, surface2, text, accent, hover));

    ui->clockLabel->setStyleSheet("color: " + accent);
    ui->stopwatchLabel->setStyleSheet("color: " + accent);
}

// apply dark/light theme
void MainWindow::applyBaseTheme(bool dark){
    resetUI();

    if (dark) { // apply dark styles
        this->setStyleSheet(
            "QMainWindow { background-color: #2b2b2b; }"

            "QLabel { color: white; }"
            "QLineEdit { color: white; background-color: #3a3a3a; }"
            "QPushButton { color: white; background-color: #444; }"

            "QMenuBar { background-color: #2b2b2b; color: white; }"
            "QMenuBar::item:selected { background: #444; }"

            "QMenu { background-color: #2b2b2b; color: white; }"
            "QMenu::item:selected { background-color: #444; }"

            "QListWidget { background-color: #2b2b2b; border: none; }"
            "QListWidget::item { background-color: transparent; }"

            "QListWidget::item { margin: 6px; }"

            "TaskWidget {"
            "background-color: rgba(255,255,255,0.05);"
            "border-radius: 10px;"
            "padding: 6px;"
            "}"

            "TaskWidget:hover {"
            "background-color: rgba(255,255,255,0.12);"
            "}"
            );
    } else { // apply light styles
        this->setStyleSheet(
            "QMainWindow { background-color: #ffffff; }"

            "QLabel { color: #111111; }"

            "QLineEdit { color: #111111; background-color: #f0f0f0; }"

            "QPushButton { color: #111111; background-color: #e0e0e0; }"
            "QPushButton:hover { background-color: #d6d6d6; }"

            "QSpinBox, QDoubleSpinBox {"
            "color: #111111;"
            "background-color: #f0f0f0;"
            "}"

            "QComboBox {"
            "color: #111111;"
            "background-color: #f0f0f0;"
            "}"

            "QComboBox QAbstractItemView {"
            "color: #111111;"
            "background-color: #ffffff;"
            "selection-background-color: #cce6ff;"
            "}"

            "QMenuBar { background-color: #ffffff; color: #111111; }"
            "QMenuBar::item:selected { background: #ddd; }"

            "QMenu { background-color: #ffffff; color: #111111; }"
            "QMenu::item:selected { background-color: #ddd; }"

            "QListWidget { background-color: #ffffff; border: none; }"
            "QListWidget::item { margin: 6px; }"

            "TaskWidget {"
            "background-color: #f8f8f8;"
            "border-radius: 10px;"
            "}"

            "TaskWidget:hover {"
            "background-color: #eeeeee;"
            "}"
            );
    }
}

void MainWindow::applyExtractedTheme(const QColor &color)
{
    resetUI();

    QColor base = color;

    QColor bg = base.darker(180);
    QColor surface = base.darker(140);
    QColor accent = base.lighter(140);

    QColor text = isLightColor(base) ? Qt::black : Qt::white;

    this->setStyleSheet(QString(
                            "QMainWindow { background-color: %1; }"
                            "QLabel { color: %4; }"
                            "QPushButton { background-color: %3; color: %4; }"
                            "QLineEdit, QSpinBox, QComboBox { background-color: %2; color: %4; }"
                            )
                            .arg(bg.name(), surface.name(), accent.name(), text.name()));
}

void MainWindow::rebuildCustomThemesMenu()
{
    QMenu *themeMenu = menuBar()->findChild<QMenu*>("Theme");
    if (!themeMenu) return;

    // Find or create submenu
    QMenu *customListMenu = themeMenu->findChild<QMenu*>("MyCustomThemes");

    if (!customListMenu) {
        customListMenu = themeMenu->addMenu("My Custom Themes");
        customListMenu->setObjectName("MyCustomThemes");
    }

    customListMenu->clear();

    for (int i = 0; i < customThemes.size(); i++) {
        const auto &saved = customThemes[i];

        QAction *a = customListMenu->addAction(saved.name);

        connect(a, &QAction::triggered, this, [this, i]() {
            activeCustomThemeIndex = i;
            applyTheme(customThemes[i].theme);
        });
    }
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);

    if (!backgroundPixmap.isNull()) {
        QPalette palette;
        palette.setBrush(QPalette::Window, backgroundPixmap.scaled(
                                               size(),
                                               Qt::KeepAspectRatio,
                                               Qt::SmoothTransformation
                                               ));

        setPalette(palette);
    }
}

// close (auto save)
void MainWindow::closeEvent(QCloseEvent *event){
    saveTasks(); // save tasks before closing
    QMainWindow::closeEvent(event); // calls the base class handler for closing the window
}