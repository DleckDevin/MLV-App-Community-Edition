#include "ExternalTool.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

namespace ExternalTool
{
QString findExecutable( const QString &name, const QString &applicationDirPath )
{
    if( name.isEmpty() ) return QString();

    QString bundledName = name;
#ifdef Q_OS_WIN
    if( !bundledName.endsWith( ".exe", Qt::CaseInsensitive ) ) bundledName += ".exe";
#endif

    const QString appDir = applicationDirPath.isEmpty() ? QCoreApplication::applicationDirPath() : applicationDirPath;
    if( !appDir.isEmpty() )
    {
        const QFileInfo bundled( QDir( appDir ).filePath( bundledName ) );
        if( bundled.isFile() && bundled.isExecutable() ) return bundled.absoluteFilePath();
    }

    return QStandardPaths::findExecutable( name );
}

bool run( const QString &program, const QStringList &arguments, QString *output,
          QString *error, int finishTimeoutMs )
{
    QProcess process;
    process.setProgram( program );
    process.setArguments( arguments );
    process.setProcessChannelMode( QProcess::MergedChannels );
    process.start();

    if( !process.waitForStarted( 10000 ) )
    {
        if( error ) *error = process.errorString();
        return false;
    }

    if( !process.waitForFinished( finishTimeoutMs < 0 ? -1 : finishTimeoutMs ) )
    {
        process.kill();
        process.waitForFinished( 1000 );
        if( output ) *output = QString::fromLocal8Bit( process.readAll() );
        if( error ) *error = QStringLiteral( "The process timed out and was terminated." );
        return false;
    }

    if( output ) *output = QString::fromLocal8Bit( process.readAll() );
    if( process.exitStatus() != QProcess::NormalExit )
    {
        if( error ) *error = QStringLiteral( "The process did not exit normally." );
        return false;
    }
    if( process.exitCode() != 0 )
    {
        if( error ) *error = QString( "The process exited with code %1." ).arg( process.exitCode() );
        return false;
    }
    return true;
}
}
