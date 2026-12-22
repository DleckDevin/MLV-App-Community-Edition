/*!
 * \file MoveToTrash.cpp
 * \author masc4ii
 * \copyright 2019
 * \brief Move a file to recycle bin / trash
 */

#include "MoveToTrash.h"
#include <QtGui>
#include <QFileInfo>
#include <QDir>
#include <QVector>
#include <stdio.h>
#include <stdlib.h>
#include <QString>
#include <QProcess>
#include <QDebug>
#if defined(Q_OS_MAC)
#include <Foundation/Foundation.h>
#endif
#ifdef Q_OS_LINUX
#include <QStandardPaths>
#endif
#ifdef Q_OS_WIN
#include "windows.h"
#include <shellapi.h>
#endif

//Move file to recycle bin / trash
int MoveToTrash( const QString &fileName )
{
    const QFileInfo fileInfo( fileName );
    if( !fileInfo.exists() ) return 1;

    const QString absolutePath = fileInfo.absoluteFilePath();

    //########################## OSX ##########################
#ifdef Q_OS_MAC
    const QByteArray utf8Path = absolutePath.toUtf8();
    NSString *path = [NSString stringWithUTF8String:utf8Path.constData()];
    if( path == nil ) return 1;

    NSURL *url = [NSURL fileURLWithPath:path];
    if( url == nil ) return 1;

    NSError *error = nil;
    const BOOL moved = [[NSFileManager defaultManager] trashItemAtURL:url
                                                       resultingItemURL:nil
                                                                  error:&error];
    if( !moved && error != nil ) qWarning() << "Could not move file to the macOS trash:" << error.localizedDescription;
    return moved ? 0 : 1;
#endif

    //########################## WINDOWS ##########################
#ifdef Q_OS_WIN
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
    return QFile::moveToTrash( absolutePath ) ? 0 : 1;
#else
    const QString gio = QStandardPaths::findExecutable( QStringLiteral( "gio" ) );
    if( gio.isEmpty() ) return 1;

    QProcess process;
    process.start( gio, QStringList() << QStringLiteral( "trash" ) << QStringLiteral( "--" ) << absolutePath );
    if( !process.waitForStarted() || !process.waitForFinished() ) return 1;
    return process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0 ? 0 : 1;
#endif
#endif

    return 1;
}
