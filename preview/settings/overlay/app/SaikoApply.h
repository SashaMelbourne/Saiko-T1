// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "modal_material.generated.h"
#include "SettingsAccent.h"
#include "ConfirmedSettingsText.h"
#include <KMessageDialog>
#include <KWindowEffects>
#include <KConfigGroup>
#include <KConfig>
#include <QDBusConnection>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QDBusMessage>
#include <QDialogButtonBox>
#include <QBoxLayout>
#include <QLabel>
#include <QPainterPath>
#include <QImage>
#include <QPointer>
#include <QPushButton>
#include <QWindow>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QStyleOptionButton>
#include <QPainter>
#include <QFileSystemWatcher>
#include <QFocusEvent>
#include <QFocusFrame>
#include <QStandardPaths>
#include <QLoggingCategory>
Q_DECLARE_LOGGING_CATEGORY(saikoSettingsLog)

#include <QTimer>
#include <qpa/qplatformwindow_p.h>
#include <wayland-client.h>
#include <cmath>

namespace CTA = SaikoModalMaterial;
// Created only by the dirty-KCM path in ModuleView. Never installed on QApplication.
class SaikoApply final : public QObject {
    Q_OBJECT
    using Box=QDialogButtonBox;
    QPointer<KMessageDialog> dialog;
    QPointer<QWidget> parentWindow;
    QPointer<QPushButton> primary;
    QPointer<QPushButton> dirty;
    QPointer<Box> box;
    QPointer<QLabel> messageIcon, messageLabel;
    QPointer<QPushButton> secondary, cancel;
    QPointer<QFocusFrame> nativeFocus;
    QPointer<QPushButton> keyboardAction;
    QPalette original, applied;
    bool keyboard=false, baseFill=true, painted=false, registered=false, enabled=false, day=false, finished=false;
    uint surface=0, ownerSurface=0, epoch=0, generation=0;
    static inline uint serial=0;
    const uint pid=uint(QCoreApplication::applicationPid());
    const QString folder=QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    QColor accent;
    QFileSystemWatcher preferences;
    QTimer renew, tick, expiry, refresh;
    QByteArray last;
    int retries=0;
    static uint sid(QWidget *widget){
        auto *w=widget?widget->windowHandle():nullptr;
        auto *native=w?w->nativeInterface<QNativeInterface::Private::QWaylandWindow>():nullptr;
        return native&&native->surface()?wl_proxy_get_id(reinterpret_cast<wl_proxy*>(native->surface())):0;
    }
    static uint next(){if(!++serial)++serial;return serial;}
    static QJsonArray rect(QRect r){return {r.x(),r.y(),r.width(),r.height()};}
    bool exact() const {
        return dialog&&primary&&parentWindow&&dirty&&dirty->isEnabled()&&dirty->window()==parentWindow&&
          dialog->parentWidget()&&dialog->parentWidget()->window()==parentWindow&&dialog->isModal()&&dialog->isVisible()&&
          box&&box->window()==dialog&&box->standardButtons()==(Box::Yes|Box::No|Box::Cancel)&&
          box->buttons().size()==3&&primary==box->button(Box::Yes)&&primary->isEnabled()&&primary->isVisible()&&
          primary->icon().name()==QLatin1String("dialog-ok-apply")&&box->button(Box::No)&&
          secondary&&cancel&&secondary==box->button(Box::No)&&cancel==box->button(Box::Cancel)&&
          secondary->icon().name()==QLatin1String("edit-delete")&&secondary->isVisible()&&cancel->isVisible()&&
          secondary->isEnabled()&&cancel->isEnabled()&&dialog->layoutDirection()==Qt::LeftToRight;
    }
    QRect button() const {return {primary->mapTo(dialog,QPoint()),primary->size()};}
    // Private exact native modal family only. Layout is owned by the original
    // KDE widget objects; no replacements, labels, signals or action roles.
    static constexpr int outside=CTA::outside, inside=CTA::group, buttonGap=CTA::gap, actionHeight=CTA::height, warningSize=48, contentPadding=CTA::padding, iconGap=CTA::iconGap;
    bool arrangeGroup(){
        if(!dialog||dialog->internalWinId()||dialog->windowHandle()||dialog->isVisible()||
           !box||box->standardButtons()!=(Box::Yes|Box::No|Box::Cancel)||box->buttons().size()!=3||
           primary->icon().name()!=QLatin1String("dialog-ok-apply"))return false;
        secondary=box->button(Box::No);cancel=box->button(Box::Cancel);
        auto *top=qobject_cast<QVBoxLayout*>(dialog->layout());
        if(!top||top->count()!=3||top->itemAt(2)->widget()!=box||!secondary||!cancel||
           secondary->icon().name()!=QLatin1String("edit-delete"))return false;
        auto *main=top->itemAt(0)->widget();
        auto *body=main?qobject_cast<QVBoxLayout*>(main->layout()):nullptr;
        auto *row=body&&body->count()==3?qobject_cast<QHBoxLayout*>(body->itemAt(0)->layout()):nullptr;
        auto *iconColumn=row&&row->count()==3?qobject_cast<QVBoxLayout*>(row->itemAt(0)->layout()):nullptr;
        auto *icon=iconColumn&&iconColumn->count()==1?qobject_cast<QLabel*>(iconColumn->itemAt(0)->widget()):nullptr;
        auto *text=row&&row->count()==3?qobject_cast<QLabel*>(row->itemAt(2)->widget()):nullptr;
        auto *actions=qobject_cast<QBoxLayout*>(box->layout());
        if(!icon||icon->pixmap().isNull()||!text||text->text().isEmpty()||!actions||
           !row->itemAt(1)->spacerItem()||
           !body->itemAt(1)->widget()||!body->itemAt(1)->widget()->isHidden()||
           !body->itemAt(2)->widget()||!body->itemAt(2)->widget()->isHidden())return false;
        const auto warning=main->style()->standardIcon(QStyle::SP_MessageBoxWarning,nullptr,main);
        if(warning.isNull())return false;
        // Exact fixture only: never squeeze taller fonts or unexpected native controls.
        for(auto *b:{primary.data(),secondary.data(),cancel.data()})
            if(!b||b->minimumHeight()>actionHeight||b->sizeHint().height()>actionHeight)return false;
        messageIcon=icon;messageLabel=text;
        top->setContentsMargins(outside,outside,outside,outside);
        top->setSpacing(inside);
        delete row->takeAt(1); // Native explicit spacer + inherited layout spacing previously doubled the gap.
        row->setSpacing(inside);
        icon->setPixmap(warning.pixmap(QSize(warningSize,warningSize),dialog->devicePixelRatioF()));
        actions->setContentsMargins(0,0,0,0);
        actions->setSpacing(buttonGap);
        for(auto *b:{primary.data(),secondary.data(),cancel.data()}){
            const auto ink=labelPieces(b,false);
            if(ink.icon.isNull()||ink.text.isNull())return false;
            b->setMinimumWidth(qMax(b->minimumWidth(),qCeil(ink.width()/b->devicePixelRatioF())+2*contentPadding));
            b->setFixedHeight(actionHeight);
        }
        top->invalidate();
        qCDebug(saikoSettingsLog,"CTA layout configured external=%d group=%d gap=%d h=%d",outside,inside,buttonGap,actionHeight);
        return true;
    }
    void reportLayout() const {
        if(!dialog||!messageIcon||!messageLabel||!secondary||!cancel)return;
        auto at=[this](QWidget *w){return rect(QRect(w->mapTo(dialog,QPoint()),w->size()));};
        QJsonObject data{{QStringLiteral("client"),rect(dialog->rect())},{QStringLiteral("icon"),at(messageIcon)},{QStringLiteral("message"),at(messageLabel)},
                         {QStringLiteral("apply"),at(primary)},{QStringLiteral("discard"),at(secondary)},{QStringLiteral("cancel"),at(cancel)}};
        qCDebug(saikoSettingsLog,"CTA layout %s",QJsonDocument(data).toJson(QJsonDocument::Compact).constData());
    }
    QStyleOptionButton buttonOption(QPushButton *b) const {
        QStyleOptionButton o;o.initFrom(b);o.text=b->text();o.icon=b->icon();o.iconSize=b->iconSize();
        if(b->isDown())o.state|=QStyle::State_Sunken;
        if(b->isChecked())o.state|=QStyle::State_On;
        if(b->isDefault())o.features|=QStyleOptionButton::DefaultButton;
        if(b->autoDefault())o.features|=QStyleOptionButton::AutoDefaultButton;
        return o;
    }
    struct LabelPieces {
        QImage icon,text;
        int gap=0;
        int width() const {return icon.width()+text.width()+gap;}
    };
    static QImage visibleInk(QImage image){
        int left=image.width(),top=image.height(),right=-1,bottom=-1;
        for(int y=0;y<image.height();++y){
            const auto *line=reinterpret_cast<const QRgb*>(image.constScanLine(y));
            for(int x=0;x<image.width();++x)if(qAlpha(line[x])>0){
                left=qMin(left,x);right=qMax(right,x);top=qMin(top,y);bottom=qMax(bottom,y);
            }
        }
        if(right<left||bottom<top)return {};
        auto result=image.copy(left,top,right-left+1,bottom-top+1);
        result.setDevicePixelRatio(image.devicePixelRatio());return result;
    }
    LabelPieces labelPieces(QPushButton *b,bool tint) const {
        const qreal dpr=b->devicePixelRatioF();
        auto o=buttonOption(b);
        if(tint){
            const QColor fg(QString::fromLatin1(CTA::onTint(day)));
            o.palette.setColor(QPalette::ButtonText,fg);
            auto mono=o.icon.pixmap(o.iconSize,dpr);
            if(!mono.isNull()){QPainter ink(&mono);ink.setCompositionMode(QPainter::CompositionMode_SourceIn);ink.fillRect(mono.rect(),fg);ink.end();o.icon=QIcon(mono);}
        }
        // Render the actual native icon and mnemonic-aware label independently
        // to transparent pixels; use their true ink footprints, not label boxes.
        const int width=qMax(b->sizeHint().width()+2*contentPadding,b->width());
        o.rect=QRect(0,0,width,actionHeight);
        auto part=[&](bool icon){
            auto item=o;
            if(icon)item.text.clear();else item.icon=QIcon();
            QImage image(QSize(qCeil(width*dpr),qCeil(actionHeight*dpr)),QImage::Format_ARGB32_Premultiplied);
            image.setDevicePixelRatio(dpr);image.fill(Qt::transparent);
            {QPainter p(&image);p.setFont(b->font());b->style()->drawControl(QStyle::CE_PushButtonLabel,&item,&p,b);
             if (!icon && tint && painted && day && b==primary) {
                 // Apply the confirmed DS foreground to Qt's unmodified glyph coverage.
                 p.setCompositionMode(QPainter::CompositionMode_SourceIn);
                 p.fillRect(item.rect,QColor(QString::fromLatin1(SettingsAccent::confirmedLightText)));
             }}
            return visibleInk(image);
        };
        return {part(true),part(false),qRound(iconGap*dpr)};
    }
    bool drawCentered(QPainter &p,QPushButton *b,bool tint) const {
        const auto ink=labelPieces(b,tint);
        if(ink.icon.isNull()||ink.text.isNull())return false;
        const auto dpr=b->devicePixelRatioF();
        const int width=qRound(b->width()*dpr),height=qRound(b->height()*dpr);
        const int x=(width-ink.width())/2;
        if(x<qFloor(contentPadding*dpr)-1)return false;
        // Physical-pixel centering of the *whole* visible content group, then
        // center each preserved native ink image vertically. No glyph redraw.
        p.drawImage(QPointF(x/dpr,((height-ink.icon.height())/2)/dpr),ink.icon);
        p.drawImage(QPointF((x+ink.icon.width()+ink.gap)/dpr,((height-ink.text.height())/2)/dpr),ink.text);
        return true;
    }
    void peerFocus(QPainter &p,QPushButton *b) const {
        if(!b->hasFocus()||!keyboard||keyboardAction!=b)return;
        p.setRenderHint(QPainter::Antialiasing);p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(QString::fromLatin1(CTA::normal(day))),CTA::focusWidth));
        const auto ring=QRectF(b->rect()).adjusted(CTA::focusInset,CTA::focusInset,-CTA::focusInset,-CTA::focusInset);
        p.drawRoundedRect(ring,ring.height()/2,ring.height()/2);
    }
    // Renderer owns all plate pixels for a confirmed group. Qt owns
    // input, accessibility, native label coverage and focus throughout.
    bool paintNeighbor(QPushButton *b){
        if(!b||!exact())return false;
        if(painted){
            QPainter p(b);
            if(!drawCentered(p,b,false))return false;
            peerFocus(p,b);
            return true;
        }
        // No ACK: keep every peer native, including default state and label.
        auto o=buttonOption(b);o.text.clear();o.icon=QIcon();
        const qreal dpr=b->devicePixelRatioF();
        const QSize raster(qCeil(b->width()*dpr),qCeil(b->height()*dpr));
        QImage base(raster,QImage::Format_ARGB32_Premultiplied);
        base.setDevicePixelRatio(dpr);base.fill(Qt::transparent);
        {QPainter p(&base);p.setFont(b->font());b->style()->drawControl(QStyle::CE_PushButton,&o,&p,b);}
        {QPainter p(&base);if(!drawCentered(p,b,false))return false;}
        QPainter p(b);p.drawImage(QPointF(),base);
        return true;
    }
    void paint(bool on){
        if(painted==on||!dialog)return;
        painted=on;
        if(!on&&nativeFocus){
            nativeFocus->removeEventFilter(this);nativeFocus->update();nativeFocus.clear();
        }
        if(on){
            original=dialog->palette();baseFill=dialog->autoFillBackground();applied=original;
            for(auto group:{QPalette::Inactive,QPalette::Active}){
                applied.setColor(group,QPalette::Window,Qt::transparent);
                for(auto role:{QPalette::WindowText,QPalette::Text,QPalette::ButtonText})
                    applied.setColor(group,role,QColor(QString::fromLatin1(CTA::normal(day))));
            }
            dialog->setPalette(applied);
            dialog->setAutoFillBackground(false);
        }else{
            if(dialog->palette()==applied)dialog->setPalette(original);
            dialog->setAutoFillBackground(baseFill);
        }
        dialog->update();
        if(primary)primary->update();
        if(secondary)secondary->update();if(cancel)cancel->update();
        qCDebug(saikoSettingsLog,"CTA paint=%d epoch=%u sid=%u",on,epoch,surface);
    }
    void detach(){
        tick.stop();renew.stop();expiry.stop();
        if(registered&&surface&&epoch){
            auto m=QDBusMessage::createTargetedSignal(QStringLiteral("org.kde.KWin"),QString::fromLatin1(CTA::path),
                     QString::fromLatin1(CTA::api),QStringLiteral("Detach"));
            m<<pid<<surface<<epoch<<QString::fromLatin1(CTA::digest);
            QDBusConnection::sessionBus().send(m);
            if(dialog&&sid(dialog)==surface)KWindowEffects::enableBlurBehind(dialog->windowHandle(),false);
        }
        paint(false);surface=ownerSurface=epoch=0;last.clear();retries=0;
    }
    void stop(){
        if(finished)return;
        finished=true;detach();refresh.stop();
        if(registered)QDBusConnection::sessionBus().unregisterService(QString::fromLatin1(CTA::service));
        registered=false;
    }
    void syncColor(){
        if(finished)return;
        KConfig config(folder+QStringLiteral("/kdeglobals"),KConfig::SimpleConfig);
        auto scheme=config.group(QStringLiteral("General")).readEntry(QStringLiteral("ColorScheme"),QString());
        bool light=scheme==QLatin1String("SaikoT1Light");
        QColor nextColor;
        auto parts=config.group(QStringLiteral("Colors:Tooltip")).readEntry(QStringLiteral("DecorationFocus"),QString()).split(QLatin1Char(','));
        if((light||scheme==QLatin1String("SaikoT1Dark"))&&parts.size()==3){
            int rgb[3]={};bool valid=true;
            for(int i=0;i<3;i++){bool ok=false;rgb[i]=parts[i].toInt(&ok);valid&=ok&&rgb[i]>=0&&rgb[i]<=255;}
            if(valid)nextColor=SettingsAccent::resolve(light,QColor(rgb[0],rgb[1],rgb[2]));
        }
        if(nextColor==accent&&light==day)return;
        if(!nextColor.isValid()||light!=day)detach();
        accent=nextColor;day=light;updateSoon();
    }
    void updateSoon(int delay=0){
        if(!finished&&enabled&&accent.isValid()&&!tick.isActive())tick.start(delay);
    }
    void send(){
        if(finished||!enabled||!accent.isValid())return;
        if(!exact()||!sid(dialog)||!sid(parentWindow)){
            if(surface)detach();
            if(++retries<=8)updateSoon(80);
            else qCDebug(saikoSettingsLog,"CTA not ready exact=%d client=%u parent=%u",exact(),sid(dialog),sid(parentWindow));
            return;
        }
        auto *w=dialog->windowHandle();
        if(w->format().alphaBufferSize()<=0||qAbs(w->devicePixelRatio()-1.25)>.001){
            if(surface)detach();
            if(++retries<=8)updateSoon(80);
            else qCDebug(saikoSettingsLog,"CTA unexpected format alpha=%d scale=%g",w->format().alphaBufferSize(),w->devicePixelRatio());
            return;
        }
        if(!registered)registered=QDBusConnection::sessionBus().registerService(QString::fromLatin1(CTA::service));
        if(!registered){
            if(++retries<=4)updateSoon(120);
            else qCDebug(saikoSettingsLog,"CTA owner not available");
            return;
        }
        if(surface!=sid(dialog)||ownerSurface!=sid(parentWindow)){
            detach();surface=sid(dialog);ownerSurface=sid(parentWindow);
            KWindowEffects::enableBlurBehind(w,true,QRegion(dialog->rect()));
            dialog->update(); // Commit the Wayland blur-region change before waiting for a draw.
            qCDebug(saikoSettingsLog,"CTA mapped sid=%u parent=%u alpha=%d modal=%d flags=%x",surface,ownerSurface,w->format().alphaBufferSize(),dialog->isModal(),dialog->windowFlags().toInt());
            reportLayout();
        }
        const QRect r=button();
        auto bounds=[this](QWidget *b){return QRect(b->mapTo(dialog,QPoint()),b->size());};
        const auto d=bounds(secondary),c=bounds(cancel);
        if(!CTA::validGroup(dialog->rect(),r,d,c)){detach();return;}
        const auto state=[](QPushButton *b){return b->isDown()?2:b->underMouse()?1:0;};
        QJsonObject data{{QStringLiteral("bounds"),rect(dialog->rect())},{QStringLiteral("cta"),rect(r)},
            {QStringLiteral("discard"),rect(d)},{QStringLiteral("cancel"),rect(c)},
            {QStringLiteral("ds"),state(secondary)},{QStringLiteral("cs"),state(cancel)},
            {QStringLiteral("parent"),double(ownerSurface)},{QStringLiteral("tone"),accent.name()},
            {QStringLiteral("hover"),primary->underMouse()},{QStringLiteral("press"),primary->isDown()}};
        auto wire=QJsonDocument(data).toJson(QJsonDocument::Compact);
        if(wire!=last){epoch=next();last=wire;retries=0;
            qCDebug(saikoSettingsLog,"CTA request=%u sid=%u %s",epoch,surface,wire.constData());}
        auto msg=QDBusMessage::createTargetedSignal(QStringLiteral("org.kde.KWin"),QString::fromLatin1(CTA::path),
                 QString::fromLatin1(CTA::api),QStringLiteral("Request"));
        msg<<pid<<surface<<epoch<<CTA::mode(day)<<QString::fromLatin1(CTA::digest)<<QString::fromUtf8(wire);
        if(!QDBusConnection::sessionBus().send(msg)){detach();return;}
        renew.start(CTA::renewMs);
    }
