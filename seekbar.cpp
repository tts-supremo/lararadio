#include "seekbar.h"

#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QtMath>

namespace {
constexpr int kSegments = 33;
const QColor kLit(0, 255, 0);      // mesmo verde aceso do VuMeter
const QColor kUnlit(0, 60, 0);     // mesmo verde apagado do VuMeter
const QColor kDisabledLit(100, 100, 100);
const QColor kDisabledUnlit(45, 45, 45);
}

SeekBar::SeekBar(QWidget *parent)
    : QSlider(Qt::Horizontal, parent)
{
    setMinimum(0);
    setMaximum(0);
    // O intervalo é em segundos: as setas andam 1 s e Page Up/Down, 10 s.
    setSingleStep(1);
    setPageStep(10);
    setTracking(true);
    setFocusPolicy(Qt::StrongFocus);

    connect(this, &QSlider::valueChanged, this, &SeekBar::refreshTexts);
    connect(this, &QSlider::rangeChanged, this, &SeekBar::refreshTexts);
    refreshTexts();
}

QString SeekBar::formatTime(qint64 seconds)
{
    if (seconds < 0)
        seconds = 0;

    const qint64 hours = seconds / 3600;
    const qint64 minutes = (seconds % 3600) / 60;
    const qint64 secs = seconds % 60;

    if (hours > 0) {
        return QStringLiteral("%1:%2:%3")
            .arg(hours)
            .arg(minutes, 2, 10, QChar('0'))
            .arg(secs, 2, 10, QChar('0'));
    }

    return QStringLiteral("%1:%2")
        .arg(minutes, 2, 10, QChar('0'))
        .arg(secs, 2, 10, QChar('0'));
}

void SeekBar::refreshTexts()
{
    const bool hasMedia = maximum() > minimum();
    const QString elapsed = hasMedia ? formatTime(value()) : QStringLiteral("--:--");
    const QString total = hasMedia ? formatTime(maximum()) : QStringLiteral("--:--");

    const QString description = hasMedia
        ? tr("%1 de %2. Arraste ou use as setas para avançar e voltar na faixa atual.")
              .arg(elapsed, total)
        : tr("Nenhuma faixa tocando.");
    if (description != accessibleDescription())
        setAccessibleDescription(description);

    const QString tip = hasMedia ? tr("%1 / %2").arg(elapsed, total)
                                 : tr("Nenhuma faixa tocando.");
    if (tip != toolTip())
        setToolTip(tip);

    update();
}

int SeekBar::valueForPosition(int x) const
{
    if (maximum() <= minimum())
        return minimum();

    const qreal left = 1.0;
    const qreal right = qMax<qreal>(left + 1.0, width() - 1.0);
    qreal ratio = (qreal(x) - left) / (right - left);
    ratio = qBound<qreal>(0.0, ratio, 1.0);

    return minimum() + qRound(ratio * (maximum() - minimum()));
}

void SeekBar::setSeekValue(int newValue)
{
    if (maximum() <= minimum())
        return;

    newValue = qBound(minimum(), newValue, maximum());
    if (newValue != value())
        setValue(newValue);
}

void SeekBar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);

    const QFontMetrics metrics(font());
    const int textHeight = metrics.height();
    const int gap = qMax(2, qRound(height() * 0.07));
    int barHeight = qBound(6, qRound(height() * 0.34), 18);
    barHeight = qMin(barHeight, qMax(6, height() - textHeight - gap - 4));

    const int contentHeight = barHeight + gap + textHeight;
    const int top = qMax(0, (height() - contentHeight) / 2);

    const QRectF bar(1.0, top, qMax(1, width() - 2), barHeight);
    const bool hasMedia = maximum() > minimum();

    int lit = 0;
    if (hasMedia && value() > minimum()) {
        const qreal ratio = qreal(value() - minimum()) / qreal(maximum() - minimum());
        lit = qBound(1, int(qCeil(ratio * kSegments)), kSegments);
    }

    const QColor litColor = isEnabled() ? kLit : kDisabledLit;
    const QColor unlitColor = isEnabled() ? kUnlit : kDisabledUnlit;

    const int spacing = qMax(1, qRound(bar.width() / 250.0));
    const qreal totalSpacing = spacing * (kSegments - 1);
    const qreal ledWidth = (bar.width() - totalSpacing) / kSegments;

    if (ledWidth >= 1.0) {
        for (int i = 0; i < kSegments; ++i) {
            const QRectF led(bar.left() + i * (ledWidth + spacing), bar.top(),
                             ledWidth, bar.height());
            painter.fillRect(led, i < lit ? litColor : unlitColor);
        }

        // Cursor branco entre o último segmento aceso e o primeiro apagado.
        if (hasMedia && lit > 0 && lit < kSegments) {
            const qreal x = bar.left() + lit * (ledWidth + spacing) - spacing / 2.0;
            painter.setPen(QPen(QColor(255, 255, 255, 220), qMax(1.0, spacing * 0.9)));
            painter.drawLine(QPointF(x, bar.top() - 1), QPointF(x, bar.bottom() + 1));
        }
    } else {
        // Janela muito estreita: mantém uma barra simples, ainda com as duas cores.
        painter.fillRect(bar, unlitColor);
        if (lit > 0) {
            QRectF done = bar;
            done.setWidth(bar.width() * qreal(lit) / kSegments);
            painter.fillRect(done, litColor);
        }
    }

    // Tempo decorrido à esquerda e duração total à direita.
    const QString elapsed = hasMedia ? formatTime(value()) : QStringLiteral("--:--");
    const QString total = hasMedia ? formatTime(maximum()) : QStringLiteral("--:--");
    const QRectF textRect(1.0, bar.bottom() + gap, qMax(1, width() - 2), textHeight);

    painter.setFont(font());
    painter.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled,
                                   QPalette::Text));
    painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, elapsed);
    painter.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, total);

    // Indicador de foco visível para navegação por teclado.
    if (hasFocus()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(palette().color(QPalette::Highlight), 1));
        painter.drawRect(bar.adjusted(-1, -1, 0, 0));
    }
}

void SeekBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !isEnabled()) {
        QSlider::mousePressEvent(event);
        return;
    }

    setSliderDown(true);
    emit sliderPressed();
    setSeekValue(valueForPosition(qRound(event->position().x())));
    event->accept();
}

void SeekBar::mouseMoveEvent(QMouseEvent *event)
{
    if (!(event->buttons() & Qt::LeftButton) || !isSliderDown()) {
        QSlider::mouseMoveEvent(event);
        return;
    }

    setSeekValue(valueForPosition(qRound(event->position().x())));
    event->accept();
}

void SeekBar::mouseReleaseEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton && isSliderDown()) {
        setSliderDown(false);
        emit sliderReleased();
        event->accept();
        return;
    }

    QSlider::mouseReleaseEvent(event);
}

void SeekBar::keyPressEvent(QKeyEvent *event)
{
    switch (event->key()) {
    case Qt::Key_Left:
        setSeekValue(value() - singleStep());
        event->accept();
        return;
    case Qt::Key_Right:
        setSeekValue(value() + singleStep());
        event->accept();
        return;
    case Qt::Key_PageDown:
        setSeekValue(value() - pageStep());
        event->accept();
        return;
    case Qt::Key_PageUp:
        setSeekValue(value() + pageStep());
        event->accept();
        return;
    case Qt::Key_Home:
        setSeekValue(minimum());
        event->accept();
        return;
    case Qt::Key_End:
        setSeekValue(maximum());
        event->accept();
        return;
    default:
        QSlider::keyPressEvent(event);
        return;
    }
}
