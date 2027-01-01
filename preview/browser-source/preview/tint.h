// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtCore/QPointer>
#include "transfer.h"
#include <QtCore/QSignalBlocker>
#include <QtWebEngineCore/QWebEngineScript>

// Focus only. One read from the active document per scheme and navigation.
// Missing, ambiguous and achromatic metadata retain the standard material.
class MetaTint final : public QObject {
    struct Document {
        quint64 navigation = 0;
        quint64 askedOnTheme = 0;
        quint64 answeredOnTheme = 0;
        qint64 renderer = 0;
        QUrl committed;
        QColor color;
        bool started = false;
        bool independent = false;
    };
    WebTrial::Window &w;
    QHash<QWebEnginePage *, Document> documents;
    QVariantAnimation shift;
    QColor base;
    QColor goal;
    bool queued = false;
    bool inactive = false;
    bool light;
    quint64 themeEpoch = 1;
    quint64 queryEpoch = 1;
    QPointer<QWebEnginePage> active;

    // One fixed expression in ApplicationWorld. Never insert addresses,
    // site data or the window's colour scheme into the script.
    // Return at most nine ASCII bytes (m: marks media-dependent hints). No persistent site state.
    static QString probe() {
        return QString::fromLatin1(R"JS(
(() => {
    "use strict";
    if (window !== window.top || !document.head) return "";
    const tags = document.head.querySelectorAll(':scope > meta[name="theme-color" i]');
    if (!tags.length || tags.length > 8) return "";
    const trim = x => x.replace(/^[\t\n\f\r ]+|[\t\n\f\r ]+$/g, "");
    let found = "";
    for (const tag of tags) {
        const media = tag.getAttribute("media") || "";
        if (media.length > 80) return "";
        if (trim(media)) {
            const m = /^\([\t\n\f\r ]*prefers-color-scheme[\t\n\f\r ]*:[\t\n\f\r ]*(light|dark)[\t\n\f\r ]*\)$/i.exec(trim(media));
            if (!m) return "";
            const matches = m[1].toLowerCase() === "dark"
                ? window.matchMedia("(prefers-color-scheme: dark)").matches
                : window.matchMedia("(prefers-color-scheme: light)").matches;
            if (!matches) continue;
        }
        const value = tag.getAttribute("content");
        if (!value || value.length > 32 || found) return "";
        const color = trim(value);
        // The same 32-character bound applies before normalization. Only
        // integer bytes and an explicit, exactly opaque alpha in rgba().
        if (!color.startsWith("#")) {
            const f = /^(rgba?)\( *([0-9.,/ ]+?) *\)$/i.exec(color.replace(/[\t\n\f\r ]+/g," "));
            if (!f) return "";
            const p = f[2].includes(",")
                ? /^([0-9]{1,3}) *, *([0-9]{1,3}) *, *([0-9]{1,3})(?: *, *([0-9.]+))?$/.exec(f[2])
                : /^([0-9]{1,3}) ([0-9]{1,3}) ([0-9]{1,3})(?: *\/ *([0-9.]+))?$/.exec(f[2]);
            if (!p || (f[1].length === 4) !== !!p[4]) return "";
            if (p[4] && !/^1(?:\.0+)?$/.test(p[4])) return "";
            const bytes = p.slice(1,4).map(Number);
            if (bytes.some(b => b > 255)) return "";
            found = "#" + bytes.map(b => b.toString(16).padStart(2,"0")).join("").toUpperCase();
            continue;
        }
        if (!/^#(?:[\da-f]{3,4}|[\da-f]{6}|[\da-f]{8})$/i.test(color)) return "";
        let hex = color.slice(1).toUpperCase();
        if (hex.length <= 4) hex = hex.split("").map(c => c+c).join("");
        if (hex.length === 8 && hex.slice(6) !== "FF") return "";
        found = "#" + hex.slice(0,6);
    }
    const conditional = tags.length !== 1 || trim(tags[0].getAttribute("media") || "");
    return found && conditional ? "m:" + found : found;
})()
)JS");
    }

    // Only the canonical, opaque CSS form can cross into QColor. In
    // particular, an eight-digit CSS string never goes through Qt's ARGB parser.
    static QColor validated(const QString &raw) {
        static const QRegularExpression rgb(QStringLiteral("\\A#[0-9A-F]{6}\\z"));
        if (raw.size() != 7 || !rgb.match(raw).hasMatch())
            return {};
        return QColor(raw);
    }

    static constexpr int level = 2;
    QColor transfer(const QColor &c) const {
        return transferTint(base, w.t.light, c, level);
    }
    void apply(QColor color) {
        color.setAlpha(base.alpha());
        if (color == w.t.windowSurface.color())
            return;
        w.t.windowSurface.setColor(color);
        if (w.sheet.joined()) w.sheet.update();
        const int margin = w.t.corner + 4;
        w.update(QRegion(w.rect()) - QRegion(w.view.adjusted(margin,margin,-margin,-margin)));
        w.frame.update();
    }
    void paintMaterial(QColor next, bool immediate = false) {
        if (!immediate && next == goal)
            return;
        goal = next;
        shift.stop();
        // Clear immediately when there is no eligible document.
        if (immediate || !w.motion || next == base || !w.isVisible()) {
            apply(next);
            return;
        }
        {
            const QSignalBlocker block(shift);
            shift.setCurrentTime(0);
            shift.setStartValue(w.t.windowSurface.color());
            shift.setEndValue(next);
        }
        shift.start();
    }
    // The existing controller owns surface visibility and tab identity.
    // A renderer being prepared offscreen cannot provide a colour.
    QWebEnginePage *eligible(bool keepPrevious = false) {
        auto *s = w.surface();
        if (inactive || !w.sharedChrome || !w.isActiveWindow() ||
            !w.isVisible() || w.isMinimized() || w.isFullScreen() || (w.preparing && !keepPrevious) ||
            w.profile.isOffTheRecord() || !s || s->waiting || !s->error.isEmpty() ||
            !s->view->isVisible() || (!s->view->isEnabled() && !keepPrevious))
            return nullptr;
        auto *doc = s->doc();
        const auto it = documents.constFind(doc);
        if (it == documents.cend() || it->committed.isEmpty() || it->started ||
            doc->profile() != &w.profile || doc->isLoading() || !doc->isVisible() ||
            doc->lifecycleState() != QWebEnginePage::LifecycleState::Active ||
            it->renderer <= 0 || doc->renderProcessPid() != it->renderer ||
            !WebTrial::allowed(it->committed) ||
            doc->url() != it->committed || WebTrial::full(it->committed) != w.page().url)
            return nullptr;
        return doc;
    }

    void request(QWebEnginePage *doc, Document &state) {
        // A stale answer may never replace a validated colour. Neither paint
        // nor tab cycling retries a request within the same scheme epoch.
        state.askedOnTheme = themeEpoch;
        const auto id = w.state.current().id;
        const auto ticket = queryEpoch;
        const auto epoch = themeEpoch;
        const auto navigation = state.navigation;
        const auto generation = w.surface()->generation;
        const auto selection = w.selectionSerial;
        const auto url = state.committed;
        const auto pid = doc->renderProcessPid();
        QPointer<MetaTint> self(this);
        QPointer<QWebEnginePage> page(doc);
        doc->runJavaScript(probe(), QWebEngineScript::ApplicationWorld,
            [self,page,id,ticket,epoch,navigation,generation,selection,url,pid](const QVariant &result) {
                // Qt may deliver an invalid result during page destruction.
                // Never inspect the page or its view in that case.
                if (!result.isValid() || result.metaType().id() != QMetaType::QString ||
                    !self || !page || self->queryEpoch != ticket || self->themeEpoch != epoch ||
                    self->w.state.current().id != id ||
                    self->w.selectionSerial != selection)
                    return;
                if (self->eligible() != page.data() || self->w.surface()->generation != generation ||
                    page->renderProcessPid() != pid || page->url() != url)
                    return;
                auto it = self->documents.find(page.data());
                if (it == self->documents.end() || it->navigation != navigation ||
                    it->committed != url || it->askedOnTheme != epoch)
                    return;
                const auto raw = result.toString();
                const bool conditional = raw.startsWith(QStringLiteral("m:"));
                it->color = validated(conditional ? raw.mid(2) : raw);
                it->independent = !conditional && it->color.isValid();
                it->answeredOnTheme = epoch;
                self->paintMaterial(self->transfer(it->color));
            });
    }

    void sync() {
        const bool themeChanged = w.t.light != light;
        if (themeChanged) {
            light = w.t.light;
            ++themeEpoch;
            ++queryEpoch;
            shift.stop();
            base = w.t.windowSurface.color();
            goal = {};
        }
        // The previous document and its URL stay visible while the target
        // submits its first frame. Keep that brush until the atomic swap.
        // The selection serial rejects callbacks dispatched before this handoff.
        if (w.preparing && active && active.data() == eligible(true) &&
            w.state.current().id == w.previousId) {
            if (themeChanged) {
                const auto &prior = documents[active.data()];
                paintMaterial(prior.independent ? transfer(prior.color) : base, true);
            }
            return;
        }
        auto *doc = eligible();
        if (active.data() != doc) {
            ++queryEpoch;
            active = doc;
        }
        if (!doc) {
            paintMaterial(base, themeChanged);
            return;
        }
        auto &state = documents[doc];
        // Theme::load() replaced the brush. Recompute directly in the new
        // palette before the next paint. Only a single unconditional hint
        // from the same committed document can survive a scheme change.
        const bool current = state.answeredOnTheme == themeEpoch || state.independent;
        paintMaterial(current ? transfer(state.color) : base, themeChanged);
        if (state.askedOnTheme == themeEpoch)
            return;
        // Only dispatch after the current selection and layout have settled.
        // Re-evaluate the active tab instead of capturing a transient document.
        if (queued)
            return;
        queued = true;
        QTimer::singleShot(0,this,[this] {
            queued = false;
            auto *page = eligible();
            if (!page || active.data() != page)
                return;
            auto it = documents.find(page);
            if (it != documents.end() && it->askedOnTheme != themeEpoch)
                request(page,it.value());
        });
    }

    void watch(int id, QWebEnginePage *doc) {
        if (!doc || doc->profile() != &w.profile || w.profile.isOffTheRecord() || documents.contains(doc))
            return;
        documents.insert(doc,Document{});
        connect(doc, &QObject::destroyed, this, [this,doc] { documents.remove(doc); });
        auto reset = [this,doc](bool starting) {
            auto &state = documents[doc];
            auto next = state.navigation + 1;
            state = Document{};
            state.navigation = next;
            state.started = starting;
            if (active.data() == doc) {
                ++queryEpoch;
                active.clear();
                paintMaterial(base);
            }
        };
        connect(doc, &QWebEnginePage::renderProcessTerminated, this, [reset](auto,int) { reset(false); });
        connect(doc, &QWebEnginePage::urlChanged, this, [this,doc,reset](const QUrl &url) {
            // Fragment / history API changes without a new load fail closed.
            const auto &state = documents[doc];
            if (!state.committed.isEmpty() && state.committed != url)
                reset(false);
        });
        connect(doc, &QWebEnginePage::renderProcessPidChanged, this, [this,doc,reset](qint64 pid) {
            auto &state = documents[doc];
            if (state.committed.isEmpty())
                return;
            if (state.renderer != 0 && state.renderer != pid) {
                reset(false);
                return;
            }
            state.renderer = pid;
            QTimer::singleShot(0,this,[this]{ sync(); });
        });
        connect(doc, &QWebEnginePage::visibleChanged, this, [this](bool) {
            QTimer::singleShot(0,this,[this]{ sync(); });
        });
        connect(doc, &QWebEnginePage::loadingChanged, this,
                [this,id,doc,reset](const QWebEngineLoadingInfo &info) {
            using Info = QWebEngineLoadingInfo;
            const auto s = w.surfaces.constFind(id);
            if (s == w.surfaces.cend() || s->doc() != doc)
                return;
            if (info.status() == Info::LoadStartedStatus) {
                reset(true);
                return;
            }
            auto &state = documents[doc];
            const bool httpOk = (info.errorDomain() == Info::NoErrorDomain && info.errorCode() == 0) ||
                (info.errorDomain() == Info::HttpStatusCodeDomain &&
                 info.errorCode() >= 200 && info.errorCode() < 300);
            if (!state.started || info.status() != Info::LoadSucceededStatus || !httpOk ||
                info.isErrorPage() || info.isDownload() || !WebTrial::allowed(info.url()) ||
                doc->url() != info.url()) {
                reset(false);
                return;
            }
            state.started = false;
            state.committed = info.url();
            state.renderer = doc->renderProcessPid();
            // The controller will update presentation and layout after this
            // signal. Only an eligible visible tab may dispatch a single read.
            QTimer::singleShot(0,this,[this]{ sync(); });
        });
    }

    bool eventFilter(QObject *obj, QEvent *event) override {
        if (obj == &w && (event->type() == QEvent::WindowDeactivate || event->type() == QEvent::Hide)) {
            inactive = true;
            ++queryEpoch;
            sync();
        }
        if (obj == &w && (event->type() == QEvent::WindowActivate || event->type() == QEvent::Show)) {
            inactive = false;
            QTimer::singleShot(0,this,[this]{ sync(); });
        }
        return false;
    }

  public:
    explicit MetaTint(WebTrial::Window &window)
        : w(window), base(w.t.windowSurface.color()), goal(base), light(w.t.light) {
        shift.setDuration(140);
        shift.setEasingCurve(QEasingCurve::InOutCubic);
        connect(&shift,&QVariantAnimation::valueChanged,this,
                [this](const QVariant &value) { apply(value.value<QColor>()); });
        w.observeDocument = [this](int id,QWebEnginePage *doc) { watch(id,doc); };
        w.observeMaterial = [this] { sync(); };
        qApp->installEventFilter(this);
    }
    ~MetaTint() override {
        qApp->removeEventFilter(this);
        w.observeMaterial = {};
        w.observeDocument = {};
    }
};
