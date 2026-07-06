#include "mainwindow.h" // main window class

#include <QApplication> // required for any Qt GUI application, DON'T GET RID OF THIS!!
#include <QIcon>

int main(int argc, char *argv[]){
    QApplication a(argc, argv); // creates the object, argc/v let this thing process arguments

    a.setWindowIcon(QIcon("C:/Users/mathw/OneDrive/Desktop/Motivation/CodingIdeas/ToDo/ToDo.png"));

    MainWindow w; // creates an instance of the main window
    w.show(); // shows the window on screen
    return QApplication::exec(); // starts the application's loop
}