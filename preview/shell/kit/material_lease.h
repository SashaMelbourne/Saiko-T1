#pragma once
#include <QHash>
#include <QString>
#include <QList>
#include <QtGlobal>
namespace SaikoMaterialLease {
struct Binding { QString sender; uint process=0,surface=0,epoch=0; int mode=0,ack=-1; qint64 last=0, deadline=0; };
// Pure monotonic admission policy. Caller supplies time from QElapsedTimer and independently validates sender PID and real surface.
// All protocol identity, mask and ACK validation remains in the role adapters.
// Focus alone permits a newer geometry epoch before the same-epoch rate floor.
template<class Key,int expiryMs,int minimumIntervalMs,int ownerMax,int globalMax,
         int ownerRequestsPerSecond,int trackedOwnersMax,bool freshEpochImmediate=false>
class LeaseBook {
    struct Rate { qint64 start=0; int count=0; };
    QHash<QString,Rate> rates;
    struct Retired { QString sender; uint process=0,surface=0,epoch=0; qint64 deadline=0; };
    QList<Retired> retired;
    void expireRetired(qint64 now){retired.removeIf([=](const Retired &r){return now>=r.deadline;});}
public:
    QHash<Key,Binding> rows;
    void expireRates(qint64 now) { for(auto i=rates.begin();i!=rates.end();) { if(now-i->start>=1000)i=rates.erase(i);else++i; } }
    bool allowCaller(const QString &owner,qint64 now){
        if(!owner.startsWith(QLatin1Char(':')))return false;
        expireRates(now);auto i=rates.find(owner);
        if(i==rates.end()){if(rates.size()>=trackedOwnersMax)return false;i=rates.insert(owner,{now,0});}
        if(i->count>=ownerRequestsPerSecond)return false;++i->count;return true;
    }
    int ownerCount(const QString &owner)const {int n=0;for(const auto &b:rows)if(b.sender==owner)++n;return n;}
    bool current(Key key,qint64 now)const {auto i=rows.constFind(key);return i!=rows.constEnd()&&now<i->deadline;}
    bool bind(Key key,const QString &owner,uint process,uint surface,uint epoch,int mode,qint64 now){
        if(!process||!surface||!epoch||mode<1||mode>2)return false;
        if(retiredIdentity(owner,process,surface,epoch,now))return false;
        auto i=rows.constFind(key);
        if(i!=rows.constEnd()){
            if(i->sender!=owner||i->process!=process||i->surface!=surface||qint32(epoch-i->epoch)<0||((!freshEpochImmediate||epoch==i->epoch)&&now-i->last<minimumIntervalMs))return false;
            if(i->epoch==epoch&&i->mode!=mode)return false;
        }else if(rows.size()>=globalMax||ownerCount(owner)>=ownerMax)return false;
        rows.insert(key,{owner,process,surface,epoch,mode,-1,now,now+expiryMs});return true;
    }
    bool renew(Key key,const QString &owner,uint process,uint surface,uint epoch,qint64 now) requires(freshEpochImmediate) {
        auto i=rows.find(key);if(i==rows.end()||now>=i->deadline||i->sender!=owner||i->process!=process||i->surface!=surface||i->epoch!=epoch||now-i->last<minimumIntervalMs)return false;
        i->last=now;i->deadline=now+expiryMs;i->ack=-1;return true;
    }
    bool matchesDetach(Key key,const QString &owner,uint process,uint surface,uint epoch)const {
        const auto i=rows.constFind(key);return i!=rows.constEnd()&&i->sender==owner&&i->process==process&&i->surface==surface&&i->epoch==epoch;
    }
    bool retiredIdentity(const QString &owner,uint process,uint surface,uint epoch,qint64 now){
        expireRetired(now);
        for(const auto &r:retired)if(r.sender==owner&&r.process==process&&r.surface==surface&&qint32(epoch-r.epoch)<=0)return true;
        return false;
    }
    void retireIdentity(const QString &owner,uint process,uint surface,uint epoch,qint64 now){
        expireRetired(now);
        // Bounded tombstones prevent delayed old retries immediately after explicit detach,
        // including a request cancelled before its popup enters the compositor scene.
        if(retired.size()>=2*globalMax)retired.removeFirst();
        retired.append({owner,process,surface,epoch,now+2*expiryMs});
    }
    void retireDetach(Key key,qint64 now){
        const auto i=rows.constFind(key);if(i==rows.constEnd())return;
        retireIdentity(i->sender,i->process,i->surface,i->epoch,now);
    }
    QList<Key> expired(qint64 now)const {QList<Key> out;for(auto i=rows.constBegin();i!=rows.constEnd();++i)if(now>=i->deadline)out.append(i.key());return out;}
    QList<Key> owned(const QString &owner)const {QList<Key> out;for(auto i=rows.constBegin();i!=rows.constEnd();++i)if(i->sender==owner)out.append(i.key());return out;}
    void forgetRate(const QString &owner){rates.remove(owner);}
};
}
