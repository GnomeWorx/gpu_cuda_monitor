#include "mainwindow.h"
#include "gpureader.h"
#include "blinkenlights.h"

#include <QVBoxLayout>
#include <QPainter>
#include <QFontMetrics>
#include <QApplication>
#include <QPalette>
#include <QTimer>

static void applyDarkPalette()
{
    QPalette p;
    p.setColor(QPalette::Window,          QColor(0x1a, 0x1a, 0x1a));
    p.setColor(QPalette::WindowText,      QColor(0xdd, 0xdd, 0xdd));
    p.setColor(QPalette::Base,            QColor(0x22, 0x22, 0x22));
    p.setColor(QPalette::AlternateBase,   QColor(0x2a, 0x2a, 0x2a));
    p.setColor(QPalette::ToolTipBase,     QColor(0x33, 0x33, 0x33));
    p.setColor(QPalette::ToolTipText,     QColor(0xdd, 0xdd, 0xdd));
    p.setColor(QPalette::Text,            QColor(0xdd, 0xdd, 0xdd));
    p.setColor(QPalette::Button,          QColor(0x2a, 0x2a, 0x2a));
    p.setColor(QPalette::ButtonText,      QColor(0xdd, 0xdd, 0xdd));
    p.setColor(QPalette::BrightText,      QColor(0xff, 0x44, 0x44));
    p.setColor(QPalette::Link,            QColor(0x66, 0xbb, 0xff));
    p.setColor(QPalette::Highlight,       QColor(0x44, 0x88, 0xcc));
    p.setColor(QPalette::HighlightedText, QColor(0xff, 0xff, 0xff));
    qApp->setPalette(p);
}

// ── ModelFooter ──────────────────────────────────

ModelFooter::ModelFooter(QWidget *parent)
    : QWidget(parent)
{
    setFixedHeight(28);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void ModelFooter::setModels(const QVector<ModelInfo> &models)
{
    m_models = models;
    update();
}

void ModelFooter::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    int w = width();
    int h = height();

    // ── Background ──
    p.fillRect(rect(), QColor(0x0a, 0x0a, 0x0a));

    if (m_models.isEmpty()) {
        QFont f = p.font();
        f.setPixelSize(12);
        p.setFont(f);
        p.setPen(QColor(0x55, 0x55, 0x55));
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("— no models in VRAM —"));
        return;
    }

    // ── Text ──
    QFont mono("monospace", 10, QFont::Bold);
    mono.setStyleHint(QFont::Monospace);
    mono.setPixelSize(12);
    p.setFont(mono);

    QFontMetrics fm(mono);
    int textY = (h - fm.height()) / 2 + fm.ascent();
    int margin = 10;

    for (int i = 0; i < m_models.size(); ++i) {
        const auto &m = m_models[i];

        // Model name: warm orange glow
        QColor textColor(0xe6, 0x7e, 0x22);

        // Glow pass
        QColor glow(textColor);
        glow.setAlpha(30);
        p.setPen(glow);
        p.drawText(margin + 1, textY + 1, m.name);

        // Solid pass
        p.setPen(textColor);
        p.drawText(margin, textY, m.name);
        margin += fm.horizontalAdvance(m.name) + 6;

        // ── tok/s value: brighter if active ──
        double tok = m.tokPerSec;
        QColor tokColor = (tok > 0.5)
            ? QColor(0xff, 0xcc, 0x44)  // bright gold when active
            : QColor(0x88, 0x66, 0x22); // dim when idle

        QString tokStr = QStringLiteral("%1 tok/s")
            .arg(tok, 0, 'f', (tok >= 10.0) ? 0 : (tok >= 1.0) ? 1 : 2);

        // Glow
        QColor tokGlow(tokColor);
        tokGlow.setAlpha(35);
        p.setPen(tokGlow);
        p.drawText(margin + 1, textY + 1, tokStr);

        // Solid
        p.setPen(tokColor);
        p.drawText(margin, textY, tokStr);
        margin += fm.horizontalAdvance(tokStr) + 6;

        // ── VRAM badge: subtle ──
        QString vram = QStringLiteral("[%1MiB]").arg(static_cast<int>(m.vramMB));
        p.setPen(QColor(0x55, 0x55, 0x55));
        p.drawText(margin, textY, vram);
        margin += fm.horizontalAdvance(vram) + 6;

        // ── Separator dot between models ──
        if (i < m_models.size() - 1) {
            p.setPen(QColor(0x33, 0x33, 0x33));
            p.drawText(margin - 4, textY, QStringLiteral("●"));
            margin += 10;
        }
    }
}

// ── MainWindow ──────────────────────────────────

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_reader = new GpuReader(this);

    auto *timer = new QTimer(this);
    timer->setInterval(1000);
    connect(timer, &QTimer::timeout, m_reader, &GpuReader::refresh);
    connect(m_reader, &GpuReader::dataReady, this, &MainWindow::onGpuData);

    setupUI();
    timer->start();
}

void MainWindow::setupUI()
{
    setWindowTitle("CUDA Cores");
    setMinimumSize(300, 300);
    resize(720, 540);

    applyDarkPalette();

    auto *central = new QWidget(this);
    auto *outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // CUDA core grid
    m_cudaGrid = new BlinkenLeds(4352, 66);
    m_cudaGrid->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    outer->addWidget(m_cudaGrid, 1);

    // Model info footer — LED-vibe text strip
    m_footer = new ModelFooter(this);
    outer->addWidget(m_footer);

    setCentralWidget(central);
}

void MainWindow::onGpuData()
{
    m_cudaGrid->setActivity(m_reader->coreActivity(), 75.0);
    m_cudaGrid->setTemperature(m_reader->temperature());
    m_footer->setModels(m_reader->loadedModels());
}