private Q_SLOTS:
    void policy(const QString &raw){
        if(finished)return;
        ++generation;
        auto v=QJsonDocument::fromJson(raw.toUtf8()).object().value(QString::fromLatin1(CTA::preference));
        enabled=v.isBool()&&v.toBool();
        qCDebug(saikoSettingsLog,"CTA policy=%d accent_valid=%d",enabled,accent.isValid());
        if(!enabled)detach();else updateSoon();
    }
    void ack(uint process,uint id,uint request,int mode,const QString &digest){
        if(finished||!enabled||!surface||pid!=process||id!=surface||epoch!=request||digest!=QString::fromLatin1(CTA::digest))return;
        bool on=exact()&&sid(dialog)==surface&&sid(parentWindow)==ownerSurface&&mode==CTA::mode(day);
        if(on)expiry.start(CTA::expiryMs-260);
        qCDebug(saikoSettingsLog,"CTA ACK=%d epoch=%u sid=%u",mode,epoch,surface);
        paint(on);
    }
public:
    SaikoApply(KMessageDialog *d, QPushButton *apply, QWidget *owner):QObject(d),dialog(d),parentWindow(owner->window()),dirty(apply){
        const auto boxes=d->findChildren<Box*>();
        if(boxes.size()!=1)return;
        box=boxes.first();primary=box->button(Box::Yes);
        if(!primary||!dirty||!arrangeGroup()){qCDebug(saikoSettingsLog,"CTA layout refused");return;}
        for(auto t:{&renew,&tick,&expiry,&refresh})t->setSingleShot(true);
        connect(&tick,&QTimer::timeout,this,&SaikoApply::send);
        connect(&renew,&QTimer::timeout,this,&SaikoApply::send);
        connect(&expiry,&QTimer::timeout,this,[this]{paint(false);});
        connect(&refresh,&QTimer::timeout,this,&SaikoApply::syncColor);
        preferences.addPath(folder);
        connect(&preferences,&QFileSystemWatcher::directoryChanged,this,[this]{if(!finished)refresh.start(45);});
        connect(d,&QDialog::finished,this,[this](int result){qCDebug(saikoSettingsLog,"CTA result=%d",result);stop();});
        for(auto *b:{primary.data(),secondary.data(),cancel.data()}){
            connect(b,&QPushButton::pressed,this,[this]{updateSoon();});
            connect(b,&QPushButton::released,this,[this]{updateSoon();});
        }
        auto bus=QDBusConnection::sessionBus();
        auto service=QStringLiteral("org.saiko.T1");
        bus.connect(QStringLiteral("org.kde.KWin"),QString::fromLatin1(CTA::path),QString::fromLatin1(CTA::api),QStringLiteral("Bound"),this,SLOT(ack(uint,uint,uint,int,QString)));
        bus.connect(service,QStringLiteral("/SaikoT1"),service,QStringLiteral("StateChanged"),this,SLOT(policy(QString)));
        auto *watch=new QDBusServiceWatcher(service,bus,QDBusServiceWatcher::WatchForOwnerChange,this);
        watch->addWatchedService(QStringLiteral("org.kde.KWin"));
        connect(watch,&QDBusServiceWatcher::serviceOwnerChanged,this,[this]{++generation;enabled=false;detach();});
        d->installEventFilter(this);primary->installEventFilter(this);secondary->installEventFilter(this);cancel->installEventFilter(this);
        syncColor();
        auto m=QDBusMessage::createMethodCall(service,QStringLiteral("/SaikoT1"),service,QStringLiteral("GetState"));
        auto *pending=new QDBusPendingCallWatcher(bus.asyncCall(m,750),this);
        connect(pending,&QDBusPendingCallWatcher::finished,this,[this,version=generation](QDBusPendingCallWatcher *p){
            QDBusPendingReply<QString> reply=*p;p->deleteLater();
            if(generation==version&&!reply.isError())policy(reply.value());
        });
    }
    ~SaikoApply() override {stop();}
    bool eventFilter(QObject *watched,QEvent *e) override {
        if(finished)return false;
        if((watched==secondary||watched==cancel||(watched==primary&&!painted))&&e->type()==QEvent::Paint)
            return paintNeighbor(qobject_cast<QPushButton*>(watched));
        if(watched==nativeFocus){
            return painted&&keyboardAction&&nativeFocus->widget()==keyboardAction&&
                   e->type()==QEvent::Paint&&exact();
        }
        if(watched==dialog&&e->type()==QEvent::Hide){detach();return false;}
        if(e->type()==QEvent::DevicePixelRatioChange||e->type()==QEvent::Resize||e->type()==QEvent::Move||e->type()==QEvent::Show||e->type()==QEvent::EnabledChange||
           (watched!=dialog&&(e->type()==QEvent::Enter||e->type()==QEvent::Leave)))updateSoon();
        if(watched==primary||watched==secondary||watched==cancel){
            auto *action=qobject_cast<QPushButton*>(watched);
            if(e->type()==QEvent::FocusIn){
                const auto reason=static_cast<QFocusEvent *>(e)->reason();
                keyboard=reason==Qt::TabFocusReason||reason==Qt::BacktabFocusReason||reason==Qt::ShortcutFocusReason;
                keyboardAction=keyboard?action:nullptr;
                if(keyboard)QTimer::singleShot(0,this,[this,action=QPointer<QPushButton>(action)]{
                    if(finished||!painted||!keyboard||!exact()||!action||keyboardAction!=action)return;
                    if(nativeFocus){nativeFocus->removeEventFilter(this);nativeFocus->update();nativeFocus.clear();}
                    for(auto *frame:dialog->findChildren<QFocusFrame*>()){
                        if(frame->widget()!=action)continue;
                        nativeFocus=frame;frame->installEventFilter(this);frame->update();break;
                    }
                    // Keep original native Apply keyboard evidence and distinguish peers.
                    if(action==primary)qCDebug(saikoSettingsLog,"CTA keyboard epoch=%u nativeFrame=%d",epoch,int(!nativeFocus.isNull()));
                    else qCDebug(saikoSettingsLog,"CTA peer keyboard epoch=%u nativeFrame=%d",epoch,int(!nativeFocus.isNull()));
                    action->update();
                });
            }
            if((e->type()==QEvent::MouseButtonPress||e->type()==QEvent::FocusOut)&&keyboardAction==action){keyboard=false;keyboardAction.clear();}
        }
        if(watched!=primary||!painted||e->type()!=QEvent::Paint||!exact())return false;
        const QColor fg(QString::fromLatin1(CTA::onTint(day)));
        QPainter p(primary);
        if(!drawCentered(p,primary,true))return false;
        peerFocus(p,primary);
        return true;
    }
};
