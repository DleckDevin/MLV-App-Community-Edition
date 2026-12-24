/*!
 * \file Updater.cpp
 * \author masc4ii
 * \copyright 2022
 * \brief Check for new MLVApp releases via github JSON API
 */

#include "Updater.h"
#include <QByteArray>
#include <QCollator>
#include <QEventLoop>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTimer>
#include <algorithm>

static const auto naturalSortQstringComparator = [](const QString& l, const QString& r) {
    static QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    return collator.compare(l, r) < 0;
};

static QString numericVersion(const QString &version)
{
    const QRegularExpressionMatch match = QRegularExpression( "[0-9]" ).match( version );
    return match.hasMatch() ? version.mid( match.capturedStart() ) : QString();
}

Updater::Updater(QObject *parent, QUrl url, QString version)
    : QObject{parent}
{
    m_url = url;
    m_version = version;
    m_downloadUrl = "";
}

bool Updater::isUpdateAvailable( void )
{
    m_checkSucceeded = false;
    m_changelog.clear();
    m_downloadUrl.clear();
    if( m_version.isEmpty() || !m_url.isValid() || m_url.scheme().compare( "https", Qt::CaseInsensitive ) != 0 ||
        m_url.host().compare( "api.github.com", Qt::CaseInsensitive ) != 0 ) return false;

    QNetworkAccessManager manager;
    QNetworkRequest request( m_url );
    request.setHeader( QNetworkRequest::UserAgentHeader, QString( "Mlvapp-fork-testing-404-experimental/%1" ).arg( m_version ) );
#if QT_VERSION >= QT_VERSION_CHECK(5, 9, 0)
    request.setAttribute( QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::SameOriginRedirectPolicy );
#endif
    QNetworkReply *reply = manager.get( request );
    QEventLoop loop;
    QTimer timeout;
    timeout.setSingleShot( true );
    connect( &timeout, &QTimer::timeout, reply, &QNetworkReply::abort );
    connect( reply, &QNetworkReply::finished, &loop, &QEventLoop::quit );
    timeout.start( 15000 );
    if( !reply->isFinished() ) loop.exec( QEventLoop::ExcludeUserInputEvents );
    if( reply->error() != QNetworkReply::NoError || reply->attribute( QNetworkRequest::HttpStatusCodeAttribute ).toInt() != 200 )
    {
        reply->deleteLater();
        return false;
    }
    m_checkSucceeded = readReleases( reply->readAll() );
    reply->deleteLater();
    return m_checkSucceeded && !m_changelog.empty();
}

bool Updater::readReleases( const QByteArray &data )
{
    const QJsonDocument doc = QJsonDocument::fromJson( data );
    if( !doc.isArray() || m_version.isEmpty() ) return false;
    ChangeLog changes;
    const QString currentVersion = numericVersion( m_version );
    if( currentVersion.isEmpty() ) return false;

    const QJsonArray releases = doc.array();
    for( const QJsonValue &entry : releases )
    {
        if( !entry.isObject() ) continue;
        const QJsonObject release = entry.toObject();
        const QString tag = release.value( "tag_name" ).toString();
        const QUrl page( release.value( "html_url" ).toString() );
        const QString releaseVersion = numericVersion( tag );
        if( tag.isEmpty() || releaseVersion.isEmpty() || !page.isValid() ||
            page.scheme().compare( "https", Qt::CaseInsensitive ) != 0 ||
            page.host().compare( "github.com", Qt::CaseInsensitive ) != 0 ||
            release.value( "draft" ).toBool() || release.value( "prerelease" ).toBool() ) continue;
        if( !naturalSortQstringComparator( currentVersion, releaseVersion ) ) continue;
        changes.push_back( { tag, release.value( "body" ).toString(), page.toString() } );
    }
    std::sort( changes.begin(), changes.end(), []( const Updater::VersionEntry &left, const Updater::VersionEntry &right ) {
        return naturalSortQstringComparator( numericVersion( right.versionString ), numericVersion( left.versionString ) );
    } );
    m_changelog.swap( changes );
    m_downloadUrl = m_changelog.empty() ? QString() : m_changelog.front().versionUpdateUrl;
    return true;
}
