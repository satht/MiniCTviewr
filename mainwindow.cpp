#include "mainwindow.h"
#include <QEvent>
#include <QKeyEvent>
#include <QWheelEvent>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QDir>
#include <QPainter>
#include <QScrollBar>
#include <QGuiApplication>
#include <cmath>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    QWidget *centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);

    QVBoxLayout *mainLayout = new QVBoxLayout(centralWidget);

    scrollArea = new QScrollArea(this);
    imageDisplay = new ImageLabel();
    imageDisplay->setAlignment(Qt::AlignCenter);

    scrollArea->setWidget(imageDisplay);
    scrollArea->setWidgetResizable(false);
    mainLayout->addWidget(scrollArea);

    // Info UI
    QHBoxLayout *infoLayout = new QHBoxLayout();
    sliceInfoLabel = new QLabel("Slice: 0/0");
    measureLabel = new QLabel("Distance: 0 px");
    measureLabel->setStyleSheet("color:red; font-weight:bold;");
    infoLayout->addWidget(sliceInfoLabel);
    infoLayout->addStretch();
    infoLayout->addWidget(measureLabel);
    mainLayout->addLayout(infoLayout);

    // Slice Control
    QHBoxLayout *sliceLayout = new QHBoxLayout();
    btnPrev = new QPushButton("Prev");
    btnNext = new QPushButton("Next");
    sliceSlider = new QSlider(Qt::Horizontal);
    sliceLayout->addWidget(btnPrev);
    sliceLayout->addWidget(sliceSlider);
    sliceLayout->addWidget(btnNext);
    mainLayout->addLayout(sliceLayout);

    // Image Adjustments
    brightnessSlider = new QSlider(Qt::Horizontal);
    contrastSlider = new QSlider(Qt::Horizontal);
    brightnessSlider->setRange(-100, 100);
    contrastSlider->setRange(-100, 100);

    mainLayout->addWidget(new QLabel("Brightness"));
    mainLayout->addWidget(brightnessSlider);
    mainLayout->addWidget(new QLabel("Contrast"));
    mainLayout->addWidget(contrastSlider);

    // Action Buttons
    QHBoxLayout *btnLayout = new QHBoxLayout();
    QPushButton *btnOpen = new QPushButton("Open");
    QPushButton *btnClear = new QPushButton("Clear");
    QPushButton *btnPointer = new QPushButton("Pointer");
    QPushButton *btnLine = new QPushButton("Line");
    QPushButton *btnRect = new QPushButton("Rectangle");

    btnLayout->addWidget(btnOpen);
    btnLayout->addWidget(btnClear);
    btnLayout->addWidget(btnPointer);
    btnLayout->addWidget(btnLine);
    btnLayout->addWidget(btnRect);
    mainLayout->addLayout(btnLayout);

    // Logic Connections
    connect(btnOpen, &QPushButton::clicked, this, &MainWindow::loadFolder);
    connect(btnClear, &QPushButton::clicked, this, &MainWindow::clearMeasurement);
    connect(sliceSlider, &QSlider::valueChanged, this, &MainWindow::updateSlice);
    connect(brightnessSlider, &QSlider::valueChanged, this, &MainWindow::applyWindowing);
    connect(contrastSlider, &QSlider::valueChanged, this, &MainWindow::applyWindowing);

    connect(btnPrev, &QPushButton::clicked, this, [=]() { clearMeasurement();
        if (currentSliceIndex > 0) sliceSlider->setValue(currentSliceIndex - 1);
    });

    connect(btnNext, &QPushButton::clicked, this, [=]() { clearMeasurement();
        if (currentSliceIndex < imageFiles.size() - 1) sliceSlider->setValue(currentSliceIndex + 1);
    });

    connect(btnPointer, &QPushButton::clicked, this, [=]() { currentMode = None; });
    connect(btnLine, &QPushButton::clicked, this, [=]() { currentMode = Line; });
    connect(btnRect, &QPushButton::clicked, this, [=]() { currentMode = Rectangle; });

    connect(imageDisplay, &ImageLabel::clicked, this, &MainWindow::handleImageClick);
    connect(imageDisplay, &ImageLabel::moved, this, &MainWindow::handleImageMove);
    connect(imageDisplay, &ImageLabel::released, this, &MainWindow::handleMouseRelease);
}

MainWindow::~MainWindow() {}

void MainWindow::loadFolder()
{
    QString path = QFileDialog::getExistingDirectory(this, "Select Folder");
    if (path.isEmpty()) return;

    QDir dir(path);
    imageFiles = dir.entryList({"*.png","*.jpg", "*.jpeg"}, QDir::Files, QDir::Name);

    for (QString &f : imageFiles) f = path + "/" + f;

    sliceSlider->setRange(0, imageFiles.size() - 1);
    if (!imageFiles.isEmpty()) updateSlice(0);
}

void MainWindow::updateSlice(int index)
{
    if (imageFiles.isEmpty()) return;
    currentSliceIndex = index;
    currentOriginal.load(imageFiles[index]);
    applyWindowing();
    sliceInfoLabel->setText(QString("Slice: %1 / %2").arg(index + 1).arg(imageFiles.size()));
}

