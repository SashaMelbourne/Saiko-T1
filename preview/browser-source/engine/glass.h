// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "../browser.h"
#include "focus_material.h"
#include "focus_material.generated.h"
#include <QElapsedTimer>
#include <qpa/qplatformwindow_p.h>
#include <wayland-client.h>
#include <QDBusServiceWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QCoreApplication>
#include <QFile>
#include <KWindowEffects>
#include <QtDBus/QDBusConnection>
#include <QtDBus/QDBusMessage>
#include <QtDBus/QDBusPendingCallWatcher>
#include <QtDBus/QDBusPendingReply>
#include <QtDBus/QDBusReply>

// No screenshot, tint or client-side blur. KWin owns one mask per surface.
class NativeGlass final : public QObject {
    Q_OBJECT
    Browser &b;
    QTimer watchdog;
    bool pending = false, permit = false, prefer = true, headerExperiment = false, nativeChrome = false;
    QRegion last;
    static constexpr auto probeObject=SaikoFocusMaterial::path;
    static constexpr auto probeApi=SaikoFocusMaterial::api;
    bool probeRegistered=false, focusPolicy=SaikoFocusMaterial::defaultEnabled;
    uint probeId=0,probeEpoch=0;
    int probeMode=0;
    QByteArray probeGeometry;
    QTimer focusHeartbeat;
    QElapsedTimer focusClock;
    qint64 focusLastAck=-1;
    quint64 focusPolicyGeneration=0;
    static QString digest(){return QString::fromLatin1(SaikoFocusMaterial::digest);}
    void applyRegular(bool on) {
        if(b.t.regularChrome==on)return;
        b.t.regularChrome=on;
        auto pal=b.edit.palette();pal.setColor(QPalette::PlaceholderText,b.t.light?b.t.chromeSecondary():b.t.ink);b.edit.setPalette(pal);
        b.update();b.sheet.update();
        for(auto *child:b.findChildren<QWidget*>(QString(),Qt::FindDirectChildrenOnly))child->update();
        qInfo("Focus material effective=%s",on?"regular-confirmed":"approved-existing");
    }
    static uint nativeId(QWindow*w) {
        const auto *native=w?w->nativeInterface<QNativeInterface::Private::QWaylandWindow>():nullptr;
        return native&&native->surface()?wl_proxy_get_id(reinterpret_cast<wl_proxy*>(native->surface())):0;
    }
    static QJsonArray serial(const QRegion&region) {
        QJsonArray a;for(const auto&r:region)a.append(QJsonArray{r.x(),r.y(),r.width(),r.height()});return a;
    }
    static QJsonArray serialRect(const QRect&r){return {r.x(),r.y(),r.width(),r.height()};}
    void sendFocus(const char* type,uint id,uint epoch,int mode=0,const QByteArray &geo={}) {
        if(!probeRegistered||!id||!epoch)return;
        auto msg=QDBusMessage::createSignal(probeObject,probeApi,QString::fromLatin1(type));
        msg<<uint(QCoreApplication::applicationPid())<<id<<epoch;
        if(qstrcmp(type,"Request")==0)msg<<mode<<digest()<<QString::fromUtf8(geo);else msg<<digest();
        QDBusConnection::sessionBus().send(msg);
    }
    void detachFocus(){
        if(probeId&&probeMode)sendFocus("Detach",probeId,probeEpoch);
        probeId=0;probeMode=0;probeGeometry.clear();focusLastAck=-1;applyRegular(false);
    }
    void setFocusPolicy(const QString &raw){
        const auto value=QJsonDocument::fromJson(raw.toUtf8()).object().value(QString::fromLatin1(SaikoFocusMaterial::preference));
        const bool enabled=value.isBool()&&value.toBool();if(enabled==focusPolicy)return;focusPolicy=enabled;
        if(!enabled)detachFocus();else sync();
    }
    void requestFocusPolicy(){
        auto request=QDBusMessage::createMethodCall("org.saiko.T1","/SaikoT1","org.saiko.T1","GetState");request.setAutoStartService(false);
        const auto ticket=++focusPolicyGeneration;auto *watcher=new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request,750),this);
        connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,ticket](QDBusPendingCallWatcher*w){QDBusPendingReply<QString> reply=*w;if(ticket==focusPolicyGeneration)setFocusPolicy(reply.isError()?QString():reply.value());w->deleteLater();});
    }
    void updateProbe(const QRegion&area,QWindow*w) {
        if(!probeRegistered)return;
        const uint id=nativeId(w);
        const int mode=focusPolicy && id && permit && b.isVisible() && b.sharedChrome && !b.isFullScreen() && !b.emptyGlass() && !b.coverDocument() && !area.isEmpty() ? SaikoFocusMaterial::mode(b.t.light):0;
        if(!mode){detachFocus();return;}
        QRegion overlay;if(b.sheet.joined()&&b.sheet.isVisible())overlay=popupRegion(b.sheet.rect(),b.t.field+2).translated(b.sheet.pos());
        const auto geo=QJsonDocument(QJsonObject{{"bounds",serialRect(b.rect())},{"document",serialRect(b.view)},{"mask",serial(area)},{"overlay",serial(overlay)}}).toJson(QJsonDocument::Compact);
        if(id==probeId&&mode==probeMode&&geo==probeGeometry)return;
        if(probeId&&probeId!=id)sendFocus("Detach",probeId,probeEpoch);
        applyRegular(false);focusLastAck=-1;probeId=id;probeMode=mode;probeGeometry=geo;if(++probeEpoch==0)++probeEpoch;
        sendFocus("Request",probeId,probeEpoch,probeMode,probeGeometry);
    }
    void renewFocus(){
        if(!focusPolicy||!permit||!b.isVisible()||!b.sharedChrome||b.emptyGlass()||b.coverDocument()||b.isFullScreen()){detachFocus();return;}
        sync();if(!probeMode||!probeId)return;
        const auto now=focusClock.elapsed();if(focusLastAck>=0&&now-focusLastAck>=SaikoFocusMaterial::expiryMs-SaikoFocusMaterial::sweepMs){focusLastAck=-1;applyRegular(false);}
        if(focusLastAck<0)sendFocus("Request",probeId,probeEpoch,probeMode,probeGeometry);else sendFocus("Renew",probeId,probeEpoch);
    }
