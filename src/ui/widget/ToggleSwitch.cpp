#include "include/ui/widget/ToggleSwitch.hpp"

#include <QEasingCurve>
#include <QPainter>
#include <QPainterPath>

#include "include/ui/setting/ThemeManager.hpp"

ToggleSwitch::ToggleSwitch(QWidget *parent) : QAbstractButton(parent) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);

    m_anim = new QVariantAnimation(this);
    m_anim->setDuration(150);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        m_thumbPosition = v.toReal();
        update();
    });
}

QSize ToggleSwitch::sizeHint() const {
    return QSize(36, 20);
}

QSize ToggleSwitch::minimumSizeHint() const {
    return sizeHint();
}

void ToggleSwitch::setThumbPosition(qreal pos) {
    m_thumbPosition = qBound(0.0, pos, 1.0);
    update();
}

bool ToggleSwitch::hitButton(const QPoint &pos) const {
    return rect().contains(pos);
}

void ToggleSwitch::checkStateSet() {
    QAbstractButton::checkStateSet();
    if (!isVisible()) {
        m_anim->stop();
        m_thumbPosition = isChecked() ? 1.0 : 0.0;
        update();
    } else {
        animateTo(isChecked());
    }
}

void ToggleSwitch::nextCheckState() {
    QAbstractButton::nextCheckState();
    animateTo(isChecked());
}

void ToggleSwitch::animateTo(bool checked) {
    const qreal target = checked ? 1.0 : 0.0;
    if (qFuzzyCompare(m_thumbPosition, target)) return;
    m_anim->stop();
    m_anim->setStartValue(m_thumbPosition);
    m_anim->setEndValue(target);
    m_anim->start();
}

void ToggleSwitch::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF trackRect = QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0);
    const qreal radius = trackRect.height() / 2.0;

    const auto &tokens = themeManager()->tokens;
    const QColor onColor = tokens.accent.isValid() ? tokens.accent : palette().color(QPalette::Highlight);
    QColor offColor = palette().color(QPalette::Mid);
    if (!offColor.isValid() || offColor == palette().color(QPalette::Window)) {
        offColor = tokens.muted;
        offColor.setAlphaF(0.35f);
    }

    auto lerpColor = [](const QColor &a, const QColor &b, qreal t) {
        return QColor::fromRgbF(
            a.redF() + (b.redF() - a.redF()) * t,
            a.greenF() + (b.greenF() - a.greenF()) * t,
            a.blueF() + (b.blueF() - a.blueF()) * t,
            a.alphaF() + (b.alphaF() - a.alphaF()) * t
        );
    };

    QColor trackColor = lerpColor(offColor, onColor, m_thumbPosition);
    if (!isEnabled()) trackColor.setAlphaF(0.45f);

    p.setPen(Qt::NoPen);
    p.setBrush(trackColor);
    p.drawRoundedRect(trackRect, radius, radius);

    const qreal pad = 2.5;
    const qreal thumbSize = trackRect.height() - pad * 2.0;
    const qreal minX = trackRect.left() + pad;
    const qreal maxX = trackRect.right() - pad - thumbSize;
    const qreal x = minX + (maxX - minX) * m_thumbPosition;
    const QRectF thumbRect(x, trackRect.top() + pad, thumbSize, thumbSize);

    p.setBrush(isEnabled() ? QColor(Qt::white) : QColor(220, 220, 220));
    p.drawEllipse(thumbRect);

    if (hasFocus()) {
        QPen focusPen(onColor, 1.5);
        p.setPen(focusPen);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(trackRect.adjusted(-0.5, -0.5, 0.5, 0.5), radius + 0.5, radius + 0.5);
    }
}
