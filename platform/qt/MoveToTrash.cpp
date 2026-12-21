/*!
 * \file MoveToTrash.cpp
 * \author masc4ii
 * \copyright 2019
 * \brief Move a file to recycle bin / trash
 */

#include "MoveToTrash.h"
#include <QtGui>
#include <QFileInfo>
#include <QVector>
#include <stdio.h>
#include <stdlib.h>
#include <QString>
#include <QProcess>
#ifdef Q_OS_LINUX
#include <QStandardPaths>
#include <cerrno>
#include <sys/stat.h>
#include <unistd.h>
#endif
#ifdef Q_OS_WIN
#include "windows.h"
#endif

//Move file to recycle bin / trash
int MoveToTrash( QString fileName )
{
    //########################## OSX ##########################
#ifdef Q_OS_MAC
    QString escapedPath = QFileInfo( fileName ).absoluteFilePath();
    escapedPath.replace( "\\", "\\\\" );
    escapedPath.replace( "\"", "\\\"" );
    escapedPath.replace( "\r", "\\r" );
    escapedPath.replace( "\n", "\\n" );
    const QString script = QString( "tell application \"Finder\" to delete POSIX file \"%1\"" ).arg( escapedPath );
    return QProcess::execute( "osascript", QStringList() << "-e" << script );
#endif

    //########################## WINDOWS ##########################
#ifdef Q_OS_WIN
    QFileInfo fileinfo( fileName );
    if( !fileinfo.exists() )
        return 1;
        //throw OdtCore::Exception( "File doesnt exists, cant move to trash" );
    const QString absolutePath = fileinfo.absoluteFilePath();
    QVector<wchar_t> from( absolutePath.size() + 2 );
    const int l = absolutePath.toWCharArray( from.data() );
    if( l < 0 || l + 1 >= from.size() ) return 1;
    from[ l ] = L'\0';
    from[ l + 1 ] = L'\0';
    SHFILEOPSTRUCT fileop;
    memset( &fileop, 0, sizeof( fileop ) );
    fileop.wFunc = FO_DELETE;
    fileop.pFrom = from;
    fileop.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT;
    int rv = SHFileOperation( &fileop );
    if( 0 != rv ){
        qDebug() << "rv" << rv << QString::number( rv ).toInt( 0, 8 );
        //throw OdtCore::Exception( "move to trash failed" );
    }
    return rv;
#endif

    //########################## LINUX ##########################
#ifdef Q_OS_LINUX
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 0)
    const QString data = QStandardPaths::writableLocation( QStandardPaths::GenericDataLocation );
    if( !QDir::isAbsolutePath( data ) || !QDir().mkpath( data ) ) return 1;
    const QString trash = QDir( data ).filePath( "Trash" );
    const QByteArray path = QFile::encodeName( trash );
    if( ::mkdir( path.constData(), 0700 ) != 0 && errno != EEXIST ) return 1;
    const QFileInfo directory( trash );
    if( !directory.isDir() || directory.isSymLink() || directory.ownerId() != geteuid() || !directory.isWritable() ) return 1;
    return QFile::moveToTrash( fileName ) ? 0 : 1;
#else
    return QProcess::execute( "gio", QStringList() << "trash" << "--" << QFileInfo( fileName ).absoluteFilePath() );
#endif
#endif
}
