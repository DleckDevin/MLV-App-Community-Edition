/*!
 * \file main.cpp
 * \author masc4ii
 * \copyright 2017
 * \brief The main... the start of the horror
 */

#include "MainWindow.h"
#include "MyApplication.h"
#include "Scripting.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>

namespace
{
const QStringList scriptingCommands = {
    QStringLiteral( "--list-scripts" ),
    QStringLiteral( "--install-script" ),
    QStringLiteral( "--run-script" ),
    QStringLiteral( "--scripting-help" ),
    QStringLiteral( "--script-dir" ),
    QStringLiteral( "--context-dir" ),
    QStringLiteral( "--output-dir" ),
    QStringLiteral( "--mlv" ),
    QStringLiteral( "--tiff-fps" ),
    QStringLiteral( "--tiff-folder" ),
    QStringLiteral( "--json" )
};

bool hasScriptingCommand( int argc, char *argv[] )
{
    for( int i = 1; i < argc; ++i )
    {
        const QString argument = QString::fromLocal8Bit( argv[i] );
        for( const QString &command : scriptingCommands )
            if( argument == command || argument.startsWith( command + QStringLiteral( "=" ) ) ) return true;
    }
    return false;
}

void printScriptingResult( bool success, const QString &command, const QString &message,
                           const QJsonObject &details, bool json )
{
    if( json )
    {
        QJsonObject result = details;
        result.insert( QStringLiteral( "ok" ), success );
        result.insert( QStringLiteral( "command" ), command );
        if( !message.isEmpty() ) result.insert( success ? QStringLiteral( "message" ) : QStringLiteral( "error" ), message );
        QTextStream( stdout ) << QJsonDocument( result ).toJson( QJsonDocument::Compact ) << Qt::endl;
        return;
    }

    QTextStream stream( success ? stdout : stderr );
    stream << ( success ? QStringLiteral( "scripting: " ) : QStringLiteral( "scripting: error: " ) )
           << ( message.isEmpty() ? command : message ) << Qt::endl;
}

int runScriptingCommand( const QStringList &arguments )
{
    QCommandLineParser parser;
    parser.setApplicationDescription( QStringLiteral( "Mlvapp fork testing 404 experimental scripting and automation commands" ) );
    parser.addHelpOption();
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "scripting-help" ),
                                          QStringLiteral( "Show scripting command help" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "list-scripts" ),
                                          QStringLiteral( "List installed post-export scripts" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "install-script" ),
                                          QStringLiteral( "Install a .command script into the script directory" ),
                                          QStringLiteral( "file" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "run-script" ),
                                          QStringLiteral( "Launch an installed post-export script" ),
                                          QStringLiteral( "name" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "script-dir" ),
                                          QStringLiteral( "Use this directory for installed scripts" ),
                                          QStringLiteral( "directory" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "context-dir" ),
                                          QStringLiteral( "Write automation context files into this directory" ),
                                          QStringLiteral( "directory" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "output-dir" ),
                                          QStringLiteral( "Set the output directory in the script context" ),
                                          QStringLiteral( "directory" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "mlv" ),
                                          QStringLiteral( "Add an MLV filename to the script context; repeatable" ),
                                          QStringLiteral( "file" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "tiff-fps" ),
                                          QStringLiteral( "Set TIFF sequence frame rate; requires --tiff-folder" ),
                                          QStringLiteral( "fps" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "tiff-folder" ),
                                          QStringLiteral( "Write the TIFF frame rate file into this directory" ),
                                          QStringLiteral( "directory" ) ) );
    parser.addOption( QCommandLineOption( QStringList() << QStringLiteral( "json" ),
                                          QStringLiteral( "Print machine-readable JSON status" ) ) );

    if( !parser.parse( arguments ) )
    {
        printScriptingResult( false, QStringLiteral( "parse" ), parser.errorText(), QJsonObject(), false );
        return 2;
    }

    const bool json = parser.isSet( QStringLiteral( "json" ) );
    if( parser.isSet( QStringLiteral( "help" ) ) || parser.isSet( QStringLiteral( "scripting-help" ) ) )
    {
        QTextStream( stdout ) << parser.helpText();
        return 0;
    }

    const int commandCount = ( parser.isSet( QStringLiteral( "list-scripts" ) ) ? 1 : 0 ) +
                             ( parser.isSet( QStringLiteral( "install-script" ) ) ? 1 : 0 ) +
                             ( parser.isSet( QStringLiteral( "run-script" ) ) ? 1 : 0 );
    if( commandCount != 1 )
    {
        printScriptingResult( false, QStringLiteral( "parse" ),
                              QStringLiteral( "Exactly one of --list-scripts, --install-script, or --run-script is required" ),
                              QJsonObject(), json );
        return 2;
    }

    Scripting scripting;
    if( parser.isSet( QStringLiteral( "script-dir" ) ) &&
        !scripting.setScriptDirectory( parser.value( QStringLiteral( "script-dir" ) ) ) )
    {
        printScriptingResult( false, QStringLiteral( "configure" ), scripting.lastError(), QJsonObject(), json );
        return 1;
    }

    if( parser.isSet( QStringLiteral( "list-scripts" ) ) )
    {
        const QStringList scripts = scripting.getScriptNames().mid( 1 );
        QJsonObject details;
        details.insert( QStringLiteral( "scripts" ), QJsonArray::fromStringList( scripts ) );
        printScriptingResult( true, QStringLiteral( "list-scripts" ), QStringLiteral( "scripts listed" ), details, json );
        if( !json )
        {
            QTextStream output( stdout );
            for( const QString &name : scripts ) output << name << Qt::endl;
        }
        return 0;
    }

    if( parser.isSet( QStringLiteral( "install-script" ) ) )
    {
        const QString source = parser.value( QStringLiteral( "install-script" ) );
        if( !scripting.installScript( source ) )
        {
            printScriptingResult( false, QStringLiteral( "install-script" ), scripting.lastError(), QJsonObject(), json );
            return 1;
        }

        QJsonObject details;
        details.insert( QStringLiteral( "script" ), QFileInfo( source ).fileName() );
        details.insert( QStringLiteral( "directory" ), scripting.scriptDirectory() );
        printScriptingResult( true, QStringLiteral( "install-script" ), QStringLiteral( "script installed" ), details, json );
        return 0;
    }

    if( parser.isSet( QStringLiteral( "context-dir" ) ) )
        scripting.setScriptContextDirectory( parser.value( QStringLiteral( "context-dir" ) ) );
    if( parser.isSet( QStringLiteral( "output-dir" ) ) )
        scripting.setExportDir( parser.value( QStringLiteral( "output-dir" ) ) );
    scripting.setMlvFileNames( parser.values( QStringLiteral( "mlv" ) ) );

    if( parser.isSet( QStringLiteral( "tiff-fps" ) ) != parser.isSet( QStringLiteral( "tiff-folder" ) ) )
    {
        printScriptingResult( false, QStringLiteral( "run-script" ),
                              QStringLiteral( "--tiff-fps and --tiff-folder must be used together" ), QJsonObject(), json );
        return 2;
    }

    if( !scripting.selectPostExportScript( parser.value( QStringLiteral( "run-script" ) ) ) )
    {
        printScriptingResult( false, QStringLiteral( "run-script" ), scripting.lastError(), QJsonObject(), json );
        return 1;
    }

    if( parser.isSet( QStringLiteral( "tiff-fps" ) ) )
    {
        bool parsed = false;
        const float fps = parser.value( QStringLiteral( "tiff-fps" ) ).toFloat( &parsed );
        if( !parsed )
        {
            printScriptingResult( false, QStringLiteral( "run-script" ), QStringLiteral( "Invalid TIFF frame rate" ), QJsonObject(), json );
            return 2;
        }
        scripting.setNextScriptInputTiff( fps, parser.value( QStringLiteral( "tiff-folder" ) ) );
        if( !scripting.lastError().isEmpty() )
        {
            printScriptingResult( false, QStringLiteral( "run-script" ), scripting.lastError(), QJsonObject(), json );
            return 1;
        }
    }

    QString error;
    if( !scripting.startPostExportScript( &error ) )
    {
        printScriptingResult( false, QStringLiteral( "run-script" ), error, QJsonObject(), json );
        return 1;
    }

    QJsonObject details;
    details.insert( QStringLiteral( "script" ), scripting.postExportScriptName() );
    details.insert( QStringLiteral( "context" ), scripting.scriptContextDirectory() );
    printScriptingResult( true, QStringLiteral( "run-script" ), QStringLiteral( "script launched" ), details, json );
    return 0;
}
}

int main(int argc, char *argv[])
{
    if( hasScriptingCommand( argc, argv ) )
    {
        QCoreApplication application( argc, argv );
        return runScriptingCommand( application.arguments() );
    }

    MyApplication a(argc, argv);
    a.setOrganizationName( "magiclantern.MLVApp" );
    a.setApplicationName( "Mlvapp fork testing 404" );
    a.setApplicationVersion( QStringLiteral( "%1.%2.%3" ).arg( VERSION_MAJOR ).arg( VERSION_MINOR ).arg( VERSION_PATCH ) );
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    a.setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
#ifdef Q_OS_WIN
    a.setAttribute(Qt::AA_Use96Dpi);
#endif
    MainWindow w(argc, argv);
    w.show();

    return a.exec();
}
