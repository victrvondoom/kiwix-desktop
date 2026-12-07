#ifndef OPDSREQUESTMANAGER_H
#define OPDSREQUESTMANAGER_H

#include <QObject>
#include <QtNetwork>

class OpdsRequestManager : public QObject
{
    Q_OBJECT

public:
    OpdsRequestManager();
    ~OpdsRequestManager() {}

public:
    void doUpdate(const QString& currentLanguage, const QString& categoryFilter);
    void getLanguagesFromOpds();
    void getCategoriesFromOpds();

private:
    struct MetadataFeed
    {
        QString content;
        bool pending = false;
    };

    using MetadataSignal = void (OpdsRequestManager::*)(const QString&);
    void getMetadata(MetadataFeed& feed, const QString& path, MetadataSignal received);
    QNetworkReply* opdsResponseFromPath(const QString& path, const QUrlQuery& query,
                                        bool cacheResponse);

    MetadataFeed m_languages;
    MetadataFeed m_categories;
    QNetworkAccessManager m_networkManager;

signals:
    void requestReceived(const QString&);
    void languagesReceived(const QString&);
    void categoriesReceived(const QString&);

public slots:
    void receiveContent(QNetworkReply*);

public:
    static QString getCatalogHost();
    static int     getCatalogPort();
};

#endif // OPDSREQUESTMANAGER_H
