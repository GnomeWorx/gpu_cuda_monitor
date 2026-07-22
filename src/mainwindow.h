#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QVector>
#include "gpureader.h"

class BlinkenLeds;

class ModelFooter : public QWidget
{
    Q_OBJECT
public:
    explicit ModelFooter(QWidget *parent = nullptr);
    void setModels(const QVector<ModelInfo> &models);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QVector<ModelInfo> m_models;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void onGpuData();

private:
    void setupUI();
    GpuReader *m_reader = nullptr;
    BlinkenLeds *m_cudaGrid = nullptr;
    ModelFooter *m_footer = nullptr;
};

#endif // MAINWINDOW_H
