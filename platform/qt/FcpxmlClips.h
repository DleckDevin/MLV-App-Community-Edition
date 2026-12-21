#ifndef FCPXMLCLIPS_H
#define FCPXMLCLIPS_H

#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStringList>
#include <QXmlStreamReader>

inline QStringList fcpxmlClips( const QString &path )
{
    QFile file( path );
    if( !file.open( QIODevice::ReadOnly ) ) return QStringList();
    QXmlStreamReader xml( &file );
    QStringList names;
    QSet<QString> seen;
    while( !xml.atEnd() )
    {
        if( xml.readNext() != QXmlStreamReader::StartElement ) continue;
        QString name;
        if( xml.name() == QString( "clipitem" ) )
        {
            while( xml.readNextStartElement() )
            {
                if( name.isEmpty() && xml.name() == QString( "name" ) ) name = xml.readElementText();
                else xml.skipCurrentElement();
            }
        }
        else if( xml.name() == QString( "asset" ) || xml.name() == QString( "asset-clip" ) || xml.name() == QString( "clip" ) )
            name = xml.attributes().value( "name" ).toString();
        if( name.isEmpty() ) continue;
        name = QFileInfo( name ).fileName();
        const int sequence = name.indexOf( ".[" );
        if( sequence >= 0 ) name.truncate( sequence );
        else
        {
            const QFileInfo clip( name );
            const QString suffix = clip.suffix();
            if( !suffix.isEmpty() && suffix.size() <= 5 && suffix.at( 0 ).isLetter() ) name = clip.completeBaseName();
        }
        const QString key = name.toCaseFolded();
        if( name.isEmpty() || seen.contains( key ) ) continue;
        seen.insert( key );
        names.append( name );
    }
    return xml.hasError() || file.error() != QFile::NoError ? QStringList() : names;
}

#endif
