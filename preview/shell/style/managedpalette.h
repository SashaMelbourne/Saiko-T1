// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <QWidget>

namespace {
// Store only the brushes the style writes. An application can change a
// different colour group or add a new role while the glass is in use.
void setGlassPalette(QWidget *w, const QPalette &palette)
{
    const auto current = w->palette();
    if (!w->property("_saikot1Base").isValid())
        w->setProperty("_saikot1Base", current);
    auto applied = w->property("_saikot1Applied").value<QPalette>();
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        for (auto role : {QPalette::Window, QPalette::Base, QPalette::AlternateBase, QPalette::Text,
                          QPalette::WindowText, QPalette::ButtonText, QPalette::ToolTipText}) {
            if (palette.brush(group, role) != current.brush(group, role))
                applied.setBrush(group, role, palette.brush(group, role));
        }
    }
    w->setProperty("_saikot1Applied", applied);
    w->setPalette(palette);
}

void restoreGlassPalette(QWidget *w)
{
    const auto old = w->property("_saikot1Base");
    if (!old.isValid()) return;
    const auto original = old.value<QPalette>();
    const auto applied = w->property("_saikot1Applied").value<QPalette>();
    auto current = w->palette();
    QPalette restored;
    for (auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        for (auto role : {QPalette::Window, QPalette::Base, QPalette::AlternateBase, QPalette::Text,
                          QPalette::WindowText, QPalette::ButtonText, QPalette::ToolTipText}) {
            if (applied.isBrushSet(group, role) && current.isBrushSet(group, role)
                && current.brush(group, role) == applied.brush(group, role))
                restored.setBrush(group, role, original.brush(group, role));
        }
    }
    w->setProperty("_saikot1FileAlpha", QVariant());
    w->setProperty("_saikot1Base", QVariant());
    w->setProperty("_saikot1Applied", QVariant());
    // Drop explicit flags on originally inherited roles. Keep all other
    // resolve bits as the application left them, including cleared roles.
    const auto mask = restored.resolveMask();
    if (!mask) return;
    const auto flags = (current.resolveMask() & ~mask) | (original.resolveMask() & mask);
    current = restored.resolve(current);
    current.setResolveMask(flags);
    w->setPalette(current);
}
}
