// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "focus_material_registry.h"
#include <QRegion>
#include <QRect>
#include <QtCore/qglobal.h>
#include <string_view>
namespace FocusMaterial {
// No new renderer is presumed from generic KWin blur/optics capability.
// A future renderer must attest the exact window mask and material revision.
// Until Design System marks the named adapter reviewed, the prior surface
// and palette remain authoritative. Web document content always bypasses.
enum class Role { Bypass, ImmersiveClear, BrowserChromeRegular, PopupRegular, Inherit };
enum class Effective { OpaqueFallback, ApprovedExistingGlass, RegularConfirmed };
struct Selection {
    Role window=Role::Bypass, popup=Role::Bypass, web=Role::Bypass;
    Effective windowEffective=Effective::OpaqueFallback, popupEffective=Effective::OpaqueFallback;
    friend bool operator==(const Selection &,const Selection &)=default;
};
constexpr const char *name(Role role) {
    switch(role){case Role::ImmersiveClear:return "Clear(immersive)";case Role::BrowserChromeRegular:return "Regular(browserChrome)";case Role::PopupRegular:return "Regular(popup)";case Role::Inherit:return "inherit";default:return "bypass";}
}
constexpr const char *name(Effective e){return e==Effective::ApprovedExistingGlass?"approved-existing":e==Effective::RegularConfirmed?"regular-confirmed":"opaque-fallback";}
constexpr Selection select(bool sharedChrome,bool sheetGlass,bool fullscreen,bool immersiveOrCovered,bool popupVisible,bool joined) {
    Selection s;
    if(!fullscreen){
        s.window=immersiveOrCovered?Role::ImmersiveClear:Role::BrowserChromeRegular;
        s.windowEffective=sharedChrome?Effective::ApprovedExistingGlass:Effective::OpaqueFallback;
        if(popupVisible){
            s.popup=joined?Role::Inherit:Role::PopupRegular;
            s.popupEffective=joined?s.windowEffective:sheetGlass?Effective::ApprovedExistingGlass:Effective::OpaqueFallback;
        }
    }
    return s;
}
// Reserved fail-closed consumer interface; no producer/transport is present
// in the installed or pinned Search-only R3 renderer. Never assert confirmation
// from desired role, generic debug output, capability, or geometry alone.
struct EffectiveAck {
    quint64 surface=0,epoch=0;
    bool sdr=false,light=false,drawn=false;
    std::string_view digest,revision;
};
constexpr bool confirmed(Role role,quint64 expectedSurface,quint64 expectedEpoch,bool light,const EffectiveAck&ack) {
    const bool reviewed=role==Role::BrowserChromeRegular?FocusMaterialRegistry::browserReviewed:role==Role::PopupRegular?FocusMaterialRegistry::popupReviewed:false;
    return reviewed && expectedSurface && expectedEpoch && ack.surface==expectedSurface && ack.epoch==expectedEpoch
        && ack.sdr && ack.light==light && ack.drawn && ack.digest==FocusMaterialRegistry::digest && ack.revision==FocusMaterialRegistry::revision;
}
// Preserve the currently approved conservative mask; the opaque document
// itself is never part of a lens except a real joined overlay over its edge.
inline QRegion protectedDocument(QRect view,int radius) {
    const auto inner=view.adjusted(2,2,-2,-2);
    return QRegion(inner.adjusted(radius,0,-radius,0))|QRegion(inner.adjusted(0,radius,0,-radius));
}
inline QRegion chromeOnly(QRegion area,QRect view,int radius,const QRegion &joinedOverlay={}) {
    area-=protectedDocument(view,radius);
    return area|joinedOverlay;
}
}
