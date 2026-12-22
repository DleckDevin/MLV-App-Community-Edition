#include "../ExternalTool.h"

#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

class ExternalToolTest : public QObject
{
    Q_OBJECT

private:
    static bool writeExecutable( const QString &path, const QByteArray &contents )
    {
        QFile file( path );
        if( !file.open( QIODevice::WriteOnly ) || file.write( contents ) != contents.size() ) return false;
        return file.setPermissions( QFile::permissions( path )
                                    | QFileDevice::ReadOwner
                                    | QFileDevice::WriteOwner
                                    | QFileDevice::ExeOwner );
    }

    static QString shellProgram()
    {
#ifdef Q_OS_WIN
        return QStandardPaths::findExecutable( QStringLiteral( "cmd" ) );
#else
        return QStandardPaths::findExecutable( QStringLiteral( "sh" ) );
#endif
    }

private slots:
    void prefersBundledExecutable()
    {
        QTemporaryDir directory;
        QVERIFY( directory.isValid() );

        QString bundled = directory.filePath( QStringLiteral( "mock-tool" ) );
#ifdef Q_OS_WIN
        bundled += QStringLiteral( ".exe" );
#endif
        QVERIFY( writeExecutable( bundled, QByteArray( "#!/bin/sh\nexit 0\n" ) ) );
        QCOMPARE( ExternalTool::findExecutable( QStringLiteral( "mock-tool" ), directory.path() ),
                  QFileInfo( bundled ).absoluteFilePath() );
    }

    void runsProcessAndCapturesFailure()
    {
        const QString shell = shellProgram();
        QVERIFY2( !shell.isEmpty(), "A shell is required for the process test." );

        QString output;
        QString error;
#ifdef Q_OS_WIN
        const QStringList arguments = { QStringLiteral( "/c" ), QStringLiteral( "echo marker 1>&2 & exit /b 7" ) };
#else
        const QStringList arguments = { QStringLiteral( "-c" ), QStringLiteral( "printf marker >&2; exit 7" ) };
#endif
        QVERIFY( !ExternalTool::run( shell, arguments, &output, &error ) );
        QVERIFY( output.contains( QStringLiteral( "marker" ) ) );
        QVERIFY( error.contains( QStringLiteral( "7" ) ) );
    }
};

QTEST_MAIN( ExternalToolTest )
#include "ExternalToolTest.moc"
