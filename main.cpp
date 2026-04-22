

#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[]) {
    QApplication a(argc, argv);
    MainWindow w;
    w.setWindowTitle("Mini CT Viewer - Candidate Assessment"); // [cite: 1, 3]
    w.show();
    return a.exec();
}
