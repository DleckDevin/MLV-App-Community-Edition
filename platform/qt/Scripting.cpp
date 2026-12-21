/*!
 * \file Scripting.cpp
 * \author masc4ii
 * \copyright 2018
 * \brief Scripting class
 */

#include "Scripting.h"

#include <cmath>

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QProcessEnvironment>
#include <QSaveFile>
#include <QStandardPaths>

Scripting::Scripting( QObject *parent ) :
    QObject( parent ),
    m_scriptDirectory( QCoreApplication::applicationDirPath() ),
    m_scriptContextDirectory( QStringLiteral( "/tmp/mlvapp_path" ) ),
    m_isTiff( false ),
    m_fps( 0.0f ),
    m_postExportScriptIndex( 0 )
{
    scanScripts();
}

bool Scripting::setScriptDirectory( const QString &directory )
{
    const QFileInfo directoryInfo( directory );
    if( !directoryInfo.isDir() )
    {
        setError( QStringLiteral( "Script directory does not exist: %1" ).arg( directory ) );
        return false;
    }

    m_scriptDirectory = directoryInfo.absoluteFilePath();
    scanScripts();
    return true;
}

QString Scripting::scriptDirectory() const
{
    return m_scriptDirectory;
}

void Scripting::scanScripts()
{
    const QString previousSelection = postExportScriptName();
    const QDir directory( m_scriptDirectory );
    QStringList names;

    const QStringList entries = directory.entryList( QDir::Files, QDir::Name );
    for( const QString &entry : entries )
    {
        if( QFileInfo( directory.filePath( entry ) ).suffix().compare( QStringLiteral( "command" ), Qt::CaseInsensitive ) == 0 )
            names.append( entry );
    }

    m_scriptNames = names;
    m_scriptNames.prepend( QStringLiteral( "None" ) );
    const int previousIndex = m_scriptNames.indexOf( previousSelection );
    m_postExportScriptIndex = previousIndex > 0 ? static_cast<uint16_t>( previousIndex ) : 0;
}

QStringList Scripting::getScriptNames() const
{
    return m_scriptNames;
}

void Scripting::setPostExportScript( const QString &name )
{
    selectPostExportScript( name );
}

void Scripting::setPostExportScript( uint16_t index )
{
    selectPostExportScript( index );
}

bool Scripting::selectPostExportScript( const QString &name )
{
    if( name == QStringLiteral( "None" ) )
    {
        m_postExportScriptIndex = 0;
        m_lastError.clear();
        return true;
    }

    const int index = m_scriptNames.indexOf( name );
    if( index <= 0 )
    {
        m_postExportScriptIndex = 0;
        setError( QStringLiteral( "Unknown post-export script: %1" ).arg( name ) );
        return false;
    }

    m_postExportScriptIndex = static_cast<uint16_t>( index );
    m_lastError.clear();
    return true;
}

bool Scripting::selectPostExportScript( uint16_t index )
{
    if( index >= static_cast<uint16_t>( m_scriptNames.size() ) )
    {
        m_postExportScriptIndex = 0;
        setError( QStringLiteral( "Post-export script index is out of range: %1" ).arg( index ) );
        return false;
    }

    m_postExportScriptIndex = index;
    m_lastError.clear();
    return true;
}

void Scripting::setExportDir( const QString &dir )
{
    m_exportDir = dir.isEmpty() ? QString() : QFileInfo( dir ).absoluteFilePath();
}

void Scripting::setMlvFileNames( const QStringList &mlvFileNames )
{
    m_mlvFileNames = mlvFileNames;
}

