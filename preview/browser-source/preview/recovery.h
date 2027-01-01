// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "state.h"
#include <QtCore/QMutex>
#include <memory>
#include <utility>
#include <QtWebEngineCore/QWebEngineNavigationRequest>
#include <QtWebEngineCore/QWebEngineUrlRequestInterceptor>

// Store just accepted roots and blank slots. No serialized history, form state,
// referrer, title, favicon, frame contents or addresses of other requests.
namespace Resume {
// One observer per WebEngine page, downstream of the unchanged profile policy.
// Never modify a request, call a UI method or keep its headers/body here.
class MainRequest final : public QWebEngineUrlRequestInterceptor {
    QMutex guard;
    QUrl root;
  public:
    explicit MainRequest(QWebEnginePage *page) : QWebEngineUrlRequestInterceptor(page) {}
    void interceptRequest(QWebEngineUrlRequestInfo &info) override {
        if (info.resourceType() != QWebEngineUrlRequestInfo::ResourceTypeMainFrame) return;
        const auto url = info.requestUrl();
        const bool ok = info.requestMethod() == "GET" && !info.isDownload() && (eligible(url) || Typed::permitted(url));
        QMutexLocker lock(&guard);
        root = ok ? url : QUrl();
    }
    bool take(const QUrl &url) {
        QMutexLocker lock(&guard);
        const auto candidate = std::exchange(root,QUrl());
        return !candidate.isEmpty() && candidate == url;
    }
};
class Controller final : public QObject {
    WebTrial::Window &w;
    Store store;
    Snapshot disk;
    QHash<int,QUrl> known;
    QSet<int> asleep;
    QList<int> rows;
    QTimer writeSoon;
    bool enabled = false, started = false, queued = false;
    int previous = 0, recovering = 0;
    const std::function<void()> paint;
    const std::function<void(int,QWebEnginePage*)> observe;

