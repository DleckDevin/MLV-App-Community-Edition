#ifndef FCPXMLCLIPS_H
#define FCPXMLCLIPS_H

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QList>
#include <QSet>
#include <QStringList>
#include <QUrl>
#include <QXmlStreamReader>
#include <QtGlobal>
#include <cmath>
#include <limits>

struct FcpxmlRational
{
    qint64 numerator = 0;
    qint64 denominator = 1;
    bool valid = false;
};

struct FcpxmlFrameRate
{
    qint64 numerator = 0;
    qint64 denominator = 1;
    bool valid = false;
    bool dropFrame = false;

    int nominalFramesPerSecond() const
    {
        if( !valid || denominator <= 0 ) return 0;
        return qRound( static_cast<double>( numerator ) / static_cast<double>( denominator ) );
    }
};

struct FcpxmlClip
{
    QString name;
    QString source;
    QString resourceId;
    FcpxmlRational sourceStart;
    FcpxmlRational timelineOffset;
    FcpxmlRational duration;
    FcpxmlFrameRate frameRate;
    qint64 sourceStartFrames = -1;
    qint64 timelineOffsetFrames = -1;
    qint64 durationFrames = -1;
    qint64 sequenceStartFrames = -1;
    qint64 timelineTimecodeFrames = -1;
    int order = -1;
};

struct FcpxmlDocument
{
    QList<FcpxmlClip> clips;
    QStringList warnings;
    QString error;
    bool valid = false;
};

