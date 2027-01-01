// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QtCore/QtGlobal>

namespace WebTrial {
// A transient acknowledgement, never a measure of how much has loaded.
// Times are monotonic, per document. No timer or callback owns a tab.
struct NavigationCue {
    static constexpr int delay = 180, cutoff = 1500;
    qint64 begin = -1, end = -1;

    void start(qint64 now) {
        begin = now + delay;
        end = now + cutoff;
    }
    void cancel() { begin = end = -1; }
    void settle(qint64 now) {
        if (now <= begin)
            cancel();
        else
            end = qMin(now, end);
    }
    qreal opacity(qint64 now, int fade) const {
        if (begin < 0 || now < begin || now >= end + fade)
            return 0.;
        if (!fade)
            return 1.;
        const auto remaining = [fade](qint64 ms) {
            const qreal left = qBound(0., 1. - qreal(ms) / fade, 1.);
            return left * left * left;
        };
        // A commit during fade-in reverses from the current level.
        return (1. - remaining(qMin(now, end) - begin)) * remaining(now - end);
    }
    int next(qint64 now, int fade) const {
        if (begin < 0 || now >= end + fade)
            return 0;
        if (now < begin)
            return int(begin - now);
        if (now >= end || now < begin + fade)
            return int(qMin<qint64>(16, end + fade - now));
        return int(end - now);
    }
};
}
