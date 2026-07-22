#ifndef GPUREADER_H
#define GPUREADER_H

#include <QObject>
#include <QProcess>
#include <QVector>
#include <QString>

struct ModelInfo {
    QString name;       // Model name (e.g., "gemma-4-9b-it:q4_K_M")
    QString process;    // Process name (e.g., "ollama")
    double vramMB = 0;  // VRAM used in MiB
    double gpuUtil = 0; // GPU compute util % for this process
    double tokPerSec = 0; // Estimated tokens/second
    int pid = 0;        // Process ID
};

class GpuReader : public QObject
{
    Q_OBJECT
public:
    explicit GpuReader(QObject *parent = nullptr);

    double util() const { return m_util; }
    double temperature() const { return m_temp; }
    QString gpuName() const { return m_name; }
    const QVector<double>& coreActivity() const { return m_activity; }
    const QVector<ModelInfo>& loadedModels() const { return m_models; }

public slots:
    void refresh();

signals:
    void dataReady();

private:
    void detectModels();
    double estimateTokPerSec(const QString &modelName, double gpuUtil) const;

    double m_util  = 0.0;
    double m_temp  = 30.0;
    QString m_name;
    QVector<double> m_activity;
    QVector<ModelInfo> m_models;
};

#endif // GPUREADER_H
