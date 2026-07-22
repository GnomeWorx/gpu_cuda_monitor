#ifndef BLINKENLIGHTS_H
#define BLINKENLIGHTS_H

#include <QWidget>
#include <QTimer>
#include <QVector>

/// High-density LED grid — per-core threshold with fade-in/fade-out.
/// Each LED gets its own activity value; if > threshold it fades in (500ms),
/// if ≤ threshold it fades out (500ms).
class BlinkenLeds : public QWidget
{
    Q_OBJECT
public:
    explicit BlinkenLeds(int ledCount, int cols,
                         QWidget *parent = nullptr);

    /// Set per-core activity values and threshold.
    /// LEDs with value > threshold fade in; others fade out.
    void setActivity(const QVector<double> &values, double threshold);

    /// Set GPU temperature to shift LED colour toward white (30°C = orange, 85°C = warm white)
    void setTemperature(double celsius);

    QSize minimumSizeHint() const override;
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void onTick();
    void rebuildGeometry();

    int m_count;
    int m_cols;
    int m_rows;

    QVector<double> m_values;    // per-core activity (0..100)
    double m_threshold = 75.0;

    QVector<int> m_fadeAlpha;    // 0..255 per LED
    static constexpr int FADE_STEP = 15;  // 17 ticks = ~500ms at 30ms

    QVector<QRect> m_ledRects;
    QTimer *m_tickTimer = nullptr;

    double m_temperature = 30.0;  // °C, used for colour interpolation

    // Colour interpolation helpers
    QColor ledColor() const;  // current interpolated colour based on temp

    QColor m_onColor  = QColor(0xe6, 0x7e, 0x22);  // mid orange
    QColor m_offColor = QColor(0x33, 0x22, 0x11);
    QColor m_bgColor  = QColor(0x0a, 0x0a, 0x0a);
    QColor m_gridColor = QColor(0x22, 0x22, 0x22); // fine charcoal grid
};

#endif