namespace FcpxmlDetail
{
struct Format
{
    FcpxmlFrameRate frameRate;
};

struct Resource
{
    QString id;
    QString name;
    QString source;
    QString formatId;
};

struct PendingClip
{
    QString name;
    QString source;
    QString resourceId;
    QString formatId;
    FcpxmlRational sourceStart;
    FcpxmlRational timelineOffset;
    FcpxmlRational duration;
    FcpxmlRational sequenceStart;
    bool dropFrame = false;
    int order = -1;
};

struct Sequence
{
    QString formatId;
    FcpxmlRational start;
    bool dropFrame = false;
};

inline qint64 gcd( qint64 left, qint64 right )
{
    left = qAbs( left );
    right = qAbs( right );
    while( right != 0 )
    {
        const qint64 remainder = left % right;
        left = right;
        right = remainder;
    }
    return left == 0 ? 1 : left;
}

inline FcpxmlRational reduced( qint64 numerator, qint64 denominator )
{
    FcpxmlRational result;
    if( denominator == 0 ) return result;
    if( denominator < 0 )
    {
        numerator = -numerator;
        denominator = -denominator;
    }
    const qint64 divisor = gcd( numerator, denominator );
    result.numerator = numerator / divisor;
    result.denominator = denominator / divisor;
    result.valid = true;
    return result;
}

inline FcpxmlRational parseRational( QString value )
{
    value = value.trimmed();
    if( value.endsWith( 's', Qt::CaseInsensitive ) ) value.chop( 1 );
    if( value.isEmpty() ) return FcpxmlRational();

    const int slash = value.indexOf( '/' );
    if( slash >= 0 )
    {
        bool numeratorOk = false;
        bool denominatorOk = false;
        const qint64 numerator = value.left( slash ).trimmed().toLongLong( &numeratorOk );
        const qint64 denominator = value.mid( slash + 1 ).trimmed().toLongLong( &denominatorOk );
        if( numeratorOk && denominatorOk ) return reduced( numerator, denominator );
        return FcpxmlRational();
    }

    const int decimal = value.indexOf( '.' );
    if( decimal < 0 )
    {
        bool integerOk = false;
        const qint64 integer = value.toLongLong( &integerOk );
        return integerOk ? reduced( integer, 1 ) : FcpxmlRational();
    }

    QString whole = value.left( decimal );
    QString fraction = value.mid( decimal + 1 );
    bool negative = false;
    if( whole.startsWith( '-' ) )
    {
        negative = true;
        whole.remove( 0, 1 );
    }
    if( whole.isEmpty() ) whole = QStringLiteral( "0" );
    if( fraction.isEmpty() ) return FcpxmlRational();

    bool wholeOk = false;
    bool fractionOk = false;
    if( fraction.size() > 18 ) return FcpxmlRational();
    const qint64 wholeValue = whole.toLongLong( &wholeOk );
    const qint64 fractionValue = fraction.toLongLong( &fractionOk );
    if( !wholeOk || !fractionOk ) return FcpxmlRational();

    qint64 denominator = 1;
    const qint64 maxValue = std::numeric_limits<qint64>::max();
    for( int index = 0; index < fraction.size(); ++index )
    {
        if( denominator > maxValue / 10 ) return FcpxmlRational();
        denominator *= 10;
    }
    if( wholeValue > ( maxValue - fractionValue ) / denominator ) return FcpxmlRational();
    qint64 numerator = wholeValue * denominator + fractionValue;
    if( negative ) numerator = -numerator;
    return reduced( numerator, denominator );
}

inline QString localFileName( QString value )
{
    value = value.trimmed();
    if( value.isEmpty() ) return QString();

    const QUrl url( value );
    if( url.isValid() && url.scheme().compare( QStringLiteral( "file" ), Qt::CaseInsensitive ) == 0 )
        value = url.toLocalFile();
    else
    {
#if QT_VERSION >= QT_VERSION_CHECK( 6, 0, 0 )
        value = QUrl::fromPercentEncoding( value.toUtf8() );
#else
        value = QString::fromUtf8( QUrl::fromPercentEncoding( value.toUtf8() ) );
#endif
    }

    value.replace( '\\', '/' );
    return QFileInfo( value ).fileName();
}

inline bool isMediaSuffix( const QString &suffix )
{
    const QString normalized = suffix.toCaseFolded();
    return normalized == QStringLiteral( "mlv" ) || normalized == QStringLiteral( "mcraw" ) ||
           normalized == QStringLiteral( "mraw" ) || normalized == QStringLiteral( "mov" ) ||
           normalized == QStringLiteral( "mp4" ) || normalized == QStringLiteral( "mxf" ) ||
           normalized == QStringLiteral( "avi" ) || normalized == QStringLiteral( "m4v" );
}

inline bool isMlvSuffix( const QString &suffix )
{
    const QString normalized = suffix.toCaseFolded();
    return normalized == QStringLiteral( "mlv" ) || normalized == QStringLiteral( "mcraw" ) ||
           normalized == QStringLiteral( "mraw" );
}

inline QString clipName( const QString &value )
{
    QString name = localFileName( value );
    const int sequence = name.indexOf( QStringLiteral( ".[" ) );
    if( sequence >= 0 ) name.truncate( sequence );

    const QFileInfo file( name );
    if( isMediaSuffix( file.suffix() ) ) name = file.completeBaseName();
    return name;
}

inline QString clipKey( const QString &value )
{
    return clipName( value ).toCaseFolded();
}

inline FcpxmlFrameRate frameRateFromDuration( const QString &value )
{
    const FcpxmlRational duration = parseRational( value );
    FcpxmlFrameRate result;
    if( !duration.valid || duration.numerator <= 0 || duration.denominator <= 0 ) return result;
    result.numerator = duration.denominator;
    result.denominator = duration.numerator;
    result.valid = true;
    return result;
}

inline qint64 framesFromSeconds( const FcpxmlRational &seconds, const FcpxmlFrameRate &frameRate )
{
    if( !seconds.valid || !frameRate.valid || seconds.denominator <= 0 || frameRate.denominator <= 0 ) return -1;
    const long double frames = static_cast<long double>( seconds.numerator ) * frameRate.numerator /
                               ( static_cast<long double>( seconds.denominator ) * frameRate.denominator );
    const long double rounded = std::round( frames );
    if( rounded > static_cast<long double>( std::numeric_limits<qint64>::max() ) ||
        rounded < static_cast<long double>( std::numeric_limits<qint64>::min() ) ) return -1;
    return static_cast<qint64>( rounded );
}

inline int dropFrameCount( const FcpxmlFrameRate &frameRate )
{
    const int nominal = frameRate.nominalFramesPerSecond();
    if( !frameRate.dropFrame || ( nominal != 30 && nominal != 60 ) ) return 0;
    return nominal / 15;
}

inline QString timecodeFromFrames( qint64 frameNumber, const FcpxmlFrameRate &frameRate )
{
    int nominal = frameRate.nominalFramesPerSecond();
    if( nominal <= 0 ) nominal = 1;

    const qint64 framesPerHour = static_cast<qint64>( nominal ) * 60 * 60;
    const qint64 framesPerDay = framesPerHour * 24;
    if( framesPerDay > 0 ) frameNumber %= framesPerDay;
    if( frameNumber < 0 ) frameNumber += framesPerDay;

    const int dropFrames = dropFrameCount( frameRate );
    if( dropFrames > 0 )
    {
        const qint64 framesPerTenMinutes = static_cast<qint64>( nominal ) * 60 * 10 - dropFrames * 9;
        const qint64 framesPerMinute = static_cast<qint64>( nominal ) * 60 - dropFrames;
        const qint64 tenMinuteChunks = frameNumber / framesPerTenMinutes;
        const qint64 remainder = frameNumber % framesPerTenMinutes;
        frameNumber += dropFrames * 9 * tenMinuteChunks;
        if( remainder >= dropFrames ) frameNumber += dropFrames * ( ( remainder - dropFrames ) / framesPerMinute );
    }

    const int frames = static_cast<int>( frameNumber % nominal );
    frameNumber /= nominal;
    const int seconds = static_cast<int>( frameNumber % 60 );
    frameNumber /= 60;
    const int minutes = static_cast<int>( frameNumber % 60 );
    const int hours = static_cast<int>( frameNumber / 60 );
    const QChar separator = dropFrames > 0 ? QChar( ';' ) : QChar( ':' );
    return QStringLiteral( "%1:%2:%3%4%5" )
            .arg( hours, 2, 10, QChar( '0' ) )
            .arg( minutes, 2, 10, QChar( '0' ) )
            .arg( seconds, 2, 10, QChar( '0' ) )
            .arg( separator )
            .arg( frames, 2, 10, QChar( '0' ) );
}

inline bool isClipElement( const QString &name )
{
    return name == QStringLiteral( "asset-clip" ) || name == QStringLiteral( "clip" ) ||
           name == QStringLiteral( "clipitem" );
}

inline QString readNestedMediaValue( QXmlStreamReader &xml )
{
    QString value;
    while( xml.readNextStartElement() )
    {
        const QString name = xml.name().toString();
        if( ( name == QStringLiteral( "name" ) || name == QStringLiteral( "path" ) ||
              name == QStringLiteral( "url" ) || name == QStringLiteral( "src" ) ) && value.isEmpty() )
            value = xml.readElementText();
        else
            xml.skipCurrentElement();
    }
    return value;
}

inline Resource readResource( QXmlStreamReader &xml )
{
    Resource resource;
    resource.id = xml.attributes().value( QStringLiteral( "id" ) ).toString();
    resource.name = xml.attributes().value( QStringLiteral( "name" ) ).toString();
    resource.source = xml.attributes().value( QStringLiteral( "src" ) ).toString();
    resource.formatId = xml.attributes().value( QStringLiteral( "format" ) ).toString();
    while( xml.readNextStartElement() )
    {
        const QString name = xml.name().toString();
        if( name == QStringLiteral( "name" ) && resource.name.isEmpty() ) resource.name = xml.readElementText();
        else if( name == QStringLiteral( "media-rep" ) )
        {
            if( resource.source.isEmpty() ) resource.source = xml.attributes().value( QStringLiteral( "src" ) ).toString();
            xml.skipCurrentElement();
        }
        else xml.skipCurrentElement();
    }
    return resource;
}

inline PendingClip readClip( QXmlStreamReader &xml, const Sequence &sequence, int order )
{
    PendingClip clip;
    clip.order = order;
    clip.name = xml.attributes().value( QStringLiteral( "name" ) ).toString();
    clip.source = xml.attributes().value( QStringLiteral( "src" ) ).toString();
    clip.resourceId = xml.attributes().value( QStringLiteral( "ref" ) ).toString();
    clip.formatId = xml.attributes().value( QStringLiteral( "format" ) ).toString();
    clip.sourceStart = parseRational( xml.attributes().value( QStringLiteral( "start" ) ).toString() );
    clip.timelineOffset = parseRational( xml.attributes().value( QStringLiteral( "offset" ) ).toString() );
    clip.duration = parseRational( xml.attributes().value( QStringLiteral( "duration" ) ).toString() );
    clip.sequenceStart = sequence.start;
    clip.dropFrame = sequence.dropFrame;

    while( xml.readNextStartElement() )
    {
        const QString name = xml.name().toString();
        if( name == QStringLiteral( "name" ) && clip.name.isEmpty() ) clip.name = xml.readElementText();
        else if( name == QStringLiteral( "file" ) )
        {
            const QString nested = readNestedMediaValue( xml );
            if( clip.name.isEmpty() ) clip.name = nested;
            if( clip.source.isEmpty() ) clip.source = nested;
        }
        else if( ( name == QStringLiteral( "path" ) || name == QStringLiteral( "url" ) ||
                   name == QStringLiteral( "src" ) ) && clip.source.isEmpty() ) clip.source = xml.readElementText();
        else xml.skipCurrentElement();
    }
    return clip;
}
}

