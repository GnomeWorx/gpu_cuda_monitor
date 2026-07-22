#include "blinkenlights.h"
#include <QPainter>
#include <algorithm>

static constexpr double TEMP_MIN = 30.0;
static constexpr double TEMP_MAX = 85.0;

BlinkenLeds::BlinkenLeds(int ledCount, int cols, QWidget *parent)
    : QWidget(parent)
    , m_count(ledCount)
    , m_cols(cols)
{
    m_rows = (m_count + m_cols - 1) / m_cols;
    m_values.resize(m_count);
    m_fadeAlpha.resize(m_count);

    // Warm up — not lit
    std::fill(m_values.begin(),  m_values.end(),  0.0);
    std::fill(m_fadeAlpha.begin(), m_fadeAlpha.end(), 0);

    m_ledRects.resize(m_count);

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(30);
    connect(m_tickTimer, &QTimer::timeout, this, &BlinkenLeds::onTick);
    m_tickTimer->start();

    setMinimumSize(200, 200);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void BlinkenLeds::setActivity(const QVector<double> &values, double threshold)
{
    m_threshold = threshold;
    if (values.size() == m_count)
        m_values = values;
    // Tick handles fade transitions
}

void BlinkenLeds::setTemperature(double celsius)
{
    m_temperature = celsius;
    update();  // repaint immediately to show colour shift
}

QColor BlinkenLeds::ledColor() const
{
    // Normalise temperature: 0 = cool (30°C), 1 = hot (85°C)
    double t = std::clamp((m_temperature - TEMP_MIN) / (TEMP_MAX - TEMP_MIN), 0.0, 1.0);

    // Dark red → mid orange: R ramps up, G ramps up, B stays low
    // 30°C : (140,  40,   0)  — dark red
    // 57°C : (220, 120,   0)  — dark orange  
    // 85°C : (255, 165,   0)  — mid orange
    return QColor(static_cast<int>(140 + t * (220 - 140)),
                  static_cast<int>( 40 + t * (165 -  40)),
                  static_cast<int>(  0 + t * (  0 -   0)));
}

void BlinkenLeds::onTick()
{
    bool changed = false;
    for (int i = 0; i < m_count; ++i) {
        bool shouldBeLit = (m_values[i] > m_threshold);
        if (shouldBeLit && m_fadeAlpha[i] < 255) {
            m_fadeAlpha[i] = qMin(255, m_fadeAlpha[i] + FADE_STEP);
            changed = true;
        } else if (!shouldBeLit && m_fadeAlpha[i] > 0) {
            m_fadeAlpha[i] = qMax(0, m_fadeAlpha[i] - FADE_STEP);
            changed = true;
        }
    }
    if (changed)
        update();
}

QSize BlinkenLeds::minimumSizeHint() const { return QSize(200, 200); }
QSize BlinkenLeds::sizeHint() const { return QSize(400, 400); }

void BlinkenLeds::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    rebuildGeometry();
}

void BlinkenLeds::rebuildGeometry()
{
    int w = width();
    int h = height();
    if (w < 10 || h < 10) return;

    double cellW = static_cast<double>(w) / m_cols;
    double cellH = static_cast<double>(h) / m_rows;

    double ledW = cellW * 0.60;
    double ledH = cellH * 0.60;
    if (ledW < 1.0) ledW = 1.0;
    if (ledH < 1.0) ledH = 1.0;

    for (int i = 0; i < m_count; ++i) {
        int col = i % m_cols;
        int row = i / m_cols;
        double cx = col * cellW + (cellW - ledW) / 2.0;
        double cy = row * cellH + (cellH - ledH) / 2.0;
        m_ledRects[i] = QRect(static_cast<int>(cx), static_cast<int>(cy),
                              static_cast<int>(ledW), static_cast<int>(ledH));
    }
}

void BlinkenLeds::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);

    p.fillRect(rect(), m_bgColor);

    // Fine charcoal grid between LEDs
    int w = width();
    int h = height();
    if (w > 0 && h > 0) {
        p.setPen(QPen(m_gridColor, 1));
        double cellW = static_cast<double>(w) / m_cols;
        double cellH = static_cast<double>(h) / m_rows;
        // vertical lines
        for (int c = 1; c < m_cols; ++c) {
            int x = static_cast<int>(c * cellW);
            p.drawLine(x, 0, x, h);
        }
        // horizontal lines
        for (int r = 1; r < m_rows; ++r) {
            int y = static_cast<int>(r * cellH);
            p.drawLine(0, y, w, y);
        }
    }

    QColor base = ledColor();  // temperature-interpolated colour

    for (int i = 0; i < m_count; ++i) {
        int a = m_fadeAlpha[i];
        if (a == 0)
            continue;

        QColor c(base);
        c.setAlpha(a);
        p.fillRect(m_ledRects[i], c);
    }
}