private Q_SLOTS:
    void focusPolicyChanged(const QString &raw){++focusPolicyGeneration;setFocusPolicy(raw);}
    void focusProbeBound(uint process,uint surface,uint epoch,int mode,const QString&receivedDigest) {
        if(!probeRegistered||process!=uint(QCoreApplication::applicationPid())||surface!=probeId||epoch!=probeEpoch||receivedDigest!=digest())return;
        const bool good=focusPolicy&&mode!=0&&mode==probeMode&&probeId==nativeId(b.windowHandle())&&b.sharedChrome&&!b.emptyGlass()&&!b.coverDocument()&&!b.isFullScreen()&&mode==SaikoFocusMaterial::mode(b.t.light);
        focusLastAck=good?focusClock.elapsed():-1;applyRegular(good);
    }
private:

    FocusMaterial::Selection selectedMaterial;
    void updateMaterialSelection() {
        const auto next=FocusMaterial::select(b.sharedChrome,b.sheet.glass,b.isFullScreen(),
            b.emptyGlass()||b.coverDocument(),b.sheet.isVisible(),b.sheet.joined());
        if(next==selectedMaterial) return;
        selectedMaterial=next;
        // Diagnostics contain only surface roles, never URL, title or query.
        if(qEnvironmentVariableIsSet("SAIKO_FOCUS_MATERIAL_TRACE"))
            qInfo("Focus material window=%s effective=%s popup=%s popupEffective=%s web=bypass",
                FocusMaterial::name(next.window),FocusMaterial::name(next.windowEffective),
                FocusMaterial::name(next.popup),FocusMaterial::name(next.popupEffective));
    }

    // The effect advertises this capability only if it can process the
    // approved paths. It never gives a captured surface back to a client.
    bool prismSupported = false, prismRegistered = false;
    void syncPrism() {
        const bool requested = prismSupported && permit && b.sharedChrome && !b.isFullScreen()
            && b.emptyGlass() && !b.loading() && b.isVisible() && b.height() >= 360;
        if (prismRegistered == requested) return;
        const QString service = QStringLiteral("org.saiko.Focus.EmptyMark1");
        if (requested)
            prismRegistered = QDBusConnection::sessionBus().registerService(service);
        else {
            QDBusConnection::sessionBus().unregisterService(service);
            prismRegistered = false;
        }
        b.update();
    }
    QPointer<QWindow> lastHandle;
    static QRegion popupRegion(QRect rect, qreal radius) {
        // Same conservative cell coverage as windows/widgets/popupglass.h.
        const qreal r = qMin(radius, qMin(rect.width(), rect.height()) / 2.);
        const int rows = qCeil(r);
        QRegion area;
        if (rect.height() > 2 * rows)
            area = rect.adjusted(0, rows, 0, -rows);
        for (int y = 0; y < rows; y++) {
            const int dx = qCeil(r - std::sqrt(y * (2 * r - y)) + .5);
            if (rect.width() <= 2 * dx)
                continue;
            area += QRect(dx, y, rect.width() - 2 * dx, 1);
            area += QRect(dx, rect.height() - 1 - y, rect.width() - 2 * dx, 1);
        }
        return area;
    }
    void apply() {
        const bool on = prefer && permit;
        if(!on)detachFocus();
        if (b.sheet.glass == on && b.glass == (on && headerExperiment) && b.sharedChrome == (on && nativeChrome))
            return;
        auto &sheet = b.sheet;
        const auto kind = sheet.kind;
        const bool reading=sheet.joined() && sheet.isVisible();
        if (kind != Sheet::None && !reading)
            sheet.dismiss();
        b.glass = on && headerExperiment;
        b.sharedChrome = on && nativeChrome;
        if (!reading) {
            sheet.setParent(&b, on ? Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus |
                                     Qt::NoDropShadowWindowHint
                               : Qt::WindowFlags(Qt::Widget));
            sheet.setAttribute(Qt::WA_TranslucentBackground, on);
            sheet.setAttribute(Qt::WA_ShowWithoutActivating, on);
        }
        sheet.glass = on;
        b.layoutChrome();
        if (reading && sheet.syncInput) {
            sheet.syncInput();
            sheet.update();
        } else if (kind == Sheet::Address)
            b.suggest();
        if (kind == Sheet::Menu)
            b.showMenu();
        if (kind == Sheet::Tabs)
            b.showTabs();
        b.update();
    }
    void probe() {
        if (pending || !prefer || !b.isVisible())
            return;
        if (!KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind)) {
            permit = false;
            apply();
            return;
        }
        auto request =
            QDBusMessage::createMethodCall("org.kde.KWin", "/Effects", "org.kde.kwin.Effects", "debug");
        request.setAutoStartService(false);
        request << QStringLiteral("saikot1glass") << QStringLiteral("material");
        pending = true;
        auto *watcher =
            new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(request, 750), this);
        connect(watcher, &QDBusPendingCallWatcher::finished, this, [this](QDBusPendingCallWatcher *w) {
            const QDBusPendingReply<QString> reply = *w;
            pending = false;
            const QString status = reply.isError() ? QString() : reply.value();
            permit = status.startsWith("lens-v") && status.contains(" active=1 ") &&
                     status.contains(" convex=1 ") && b.windowHandle() &&
                     b.windowHandle()->format().alphaBufferSize() > 0;
            prismSupported = permit && status.contains(" focusPrism=1 ");
            w->deleteLater();
            apply();
            syncPrism();
        });
    }

  public:
    explicit NativeGlass(Browser &browser) : b(browser) {}
    ~NativeGlass() override { focusHeartbeat.stop();if(probeId&&probeMode)sendFocus("Detach",probeId,probeEpoch); }
    FocusMaterial::Selection materialSelection() const { return selectedMaterial; }
    bool prism() const { return prismRegistered && prismSupported && permit; }
    void useWindowMaterial(bool requested) {
        nativeChrome = requested;
        headerExperiment = false;
        apply();
    }
    void start(bool useGlass, bool experiment = false) {
        prefer = useGlass;
        headerExperiment = experiment && prefer;
        if (!prefer || !QGuiApplication::platformName().startsWith("wayland"))
            return;
        // Qt Wayland negotiates a shared ARGB format for the transient family.
        // An RGB-only parent blackens popup margins.
        b.setAttribute(Qt::WA_TranslucentBackground);
        b.sheet.setAttribute(Qt::WA_TranslucentBackground);
        b.sheet.syncGlass = [this] {
            auto &sheet = b.sheet;
            if (!sheet.glass || sheet.joined() || !sheet.windowHandle())
                return;
            KWindowEffects::enableBlurBehind(sheet.windowHandle(), true, popupRegion(sheet.rect(), b.t.menu));
        };
        auto bus=QDBusConnection::sessionBus();
        probeRegistered=bus.connect(QStringLiteral("org.kde.KWin"),probeObject,probeApi,"Bound",this,SLOT(focusProbeBound(uint,uint,uint,int,QString)));
        if(probeRegistered){
            bus.connect(QStringLiteral("org.saiko.T1"),QStringLiteral("/SaikoT1"),QStringLiteral("org.saiko.T1"),QStringLiteral("StateChanged"),this,SLOT(focusPolicyChanged(QString)));
            auto *watch=new QDBusServiceWatcher(QStringLiteral("org.kde.KWin"),bus,QDBusServiceWatcher::WatchForOwnerChange,this);
            connect(watch,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,auto){detachFocus();});
            auto *settings=new QDBusServiceWatcher(QStringLiteral("org.saiko.T1"),bus,QDBusServiceWatcher::WatchForOwnerChange,this);
            connect(settings,&QDBusServiceWatcher::serviceOwnerChanged,this,[this](auto,auto,QString owner){++focusPolicyGeneration;setFocusPolicy({});if(!owner.isEmpty())requestFocusPolicy();});
            focusClock.start();focusHeartbeat.setInterval(SaikoFocusMaterial::heartbeatMs);connect(&focusHeartbeat,&QTimer::timeout,this,&NativeGlass::renewFocus);focusHeartbeat.start();requestFocusPolicy();
        }
        watchdog.setInterval(3200);
        connect(&watchdog, &QTimer::timeout, this, [this] { probe(); });
        watchdog.start();
        QTimer::singleShot(0, this, [this] { probe(); });
        // On startup the Wayland registry and the window's alpha format may
        // become available just after the first event turn. Do not wait for
        // the periodic compositor recheck, or block the first page on D-Bus.
        for (int delay : {35, 155, 460})
            QTimer::singleShot(delay, this, [this] {
                if (!permit && nativeChrome)
                    probe();
            });
    }
    void sync() {
        syncPrism();
        updateMaterialSelection();
        auto *w = b.windowHandle();
        if (!w) { detachFocus(); return; }
        QRegion area;
        if (b.sharedChrome && !b.isFullScreen()) {
            // Same client-owned content boundary as SaikoT1Chrome for windows
            // whose central surface manages its own alpha. Do not blur the web page.
            area = b.isMaximized() ? QRegion(b.rect()) : popupRegion(b.rect(), b.t.corner);
            // Fractional Wayland scaling snaps the blur region and the browser
            // buffer independently. Tuck the mask just under the opaque document.
            if (!b.coverDocument()) {
                QRegion overlay;
                if (b.sheet.joined() && b.sheet.isVisible())
                    overlay=popupRegion(b.sheet.rect(),b.t.field+2).translated(b.sheet.pos());
                area=FocusMaterial::chromeOnly(area,b.view,b.t.corner,overlay);
            }
        } else if (b.glass && !b.isFullScreen()) {
            const QRect header(0, 0, b.width(), Browser::bar);
            if (b.isMaximized())
                area = header;
            else {
                area = popupRegion(header, b.t.corner);
                area += header.adjusted(0, b.t.corner, 0, 0);
            }
        }
        if(area!=last || (!area.isEmpty() && w!=lastHandle)) {
            KWindowEffects::enableBlurBehind(w,!area.isEmpty(),area);
            last=area;lastHandle=w;
        }
        updateProbe(area,w);
    }
};