inline FcpxmlDocument fcpxmlDocument( const QString &path )
{
    FcpxmlDocument document;
    QFile file( path );
    if( !file.open( QIODevice::ReadOnly ) )
    {
        document.error = QStringLiteral( "Cannot open FCPXML: %1" ).arg( file.errorString() );
        return document;
    }

    QXmlStreamReader xml( &file );
    QHash<QString, FcpxmlDetail::Format> formats;
    QHash<QString, FcpxmlDetail::Resource> resources;
    QStringList resourceOrder;
    QList<FcpxmlDetail::PendingClip> pending;
    QList<FcpxmlDetail::Sequence> sequences;
    int clipOrder = 0;

    while( !xml.atEnd() )
    {
        const QXmlStreamReader::TokenType token = xml.readNext();
        if( token == QXmlStreamReader::StartElement )
        {
            const QString name = xml.name().toString();
            if( name == QStringLiteral( "format" ) )
            {
                const QString id = xml.attributes().value( QStringLiteral( "id" ) ).toString();
                if( !id.isEmpty() )
                {
                    FcpxmlDetail::Format format;
                    format.frameRate = FcpxmlDetail::frameRateFromDuration( xml.attributes().value( QStringLiteral( "frameDuration" ) ).toString() );
                    formats.insert( id, format );
                }
                xml.skipCurrentElement();
            }
            else if( name == QStringLiteral( "asset" ) )
            {
                const FcpxmlDetail::Resource resource = FcpxmlDetail::readResource( xml );
                if( !resource.id.isEmpty() )
                {
                    if( !resources.contains( resource.id ) ) resourceOrder.append( resource.id );
                    resources.insert( resource.id, resource );
                }
            }
            else if( name == QStringLiteral( "sequence" ) )
            {
                FcpxmlDetail::Sequence sequence;
                sequence.formatId = xml.attributes().value( QStringLiteral( "format" ) ).toString();
                sequence.start = FcpxmlDetail::parseRational( xml.attributes().value( QStringLiteral( "tcStart" ) ).toString() );
                const QString tcFormat = xml.attributes().value( QStringLiteral( "tcFormat" ) ).toString().toCaseFolded();
                sequence.dropFrame = tcFormat == QStringLiteral( "df" ) || tcFormat == QStringLiteral( "drop-frame" ) ||
                                     tcFormat == QStringLiteral( "dropframe" );
                sequences.append( sequence );
            }
            else if( FcpxmlDetail::isClipElement( name ) )
            {
                const FcpxmlDetail::Sequence sequence = sequences.isEmpty() ? FcpxmlDetail::Sequence() : sequences.last();
                FcpxmlDetail::PendingClip clip = FcpxmlDetail::readClip( xml, sequence, clipOrder++ );
                if( clip.formatId.isEmpty() ) clip.formatId = sequence.formatId;
                pending.append( clip );
            }
        }
        else if( token == QXmlStreamReader::EndElement && xml.name() == QStringLiteral( "sequence" ) && !sequences.isEmpty() )
        {
            sequences.removeLast();
        }
    }

    if( xml.hasError() || file.error() != QFile::NoError )
    {
        document.error = QStringLiteral( "Invalid FCPXML at line %1, column %2: %3" )
                .arg( xml.lineNumber() )
                .arg( xml.columnNumber() )
                .arg( xml.hasError() ? xml.errorString() : file.errorString() );
        return document;
    }

    document.valid = true;
    const bool hasTimelineClips = !pending.isEmpty();
    if( !hasTimelineClips )
    {
        for( const QString &resourceId : resourceOrder )
        {
            const FcpxmlDetail::Resource resource = resources.value( resourceId );
            FcpxmlDetail::PendingClip clip;
            clip.name = resource.name;
            clip.source = resource.source;
            clip.resourceId = resource.id;
            clip.formatId = resource.formatId;
            clip.order = clipOrder++;
            pending.append( clip );
        }
    }

    QSet<QString> seen;
    for( const FcpxmlDetail::PendingClip &pendingClip : pending )
    {
        const FcpxmlDetail::Resource resource = resources.value( pendingClip.resourceId );
        QString name = pendingClip.name.isEmpty() ? resource.name : pendingClip.name;
        QString source = pendingClip.source.isEmpty() ? resource.source : pendingClip.source;
        if( name.isEmpty() ) name = source;
        if( source.isEmpty() ) source = name;
        const QString sourceFileName = FcpxmlDetail::localFileName( source );
        const QString sourceStem = FcpxmlDetail::clipName( sourceFileName );
        name = FcpxmlDetail::clipName( name );
        if( FcpxmlDetail::isMlvSuffix( QFileInfo( sourceFileName ).suffix() ) && !sourceStem.isEmpty() )
            name = sourceStem;
        source = sourceFileName;
        if( name.isEmpty() ) name = sourceStem;
        const QString key = FcpxmlDetail::clipKey( name );
        if( key.isEmpty() || seen.contains( key ) ) continue;

        FcpxmlClip clip;
        clip.name = name;
        clip.source = source;
        clip.resourceId = pendingClip.resourceId;
        clip.sourceStart = pendingClip.sourceStart;
        clip.timelineOffset = pendingClip.timelineOffset;
        clip.duration = pendingClip.duration;
        clip.order = pendingClip.order;

        if( formats.contains( pendingClip.formatId ) ) clip.frameRate = formats.value( pendingClip.formatId ).frameRate;
        clip.frameRate.dropFrame = pendingClip.dropFrame;
        clip.sourceStartFrames = FcpxmlDetail::framesFromSeconds( clip.sourceStart, clip.frameRate );
        clip.timelineOffsetFrames = FcpxmlDetail::framesFromSeconds( clip.timelineOffset, clip.frameRate );
        clip.durationFrames = FcpxmlDetail::framesFromSeconds( clip.duration, clip.frameRate );
        clip.sequenceStartFrames = FcpxmlDetail::framesFromSeconds( pendingClip.sequenceStart, clip.frameRate );
        if( clip.sequenceStartFrames >= 0 && clip.timelineOffsetFrames >= 0 )
            clip.timelineTimecodeFrames = clip.sequenceStartFrames + clip.timelineOffsetFrames;

        seen.insert( key );
        document.clips.append( clip );
    }

    if( document.clips.isEmpty() ) document.warnings.append( QStringLiteral( "No media clips were found in the FCPXML." ) );
    if( !hasTimelineClips && !resources.isEmpty() )
        document.warnings.append( QStringLiteral( "No timeline clips were found; resource entries were used." ) );
    return document;
}

inline QStringList fcpxmlClips( const QString &path )
{
    const FcpxmlDocument document = fcpxmlDocument( path );
    QStringList names;
    for( const FcpxmlClip &clip : document.clips ) names.append( clip.name );
    return document.error.isEmpty() ? names : QStringList();
}

#endif
