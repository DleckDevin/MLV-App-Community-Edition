#ifndef EXTERNALTOOL_H
#define EXTERNALTOOL_H

#include <QString>
#include <QStringList>

namespace ExternalTool
{
QString findExecutable( const QString &name, const QString &applicationDirPath = QString() );
bool run( const QString &program, const QStringList &arguments, QString *output = nullptr,
          QString *error = nullptr, int finishTimeoutMs = -1 );
}

#endif // EXTERNALTOOL_H
