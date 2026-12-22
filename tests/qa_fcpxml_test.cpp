#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>

#include <cassert>

#include "../platform/qt/FcpxmlClips.h"

static QString writeFixture( const QTemporaryDir &directory, const QString &name, const QString &xml )
{
    const QString path = directory.filePath( name );
    QFile file( path );
    assert( file.open( QIODevice::WriteOnly ) );
    const QByteArray bytes = xml.toUtf8();
    assert( file.write( bytes ) == bytes.size() );
    file.close();
    return path;
}

int main( int argc, char **argv )
{
    QCoreApplication application( argc, argv );
    QTemporaryDir directory;
    assert( directory.isValid() );

    const QString fcpxml = QStringLiteral(
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
        "<fcpxml xmlns=\"http://developer.apple.com/fcpxml\" version=\"1.10\">"
        "<resources>"
        "<format id=\"r1\" frameDuration=\"1001/30000s\"/>"
        "<asset id=\"r2\" name=\"A &amp; B.MLV\" format=\"r1\">"
        "<media-rep kind=\"original-media\" src=\"file:///media/A%20%26%20B.MLV\"/>"
        "</asset>"
        "<asset id=\"r3\" name=\"Display name\" format=\"r1\">"
        "<media-rep kind=\"original-media\" src=\"file:///media/second.MLV\"/>"
        "</asset>"
        "</resources>"
        "<library><event><project><sequence format=\"r1\" tcStart=\"3600s\" tcFormat=\"DF\">"
        "<spine>"
        "<asset-clip ref=\"r2\" offset=\"0s\" start=\"1001/30000s\" duration=\"2002/30000s\"/>"
        "<asset-clip ref=\"r3\" offset=\"1001/30000s\" start=\"0s\" duration=\"1001/30000s\"/>"
        "<asset-clip ref=\"r2\" offset=\"2002/30000s\" start=\"0s\" duration=\"1001/30000s\"/>"
        "</spine></sequence></project></event></library>"
        "</fcpxml>" );
    const QString fcpxmlPath = writeFixture( directory, QStringLiteral( "timeline.fcpxml" ), fcpxml );

    const FcpxmlDocument document = fcpxmlDocument( fcpxmlPath );
    assert( document.valid );
    assert( document.error.isEmpty() );
    assert( document.clips.size() == 2 );
    assert( document.clips.at( 0 ).name == QStringLiteral( "A & B" ) );
    assert( document.clips.at( 0 ).source == QStringLiteral( "A & B.MLV" ) );
    assert( document.clips.at( 1 ).name == QStringLiteral( "second" ) );
    assert( document.clips.at( 0 ).order < document.clips.at( 1 ).order );
    assert( document.clips.at( 0 ).frameRate.valid );
    assert( document.clips.at( 0 ).frameRate.numerator == 30000 );
    assert( document.clips.at( 0 ).frameRate.denominator == 1001 );
    assert( document.clips.at( 0 ).frameRate.dropFrame );
    assert( document.clips.at( 0 ).sourceStartFrames == 1 );
    assert( document.clips.at( 0 ).durationFrames == 2 );
    assert( document.clips.at( 1 ).timelineOffsetFrames == 1 );
    assert( document.clips.at( 0 ).sequenceStartFrames == 107892 );
    assert( document.clips.at( 0 ).timelineTimecodeFrames == 107892 );
    assert( FcpxmlDetail::timecodeFromFrames( 0, document.clips.at( 0 ).frameRate ) == QStringLiteral( "00:00:00;00" ) );
    assert( FcpxmlDetail::timecodeFromFrames( 1800, document.clips.at( 0 ).frameRate ) == QStringLiteral( "00:01:00;02" ) );
    assert( fcpxmlClips( fcpxmlPath ) == QStringList( { QStringLiteral( "A & B" ), QStringLiteral( "second" ) } ) );

    const QString legacy = QStringLiteral(
        "<xmeml><sequence><media><video><track>"
        "<clipitem><name>legacy.MLV</name><file><path>/raw/legacy.MLV</path></file></clipitem>"
        "</track></video></media></sequence></xmeml>" );
    const FcpxmlDocument legacyDocument = fcpxmlDocument( writeFixture( directory, QStringLiteral( "legacy.xml" ), legacy ) );
    assert( legacyDocument.valid );
    assert( legacyDocument.clips.size() == 1 );
    assert( legacyDocument.clips.first().name == QStringLiteral( "legacy" ) );
    assert( legacyDocument.clips.first().source == QStringLiteral( "legacy.MLV" ) );

    const QString resourcesOnly = QStringLiteral(
        "<fcpxml><resources><asset id=\"r1\" name=\"only.MLV\"><media-rep src=\"file:///raw/only.MLV\"/></asset></resources></fcpxml>" );
    const FcpxmlDocument resourceDocument = fcpxmlDocument( writeFixture( directory, QStringLiteral( "resources.fcpxml" ), resourcesOnly ) );
    assert( resourceDocument.valid );
    assert( resourceDocument.clips.size() == 1 );
    assert( !resourceDocument.warnings.isEmpty() );

    const QString malformed = QStringLiteral( "<fcpxml><resources><asset id=\"r1\"></fcpxml>" );
    const FcpxmlDocument malformedDocument = fcpxmlDocument( writeFixture( directory, QStringLiteral( "malformed.fcpxml" ), malformed ) );
    assert( !malformedDocument.valid );
    assert( !malformedDocument.error.isEmpty() );
    assert( fcpxmlClips( directory.filePath( QStringLiteral( "malformed.fcpxml" ) ) ).isEmpty() );

    const FcpxmlFrameRate progressive = FcpxmlDetail::frameRateFromDuration( QStringLiteral( "1/25s" ) );
    assert( progressive.valid );
    assert( !progressive.dropFrame );
    assert( FcpxmlDetail::timecodeFromFrames( 25, progressive ) == QStringLiteral( "00:00:01:00" ) );
    return 0;
}
