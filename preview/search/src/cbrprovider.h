// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "currency.h"
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QElapsedTimer>
#include <QTimer>
#include <functional>
#include <algorithm>
#include <memory>
namespace SaikoCurrency {
// No raw query, currency pair, amount, history or account data enters this adapter.
// One fixed HTTPS daily-table request in flight per Search process, regardless of edits.
class Provider final:public QObject {
public:
    using Done=std::function<void(std::optional<Table>)>;
    struct Options { QString directory=defaultCacheDirectory();std::function<QDate()> day=[](){return moscowDate();};QNetworkAccessManager *network=nullptr;int timeoutMs=1500; };
    explicit Provider(Options options,QObject *parent=nullptr):QObject(parent),cache(std::move(options.directory)),day(std::move(options.day)),network(options.network?options.network:&owned),timeout(std::clamp(options.timeoutMs,50,2500)){}
    explicit Provider(QObject *parent=nullptr):Provider(Options{},parent){}
    ~Provider() override {waiter={};++generation;if(reply){reply->abort();reply.clear();}}
    QDate today()const{return day?day():QDate{};}
    // Cancel UI delivery without cancelling an already-authorized table download; this also avoids re-fetching on typing.
    void cancelWaiter(){waiter={};}
    std::optional<Table> current(){const auto date=today();if(!loaded){last=cache.load(date);loaded=true;}if(last&&last->asOf>date)last={};return last;}
    void resolve(Done done) {
        const auto requested=today();const auto prior=current();if(!requested.isValid()){done({});return;}
        if(prior&&prior->asOf==requested){done(prior);return;}
        waiter=std::move(done);
        if(reply)return; // same fixed table serves latest interested UI generation
        if(failureDay==requested&&failureClock.isValid()&&failureClock.elapsed()<30000){complete(prior);return;}
        const auto url=dailyUrl(requested);if(!url.isValid()){complete(prior);return;}
        QNetworkRequest req(url);req.setRawHeader("Accept","application/xml,text/xml");req.setRawHeader("User-Agent","SaikoSearch/1.0");
        req.setAttribute(QNetworkRequest::RedirectPolicyAttribute,QNetworkRequest::ManualRedirectPolicy);
        req.setAttribute(QNetworkRequest::CookieLoadControlAttribute,QNetworkRequest::Manual);
        req.setAttribute(QNetworkRequest::CookieSaveControlAttribute,QNetworkRequest::Manual);
        req.setAttribute(QNetworkRequest::AuthenticationReuseAttribute,QNetworkRequest::Manual);
        req.setAttribute(QNetworkRequest::CacheLoadControlAttribute,QNetworkRequest::AlwaysNetwork);
        req.setAttribute(QNetworkRequest::CacheSaveControlAttribute,false);
        auto *r=network->get(req);reply=r;r->setReadBufferSize(maxXml+1);auto body=std::make_shared<QByteArray>();const auto rev=++generation;
        auto *timer=new QTimer(r);timer->setSingleShot(true);connect(timer,&QTimer::timeout,r,&QNetworkReply::abort);timer->start(timeout);
        connect(r,&QIODevice::readyRead,r,[r,body]{if(body->size()<=maxXml)*body+=r->read(maxXml+1-body->size());if(body->size()>maxXml)r->abort();});
        connect(r,&QNetworkReply::finished,this,[this,r,timer,body,rev,requested,url]{
            timer->stop();if(body->size()<=maxXml)*body+=r->read(maxXml+1-body->size());
            const auto mime=r->header(QNetworkRequest::ContentTypeHeader).toString().split(';').value(0).trimmed().toLower();
            const bool ok=r->error()==QNetworkReply::NoError&&r->url()==url&&!r->attribute(QNetworkRequest::RedirectionTargetAttribute).isValid()
                &&r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt()==200&&body->size()<=maxXml&&(mime=="application/xml"||mime=="text/xml");
            r->deleteLater();if(rev!=generation)return;reply.clear();
            auto table=ok?parseXml(*body,requested):std::optional<Table>{};const auto date=today();
            if(table&&date.isValid()&&requested<=date&&(!last||last->asOf<=table->asOf&&last->effective<=table->effective)){
                last=*table;cache.store(*table,date);failureDay={};failureClock.invalidate();
            }else {failureDay=requested;failureClock.restart();}
            complete(current());
        });
    }
private:
    void complete(std::optional<Table> table){auto done=std::move(waiter);waiter={};if(done)done(std::move(table));}
    Cache cache;std::function<QDate()> day;QNetworkAccessManager owned;QNetworkAccessManager *network;const int timeout;
    QPointer<QNetworkReply> reply;Done waiter;quint64 generation=0;std::optional<Table> last;bool loaded=false;QDate failureDay;QElapsedTimer failureClock;
};
}
