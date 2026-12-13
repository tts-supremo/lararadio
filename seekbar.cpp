#include "seekbar.h"

#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QtMath>

namespace {
constexpr int kSegments = 33;
const QColor kProgress(255, 210, 0);    // amarelo do trecho já percorrido
const QColor kRemaining(110, 200, 110); // verde claro do restante da faixa
const QColor kEmpty(0, 70, 0);          // verde escuro quando não há mídia
const QColor kEndLit(235, 50, 50);      // vermelho aceso na faixa final
const QColor kEndUnlit(150, 35, 35);    // vermelho apagado na faixa final
const QColor kDisabledLit(100, 100, 100);
const QColor kDisabledUnlit(45, 45, 45);
const QColor kDisabledEnd(80, 55, 55);

// Zona de aviso no fim da faixa: últimos 10% da duração, limitados entre
// 5 e 30 segundos. Itens muito curtos ficam inteiros na zona vermelha.
int endSegmentsFor(qint64 durationSeconds)
{
    if (durationSeconds <= 0)
        return 0;

    const qint64 tenPercent = qRound64(qreal(durationSeconds) * 0.10);
    const qint64 seconds = qMin(durationSeconds,
                                qBound<qint64>(qint64(5), tenPercent, qint64(30)));
    const qreal ratio = qreal(seconds) / qreal(durationSeconds);
    return qBound(1, int(qCeil(ratio * kSegments)), kSegments);
}
} // namespace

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

void SeekBar::setTrackName(const QString &name)
{
    if (name == m_trackName)
        return;

    m_trackName = name;
    refreshTexts();
}

QString SeekBar::trackName() const
{
    return m_trackName;
}