void Scripting::setNextScriptInputTiff( float fps, const QString &folderName )
{
    if( !m_postExportScriptIndex )
    {
        m_isTiff = false;
        return;
    }
    m_isTiff = false;

    if( !std::isfinite( fps ) || fps <= 0.0f )
    {
        setError( QStringLiteral( "Invalid TIFF frame rate: %1" ).arg( fps ) );
        return;
    }

    QDir folder( folderName );
    if( !folder.exists() && !QDir().mkpath( folderName ) )
    {
        setError( QStringLiteral( "Cannot create TIFF output directory: %1" ).arg( folderName ) );
        return;
    }

    QLocale locale( QLocale::English, QLocale::UnitedKingdom );
    locale.setNumberOptions( QLocale::OmitGroupSeparator );
    const QByteArray fpsText = locale.toString( fps ).toUtf8();
    QSaveFile file( folder.filePath( QStringLiteral( "fps" ) ) );
    file.setDirectWriteFallback( false );
    if( !file.open( QIODevice::WriteOnly ) || file.write( fpsText ) != fpsText.size() || !file.commit() )
    {
        setError( QStringLiteral( "Cannot write TIFF frame rate file: %1" ).arg( file.fileName() ) );
        return;
    }

    m_fps = fps;
    m_isTiff = true;
    m_lastError.clear();
}

QString Scripting::postExportScriptName() const
{
    if( m_postExportScriptIndex == 0 || m_postExportScriptIndex >= static_cast<uint16_t>( m_scriptNames.size() ) )
        return QStringLiteral( "None" );
    return m_scriptNames.at( m_postExportScriptIndex );
}

uint16_t Scripting::postExportScriptIndex() const
{
    if( m_postExportScriptIndex >= static_cast<uint16_t>( m_scriptNames.size() ) ) return 0;
    return m_postExportScriptIndex;
}

QString Scripting::lastError() const
{
    return m_lastError;
}

void Scripting::setScriptContextDirectory( const QString &directory )
{
    m_scriptContextDirectory = directory.isEmpty() ? QStringLiteral( "/tmp/mlvapp_path" ) : QFileInfo( directory ).absoluteFilePath();
}

QString Scripting::scriptContextDirectory() const
{
    return m_scriptContextDirectory;
}

void Scripting::executePostExportScript()
{
    startPostExportScript();
}

bool Scripting::startPostExportScript( QString *errorMessage )
{
    m_lastError.clear();
    if( !m_postExportScriptIndex ) return true;

    const QString scriptPath = selectedScriptPath();
    if( scriptPath.isEmpty() )
    {
        setError( QStringLiteral( "Selected post-export script is not available" ) );
        if( errorMessage ) *errorMessage = m_lastError;
        return false;
    }

    const QDir contextDirectory( m_scriptContextDirectory );
    if( !contextDirectory.exists() && !QDir().mkpath( m_scriptContextDirectory ) )
    {
        setError( QStringLiteral( "Cannot create script context directory: %1" ).arg( m_scriptContextDirectory ) );
        if( errorMessage ) *errorMessage = m_lastError;
        return false;
    }

    if( !writeContextFile( QStringLiteral( "app_path.txt" ), QCoreApplication::applicationDirPath().toUtf8() ) ||
        !writeContextFile( QStringLiteral( "output_folder.txt" ), m_exportDir.toUtf8() ) )
    {
        if( errorMessage ) *errorMessage = m_lastError;
        return false;
    }

    QByteArray fileNames;
    for( const QString &fileName : m_mlvFileNames )
    {
        fileNames.append( fileName.toUtf8() );
        fileNames.append( '\n' );
    }
    if( !writeContextFile( QStringLiteral( "file_names.txt" ), fileNames ) )
    {
        if( errorMessage ) *errorMessage = m_lastError;
        return false;
    }

    const QString tiffMarker = contextDirectory.filePath( QStringLiteral( "tif_creation" ) );
    if( m_isTiff )
    {
        if( !writeContextFile( QStringLiteral( "tif_creation" ), QByteArray() ) )
        {
            if( errorMessage ) *errorMessage = m_lastError;
            return false;
        }
    }
    else if( QFileInfo::exists( tiffMarker ) && !QFile::remove( tiffMarker ) )
    {
        setError( QStringLiteral( "Cannot remove stale TIFF marker: %1" ).arg( tiffMarker ) );
        if( errorMessage ) *errorMessage = m_lastError;
        return false;
    }

    QString shell = QStandardPaths::findExecutable( QStringLiteral( "bash" ) );
    if( shell.isEmpty() && QFileInfo( QStringLiteral( "/bin/bash" ) ).isExecutable() )
        shell = QStringLiteral( "/bin/bash" );
    if( shell.isEmpty() )
    {
        setError( QStringLiteral( "Cannot find bash to launch post-export script" ) );
        if( errorMessage ) *errorMessage = m_lastError;
        return false;
    }

    QProcess process;
    process.setProgram( shell );
    process.setArguments( QStringList() << scriptPath );
    process.setWorkingDirectory( m_scriptDirectory );
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    environment.insert( QStringLiteral( "MLVAPP_SCRIPT_CONTEXT" ), m_scriptContextDirectory );
    process.setProcessEnvironment( environment );
    if( !process.startDetached() )
    {
        setError( QStringLiteral( "Cannot launch post-export script: %1" ).arg( scriptPath ) );
        if( errorMessage ) *errorMessage = m_lastError;
        return false;
    }

    m_isTiff = false;
    if( errorMessage ) errorMessage->clear();
    return true;
}