    Snapshot capture() const {
        Snapshot next;
        const auto &state = w.state;
        // Bound memory and disk without losing the entire list at tab 33.
        const int count = int(state.tabs.size());
        const int first = qBound(0, state.selected - limit/2, qMax(0,count-limit));
        bool useful = false;
        for (int i=first; i<qMin(first+limit,count); ++i) {
            const auto url = known.value(state.tabs.at(i).id);
            next.urls << url;  // Unsuitable pages become inert blank slots.
            useful |= !url.isEmpty();
        }
        next.selected = state.selected - first;
        return useful ? next : Snapshot{};
    }
    bool commit(const Snapshot &next) {
        if (!enabled) return false;
        if (next == disk) return true;
        if (!store.write(next,disk)) {
            enabled = false;
            qWarning("Focus: session checkpoint refused");
            return false;
        }
        disk = next;
        return true;
    }
    void save(bool final = false) {
        if (!started || !enabled) return;
        writeSoon.stop();
        auto next = capture();
        // Keep the interrupted-replay guard while recording a closed or moved
        // background tab. Never resurrect it if the active load stalls and dies.
        next.restoring = recovering && !final && !next.urls.isEmpty();
        commit(next);
    }
    void changed() {
        if (started && enabled && !writeSoon.isActive()) writeSoon.start(100);
    }
    void wake() {
        queued = false;
        const int id = w.state.current().id;
        if (!asleep.remove(id) || w.surfaces.contains(id)) return;
        const auto url = known.value(id);
        if (!eligible(url)) return;
        // A crash during automatic replay must not restart this navigation
        // indefinitely. Manual activation of a background tab never replays
        // the complete session.
        w.navigate(url);
    }
    void layout() {
        if (!started) return;
        const int id = w.state.current().id;
        QList<int> ids;
        for (const auto &tab : std::as_const(w.state.tabs)) ids.append(tab.id);
        if (ids != rows || previous != id) {
            const bool removed = ids.size() < rows.size() || (ids.size() == 1 && !rows.contains(id));
            if (recovering && !ids.contains(recovering)) recovering = 0;
            if (ids != rows) {
                for (auto it = known.begin(); it != known.end();) {
                    if (!ids.contains(it.key())) {
                        asleep.remove(it.key());
                        it = known.erase(it);
                    } else ++it;
                }
            }
            previous = id;
            rows = ids;
            if (removed) save();
            else changed();
        }
        if (asleep.contains(id) && !queued) {
            queued = true;
            QTimer::singleShot(0,this,[this]{ wake(); });
        }
    }
    void watch(int id, QWebEnginePage *doc) {
        asleep.remove(id);
        const auto live = [this,id,doc] {
            auto it = w.surfaces.constFind(id);
            return it != w.surfaces.cend() && it->doc() == doc && w.state.index(id) >= 0;
        };
        auto *requests = new MainRequest(doc);
        doc->setUrlRequestInterceptor(requests);
        auto form = std::make_shared<bool>(false);
        connect(doc,&QWebEnginePage::navigationRequested,this,[form,doc,requests](QWebEngineNavigationRequest &r) {
            if (!r.isMainFrame()) return;
            // Qt replaces the page's internal WebContentsAdapter when a
            // QWebEngineHistory stream is read. Bind our observer to that
            // adapter before its first request, without assuming the method.
            doc->setUrlRequestInterceptor(requests);
            if (r.navigationType() != QWebEngineNavigationRequest::RedirectNavigation)
                *form = false;
            *form |= r.hasFormData() || r.navigationType() == QWebEngineNavigationRequest::FormSubmittedNavigation;
        });
        connect(doc,&QWebEnginePage::loadingChanged,this,[this,id,doc,live,requests,form](const QWebEngineLoadingInfo &info){
            using Info = QWebEngineLoadingInfo;
            if (!live() || info.status() == Info::LoadStartedStatus) return;
            const bool get = requests->take(info.url());
            const bool success=get && !*form && info.status() == Info::LoadSucceededStatus &&
                info.errorDomain() == Info::HttpStatusCodeDomain &&
                replayableResponse(info.errorCode(),info.isErrorPage(),info.isDownload(),info.responseHeaders()) &&
                info.url() == doc->url();
            w.noteLoad(id,doc,info,success);
            if (success && eligible(doc->url())) known.insert(id,doc->url());
            else if (!info.isDownload() && (info.status() != Info::LoadStoppedStatus ||
                     doc->url() != known.value(id))) known.remove(id);
            if (recovering == id) { recovering = 0; save(); }
            else changed();
        });
        connect(doc,&QWebEnginePage::urlChanged,this,[this,id,live,doc](const QUrl &u){
            // A same-document change must not grant a replay capability.
            if (live() && !doc->isLoading() && known.contains(id) && known.value(id) != u) {
                known.remove(id);
                changed();
            }
        });
        connect(doc,&QWebEnginePage::renderProcessTerminated,this,[this,id,live](auto,int) {
            if (!live()) return;
            if (recovering == id) recovering = 0;
            known.remove(id);
            save();
        });
    }
  public:
    explicit Controller(WebTrial::Window &window, const QString &dir)
        : w(window), store(dir), paint(w.observeMaterial), observe(w.observeDocument) {
        writeSoon.setSingleShot(true);
        connect(&writeSoon,&QTimer::timeout,this,[this]{ save(); });
        connect(qApp,&QCoreApplication::aboutToQuit,this,[this]{ save(true); });
        w.observeMaterial = [this] { if (paint) paint(); layout(); };
        w.observeDocument = [this](int id,QWebEnginePage *doc) {
            if (observe) observe(id,doc);
            watch(id,doc);
        };
    }
    ~Controller() override {
        w.observeDocument = observe;
        w.observeMaterial = paint;
    }
    bool resume(const QList<QUrl> &links) {
        const auto state = store.read();
        started = true;
        if (!state) return false; // Preserve corrupt or foreign records untouched.
        enabled = true;
        disk = *state;
        if (disk.urls.isEmpty()) return false;
        if (disk.restoring) {
            // No automatic network work after an interrupted replay. Keep the
            // other slots asleep until chosen. Reuse an existing empty slot.
            Snapshot safe = disk;
            safe.restoring = false;
            const int empty = safe.urls.indexOf(QUrl());
            if (empty >= 0) safe.selected = empty;
            else if (safe.urls.size() < limit) {
                safe.selected = int(safe.urls.size());
                safe.urls << QUrl();
            } else safe.urls[safe.selected] = QUrl();
            if (!commit(safe)) return false;
        }
        const int incoming = links.size() == 1 ? disk.urls.indexOf(links.first()) : -1;
        const bool extra = !links.isEmpty() && incoming < 0;
        const int row = incoming >= 0 ? incoming : disk.selected;
        if (!extra && !disk.urls.at(row).isEmpty()) {
            Snapshot attempt = disk;
            attempt.restoring = true;
            if (!commit(attempt)) return false;
        }
        w.state.tabs.clear();
        for (const auto &url : std::as_const(disk.urls)) {
            if (url.isEmpty()) { w.state.open(); continue; }
            const QString name = url.host(QUrl::FullyEncoded);
            w.state.open(Page{Web,WebTrial::full(url),name,{},{},{}});
            const int id = w.state.current().id;
            known.insert(id,url);
            asleep.insert(id);
        }
        w.state.selected = row;
        if (extra) {
            if (w.page().site != Blank) w.state.open();
            return false; // Existing openLinks handles the command once.
        }
        const int id = w.state.current().id;
        if (asleep.contains(id)) {
            recovering = id;
            wake();
        } else {
            w.layoutChrome();
            w.startEdit();
        }
        return true;
    }
};
} // namespace Resume
