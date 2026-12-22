/*!
 * \file TimeCodeLabel.cpp
 * \author masc4ii
 * \copyright 2018
 * \brief Paint TimeCode Image
 */

#include "TimeCodeLabel.h"
#include <QRect>
#include <QPainter>
#include <QLinearGradient>
#include <QFontDatabase>
#include <QString>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace
{
struct RationalFrameRate
{
    uint64_t numerator;
    uint64_t denominator;
    uint64_t displayFramesPerSecond;
};

uint64_t greatestCommonDivisor( uint64_t first, uint64_t second )
{
    while( second != 0 )
    {
        const uint64_t remainder = first % second;
        first = second;
        second = remainder;
    }
    return first;
}

RationalFrameRate rationalFrameRate( double clipFps )
{
    if( !std::isfinite( clipFps ) || clipFps <= 0.0 ) clipFps = 1.0;

    const struct KnownRate
    {
        double value;
        uint64_t numerator;
        uint64_t denominator;
        uint64_t displayFramesPerSecond;
    } knownRates[] = {
        { 24000.0 / 1001.0, 24000, 1001, 24 },
        { 30000.0 / 1001.0, 30000, 1001, 30 },
        { 60000.0 / 1001.0, 60000, 1001, 60 }
    };

    for( const KnownRate &knownRate : knownRates )
    {
        if( std::abs( clipFps - knownRate.value ) < 0.0005 )
            return { knownRate.numerator, knownRate.denominator, knownRate.displayFramesPerSecond };
    }

    constexpr uint64_t scale = 1000000;
    const double maxScaledRate = static_cast<double>( std::numeric_limits<long long>::max() ) / scale;
    if( clipFps >= maxScaledRate ) clipFps = 1.0;
    uint64_t numerator = static_cast<uint64_t>( std::llround( clipFps * scale ) );
    if( numerator == 0 ) numerator = 1;
    const uint64_t divisor = greatestCommonDivisor( numerator, scale );
    numerator /= divisor;
    const uint64_t denominator = scale / divisor;
    const uint64_t displayFramesPerSecond = std::max<uint64_t>( 1, static_cast<uint64_t>( std::llround( clipFps ) ) );
    return { numerator, denominator, displayFramesPerSecond };
}
}

//Constructor
TimeCodeLabel::TimeCodeLabel()
{
    m_tcImage = new QImage( 400, 60, QImage::Format_RGB888 );
    m_mode = false;

    QFontDatabase::addApplicationFont( ":/Fonts/Fonts/DSEG7Modern-Regular.ttf" );
}

//Destructor
TimeCodeLabel::~TimeCodeLabel()
{
    delete m_tcImage;
}

//Get the image for frameNumber at clipFps
QImage TimeCodeLabel::getTimeCodeLabel(uint32_t frameNumber, double clipFps)
{
    //Background
    m_tcImage->fill( QColor( 20, 20, 20, 255 ) );

    //Boarder
    QRect rect( 0, 0, 2, 60 );
    QPainter painterTc( m_tcImage );
    QLinearGradient gradient( rect.topLeft(), (rect.topLeft() + rect.bottomLeft() ) / 2 ); // diagonal gradient from top-left to bottom-right
    gradient.setColorAt( 0, QColor( 30, 30, 30, 255 ) );
    gradient.setColorAt( 1, QColor( 90, 90, 90, 255 ) );
    painterTc.fillRect(rect, gradient);

    QRect rect2( 398, 0, 2, 60 );
    painterTc.fillRect(rect2, gradient);

    QRect rect3( 0, 0, 400, 2 );
    QLinearGradient gradient3( rect3.topLeft(), rect3.bottomLeft() );
    gradient3.setColorAt( 0, QColor( 90, 90, 90, 255 ) );
    gradient3.setColorAt( 1, QColor( 30, 30, 30, 255 ) );
    painterTc.fillRect(rect3, gradient3);

    QRect rect4( 0, 58, 400, 2 );
    QLinearGradient gradient4( rect4.topLeft(), rect4.bottomLeft() );
    gradient4.setColorAt( 0, QColor( 90, 90, 90, 255 ) );
    gradient4.setColorAt( 1, QColor( 60, 60, 60, 255 ) );
    painterTc.fillRect(rect4, gradient4);

    //Mode
#ifdef Q_OS_MAC
    QFont font = QFont("Arial Bold", 16, 1);
#else
    QFont font = QFont("Arial Bold", 12, 1);
#endif
    painterTc.setFont( font );
    if( !m_mode )
    {
        painterTc.setPen( QPen( QColor( 220, 220, 220 ) ) );
        painterTc.drawText( 340, 11, 50, 50, 0, QString( "TC" ) );
        painterTc.setPen( QPen( QColor( 70, 70, 70 ) ) );
        painterTc.drawText( 340, 30, 50, 50, 0, QString( "[<–>]" ) );
    }
    else
    {
        painterTc.setPen( QPen( QColor( 70, 70, 70 ) ) );
        painterTc.drawText( 340, 11, 50, 50, 0, QString( "TC" ) );
        painterTc.setPen( QPen( QColor( 220, 220, 220 ) ) );
        painterTc.drawText( 340, 30, 50, 50, 0, QString( "[<–>]" ) );
    }

    //Font selection
#ifdef Q_OS_MAC
    font = QFont("DSEG7 Modern", 32, 1);
#else
    font = QFont("DSEG7 Modern", 24, 1);
#endif

    //Shadow
    painterTc.setPen( QPen( QColor( 70, 70, 70 ) ) );
    painterTc.setFont( font );
    painterTc.drawText( 70, 14, 380, 40, 0, QString( "88 : 88 : 88 . 88" ) );

    //Foreground
    painterTc.setPen( QPen( QColor( 220, 220, 220 ) ) );
    painterTc.setFont( font );
    painterTc.drawText( 70, 14, 380, 40, 0, getTimeCodeFromFps( frameNumber, clipFps, true ) );

    return *m_tcImage;
}

//Generate Timecode String
QString TimeCodeLabel::getTimeCodeFromFps(uint32_t frameNumber, double clipFps, bool space)
{
    const RationalFrameRate rate = rationalFrameRate( clipFps );
    const uint64_t scaledFrameNumber = static_cast<uint64_t>( frameNumber ) * rate.denominator;
    const uint64_t totalSeconds = scaledFrameNumber / rate.numerator;
    const uint64_t remainder = scaledFrameNumber % rate.numerator;
    const uint64_t frame = ( remainder * rate.displayFramesPerSecond ) / rate.numerator;
    const uint64_t seconds = totalSeconds % 60;
    const uint64_t minutes = ( totalSeconds / 60 ) % 60;
    const uint64_t hours = totalSeconds / 3600;

    if( space )
    {
        return QString( "%1 : %2 : %3 . %4" )
                          .arg( hours, 2, 10, QChar('0') )
                          .arg( minutes, 2, 10, QChar('0') )
                          .arg( seconds, 2, 10, QChar('0') )
                          .arg( frame, 2, 10, QChar('0') );
    }
    else
    {
        return QString( "%1:%2:%3" )
                          .arg( hours, 2, 10, QChar('0') )
                          .arg( minutes, 2, 10, QChar('0') )
                          .arg( seconds, 2, 10, QChar('0') );
    }
}

//Switch mode
void TimeCodeLabel::setTimeDurationMode(bool mode)
{
    m_mode = mode;
}
