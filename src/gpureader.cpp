#include "gpureader.h"
#include <QRandomGenerator>
#include <algorithm>
#include <numeric>
#include <cmath>
#include <QDir>
#include <QFile>
#include <QMap>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>

GpuReader::GpuReader(QObject *parent)
    : QObject(parent)
{
    m_activity.resize(4352);

    QProcess p;
    p.start("nvidia-smi", {"--query-gpu=name", "--format=csv,noheader,nounits"});
    p.waitForFinished(3000);
    m_name = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    if (m_name.isEmpty())
        m_name = QStringLiteral("GPU");
}

void GpuReader::refresh()
{
    // ── GPU util + temp ──
    {
        QProcess p;
        p.start("nvidia-smi", {"--query-gpu=utilization.gpu,temperature.gpu",
                               "--format=csv,noheader,nounits"});
        if (!p.waitForFinished(3000)) { p.kill(); return; }
        QString out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
        QStringList parts = out.split(',');
        if (parts.size() >= 2) {
            m_util = qBound(0.0, parts[0].trimmed().toDouble(), 100.0);
            m_temp = parts[1].trimmed().toDouble();
        }
    }

    // ── VRAM model detection + tok/s ──
    detectModels();

    // ── Per-core activity ──
    static QVector<int> indices(4352);
    static bool seeded = false;
    if (!seeded) {
        std::iota(indices.begin(), indices.end(), 0);
        seeded = true;
    }
    int hotCount = qMin(static_cast<int>(std::ceil(m_util * 4352.0 / 100.0)), 4352);
    m_activity.fill(0.0);
    auto *rng = QRandomGenerator::global();
    for (int i = 0; i < hotCount; ++i) {
        int j = rng->bounded(i, 4352);
        std::swap(indices[i], indices[j]);
        m_activity[indices[i]] = 100.0;
    }

    emit dataReady();
}

// ──────────────────────────────────────────────
// Model detection: nvidia-smi compute apps + ollama ps
// ──────────────────────────────────────────────
void GpuReader::detectModels()
{
    m_models.clear();

    // 1. Get compute apps from nvidia-smi
    QVector<ModelInfo> apps;
    {
        QProcess p;
        p.start("nvidia-smi", {"--query-compute-apps=pid,process_name,used_memory",
                               "--format=csv,noheader"});
        if (!p.waitForFinished(3000)) return;
        QByteArray raw = p.readAllStandardOutput();
        for (const QByteArray &line : raw.split('\n')) {
            if (line.trimmed().isEmpty()) continue;
            // Format: "12345, ollama, 4096 MiB"
            QStringList csv = QString::fromUtf8(line).split(',');
            if (csv.size() < 3) continue;
            ModelInfo mi;
            mi.pid   = csv[0].trimmed().toInt();
            mi.process = csv[1].trimmed();
            QString vram = csv[2].trimmed();
            vram.remove("MiB").remove("mib").remove("Mi");
            vram = vram.trimmed();
            mi.vramMB = vram.toDouble();
            apps.append(mi);
        }
    }

    if (apps.isEmpty()) return;

    // 2. Get per-process GPU utilization from nvidia-smi pmon
    QMap<int, double> pidUtil;
    {
        QProcess p;
        p.start("nvidia-smi", {"pmon", "-c", "1", "-s", "u"});
        if (p.waitForFinished(3000)) {
            QByteArray raw = p.readAllStandardOutput();
            // pmon format: # gpu   pid  type    sm   mem   enc   dec   command
            // Lines with data: "  0  12345  C    45     8     0     0  python"
            for (const QByteArray &line : raw.split('\n')) {
                if (line.trimmed().isEmpty() || line.startsWith('#')) continue;
                QStringList fields = QString::fromUtf8(line).trimmed().split(QRegularExpression("\\s+"));
                if (fields.size() >= 4) {
                    int pid = fields[1].toInt();
                    double sm = fields[3].toDouble();
                    if (pid > 0)
                        pidUtil[pid] = sm;
                }
            }
        }
    }

    // 3. Get Ollama loaded models — parse tabular output
    QStringList ollamaModels;
    {
        QProcess p;
        p.start("ollama", {"ps"});
        if (p.waitForFinished(3000)) {
            QByteArray raw = p.readAllStandardOutput();
            // Parse lines after the header (NAME  ID  SIZE  ...)
            QStringList lines = QString::fromUtf8(raw).split('\n', Qt::SkipEmptyParts);
            for (int i = 1; i < lines.size(); ++i) {  // skip header
                QString line = lines[i].trimmed();
                if (line.isEmpty()) continue;
                // First whitespace-delimited token is the model name
                int sp = line.indexOf(' ');
                if (sp > 0)
                    ollamaModels.append(line.left(sp));
            }
        }
    }
    // Ollama models are associated with any "llama" or "ollama" process in order
    // We can't get PIDs from the text output, so match by process name

    // 4. For non-Ollama processes, try to get model name from cmdline
    auto cmdlineForPid = [](int pid) -> QString {
        QFile f(QStringLiteral("/proc/%1/cmdline").arg(pid));
        if (!f.open(QIODevice::ReadOnly)) return {};
        QByteArray raw = f.readAll();
        f.close();
        // cmdline uses \0 as separator
        return QString::fromUtf8(raw).replace(QChar('\0'), ' ').trimmed();
    };

    int ollamaIdx = 0;
    for (auto &app : apps) {
        app.gpuUtil = pidUtil.value(app.pid, 0.0);

        // Extract short process name from full path
        int lastSlash = app.process.lastIndexOf('/');
        if (lastSlash >= 0)
            app.process = app.process.mid(lastSlash + 1);

        // Match model name
        QString procLower = app.process.toLower();
        if ((procLower.contains("ollama") || procLower.contains("llama")) && ollamaIdx < ollamaModels.size()) {
            app.name = ollamaModels[ollamaIdx++];
        } else if (procLower.contains("llama") && app.process.contains("server")) {
            // llama-server subprocess of Ollama — same model as last Ollama entry
            if (!ollamaModels.isEmpty())
                app.name = ollamaModels.last();
        } else {
            // Try to extract model name from cmdline
            QString cmdline = cmdlineForPid(app.pid);
            // Known patterns: --model, -m, model name in llama.cpp args
            static QRegularExpression modelRx("--model\\s+(?:/\\S+/)?(\\S+)");
            auto match = modelRx.match(cmdline);
            if (match.hasMatch()) {
                app.name = match.captured(1);
            } else {
                app.name = app.process + " (pid " + QString::number(app.pid) + ")";
            }
        }

        // Estimate tok/s
        app.tokPerSec = estimateTokPerSec(app.name, app.gpuUtil);
    }

    m_models = apps;
}

double GpuReader::estimateTokPerSec(const QString &modelName, double gpuUtil) const
{
    // Estimate model parameter count from name
    // Patterns: "gemma-4-9b", "qwen25-coder-14b", "7b", "13b", etc.
    static QRegularExpression sizeRx(R"((\d+)[bB])");
    auto match = sizeRx.match(modelName);
    double paramCount = match.hasMatch() ? match.captured(1).toDouble() : 7.0;

    // RTX 4060 Ti baseline: ~100 tok/s for a 7B Q4 at 100% GPU util
    // Token rate scales roughly as 1/paramCount on the same hardware
    double maxTok = 100.0 * (7.0 / paramCount);
    if (maxTok < 1.0) maxTok = 1.0;

    return maxTok * (gpuUtil / 100.0);
}
