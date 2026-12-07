#include "opdsrequestmanager.h"
#include "useragent.h"

#include <QNetworkDiskCache>
#include <QStandardPaths>
#include <cstdlib>

OpdsRequestManager::OpdsRequestManager()
{
    const auto cacheRoot = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation);
    if (!cacheRoot.isEmpty()) {
        auto* cache = new QNetworkDiskCache(&m_networkManager);
        cache->setCacheDirectory(cacheRoot + "/kiwix-desktop/opds");
        m_networkManager.setCache(cache);
    }
}

QString OpdsRequestManager::getCatalogHost()
{
    const char* const envVarVal = getenv("KIWIX_CATALOG_HOST");
    return envVarVal
         ? envVarVal
         // TODO: switch back to "opds.library.kiwix.org" before the release
         // (the /catalog/v3 feeds are only served by the nightly catalog yet)
         : "opds.nightly.library.kiwix.org";
}

int OpdsRequestManager::getCatalogPort()
{
    const char* const envVarVal = getenv("KIWIX_CATALOG_PORT");
    return envVarVal
         ? atoi(envVarVal)
         : 443;
}

void OpdsRequestManager::doUpdate(const QString& currentLanguage, const QString& categoryFilter)
{
    QUrlQuery query;

    // Service worker ZIM files are not (yet) supported
    QStringList excludeTags("_sw:yes");

    // Add filter by language (if necessary)
    if (currentLanguage != "") {
        query.addQueryItem("lang", currentLanguage);
    }

    // Request all results (no pagination)
    query.addQueryItem("count", QString::number(-1));

    // Add filter by category (if necessary)
    if (categoryFilter != "") {
        query.addQueryItem("category", categoryFilter);
    }

    auto mp_reply = opdsResponseFromPath("/catalog/v3/entries", query, /*cacheResponse=*/false);
    connect(mp_reply, &QNetworkReply::finished, this, [=]() {
        receiveContent(mp_reply);
    });
}

QNetworkReply* OpdsRequestManager::opdsResponseFromPath(const QString& path, const QUrlQuery& query,
                                                        bool cacheResponse)
{
    QUrl url;
    const int port = getCatalogPort();
    url.setScheme(port == 443 ? "https" : "http");
    url.setHost(getCatalogHost());
    url.setPort(port);
    url.setPath(path);
    url.setQuery(query);
    qInfo() << "Downloading" << url.toString(QUrl::FullyEncoded);
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setHeader(QNetworkRequest::UserAgentHeader, kiwixUserAgent());
    request.setAttribute(QNetworkRequest::CacheSaveControlAttribute, cacheResponse);
    return m_networkManager.get(request);
}

void OpdsRequestManager::getLanguagesFromOpds()
{
    getMetadata(m_languages, "/catalog/v3/languages", &OpdsRequestManager::languagesReceived);
}

void OpdsRequestManager::getCategoriesFromOpds()
{
    getMetadata(m_categories, "/catalog/v3/categories", &OpdsRequestManager::categoriesReceived);
}

void OpdsRequestManager::getMetadata(MetadataFeed& feed, const QString& path, MetadataSignal received)
{
    if (!feed.content.isNull()) {
        emit (this->*received)(feed.content);
        return;
    }
    if (feed.pending) {
        return;
    }

    feed.pending = true;
    auto* reply = opdsResponseFromPath(path, QUrlQuery(), /*cacheResponse=*/true);
    connect(reply, &QNetworkReply::finished, this, [this, &feed, received, reply]() {
        feed.pending = false;
        const auto content = reply->error() == QNetworkReply::NoError
            ? reply->readAll()
            : QByteArray();
        reply->deleteLater();
        if (!content.isEmpty()) {
            feed.content = QString::fromUtf8(content);
            emit (this->*received)(feed.content);
        }
    });
}

QString replyContent(QNetworkReply *mp_reply)
{
    QString content;
    if (mp_reply->error() != QNetworkReply::OperationCanceledError) {
        content = mp_reply->readAll().data();
    }
    mp_reply->deleteLater();
    mp_reply = nullptr;
    return content;
}

void OpdsRequestManager::receiveContent(QNetworkReply *mp_reply)
{
    emit(requestReceived(replyContent(mp_reply)));
}

