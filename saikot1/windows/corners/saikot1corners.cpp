// SPDX-License-Identifier: GPL-2.0-or-later
#include <effect/effect.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <window.h>
#include <workspace.h>

#include <KConfigGroup>
#include <KSharedConfig>
#include <QHash>
#include <QSet>

namespace KWin
{
// KWin applies the radius to the window container, including client-drawn
// content. No extra textures, full-screen shaders or per-frame callbacks.
class SaikoT1Corners final : public Effect
{
public:
    SaikoT1Corners()
    {
        connect(effects, &EffectsHandler::windowAdded, this, &SaikoT1Corners::watch);
        // A decoration change need not reconfigure individual effects.
        connect(workspace(), &Workspace::configChanged, this, [this] { reconfigure(ReconfigureAll); });
        reconfigure(ReconfigureAll);
    }

    ~SaikoT1Corners() override
    {
        for (auto *w : m_overrides.keys()) {
            restore(w);
        }
    }

    bool isActive() const override { return false; }

    void reconfigure(ReconfigureFlags) override
    {
        const KConfigGroup decoration(effects->config(), QStringLiteral("org.kde.kdecoration2"));
        const QString theme = decoration.readEntry("theme", QString());
        m_enabled = decoration.readEntry("library", QString()) == QLatin1String("org.kde.kwin.aurorae.v2")
            && (theme == QLatin1String("__aurorae__svg__SaikoT1")
                || theme == QLatin1String("__aurorae__svg__SaikoT1Light"));
        if (m_enabled) {
            for (auto *window : effects->stackingOrder()) {
                watch(window);
            }
        } else {
            for (auto *w : m_overrides.keys()) {
                restore(w);
            }
        }
    }

private:
    void watch(EffectWindow *window)
    {
        Window *w = window->window();
        if (!m_enabled || !w || w->isDeleted() || !window->isManaged() || w->isInternal()
            || w->isPopupWindow() || (!w->isNormalWindow() && !w->isDialog())
            || w->isLockScreen() || w->isLockScreenOverlay() || w->isInputMethod()
            || w->isOutline() || w->isPictureInPicture()) {
            return;
        }
        if (!m_watched.contains(w)) {
            m_watched.insert(w);
            connect(w, &QObject::destroyed, this, [this, w] {
                m_watched.remove(w);
                m_overrides.remove(w);
            });
            const auto update = [this, w] { sync(w); };
            connect(w, &Window::fullScreenChanged, this, update);
            connect(w, &Window::maximizedChanged, this, update);
            connect(w, &Window::quickTileModeChanged, this, update);
            connect(w, &Window::tileChanged, this, update);
            connect(w, &Window::decorationChanged, this, update);
        }
        sync(w);
    }

    void restore(Window *w)
    {
        if (m_overrides.contains(w)) {
            const auto state = m_overrides.take(w);
            // A decoration may have taken over while our effect was active.
            if (!w->isDeleted() && w->borderRadius() == state.applied) {
                setRadius(w, state.original);
            }
        }
    }

    static void setRadius(Window *w, const BorderRadius &radius)
    {
        w->setBorderRadius(radius);
        if (auto *window = w->effectWindow()) {
            window->addRepaintFull();
        }
    }

    void sync(Window *w)
    {
        if (w->isDeleted()) {
            return;
        }
        if (!m_enabled || w->isFullScreen() || w->maximizeMode() != MaximizeRestore
            || w->tile() || w->quickTileMode()) {
            restore(w);
            return;
        }
        // Aurorae's SVG is antialiased, but its blur region is pixel-aligned.
        // Clip the composed decoration and client together, including the top.
        const BorderRadius target(SAIKOT1_RADIUS);
        const BorderRadius current = w->borderRadius();
        if (current != target) {
            auto &state = m_overrides[w];
            if (state.applied != current) {
                state.original = current;
            }
            state.applied = target;
            setRadius(w, target);
        }
    }

    struct Override {
        BorderRadius original;
        BorderRadius applied;
    };
    QSet<Window *> m_watched;
    QHash<Window *, Override> m_overrides;
    bool m_enabled = false;
};

KWIN_EFFECT_FACTORY(SaikoT1Corners, "saikot1corners.json")
}

#include "saikot1corners.moc"
