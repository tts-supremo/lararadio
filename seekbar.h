#ifndef SEEKBAR_H
#define SEEKBAR_H

#include <QSlider>

// Barra de progresso da faixa desenhada como os medidores de VU: segmentos
// acesos para o trecho percorrido e segmentos apagados para o restante da
// mídia. Continua sendo um QSlider, portanto mantém foco, teclado e o papel de
// acessibilidade de slider.
class SeekBar : public QSlider
{
    Q_OBJECT

public:
    explicit SeekBar(QWidget *parent = nullptr);

    // Formata uma quantidade de segundos como m:ss ou h:mm:ss.
    static QString formatTime(qint64 seconds);

    // Nome da faixa exibido sobre a barra; também entra na descrição
    // acessível e no tooltip.
    void setTrackName(const QString &name);
    QString trackName() const;

    // Recalcula a descrição acessível e o tooltip. Chamado quando o idioma
    // muda ou quando o intervalo/valor é alterado.
    void refreshTexts();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    int valueForPosition(int x) const;
    void setSeekValue(int value);

    QString m_trackName;
};

#endif // SEEKBAR_H
