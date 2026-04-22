#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "qevent.h"
#include <QMainWindow>
#include <QLabel>
#include <QScrollArea>
#include <QPushButton>
#include <QSlider>
#include <QVector>
#include <QPointF>

enum DrawMode { None, Line, Rectangle };

struct Shape {
    DrawMode type;
    QPointF start;
    QPointF end;
};

// Simple subclass to catch mouse events on the image itself
class ImageLabel : public QLabel {
    Q_OBJECT
signals:
    void clicked(QPoint pos);
    void moved(QPoint pos, Qt::MouseButtons buttons);
    void released();

protected:
    void mousePressEvent(QMouseEvent *event) override { emit clicked(event->pos()); }
    void mouseMoveEvent(QMouseEvent *event) override { emit moved(event->pos(), event->buttons()); }
    // void mouseReleaseEvent(QMouseEvent *event) override { emit released(); }
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;

private slots:
    void loadFolder();
    void updateSlice(int index);
    void applyWindowing();
    void handleImageClick(QPoint pos);
    void handleImageMove(QPoint pos, Qt::MouseButtons buttons);
    void handleMouseRelease();
    void clearMeasurement();

private:
    void calculateTotalDistance();

    // UI Elements
    QScrollArea *scrollArea;
    ImageLabel *imageDisplay;
    QLabel *sliceInfoLabel;
    QLabel *measureLabel;
    QSlider *sliceSlider;
    QSlider *brightnessSlider;
    QSlider *contrastSlider;
    QPushButton *btnPrev, *btnNext;

    // Data
    QStringList imageFiles;
    QImage currentOriginal;
    int currentSliceIndex = 0;
    double zoomScale = 1.0;
    int brightnessValue = 0;
    int contrastValue = 0;

    // Drawing/Pan State
    DrawMode currentMode = None;
    bool drawing = false;
    QPointF startPoint, endPoint;
    QVector<QPointF> measurementPoints;
    QVector<Shape> shapes;

    // Panning State
    bool isPanning = false;
    QPoint lastMousePos;
};

#endif // MAINWINDOW_H