void MainWindow::applyWindowing()
{
    if (currentOriginal.isNull()) return;

    brightnessValue = brightnessSlider->value();
    contrastValue   = contrastSlider->value();

    double factor = (259.0 * (contrastValue + 255)) / (255 * (259 - contrastValue));
    QImage img = currentOriginal.convertToFormat(QImage::Format_RGB32);

    for (int y = 0; y < img.height(); y++) {
        QRgb *line = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < img.width(); x++) {
            int r = qBound(0, (int)(factor * (qRed(line[x]) - 128) + 128 + brightnessValue), 255);
            int g = qBound(0, (int)(factor * (qGreen(line[x]) - 128) + 128 + brightnessValue), 255);
            int b = qBound(0, (int)(factor * (qBlue(line[x]) - 128) + 128 + brightnessValue), 255);
            line[x] = qRgb(r, g, b);
        }
    }

    QPixmap pix = QPixmap::fromImage(img);
    QPixmap scaled = pix.scaled(pix.size() * zoomScale, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QPainter painter(&scaled);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(Qt::red, 2));

    // Draw Distance Measurement
    for (int i = 0; i < measurementPoints.size(); i++) {
        QPointF p = measurementPoints[i] * zoomScale;
        painter.drawEllipse(p, 3, 3);
        if (i > 0) painter.drawLine(measurementPoints[i-1] * zoomScale, p);
    }

    // Draw Stored Shapes
    for (auto &s : shapes) {
        if (s.type == Line) painter.drawLine(s.start * zoomScale, s.end * zoomScale);
        else if (s.type == Rectangle) painter.drawRect(QRectF(s.start * zoomScale, s.end * zoomScale));
    }

    // Draw Active Shape
    if (drawing) {
        if (currentMode == Line) painter.drawLine(startPoint * zoomScale, endPoint * zoomScale);
        else if (currentMode == Rectangle) painter.drawRect(QRectF(startPoint * zoomScale, endPoint * zoomScale));
    }

    imageDisplay->setPixmap(scaled);
    imageDisplay->resize(scaled.size());
}

void MainWindow::handleImageClick(QPoint pos)
{
    // Right button starts panning
    if (QGuiApplication::mouseButtons() & Qt::RightButton) {
        isPanning = true;
        lastMousePos = QCursor::pos();
        imageDisplay->setCursor(Qt::ClosedHandCursor);
        return;
    }

    QPointF p = QPointF(pos) / zoomScale;
    if (currentMode == None) {
        measurementPoints.append(p);
        calculateTotalDistance();
    } else {
        startPoint = endPoint = p;
        drawing = true;
    }
    applyWindowing();
}

void MainWindow::handleImageMove(QPoint pos, Qt::MouseButtons buttons)
{
    if (isPanning && (buttons & Qt::RightButton)) {
        QPoint currentGlobalPos = QCursor::pos();
        QPoint delta = currentGlobalPos - lastMousePos;
        lastMousePos = currentGlobalPos;

        scrollArea->horizontalScrollBar()->setValue(scrollArea->horizontalScrollBar()->value() - delta.x());
        scrollArea->verticalScrollBar()->setValue(scrollArea->verticalScrollBar()->value() - delta.y());
        return;
    }

    if (drawing && (buttons & Qt::LeftButton)) {
        endPoint = QPointF(pos) / zoomScale;
        applyWindowing();
    }
}

void MainWindow::handleMouseRelease()
{
    if (isPanning) {
        isPanning = false;
        imageDisplay->setCursor(Qt::ArrowCursor);
    }
    if (drawing) {
        shapes.append({currentMode, startPoint, endPoint});
        drawing = false;
    }
    applyWindowing();
}

void MainWindow::wheelEvent(QWheelEvent *event)
{
    double oldScale = zoomScale;
    zoomScale *= (event->angleDelta().y() > 0) ? 1.1 : 0.9;
    zoomScale = qBound(0.1, zoomScale, 10.0);

    double ratio = zoomScale / oldScale;

    // Zoom relative to cursor
    int hBarValue = scrollArea->horizontalScrollBar()->value();
    int vBarValue = scrollArea->verticalScrollBar()->value();
    int mouseX = event->position().x() - scrollArea->viewport()->rect().x();
    int mouseY = event->position().y() - scrollArea->viewport()->rect().y();

    applyWindowing();

    scrollArea->horizontalScrollBar()->setValue(static_cast<int>((hBarValue + mouseX) * ratio - mouseX));
    scrollArea->verticalScrollBar()->setValue(static_cast<int>((vBarValue + mouseY) * ratio - mouseY));
}

void MainWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Left && currentSliceIndex > 0) sliceSlider->setValue(currentSliceIndex - 1);
    else if (event->key() == Qt::Key_Right && currentSliceIndex < imageFiles.size() - 1) sliceSlider->setValue(currentSliceIndex + 1);
    QMainWindow::keyPressEvent(event);
}

void MainWindow::calculateTotalDistance()
{
    double total = 0;
    for (int i = 1; i < measurementPoints.size(); i++) {
        total += std::hypot(measurementPoints[i].x() - measurementPoints[i-1].x(),
                            measurementPoints[i].y() - measurementPoints[i-1].y());
    }
    measureLabel->setText(QString("Distance: %1 px").arg(qRound(total)));
}

void MainWindow::clearMeasurement()
{
    measurementPoints.clear();
    shapes.clear();
    measureLabel->setText("Distance: 0 px");
    applyWindowing();
}