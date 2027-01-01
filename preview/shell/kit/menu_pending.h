#pragma once
#include "menu_material.generated.h"
#include <QList>
#include <QString>
#include <QtGlobal>
#include <algorithm>
namespace SaikoMenuMaterial {
struct PendingMenu { QString sender; uint process,surface,epoch; int mode; qint64 deadline; };
class PendingBook {
public:
    QList<PendingMenu> rows;
    void expire(qint64 now){rows.removeIf([=](const PendingMenu&p){return now>=p.deadline;});}
    void clear(){rows.clear();}
    bool has(uint process,uint surface) const {return std::any_of(rows.cbegin(),rows.cend(),[=](const PendingMenu&p){return p.process==process&&p.surface==surface;});}
    bool enqueue(PendingMenu p,int boundCount,int totalBound,qint64 now){
        expire(now);
        if(p.deadline<=now||p.deadline-now>150||!p.sender.startsWith(QLatin1Char(':'))||!p.process||!p.surface||!p.epoch||p.mode<1||p.mode>2)return false;
        int ownerPending=0;
        for(const auto&r:std::as_const(rows)){
            if(r.sender==p.sender)++ownerPending;
            if(r.sender==p.sender&&r.process==p.process&&r.surface==p.surface)return false;
        }
        if(rows.size()+totalBound>=globalMax||ownerPending+boundCount>=ownerMax)return false;
        rows.append(p);return true;
    }
    QList<PendingMenu> take(uint process,uint surface,qint64 now){
        expire(now);QList<PendingMenu> out;
        for(auto i=rows.begin();i!=rows.end();)if(i->process==process&&i->surface==surface){out.append(*i);i=rows.erase(i);}else ++i;
        return out;
    }
    bool detach(const QString&sender,uint process,uint surface,uint epoch,qint64 now){
        expire(now);
        for(auto i=rows.begin();i!=rows.end();++i)if(i->sender==sender&&i->process==process&&i->surface==surface&&i->epoch==epoch){rows.erase(i);return true;}
        return false;
    }
};
}
