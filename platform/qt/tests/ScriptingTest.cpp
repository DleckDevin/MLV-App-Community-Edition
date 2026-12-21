#include "../Scripting.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

class ScriptingTest : public QObject
{
    Q_OBJECT

private:
    static bool writeFile( const QString &path, const QByteArray &contents )
    {
        QFile file( path );
        return file.open( QIODevice::WriteOnly ) && file.write( contents ) == contents.size();
    }

private slots:
    void selectsScriptsSafely()
    {
        QTemporaryDir scriptDirectory;
        QVERIFY( scriptDirectory.isValid() );
        QVERIFY( writeFile( scriptDirectory.filePath( QStringLiteral( "alpha.command" ) ), QByteArray( "#!/bin/sh\n" ) ) );
        QVERIFY( writeFile( scriptDirectory.filePath( QStringLiteral( "BETA.COMMAND" ) ), QByteArray( "#!/bin/sh\n" ) ) );

        Scripting scripting;
        QVERIFY( scripting.setScriptDirectory( scriptDirectory.path() ) );
        QVERIFY( scripting.getScriptNames().contains( QStringLiteral( "alpha.command" ) ) );
        QVERIFY( scripting.getScriptNames().contains( QStringLiteral( "BETA.COMMAND" ) ) );
        QCOMPARE( scripting.postExportScriptName(), QStringLiteral( "None" ) );
        QVERIFY( scripting.selectPostExportScript( QStringLiteral( "None" ) ) );
        QVERIFY( scripting.lastError().isEmpty() );

        QVERIFY( scripting.selectPostExportScript( QStringLiteral( "alpha.command" ) ) );
        QCOMPARE( scripting.postExportScriptName(), QStringLiteral( "alpha.command" ) );
        QVERIFY( !scripting.selectPostExportScript( static_cast<uint16_t>( 1000 ) ) );
        QCOMPARE( scripting.postExportScriptIndex(), static_cast<uint16_t>( 0 ) );
        QCOMPARE( scripting.postExportScriptName(), QStringLiteral( "None" ) );
        QVERIFY( !scripting.lastError().isEmpty() );
    }

    void installsAndLaunchesScript()
    {
        QTemporaryDir sourceDirectory;
        QTemporaryDir scriptDirectory;
        QTemporaryDir contextDirectory;
        QTemporaryDir outputDirectory;
        QVERIFY( sourceDirectory.isValid() );
        QVERIFY( scriptDirectory.isValid() );
        QVERIFY( contextDirectory.isValid() );
        QVERIFY( outputDirectory.isValid() );

        const QString sourcePath = sourceDirectory.filePath( QStringLiteral( "runner.command" ) );
        const QByteArray scriptContents = "#!/bin/sh\nprintf started > \"$(dirname \"$0\")/ran\"\nprintf '%s' \"$MLVAPP_SCRIPT_CONTEXT\" > \"$(dirname \"$0\")/context_env\"\n";
        QVERIFY( writeFile( sourcePath, scriptContents ) );

        Scripting scripting;
        QVERIFY( scripting.setScriptDirectory( scriptDirectory.path() ) );
        QVERIFY( scripting.installScript( sourcePath ) );
        QVERIFY( QFileInfo::exists( scriptDirectory.filePath( QStringLiteral( "runner.command" ) ) ) );
        QVERIFY( scripting.selectPostExportScript( QStringLiteral( "runner.command" ) ) );
        scripting.setScriptContextDirectory( contextDirectory.path() );
        scripting.setExportDir( outputDirectory.path() );
        scripting.setMlvFileNames( QStringList() << QStringLiteral( "first.mlv" ) << QStringLiteral( "second.mlv" ) );
        scripting.setNextScriptInputTiff( 23.976f, outputDirectory.path() );

        QString error;
        QVERIFY2( scripting.startPostExportScript( &error ), qPrintable( error ) );
        QVERIFY( QFileInfo::exists( contextDirectory.filePath( QStringLiteral( "app_path.txt" ) ) ) );

        QFile outputFolder( contextDirectory.filePath( QStringLiteral( "output_folder.txt" ) ) );
        QVERIFY( outputFolder.open( QIODevice::ReadOnly ) );
        QCOMPARE( QString::fromUtf8( outputFolder.readAll() ), QFileInfo( outputDirectory.path() ).absoluteFilePath() );
        outputFolder.close();

        QFile fileNames( contextDirectory.filePath( QStringLiteral( "file_names.txt" ) ) );
        QVERIFY( fileNames.open( QIODevice::ReadOnly ) );
        QCOMPARE( QString::fromUtf8( fileNames.readAll() ), QStringLiteral( "first.mlv\nsecond.mlv\n" ) );
        QVERIFY( QFileInfo::exists( contextDirectory.filePath( QStringLiteral( "tif_creation" ) ) ) );

        const QString ranPath = scriptDirectory.filePath( QStringLiteral( "ran" ) );
        for( int attempt = 0; attempt < 30 && !QFileInfo::exists( ranPath ); ++attempt ) QTest::qWait( 100 );
        QVERIFY( QFileInfo::exists( ranPath ) );
        QFile contextEnvironment( scriptDirectory.filePath( QStringLiteral( "context_env" ) ) );
        QVERIFY( contextEnvironment.open( QIODevice::ReadOnly ) );
        QCOMPARE( QString::fromUtf8( contextEnvironment.readAll() ), QFileInfo( contextDirectory.path() ).absoluteFilePath() );

        QVERIFY( scripting.selectPostExportScript( static_cast<uint16_t>( 0 ) ) );
        QVERIFY( writeFile( contextDirectory.filePath( QStringLiteral( "tif_creation" ) ), QByteArray() ) );
        QVERIFY( scripting.selectPostExportScript( QStringLiteral( "runner.command" ) ) );
        QVERIFY( QFile::remove( ranPath ) );
        QVERIFY2( scripting.startPostExportScript( &error ), qPrintable( error ) );
        QVERIFY( !QFileInfo::exists( contextDirectory.filePath( QStringLiteral( "tif_creation" ) ) ) );
        for( int attempt = 0; attempt < 30 && !QFileInfo::exists( ranPath ); ++attempt ) QTest::qWait( 100 );
        QVERIFY( QFileInfo::exists( ranPath ) );
    }
};

QTEST_MAIN( ScriptingTest )
#include "ScriptingTest.moc"