bool Scripting::installScript( QString fileName )
{
    m_lastError.clear();
    const QFileInfo sourceInfo( fileName );
    const QFileInfo targetInfo( QDir( m_scriptDirectory ), sourceInfo.fileName() );
    if( !sourceInfo.isFile() || sourceInfo.suffix().compare( QStringLiteral( "command" ), Qt::CaseInsensitive ) != 0 )
    {
        setError( QStringLiteral( "Script must be a regular .command file: %1" ).arg( fileName ) );
        return false;
    }
    if( QDir::cleanPath( sourceInfo.absoluteFilePath() ) == QDir::cleanPath( targetInfo.absoluteFilePath() ) )
    {
        setError( QStringLiteral( "Script is already installed: %1" ).arg( targetInfo.filePath() ) );
        return false;
    }
    if( targetInfo.isSymLink() || ( targetInfo.exists() && !targetInfo.isFile() ) )
    {
        setError( QStringLiteral( "Installed script target is not a regular file: %1" ).arg( targetInfo.filePath() ) );
        return false;
    }

    QFile source( sourceInfo.absoluteFilePath() );
    if( !source.open( QIODevice::ReadOnly ) )
    {
        setError( QStringLiteral( "Cannot read script: %1" ).arg( source.fileName() ) );
        return false;
    }

    const qint64 expectedSize = source.size();
    QSaveFile target( targetInfo.filePath() );
    target.setDirectWriteFallback( false );
    if( !target.open( QIODevice::WriteOnly | QIODevice::Unbuffered ) )
    {
        setError( QStringLiteral( "Cannot write installed script: %1" ).arg( target.fileName() ) );
        return false;
    }

    char buffer[64 * 1024];
    while( source.pos() < expectedSize )
    {
        const qint64 count = source.read( buffer, sizeof( buffer ) );
        if( count <= 0 || target.write( buffer, count ) != count )
        {
            setError( QStringLiteral( "Cannot copy script to: %1" ).arg( target.fileName() ) );
            return false;
        }
    }

    if( source.error() != QFile::NoError || source.size() != expectedSize || !target.flush() ||
        target.size() != expectedSize || !target.setPermissions( source.permissions() ) || !target.commit() )
    {
        setError( QStringLiteral( "Cannot finish installing script: %1" ).arg( targetInfo.filePath() ) );
        return false;
    }

    scanScripts();
    return true;
}

bool Scripting::writeContextFile( const QString &fileName, const QByteArray &contents )
{
    QSaveFile file( QDir( m_scriptContextDirectory ).filePath( fileName ) );
    file.setDirectWriteFallback( false );
    if( !file.open( QIODevice::WriteOnly ) || file.write( contents ) != contents.size() || !file.commit() )
    {
        setError( QStringLiteral( "Cannot write script context file: %1" ).arg( file.fileName() ) );
        return false;
    }
    return true;
}

QString Scripting::selectedScriptPath() const
{
    if( m_postExportScriptIndex == 0 || m_postExportScriptIndex >= static_cast<uint16_t>( m_scriptNames.size() ) )
        return QString();

    const QFileInfo scriptInfo( QDir( m_scriptDirectory ), m_scriptNames.at( m_postExportScriptIndex ) );
    return scriptInfo.isFile() ? scriptInfo.absoluteFilePath() : QString();
}

void Scripting::setError( const QString &message )
{
    m_lastError = message;
}
