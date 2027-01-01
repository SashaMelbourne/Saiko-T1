// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QDateTime>
#include <QDir>
#include <QBuffer>
#include <QCryptographicHash>
#include <QImageReader>
#include <QImage>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSet>
#include <QTimer>
#include "series.h"
#include <QVariantMap>
#include <functional>
#include <algorithm>
#include <memory>
#include <unistd.h>

namespace SaikoCatalog {
// Direct clients without semantic routing can only use the original explicit
// series form. A provider never receives text from the embedding service.
inline QString titleFor(const QString &query) {
    const auto slot=seriesSlot(query);
    return slot.explicitCue ? slot.title : QString();
}
inline bool enabled() {
    const QFileInfo f(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)+"/saiko-t1/catalog-enabled");
    return f.isFile()&&!f.isSymLink()&&f.ownerId()==::getuid();
}
inline bool exactHttps(const QUrl &u,const QString &host) {
    return u.isValid()&&u.scheme()=="https"&&u.host()==host&&u.port()==-1&&u.userInfo().isEmpty()&&!u.hasQuery()&&!u.hasFragment();
}
inline bool safeDetail(const QUrl &u) {
    static const QRegularExpression path("^/shows/[1-9][0-9]{0,9}/[a-z0-9-]+$");
    return exactHttps(u,"www.tvmaze.com")&&path.match(u.path()).hasMatch();
}
inline bool safePoster(const QUrl &u) {
    static const QRegularExpression path("^/uploads/images/medium_portrait/[0-9]+/[0-9]+\\.(?:jpg|jpeg|png)$");
    return exactHttps(u,"static.tvmaze.com")&&path.match(u.path()).hasMatch();
}
inline QString clean(const QJsonValue &v,int max=100) {
    auto s=v.toString().simplified();
    static const QRegularExpression ctl(QStringLiteral(R"([\p{Cc}\p{Cf}])"),QRegularExpression::UseUnicodePropertiesOption);
    if(s.contains(ctl)||s.contains('<')||s.contains('>'))return {};
    return s.left(max);
}
inline QVariantList normalize(const QByteArray &json,bool ru,const QString &preferred = {}) {
    if(json.size()>512*1024)return {};
    QJsonParseError err; auto doc=QJsonDocument::fromJson(json,&err);
    if(err.error!=QJsonParseError::NoError||!doc.isArray())return {};
    QVariantList list; QSet<QString> seen;
    for(const auto &candidate:doc.array()) {
        if(list.size()==128)break;
        auto o=candidate.toObject().value("show").toObject();
        const auto id=o.value("id").toInteger(); if(id<1||id>9999999999LL)continue;
        const auto key=QString("show:%1").arg(id);
        auto title=clean(o.value("name")); auto url=QUrl(o.value("url").toString(),QUrl::StrictMode);
        if(title.isEmpty()||!safeDetail(url)||!url.path().startsWith(QString("/shows/%1/").arg(id))||seen.contains(key))continue;
        seen.insert(key);
        const auto year=clean(o.value("premiered"),10).left(4);
        QStringList meta;if(QRegularExpression("^[12][0-9]{3}$").match(year).hasMatch())meta<<year;
        meta<<(ru?QStringLiteral("Сериал"):QStringLiteral("TV series"));
        auto network=clean(o.value("network").toObject().value("name"));
        if(network.isEmpty())network=clean(o.value("webChannel").toObject().value("name"));
        if(!network.isEmpty())meta<<network;
        QStringList genres; for(const auto &g:o.value("genres").toArray()) {if(genres.size()==3)break;auto genre=clean(g,30);if(!genre.isEmpty())genres<<genre;}
        const auto status=clean(o.value("status"),40); QString localized=status;
        if(ru){if(status=="Running")localized=QStringLiteral("Продолжается");else if(status=="Ended")localized=QStringLiteral("Завершён");else if(status=="In Development")localized=QStringLiteral("В разработке");}
        const auto rating=o.value("rating").toObject().value("average");
        QString score;if(rating.isDouble()&&rating.toDouble()>=0&&rating.toDouble()<=10){score=QString::number(rating.toDouble(),'f',1);if(ru)score.replace('.',',');score+=" / 10 TVmaze";}
        auto poster=QUrl(o.value("image").toObject().value("medium").toString(),QUrl::StrictMode);
        list<<QVariantMap{{"providerId","tvmaze"},{"id",key},{"title",title},{"meta",meta.join(" · ")},{"genres",genres.join(" · ")},{"status",localized},{"rating",score},{"catalogUrl",url.toString()},{"posterUrl",safePoster(poster)?poster.toString():QString()},{"kind","show"},{"actionId","open_catalog"}};
    }
    if(!preferred.isEmpty()) {
        const auto key=titleKey(preferred);
        std::stable_partition(list.begin(),list.end(),[&](const QVariant &row){
            return titleKey(row.toMap().value("title").toString())==key;
        });
    }
    while(list.size()>3)list.removeLast();
    return list;
}
inline QVariantList detail(const QByteArray &body,bool russian,qint64 expected) {
    if(body.size()>512*1024 || expected<1)return {};
    const auto show=QJsonDocument::fromJson(body).object();
    if(show.value("id").toInteger()!=expected)return {};
    const QJsonArray rows{QJsonObject{{"show",show}}};
    return normalize(QJsonDocument(rows).toJson(QJsonDocument::Compact),russian);
}
inline QUrl endpointFor(const SeriesSlot &slot) {
    return slot.id>0 && slot.id<=9999999999LL
        ? QUrl(QStringLiteral("https://api.tvmaze.com/shows/%1").arg(slot.id)) : QUrl{};
}
class Provider final:public QObject {
public:
    using Done=std::function<void(QVariantList)>;
    explicit Provider(QObject *parent=nullptr):QObject(parent) {}
    ~Provider() override { cancel(); }
    void cancel(){++generation; if(reply){reply->abort();reply.clear();} if(posterReply){posterReply->abort();posterReply.clear();}}
    void search(const QString &query,bool russian,Done done){
        const auto slot=seriesSlot(query);
        if(!slot.explicitCue){cancel();done({});return;}
        lookup(slot,russian,std::move(done));
    }
    void lookup(const SeriesSlot &slot,bool russian,Done done){
        cancel();
        const auto endpoint=endpointFor(slot);
        if(endpoint.isEmpty()||!enabled()){done({});return;}
        const auto key=QString::number(slot.id)+(russian?"|ru":"|en");
        const auto now=QDateTime::currentMSecsSinceEpoch();
        if(cache.contains(key)&&now-cache[key].first<300000){const auto cached=cache[key].second;const auto rev=generation;QPointer<Provider> self(this);done(cached);if(self&&rev==generation)fetchPoster(key,cached,rev,done);return;}
        const auto rev=generation;
        QNetworkRequest req(endpoint);req.setRawHeader("Accept","application/json");req.setRawHeader("User-Agent","SaikoSearch/1.0");req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);req.setAttribute(QNetworkRequest::CookieLoadControlAttribute,QNetworkRequest::Manual);req.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
        auto *r=network.get(req);reply=r;auto body=std::make_shared<QByteArray>();
        auto *timer=new QTimer(r);timer->setSingleShot(true);connect(timer,&QTimer::timeout,r,&QNetworkReply::abort);timer->start(1500);
        connect(r,&QIODevice::readyRead,r,[r,body]{*body+=r->read(512*1024+1-body->size());if(body->size()>512*1024)r->abort();});
        connect(r,&QNetworkReply::finished,this,[this,r,body,rev,key,russian,expected=slot.id,done=std::move(done),timer]{
            timer->stop();if(body->size()<=512*1024)*body+=r->read(512*1024+1-body->size());
            const bool ok=r->error()==QNetworkReply::NoError&&r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==200&&r->header(QNetworkRequest::ContentTypeHeader).toString().startsWith("application/json",Qt::CaseInsensitive)&&body->size()<=512*1024;
            r->deleteLater();if(rev!=generation)return;reply.clear();
            if(!enabled())return;
            auto values=ok?detail(*body,russian,expected):QVariantList{};
            if(!values.isEmpty()){if(cache.size()>=16){cache.clear();posterDir.reset();}cache.insert(key,{QDateTime::currentMSecsSinceEpoch(),values});}
            QPointer<Provider> self(this);done(values);if(self&&rev==generation&&ok)fetchPoster(key,values,rev,done);
        });
    }
