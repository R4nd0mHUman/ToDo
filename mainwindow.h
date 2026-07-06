#ifndef MAINWINDOW_H // if not defined, then define it.
#define MAINWINDOW_H

#include <QMainWindow>
#include <QTimer>
#include <QElapsedTimer>
#include <QCloseEvent> // handles the window closing
#include <QColor> // handles the colours
#include <QVector>

// set themes
struct Theme {
    QColor base;
    QColor surface;
    QColor surface2;
    QColor text;
    QColor accent;
    QColor hover;
};

struct SavedTheme {
    QString name;
    Theme theme;
};

extern QVector<SavedTheme> customThemes;
extern int activeCustomThemeIndex;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow { // the main window class is inheriting from the QMainWindow class
    Q_OBJECT // this allows for signals and slot mechanisms

public:
    explicit MainWindow(QWidget *parent = nullptr); // constructor
    ~MainWindow() override; // destructor

private slots:
    // for when these buttons are clicked
    void on_startButton_clicked();
    void on_pauseButton_clicked();
    void on_resetButton_clicked();
    void on_addTaskButton_clicked();

    // for re/setting the background
    void on_actionSet_Background_triggered();
    void on_actionReset_Background_triggered();
    // picks the colour from the background
    void extractThemeFromBackground();

    // pomodoro
    void on_pomodoroStartButton_clicked();
    void on_pomodoroPauseButton_clicked();
    void on_pomodoroResetButton_clicked();
    void updatePomodoro();

    // Countdown
    void on_countdownStartButton_clicked();
    void on_countdownPauseButton_clicked();
    void on_countdownResetButton_clicked();

    void updateCountdown();

private:
    Ui::MainWindow *ui; // points to things from the mainwindow.ui file
    QTimer* timer; // points to the general timer

    QElapsedTimer stopwatch;
    QTimer* stopwatchTimer;
    bool running = false; // flag indicating if the stopwatch is currently running
    qint64 totalElapsed = 0; // stores the total elapsed time in ms (default)

    // save/load task data
    void saveTasks();
    void loadTasks();

    QString backgroundPath; // stores the file path of the selected background image
    void applyBackground(const QString &path);
    QPixmap backgroundPixmap;

    // stores the extracted theme colour and says whether the theme is active
    QColor themeColor;
    bool themeActive = false;

    void resetUI(); // resets ui elements to their default state
    void applyBaseTheme(bool dark); // applies base theme (dark/light)
    void applyExtractedTheme(const QColor &color); // applies the theme based on the extracted colour

    void applyColorTheme(const QColor &color); // for different coloured themes
    void applyTheme(const Theme &t);

    void rebuildCustomThemesMenu();

    // pomodoro
    QTimer *pomodoroTimer;
    int pomodoroSecondsRemaining = 1500;
    bool pomodoroRunning = false;
    bool workSession = true;
    int totalSessions = 0;
    int completedSessions = 0;

    // countdown
    QTimer *countdownTimer = nullptr;
    int countdownSecondsRemaining = 600; // 10 min default
    bool countdownRunning = false;

    // time
    QString clockFormat = "24h"; // "12h" or "24h"

protected:
    void closeEvent(QCloseEvent *event) override; // handles the window closing
    void resizeEvent(QResizeEvent *event) override;
};

#endif //MAINWINDOW_H