void SeekBar::refreshTexts()
{
    const bool hasMedia = maximum() > minimum();
    const QString elapsed = hasMedia ? formatTime(value()) : QStringLiteral("--:--");
    const QString total = hasMedia ? formatTime(maximum()) : QStringLiteral("--:--");

    const QString times = tr("%1 de %2. Arraste ou use as setas para avançar e voltar na faixa atual.")
                              .arg(elapsed, total);

    QString description;
    if (hasMedia) {
        description = m_trackName.isEmpty()
            ? times
            : m_trackName + QStringLiteral(". ") + times;
    } else {
        description = tr("Nenhuma faixa tocando.");
    }
    if (description != accessibleDescription())
        setAccessibleDescription(description);

    QString tip;
    if (hasMedia) {
        tip = tr("%1 / %2").arg(elapsed, total);
        if (!m_trackName.isEmpty())
            tip = m_trackName + QStringLiteral(" — ") + tip;
    } else {
        tip = tr("Nenhuma faixa tocando.");
    }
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

    QFont titleFont = font();
    if (titleFont.pointSizeF() > 0.0)
        titleFont.setPointSizeF(titleFont.pointSizeF() * 1.6);
    else if (titleFont.pixelSize() > 0)
        titleFont.setPixelSize(qMax(1, qRound(titleFont.pixelSize() * 1.6)));
    titleFont.setBold(true);

    const QFontMetrics titleMetrics(titleFont);
    const QFontMetrics timeMetrics(font());
    const int gap = qMax(1, qRound(height() * 0.05));
    const int titleHeight = titleMetrics.height();
    const int timeHeight = timeMetrics.height();
    int barHeight = qBound(6, qRound(height() * 0.20), 16);
    barHeight = qMin(barHeight, height() - titleHeight - timeHeight - 2 * gap);
    barHeight = qMax(3, barHeight);

    const int contentHeight = titleHeight + gap + barHeight + gap + timeHeight;
    const int top = qMax(0, (height() - contentHeight) / 2);

    const QRectF titleRect(1.0, top, qMax(1, width() - 2), titleHeight);
    const QRectF bar(1.0, titleRect.bottom() + gap, qMax(1, width() - 2), barHeight);
    const QRectF textRect(1.0, bar.bottom() + gap, qMax(1, width() - 2), timeHeight);

    const bool hasMedia = maximum() > minimum();

    int lit = 0;
    if (hasMedia && value() > minimum()) {
        const qreal ratio = qreal(value() - minimum()) / qreal(maximum() - minimum());
        lit = qBound(1, int(qCeil(ratio * kSegments)), kSegments);
    }

    const int endSegments = hasMedia ? endSegmentsFor(qint64(maximum()) - minimum()) : 0;
    const int endStart = kSegments - endSegments;
    const bool enabled = isEnabled();

    const int spacing = qMax(1, qRound(bar.width() / 250.0));
    const qreal totalSpacing = spacing * (kSegments - 1);
    const qreal ledWidth = (bar.width() - totalSpacing) / kSegments;

    if (ledWidth >= 1.0) {
        for (int i = 0; i < kSegments; ++i) {
            QColor color;
            if (!enabled) {
                color = (endSegments > 0 && i >= endStart) ? kDisabledEnd
                      : (i < lit ? kDisabledLit : kDisabledUnlit);
            } else if (!hasMedia) {
                color = kEmpty;
            } else if (endSegments > 0 && i >= endStart) {
                color = (i < lit) ? kEndLit : kEndUnlit;
            } else {
                color = (i < lit) ? kProgress : kRemaining;
            }

            const QRectF led(bar.left() + i * (ledWidth + spacing), bar.top(),
                             ledWidth, bar.height());
            painter.fillRect(led, color);
        }

        // Cursor branco entre o último segmento aceso e o primeiro apagado.
        if (hasMedia && lit > 0 && lit < kSegments) {
            const qreal x = bar.left() + lit * (ledWidth + spacing) - spacing / 2.0;
            painter.setPen(QPen(QColor(255, 255, 255, 220), qMax(1.0, spacing * 0.9)));
            painter.drawLine(QPointF(x, bar.top() - 1), QPointF(x, bar.bottom() + 1));
        }
    } else {
        // Janela muito estreita: mantém uma barra simples com as três cores.
        painter.fillRect(bar, !enabled ? kDisabledUnlit : (hasMedia ? kRemaining : kEmpty));
        const qreal endX = bar.left() + bar.width() * qreal(endStart) / kSegments;
        if (endSegments > 0)
            painter.fillRect(QRectF(endX, bar.top(), bar.right() - endX, bar.height()),
                             enabled ? kEndUnlit : kDisabledEnd);
        if (lit > 0) {
            QRectF done = bar;
            done.setWidth(bar.width() * qreal(lit) / kSegments);
            painter.fillRect(done, enabled ? kProgress : kDisabledLit);
            if (lit > endStart) {
                const qreal litEndX = done.right();
                painter.fillRect(QRectF(endX, bar.top(), litEndX - endX, bar.height()),
                                 enabled ? kEndLit : kDisabledEnd);
            }
        }
    }

    // Nome da faixa centralizado sobre a barra.
    painter.setFont(titleFont);
    painter.setPen(palette().color(enabled ? QPalette::Active : QPalette::Disabled,
                                   QPalette::Text));
    const QString title = m_trackName.isEmpty() ? tr("Nenhuma faixa tocando.") : m_trackName;
    const QString elided = titleMetrics.elidedText(title, Qt::ElideRight,
                                                   int(titleRect.width()));
    painter.drawText(titleRect, Qt::AlignHCenter | Qt::AlignVCenter, elided);

    // Tempo decorrido à esquerda e duração total à direita.
    const QString elapsed = hasMedia ? formatTime(value()) : QStringLiteral("--:--");
    const QString total = hasMedia ? formatTime(maximum()) : QStringLiteral("--:--");

    painter.setFont(font());
    painter.setPen(palette().color(enabled ? QPalette::Active : QPalette::Disabled,
                                   QPalette::Text));
    painter.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, elapsed);
    painter.drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, total);

    // Indicador de foco visível para navegação por teclado.
    if (hasFocus()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(palette().color(QPalette::Highlight), 1));
        painter.drawRect(rect().adjusted(0, 0, -1, -1));
    }
}

void SeekBar::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || !isEnabled()) {
        QSlider::mousePressEvent(event);
        return;
    }

    setFocus(Qt::MouseFocusReason);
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
