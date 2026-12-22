/*!
 * \file JumpSlider.cpp
 * \author masc4ii
 * \copyright 2017
 * \brief A slider which directly jumps to a clicked position
 */

#include "JumpSlider.h"
#include "QtCompat.h"
#include <QStyleOptionSlider>

//Reimplement MousePressEvent -> Jump to clicked position
void JumpSlider::mousePressEvent(QMouseEvent *event)
{
    QStyleOptionSlider opt;
    initStyleOption(&opt);
    QRect sr = style()->subControlRect(QStyle::CC_Slider, &opt, QStyle::SC_SliderHandle, this);

    if( event->button() == Qt::LeftButton &&
        !sr.contains( event->pos() ) )
    {
        const int handleLength = orientation() == Qt::Horizontal ? sr.width() : sr.height();
        const int sliderLength = qMax( 1, ( orientation() == Qt::Horizontal ? width() : height() ) - handleLength );
        const int position = orientation() == Qt::Horizontal ? mouseEventPos( event ).x() : mouseEventPos( event ).y();
        const int handleOffset = handleLength / 2;
        const int pixelPosition = qBound( 0, position - handleOffset, sliderLength );
        const int newValue = QStyle::sliderValueFromPosition( minimum(), maximum(), pixelPosition, sliderLength, opt.upsideDown );
        setValue( newValue );

        event->accept();
        return;
    }
    QSlider::mousePressEvent(event);
}

