// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "../preview/state.h"
#include <QCompleter>
#include <QStringListModel>
#include <QDateTime>
#include <QIcon>
#include <QPainter>
#include <QPointer>
#include <QSet>
#include <algorithm>
#include <memory>

// This index has no network client, resolver, clipboard or web-history import.
// The default lifetime is this process. Persist only freshly accepted site
// roots after an explicit local choice. Titles and paths stay in memory.
namespace Typed {
inline QUrl canonical(QUrl u) {
    if (u.path().isEmpty()) u.setPath("/");
    return u;
}
inline QString target(const QUrl &u) {
    return u.toString(QUrl::FullyEncoded);
}
inline QString key(const QUrl &u) {
    return u.authority(QUrl::FullyEncoded)+(u.path()=="/"?QString():u.path(QUrl::FullyEncoded));
}
// Match the first meaningful letter without rewriting the URL or origin.
inline bool startsWith(const QUrl &u,const QString &q) {
    const auto address=key(u);
    return address.startsWith(q,Qt::CaseInsensitive) ||
        (address.startsWith("www.") && QStringView(address).mid(4).startsWith(q,Qt::CaseInsensitive));
}
inline bool permitted(const QUrl &u) {
    if (!u.isValid() || u.scheme()!="https" || u.hasQuery() || u.hasFragment() ||
        u.authority().contains('@') || !u.userInfo().isEmpty() || u.port()==0) return false;
    auto root=u;
    root.setPort(-1);
    root.setPath("/");
    if (!Resume::eligible(root)) return false;
    // Keep only simple readable slugs in RAM. No escape sequences, tokens
    // in the query/fragment, hidden routes or paths resembling credentials.
    static const QRegularExpression slug(QStringLiteral(
        R"(\A/(?:[A-Za-z][A-Za-z0-9_-]{0,23}(?:/[A-Za-z][A-Za-z0-9_-]{0,23}){0,2}/?)?\z)"));
    static const QRegularExpression sensitive(QStringLiteral(
        R"((?:^|/)(?:accounts?|oauth2?|login|logout|reset|invite|activate|share|token|password|callback|verify|auth|search|secret|sso|signin)(?:/|$))"),
        QRegularExpression::CaseInsensitiveOption);
    const auto path=u.path(QUrl::FullyEncoded);
    return slug.match(path).hasMatch() && !sensitive.match(path).hasMatch();
}
inline bool privateResponse(const QMultiMap<QByteArray,QByteArray> &headers, bool keyboardOnly=false) {
    for (auto it=headers.cbegin();it!=headers.cend();++it) {
        const auto key=it.key().toLower();
        const auto value=it.value().toLower();
        if (key=="cache-control" && (value.contains("private") || (!keyboardOnly && value.contains("no-store")))) return true;
        if (key=="vary" && (value.contains("authorization") || value.contains("cookie") || value.contains('*'))) return true;
        if (key=="content-disposition" && value.trimmed().startsWith("attachment")) return true;
    }
    return false;
}
// A submitted root is keyboard input, never a response or a replay grant.
// Track the page's main-frame navigations, not every request interceptor
// callback. Chromium can report the same request more than once.
struct RootInput {
    QUrl entered, page;
    bool transient=false;
    void start(const QUrl &url) {
        *this={};
        static const QRegularExpression sensitive(
            R"((^|\.)(accounts?|auth|oauth2?|login|signin|sso|reset|token|password|admin|private|internal|intranet|vpn)(\.|$))");
        if (Resume::eligible(url) && !sensitive.match(url.host()).hasMatch()) entered=url;
    }
    void observe(const QUrl &url,bool first,bool redirect) {
        if (entered.isEmpty()) return;
        if (transient) { *this={}; return; }
        if (first && page.isEmpty() && url==entered) {
            page=url;
            return;
        }
        // A site may briefly add a query to its own root and then
        // replace it. Never retain the query. Wait for the clean URL.
        if (redirect && !page.isEmpty() && url.hasQuery() && url.adjusted(QUrl::RemoveQuery)==page) {
            transient=true;
            return;
        }
        // Only a single HTTPS root redirect adding/removing "www.".
        if (redirect && page==entered && Resume::eligible(url) &&
            (url.host()=="www."+entered.host() || entered.host()=="www."+url.host())) {
            page=url;
            return;
        }
        *this={};
    }
    bool matches(const QUrl &typed,const QUrl &requested,const QUrl &final) const {
        if (entered.isEmpty() || entered!=typed || page.isEmpty()) return false;
        if (transient && final.hasQuery() && final.adjusted(QUrl::RemoveQuery)==page)
            return requested==entered || requested==page || requested==final;
        // replaceState may clean the root before loadSucceeded. Qt can
        // retain the earlier request URL even though both final URLs are
        // clean. Compare only the observed root and never persist the query.
        return page==final && (requested==entered || requested==page ||
            (transient && requested.hasQuery() && requested.adjusted(QUrl::RemoveQuery)==page));
    }
};
inline QString cleanTitle(QString title) {
    static const QRegularExpression controls(QStringLiteral(R"([\p{Cc}\p{Cf}\p{Zl}\p{Zp}])"));
    title=title.left(96).remove(controls).simplified();
    if (!title.isValidUtf16() || title.contains("://") || title.contains(u'@') || title.contains(u'?'))
        return {};
    return title;
}
// The verified redirect itself is kept only in memory. Forgetting the
// record invalidates pending database callbacks.
struct SiteMark {
    QUrl page;
    QIcon icon;
    bool lookedUp=false;
};
struct Record {
    QUrl url;
    QString title;
    std::shared_ptr<SiteMark> mark=std::make_shared<SiteMark>();
    bool operator==(const Record &other) const { return url==other.url && title==other.title; }
};
struct Roots {
    bool enabled=false;
    QList<QPair<qint64,QUrl>> entries;
    bool operator==(const Roots &) const = default;
};
inline constexpr int maxRecords=64;
inline constexpr int maxRoots=32;
inline constexpr int ttl=30*24*3600;
struct Codec {
    using Data=Roots;
    static constexpr char name[]="typed-sites-v1";
    static QByteArray encode(const Roots &r) {
        if (r.entries.size()>maxRoots || (!r.enabled && !r.entries.isEmpty())) return {};
        QByteArray b=r.enabled?"focus-sites-v1\non\n":"focus-sites-v1\noff\n";
        QSet<QUrl> seen;
        for (const auto &[when,u]:r.entries) {
            if (when<=0 || seen.contains(u) || !Resume::eligible(u)) return {};
            seen.insert(u);
            b+=QByteArray::number(when)+' '+u.toEncoded(QUrl::FullyEncoded)+'\n';
        }
        return b;
    }
    static std::optional<Roots> decode(const QByteArray &b) {
        if (b.size()>16384 || !b.startsWith("focus-sites-v1\n") || !b.endsWith('\n') ||
            b.count('\n')<2 || b.count('\n')>maxRoots+2) return {};
        const auto parts=b.split('\n');
        Roots r;
        r.enabled=parts.at(1)=="on";
        for (int i=2;i<parts.size()-1;++i) {
            const auto &s=parts.at(i);
            const int pos=s.indexOf(' ');
            if (pos<1) return {};
            r.entries.append({s.left(pos).toLongLong(),QUrl::fromEncoded(s.mid(pos+1),QUrl::StrictMode)});
        }
        if (encode(r)!=b) return {};
        return r;
    }
};
// An optional private cache: fixed-size transparent RGBA tiles in the
// same order as the saved public roots. No URL, title, raw network image,
// image decoder, alias guessing or change to the original sites format.
struct MarkCodec {
    using Data=QByteArray;
    static constexpr char name[]="typed-marks-v1";
    static constexpr int side=22, bytes=side*side*4;
    static QByteArray header(const Roots &r) {
        return "marks1\n"+QCryptographicHash::hash(Codec::encode(r),QCryptographicHash::Sha256);
    }
    static QByteArray encode(const Data &data) { return data.isEmpty()?QByteArray("-"):data; }
    static std::optional<Data> decode(const QByteArray &v) {
        if (v=="-") return Data{};
        if (!v.startsWith("marks1\n") || v.size()<39+bytes ||
            v.size()>39+maxRoots*bytes || (v.size()-39)%bytes) return {};
        return v;
    }
    static QByteArray pixels(const QIcon &icon) {
        QImage tile(side,side,QImage::Format_RGBA8888);
        tile.fill(Qt::transparent);
        if (!icon.isNull()) {
            QPainter p(&tile);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            const auto pix=icon.pixmap(32,32);
            const auto sz=pix.size().scaled(side,side,Qt::KeepAspectRatio);
            p.drawPixmap(QRect((side-sz.width())/2,(side-sz.height())/2,sz.width(),sz.height()),pix);
        }
        return QByteArray(reinterpret_cast<const char *>(tile.constBits()),bytes);
    }
};
class Index final {
    using Storage=Resume::PrivateStore<Codec>;
    std::unique_ptr<Storage> store;
    using Marks=Resume::PrivateStore<MarkCodec>;
    std::unique_ptr<Marks> marks;
    QByteArray cached;
    Roots disk;
    bool writeFailed=false;
    QList<Record> recent;
    QStringListModel keys;
    QCompleter completer{&keys};
    static qint64 now() { return QDateTime::currentSecsSinceEpoch(); }
    void rebuild() {
        QStringList items;
        for (const auto &entry:std::as_const(recent))
            items << target(entry.url)+u'\n'+entry.title;
        keys.setStringList(items);
    }
    bool commit(const Roots &next) {
        if (!store) return false;
        if (disk!=next && !store->write(next,disk)) {
            writeFailed=true;
            store.reset();
            disk={};
            return false;
        }
        disk=next;
        return syncIcons();
    }
public:
    bool syncIcons() {
        // A refused cache file is not ours to overwrite. Never report a
        // successful purge if the private store could not verify the file.
        if (!marks || !store) return false;
        QByteArray next;
        if (persists() && !disk.entries.isEmpty()) {
            next=MarkCodec::header(disk);
            bool any=false;
            for (const auto &item:std::as_const(disk.entries)) {
                const auto *r=find(item.second);
                const auto icon=r?r->mark->icon:QIcon();
                any|=!icon.isNull();
                next+=MarkCodec::pixels(icon);
            }
            if (!any) next.clear();
        }
        if (next==cached) return true;
        if (!marks->write(next,cached)) return false;
        cached=std::move(next);
        return true;
    }
    Index() {
        completer.setCompletionMode(QCompleter::InlineCompletion);
        completer.setCaseSensitivity(Qt::CaseInsensitive);
        completer.setFilterMode(Qt::MatchContains);
        // No setWidget / QLineEdit::setCompleter — the trusted Focus sheet
        // controls focus, geometry, explicit acceptance and IME behavior.
    }
    void attach(const QString &root) {
        if (store || !recent.isEmpty()) return;
        auto backend=std::make_unique<Storage>(root);
        const auto old=backend->read();
        if (!old) return;
        store=std::move(backend);
        disk=*old;
        marks=std::make_unique<Marks>(root);
        if (const auto data=marks->read()) cached=*data;
        else marks.reset();
        const auto prefix=MarkCodec::header(disk);
        const bool same=cached.size()==prefix.size()+disk.entries.size()*MarkCodec::bytes &&
                        cached.startsWith(prefix);
        auto next=disk;
        const auto time=now();
        next.entries.clear();
        for (int i=0;i<disk.entries.size();++i) {
            const auto &item=disk.entries.at(i);
            if (item.first>time || time-item.first>=ttl) continue;
            next.entries.append(item);
            recent.append(Record{item.second,{}});
            if (same) {
                const auto tile=cached.mid(prefix.size()+i*MarkCodec::bytes,MarkCodec::bytes);
                if (tile!=QByteArray(MarkCodec::bytes,'\0')) {
                    QImage image(reinterpret_cast<const uchar *>(tile.constData()),
                                 MarkCodec::side,MarkCodec::side,QImage::Format_RGBA8888);
                    recent.last().mark->icon=QIcon(QPixmap::fromImage(image.copy()));
                }
            }
        }
        if (next!=disk || (!cached.isEmpty() && !same)) commit(next);
        if (!store) { recent.clear(); return; }
        rebuild();
    }
    bool available() const { return bool(store); }
    bool persists() const { return available() && disk.enabled; }
    int size() const { return int(recent.size()); }
    const Record *find(const QUrl &url) const {
        const auto it=std::find_if(recent.cbegin(),recent.cend(),
            [&](const Record &r){return r.url==url;});
        return it==recent.cend() ? nullptr : &*it;
    }
    bool setPersistent(bool enable) {
        if (enable==persists()) return available();
        if (enable && !marks) return false;
        // Enabling never backfills earlier session entries.
        const bool ok=commit(Roots{enable,{}});
        if (!enable) { recent.clear(); rebuild(); }
        return ok;
    }
    bool clear() {
        recent.clear();
        rebuild();
        return !writeFailed && (!store || commit(Roots{disk.enabled,{}}));
    }
    bool forget(const QUrl &url) {
        recent.removeIf([&](const auto &e){return e.url==url;});
        rebuild();
        if (!persists()) return !writeFailed;
        auto next=disk;
        next.entries.removeIf([&](const auto &p){return p.second==url;});
        return commit(next);
    }
    bool remember(const QUrl &url,const QString &title,const QUrl &page={},const QIcon &icon={}) {
        if (!permitted(url)) return false;
        recent.removeIf([&](const auto &e){return e.url==url;});
        recent.prepend(Record{url,cleanTitle(title)});
        recent.first().mark->page=page;
        recent.first().mark->icon=icon;
        if (recent.size()>maxRecords) recent.removeLast();
        rebuild();
        if (!persists() || !Resume::eligible(url)) return true;
        auto next=disk;
        const auto time=now();
        next.entries.removeIf([&](const auto &e) {
            return e.second==url || e.first>time || time-e.first>=ttl;
        });
        next.entries.prepend({time,url});
        if (next.entries.size()>maxRoots) next.entries.removeLast();
        return commit(next);
    }
    QList<Record> match(QString q,const QSet<QUrl> &skip={}) {
        q=q.trimmed();
        if (q.isEmpty() || q.size()>256 || q.contains(u'\n') || q.startsWith('>')) return {};
        completer.setCompletionPrefix(q);
        const auto *model=completer.completionModel();
        QList<Record> exact, partial, title;
        for (int i=0;i<model->rowCount();++i) {
            const auto row=model->index(i,0).data(Qt::EditRole).toString();
            // The first field is always our own validated fully encoded URL.
            const auto addr=row.section(u'\n',0,0);
            const QUrl url(addr,QUrl::StrictMode);
            if (!permitted(url) || skip.contains(url)) continue;
            const auto *found=find(url);
            if (!found) continue;
            const auto &hit=*found;
            if (skip.contains(hit.mark->page)) continue;
            const bool prefix=startsWith(url,q);
            if (q.size()==1 && !prefix &&
                !hit.title.startsWith(q,Qt::CaseInsensitive)) continue;
            if (prefix || (q.size()>1 && addr.startsWith(q,Qt::CaseInsensitive)))
                exact.append(hit);
            else if (addr.contains(q,Qt::CaseInsensitive)) partial.append(hit);
            else title.append(hit);
        }
        return (exact+partial+title).mid(0,5);
    }
};
} // namespace Typed
