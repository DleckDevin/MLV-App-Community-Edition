#ifndef CLIPFILES_H
#define CLIPFILES_H

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

namespace ClipFiles
{
inline QStringList members( const QString &path, bool includeMissing = false )
{
    QStringList files( path );
    if( !path.endsWith( ".mlv", Qt::CaseInsensitive ) ) return files;
    const QString stem = path.left( path.size() - 4 );
    const QString cache = stem + ".MAPP";
    if( includeMissing || QFileInfo::exists( cache ) ) files.append( cache );
    for( int number = 0; number < 100; ++number )
    {
        const QString chunk = path.left( path.size() - 2 ) + QString::number( number ).rightJustified( 2, '0' );
        if( !includeMissing && !QFileInfo::exists( chunk ) ) break;
        files.append( chunk );
    }
    return files;
}

inline QString rename( const QString &source, const QString &destination )
{
    const QStringList sources = members( source, true );
    const QStringList targets = members( destination, true );
    if( sources.size() != targets.size() || !QFileInfo( source ).isFile() ) return source;
    QList<int> pending;
    bool gap = false;
    for( int index = 0; index < sources.size(); ++index )
    {
        const QFileInfo target( targets.at( index ) );
        if( target.exists() || target.isSymLink() ) return targets.at( index );
        const QFileInfo original( sources.at( index ) );
        if( !original.exists() && !original.isSymLink() )
        {
            if( index >= 2 ) gap = true;
            continue;
        }
        if( gap || !original.isFile() || original.isSymLink() ) return sources.at( index );
        pending.prepend( index );
    }
    QList<int> moved;
    for( int index : pending )
    {
        if( !QFile::rename( sources.at( index ), targets.at( index ) ) )
        {
            QStringList failures( sources.at( index ) );
            for( int previous : moved )
                if( !QFile::rename( targets.at( previous ), sources.at( previous ) ) ) failures.append( targets.at( previous ) );
            return failures.join( '\n' );
        }
        moved.prepend( index );
    }
    return QString();
}
}

#endif
