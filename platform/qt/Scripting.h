/*!
 * \file Scripting.h
 * \author masc4ii
 * \copyright 2018
 * \brief Scripting class
 */

#ifndef SCRIPTING_H
#define SCRIPTING_H

#include <cstdint>

#include <QByteArray>
#include <QStringList>
#include <QObject>

class Scripting : public QObject
{
    Q_OBJECT
public:
    Scripting( QObject *parent = Q_NULLPTR );
    bool setScriptDirectory( const QString &directory );
    QString scriptDirectory() const;
    void scanScripts();
    QStringList getScriptNames() const;
    void setPostExportScript( const QString &name );
    void setPostExportScript( uint16_t index );
    bool selectPostExportScript( const QString &name );
    bool selectPostExportScript( uint16_t index );
    void setExportDir( const QString &dir );
    void setMlvFileNames( const QStringList &mlvFileNames );
    void setNextScriptInputTiff( float fps, const QString &folderName );
    QString postExportScriptName() const;
    uint16_t postExportScriptIndex() const;
    QString lastError() const;
    void setScriptContextDirectory( const QString &directory );
    QString scriptContextDirectory() const;
    void executePostExportScript( void );
    bool startPostExportScript( QString *errorMessage = Q_NULLPTR );
    bool installScript( QString fileName );

private:
    bool writeContextFile( const QString &fileName, const QByteArray &contents );
    QString selectedScriptPath() const;
    void setError( const QString &message );

    QStringList m_scriptNames;
    QStringList m_mlvFileNames;
    QString m_scriptDirectory;
    QString m_scriptContextDirectory;
    QString m_exportDir;
    QString m_lastError;
    bool m_isTiff;
    float m_fps;
    uint16_t m_postExportScriptIndex;
};

#endif // SCRIPTING_H
