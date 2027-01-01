// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QList>
#include <QtGlobal>

namespace SaikoClockPolicy {

// How a paint pass treats the registered clock strip.
enum class Damage {
    None,           // no intersection with the strip
    Partial,        // keep native; a full repaint or transition refresh restores glass
    Full,           // fresh backdrop covers the whole strip, render glass
};

constexpr Damage classifyDamage(bool intersects, bool contains)
{
    if (!intersects) return Damage::None;
    return contains ? Damage::Full : Damage::Partial;
}

// Full-screen effects own their paint passes (including Slide and overview),
// so the clock stays out of the chain while any of them is active. The
// desktopChanged and activeFullScreenEffectChanged handlers request a fresh
// strip repaint once the normal pass resumes.
constexpr bool effectActive(bool hasRegistration, bool failed, bool locked,
                            bool hasFullscreenEffect)
{
    if (!hasRegistration || failed || locked) return false;
    return !hasFullscreenEffect;
}

constexpr bool paintWindowAllowed(bool hasFullscreenEffect)
{
    return !hasFullscreenEffect;
}

// Remember a valid Attach whose window is temporarily absent from KWin's
// stacking order. Only the newest request for a bridge identity is retained.
template<typename Layout>
bool rememberPending(QList<Layout> &pending, const Layout &next, int limit = 16)
{
    for (auto &item : pending) {
        if (item.pid == next.pid && item.id == next.id && item.token == next.token) {
            item = next;
            return true;
        }
    }
    if (pending.size() >= limit) pending.removeFirst();
    pending.append(next);
    return true;
}

template<typename Layout, typename Bind>
bool retryPending(QList<Layout> &pending, Bind &&bind)
{
    bool any = false;
    for (int i = 0; i < pending.size();) {
        if (bind(pending[i])) {
            pending.removeAt(i);
            any = true;
        } else {
            ++i;
        }
    }
    return any;
}

template<typename Layout>
bool removePending(QList<Layout> &pending, quint32 pid, quint32 id, quint32 token)
{
    bool removed = false;
    for (int i = pending.size() - 1; i >= 0; --i) {
        const auto &item = pending.at(i);
        if (item.pid == pid && item.id == id && item.token == token) {
            pending.removeAt(i);
            removed = true;
        }
    }
    return removed;
}

} // namespace SaikoClockPolicy