private:
    void fetchPoster(const QString &key,QVariantList values,quint64 rev,Done done){
        if(values.isEmpty()||!enabled())return;
        auto first=values.front().toMap();if(!first.value("poster").toString().isEmpty())return;
        QUrl url(first.value("posterUrl").toString(),QUrl::StrictMode);if(!safePoster(url))return;
        QNetworkRequest req(url);req.setRawHeader("Accept","image/jpeg,image/png");req.setRawHeader("User-Agent","SaikoSearch/1.0");req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);req.setAttribute(QNetworkRequest::CookieLoadControlAttribute,QNetworkRequest::Manual);req.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
        auto *r=network.get(req);posterReply=r;auto body=std::make_shared<QByteArray>();auto *timer=new QTimer(r);timer->setSingleShot(true);connect(timer,&QTimer::timeout,r,&QNetworkReply::abort);timer->start(1000);
        connect(r,&QIODevice::readyRead,r,[r,body]{*body+=r->read(512*1024+1-body->size());if(body->size()>512*1024)r->abort();});
        connect(r,&QNetworkReply::finished,this,[this,r,body,timer,key,values=std::move(values),first=std::move(first),rev,done=std::move(done),url]() mutable {
            timer->stop();if(body->size()<=512*1024)*body+=r->read(512*1024+1-body->size());
            auto mime=r->header(QNetworkRequest::ContentTypeHeader).toString().split(';').value(0).trimmed().toLower();const bool ok=r->error()==QNetworkReply::NoError&&r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==200&&body->size()<=512*1024&&(mime=="image/jpeg"||mime=="image/png");
            r->deleteLater();if(rev!=generation)return;posterReply.clear();if(!ok||!enabled())return;
            QBuffer buffer(body.get());buffer.open(QIODevice::ReadOnly);QImageReader reader(&buffer,mime=="image/jpeg"?"jpeg":"png");const auto size=reader.size();if(!size.isValid()||size.width()>1024||size.height()>1536)return;
            QSize scaled=size;scaled.scale(QSize(300,450),Qt::KeepAspectRatio);reader.setScaledSize(scaled);auto image=reader.read();if(image.isNull())return;
            if(!posterDir)posterDir=std::make_unique<QTemporaryDir>(QDir::tempPath()+"/saiko-catalog-XXXXXX");if(!posterDir->isValid())return;
            const auto digest=QCryptographicHash::hash(url.toEncoded(),QCryptographicHash::Sha256).toHex();const auto file=posterDir->filePath(QString::fromLatin1(digest)+".png");
            QSaveFile out(file);if(!out.open(QIODevice::WriteOnly)||!image.save(&out,"PNG")||!out.commit())return;
            first.insert("poster",QUrl::fromLocalFile(file).toString());values[0]=first;if(cache.contains(key))cache[key].second=values;done(values);
        });
    }
    QNetworkAccessManager network;QPointer<QNetworkReply> reply,posterReply;quint64 generation=0;QHash<QString,QPair<qint64,QVariantList>> cache;std::unique_ptr<QTemporaryDir> posterDir;
};
}
