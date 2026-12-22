#include "QRecentFilesMenu.h"

#include <QDataStream>
#include <QFileInfo>

static const qint32 RecentFilesMenuMagic = 0xff;

QRecentFilesMenu::QRecentFilesMenu(QWidget * parent)
: QMenu(parent)
, m_maxCount(10)
, m_format(QLatin1String("%d %s"))
{
    connect(this, SIGNAL(triggered(QAction*)), this, SLOT(menuTriggered(QAction*)));

    setMaxCount(m_maxCount);
}

QRecentFilesMenu::QRecentFilesMenu(const QString & title, QWidget * parent)
: QMenu(title, parent)
, m_maxCount(10)
, m_format(QLatin1String("%d %s"))
{
    connect(this, SIGNAL(triggered(QAction*)), this, SLOT(menuTriggered(QAction*)));

    setMaxCount(m_maxCount);
}

void QRecentFilesMenu::addRecentFile(const QString &fileName)
{
    if( fileName.isEmpty() ) return;

    m_files.removeAll(fileName);
    m_files.prepend(fileName);

    while (m_files.size() > maxCount())
        m_files.removeLast();

    updateRecentFileActions();
}

void QRecentFilesMenu::removeRecentFile(const QString &fileName)
{
    m_files.removeAll(fileName);

    updateRecentFileActions();
}

void QRecentFilesMenu::clearMenu()
{
    m_files.clear();

    updateRecentFileActions();
}

int QRecentFilesMenu::maxCount() const
{
    return m_maxCount;
}

void QRecentFilesMenu::setFormat(const QString &format)
{
    if (m_format == format)
        return;
    m_format = format;

    updateRecentFileActions();
}

const QString & QRecentFilesMenu::format() const
{
    return m_format;
}

QByteArray QRecentFilesMenu::saveState() const
{
    int version = 0;
    QByteArray data;
    QDataStream stream(&data, QIODevice::WriteOnly);

    stream << qint32(RecentFilesMenuMagic);
    stream << qint32(version);
    stream << m_files;

    return data;
}

bool QRecentFilesMenu::restoreState(const QByteArray &state)
{
    const qint32 version = 0;
    QByteArray sd = state;
    QDataStream stream(&sd, QIODevice::ReadOnly);
    qint32 marker = 0;
    qint32 v = 0;
    QStringList restoredFiles;

    stream >> marker;
    stream >> v;
    if (marker != RecentFilesMenuMagic || v != version)
        return false;

    stream >> restoredFiles;
    if( stream.status() != QDataStream::Ok ) return false;

    restoredFiles.removeAll(QString());
    restoredFiles.removeDuplicates();
    while( restoredFiles.size() > maxCount() ) restoredFiles.removeLast();
    m_files = restoredFiles;

    updateRecentFileActions();

    return true;
}

void QRecentFilesMenu::setMaxCount(int count)
{
    m_maxCount = qMax(0, count);

    while( m_files.size() > m_maxCount ) m_files.removeLast();

    updateRecentFileActions();
}

void QRecentFilesMenu::menuTriggered(QAction* action)
{
    if (action->data().isValid())
        emit recentFileTriggered(action->data().toString());
}

void QRecentFilesMenu::updateRecentFileActions()
{
    int numRecentFiles = qMin(m_files.size(), maxCount());

    clear();

    for (int i = 0; i < numRecentFiles; ++i) {
        QString strippedName = QFileInfo(m_files[i]).fileName();

        QString text = m_format;
        text.replace(QLatin1String("%d"), QString::number(i + 1));
        text.replace(QLatin1String("%s"), strippedName);

        QAction* recentFileAct = addAction(text);
        if( i == 0 ) recentFileAct->setShortcut( QKeySequence(Qt::CTRL | Qt::Key_R) );
        recentFileAct->setData(m_files[i]);
    }
    addSeparator();
    addAction(tr("Clear Menu"), this, SLOT(clearMenu()));

    setEnabled(numRecentFiles > 0);
}

