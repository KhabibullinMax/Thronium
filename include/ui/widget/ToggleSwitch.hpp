#pragma once

#include <QAbstractButton>
#include <QVariantAnimation>

class ToggleSwitch : public QAbstractButton {
    Q_OBJECT
    Q_PROPERTY(qreal thumbPosition READ thumbPosition WRITE setThumbPosition)

public:
    explicit ToggleSwitch(QWidget *parent = nullptr);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

    qreal thumbPosition() const { return m_thumbPosition; }
    void setThumbPosition(qreal pos);

protected:
    void paintEvent(QPaintEvent *event) override;
    void checkStateSet() override;
    void nextCheckState() override;
    bool hitButton(const QPoint &pos) const override;

private:
    void animateTo(bool checked);

    QVariantAnimation *m_anim = nullptr;
    qreal m_thumbPosition = 0.0;
};
