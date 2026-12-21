#ifndef CURVEPOINTS_H
#define CURVEPOINTS_H

#include <QPointF>
#include <QStringList>
#include <QVector>
#include <cmath>

inline bool parseCurvePoints( const QString &config, QVector<QPointF> &line )
{
    QStringList values = config.split( ';' );
    if( !values.isEmpty() && values.last().isEmpty() ) values.removeLast();
    if( values.size() < 4 || values.size() % 2 ) return false;
    QVector<QPointF> points;
    points.reserve( values.size() / 2 );
    for( int index = 0; index < values.size(); index += 2 )
    {
        bool validX, validY;
        const float valueX = values.at( index ).toFloat( &validX );
        const float valueY = values.at( index + 1 ).toFloat( &validY );
        if( !validX || !validY || !std::isfinite( valueX ) || !std::isfinite( valueY ) ) return false;
        points.append( QPointF( valueX, valueY ) );
    }
    line.swap( points );
    return true;
}

inline bool parseGradationCurves( const QString &config, QVector<QPointF> (&lines)[4] )
{
    QStringList channels = config.split( '?' );
    if( channels.size() == 5 && channels.last().isEmpty() ) channels.removeLast();
    if( channels.size() != 4 ) return false;
    for( int channel = 0; channel < 4; ++channel )
        if( !parseCurvePoints( channels.at( channel ), lines[channel] ) ) return false;
    return true;
}

#endif
