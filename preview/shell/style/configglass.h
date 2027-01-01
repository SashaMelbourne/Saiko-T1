// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <KWindowEffects>
#include <QColor>
#include <QHash>
#include <QMetaProperty>
#include <QPointer>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QTimer>

namespace {
// Plasma's AppletConfiguration and embedded KCM pages use the same
// Kirigami layers. Keep exactly one chrome tint, including on renderers
// that composite the sidebar as an independent texture.
class ConfigGlass final : public QObject
{
    struct Paint {
        QColor original;
        QColor applied;
        QVariant radius;
        QVariant border;
        QVariant opacity;
        bool striped;
        QVariant borderWidth;
        QVariant shadowSize;
    };
    QHash<QQuickItem *, Paint> items;
    QQuickWindow *const window;
    const QPointer<QQuickWidget> embedded;
    bool raisedSidebar = false;
    QColor clearColor;
    QTimer pending;
    bool blurred = false;
    bool restoring = false;
    int layer = theme::layer;

    static QColor ink(int alpha)
    {
        return QColor(theme::ink, theme::ink, theme::ink, alpha);
    }

    // QML appends a different number to each generated component name.
    static bool component(QQuickItem *item, QByteArrayView prefix)
    {
        for (auto *m = item ? item->metaObject() : nullptr; m; m = m->superClass())
            if (QByteArrayView(m->className()).startsWith(prefix)) return true;
        return false;
    }

    static bool named(QQuickItem *item, const char *id)
    {
        const auto *context = qmlContext(item);
        return context && context->nameForObject(item) == QLatin1StringView(id);
    }

    static bool header(QQuickItem *item)
    {
        return component(item, "ToolBarPageHeader_QMLTYPE_")
            || component(item, "PageRowGlobalToolBarUI_QMLTYPE_")
            || component(item, "AbstractApplicationHeader_QMLTYPE_");
    }

    static bool tabHeader(QQuickItem *column)
    {
        // SimpleKCM places a separator under the row. Kirigami puts the
        // other one in the toolbar background belonging to the same page.
        if (column && named(column, "background") && column->parentItem()) {
            auto *bar = column->parentItem()->parentItem();
            if (!component(bar, "ToolBarPageHeader_QMLTYPE_")) return false;
            auto *page = bar->property("page").value<QObject *>();
            column = page ? page->property("header").value<QQuickItem *>() : nullptr;
        }
        if (!column || !column->inherits("QQuickColumn") || !named(column, "header")) return false;
        for (auto *child : column->childItems()) {
            auto *content = child->property("contentItem").value<QObject *>();
            if (content && content->inherits("QQuickTabBar")) return true;
        }
        return false;
    }

    void remember(QQuickItem *item, Paint paint = {})
    {
        if (!items.contains(item))
            connect(item, &QObject::destroyed, this, [this, item] { items.remove(item); });
        items.insert(item, paint);
    }

    void paint(QQuickItem *item, const QColor &original, const QColor &color)
    {
        if (original == color) return;
        // Kirigami re-evaluates the background bindings after activating
        // a page, sometimes well after childrenChanged (display detection,
        // page transitions and focus changes). Observe just the surfaces
        // we changed and coalesce the next layout pass.
        if (!items.value(item).applied.isValid()) {
            const auto *meta = item->metaObject();
            const int index = meta->indexOfProperty("color");
            if (index >= 0 && meta->property(index).hasNotifySignal()) {
                QMetaObject::connect(item, meta->property(index).notifySignal(), this, [this, item] {
                    if (restoring) return;
                    const auto current = item->property("color").value<QColor>();
                    if (current.alpha() == 255 && current != items.value(item).applied)
                        pending.start(0);
                });
            }
        }
        auto state = items.value(item);
        state.original = original;
        state.applied = color;
        remember(item, state);
        // Write the C++ property, keeping bindings and all child opacities.
        item->setProperty("color", color);
    }

    // A QQC2 menu is inside the window. The full window blur cannot blur
    // the text *inside* the same scene, so give these menus a denser tint.
    void menuSurface(QQuickItem *bg, bool row)
    {
        if (!bg || items.contains(bg)) return;
        auto *border = bg->property("border").value<QObject *>();
        if (!border || !(row ? bg->inherits("QQuickRectangle") : bg->inherits("ShadowedRectangle"))) return;
        const auto color = bg->property("color").value<QColor>();
        const auto applied = row ? ink(theme::layer)
                                 : QColor(theme::popup, theme::popup, theme::popup, theme::embedded);
        remember(bg, {color, applied, bg->property("radius"), border->property("color")});
        bg->setProperty("radius", row ? theme::radius : theme::menuRadius);
        border->setProperty("color", ink(row ? 0 : theme::divider));
        bg->setProperty("color", applied);
        if (row) {
            // The desktop menu's binding also runs on press and release.
            auto *control = bg->parentItem();
            if (!control) return;
            const auto *meta = control->metaObject();
            const int index = meta->indexOfProperty("pressed");
            if (index >= 0 && meta->property(index).hasNotifySignal()) {
                QPointer<QQuickItem> owner(control);
                QMetaObject::connect(control, meta->property(index).notifySignal(), this, [this, owner] {
                    if (restoring || !owner) return;
                    auto *item = owner->property("background").value<QQuickItem *>();
                    auto found = items.find(item);
                    if (!item || found == items.end()) return;
                    found->applied = ink(owner->property("pressed").toBool() ? theme::field : theme::layer);
                    item->setProperty("color", found->applied);
                }, Qt::QueuedConnection);
            }
        }
    }

    void menus(QQuickItem *item)
    {
        if (item->inherits("QQuickMenuItem")) {
            menuSurface(item->property("background").value<QQuickItem *>(), true);
            return;
        }
        if (item->inherits("QQuickPopupItem")) {
            if (!item->parent() || !item->parent()->inherits("QQuickMenu")) return;
            menuSurface(item->property("background").value<QQuickItem *>(), false);
        }
        if (!items.contains(item) && (item->inherits("QQuickOverlay") || item->inherits("QQuickPopupItem")
            || (item->parentItem() && item->parentItem()->inherits("QQuickItemView")))) {
            remember(item);
            connect(item, &QQuickItem::childrenChanged, this, [this] { pending.start(0); });
        }
        for (auto *child : item->childItems()) menus(child);
    }

    void formCard(QQuickItem *item)
    {
        const auto color = item->property("color").value<QColor>();
        const auto original = QColor(theme::canvas, theme::canvas, theme::canvas);
        if (color != original && !(items.contains(item) && items.value(item).original == original
                                  && items.value(item).applied == color)) return;
        // A form already sits on window glass. Retain a light tint under
        // secondary text, without a second opaque sheet, rim and shadow.
        // The GL-backed QQuickWidget adds the texture alpha to the
        // backing store. Software and standalone scenes use source-over.
        const bool texture = embedded && window->rendererInterface()->graphicsApi() != QSGRendererInterface::Software;
        const int tint = 255 - theme::ink;
        const int alpha = texture ? qMin(theme::hover, layer) : qMin(layer, theme::ink ? 61 : 36);
        const QColor wash(tint, tint, tint, alpha);
        if (color == wash) return;
        paint(item, original, wash);
        auto &state = items[item];
        if (auto *border = item->property("border").value<QObject *>()) {
            if (!state.borderWidth.isValid()) state.borderWidth = border->property("width");
            border->setProperty("width", 0);
        }
        if (auto *shadow = item->property("shadow").value<QObject *>()) {
            if (!state.shadowSize.isValid()) state.shadowSize = shadow->property("size");
            shadow->setProperty("size", 0);
        }
    }

    void switchTrack(QQuickItem *control)
    {
        auto *indicator = control->property("indicator").value<QQuickItem *>();
        if (!component(indicator, "SwitchIndicator_QMLTYPE_")) return;
        // Leave the accent layer, focus border and handle animation intact.
        for (auto *item : indicator->childItems()) {
            if (!named(item, "inactive") && !named(item, "handle")) continue;
            const auto color = item->property("color").value<QColor>();
            if (color.alpha() == 255 && color.red() == color.green() && color.red() == color.blue()
                && qAbs(color.red() - theme::surface) < 36)
                paint(item, color, ink(named(item, "handle") ? 240 : 38));
        }
    }

    void listChrome(QQuickItem *content)
    {
        // Only the visible section headings and effect descriptions.
        // Never walk into preview tiles or change a disabled label.
        for (auto *section : content->childItems()) {
            const bool effect = component(section, "Effect_QMLTYPE_");
            if (!effect && !component(section, "ListSectionHeader_QMLTYPE_")) continue;
            for (auto *row : section->childItems()) {
                for (auto *child : row->childItems()) {
                    if (effect && child->inherits("QQuickColumnLayout")) {
                        for (auto *label : child->childItems()) {
                            if (!component(label, "Label_QMLTYPE_") || !label->isEnabled()
                                || !qFuzzyCompare(label->opacity(), .6)) continue;
                            remember(label, {.opacity = label->opacity()});
                            label->setOpacity(1);
                        }
                    } else if (component(child, "Heading_QMLTYPE_") && qFuzzyCompare(child->opacity(), .75)) {
                        remember(child, {.opacity = child->opacity()});
                        child->setOpacity(1);
                    } else if (component(child, "Separator_QMLTYPE_")) {
                        const auto color = child->property("color").value<QColor>();
                        if (color.alpha() == 255) paint(child, color, Qt::transparent);
                    }
                }
            }
        }
    }

    void tableHeader(QQuickItem *item)
    {
        auto *content = item->property("contentItem").value<QQuickItem *>();
        if (!content) return;
        if (!items.contains(content)) {
            remember(content);
            connect(content, &QQuickItem::childrenChanged, this, [this] { pending.start(0); });
        }
        for (auto *cell : content->childItems()) {
            if (!component(cell, "HeaderDelegate_QMLTYPE_")) continue;
            auto *bg = cell->property("background").value<QQuickItem *>();
            if (!bg) continue;
            const auto color = bg->property("color").value<QColor>();
            if (color.alpha() == 255 && color.red() == color.green() && color.red() == color.blue())
                paint(bg, color, Qt::transparent);
            for (auto *line : bg->childItems())
                if (component(line, "Separator_QMLTYPE_"))
                    paint(line, line->property("color").value<QColor>(), Qt::transparent);
        }
    }

    void listHeader(QQuickItem *view, QQuickItem *head, QQuickItem *root)
    {
        if (head->inherits("QQuickHorizontalHeaderView")) {
            tableHeader(head);
            return;
        }
        if (!component(head, "InlineViewHeader_QMLTYPE_")) return;
        // A pinned header can cover scrolling rows. Put its original
        // backing back if adding entries or resizing makes them overlap.
        if (view->property("headerPositioning").toInt()) {
            if (!items.contains(head)) {
                remember(head);
                connect(view, &QQuickItem::heightChanged, this, [this] { pending.start(0); });
                if (auto *content = view->property("contentItem").value<QQuickItem *>())
                    connect(content, &QQuickItem::heightChanged, this, [this] { pending.start(0); });
            }
            if (view->property("contentHeight").toReal() > view->height() - head->height()) {
                auto *bg = head->property("background").value<QQuickItem *>();
                const auto state = items.value(bg);
                if (bg && state.original.isValid() && bg->property("color").value<QColor>() == state.applied)
                    bg->setProperty("color", state.original);
                return;
            }
        }
        visit(head, root);
    }

    void visit(QQuickItem *item, QQuickItem *root)
    {
        auto *parent = item->parentItem();
        const QByteArrayView type(item->metaObject()->className());
        if (component(item, "FormCardBackground_QMLTYPE_")) {
            formCard(item);
            return;
        }
        if (item->inherits("QQuickSwitch")) switchTrack(item);
        if (component(item, "FormSwitchDelegate_QMLTYPE_")) {
            for (auto *control : item->findChildren<QQuickItem *>())
                if (control->inherits("QQuickSwitch") && named(control, "switchItem")) switchTrack(control);
        }
        // Kirigami Addons list tables paint alternate rows with their own
        // rectangles, bypassing QStyle. Use the table's built-in switch.
        const bool table = component(item, "AbstractTable_QMLTYPE_");
        if (table || item->inherits("QQuickTableView")) {
            if (item->property("alternatingRows").toBool() && !items.contains(item)) {
                remember(item, {.striped = true});
                item->setProperty("alternatingRows", false);
            }
            if (item->inherits("QQuickHorizontalHeaderView")) tableHeader(item);
            if (!table) return;
        }
        // A 75% heading falls below 3:1 on white behind dark glass. The
        // section already uses bold text. Keep its foreground fully legible.
        if (item->inherits("QQuickListView")) {
            if (auto *head = item->property("headerItem").value<QQuickItem *>()) listHeader(item, head, root);
            if (!named(item, "categoryView") && !named(item, "effectsList") && !named(item, "components")) return;
            auto *content = item->property("contentItem").value<QQuickItem *>();
            if (!content) return;
            if (!items.contains(content)) {
                remember(content);
                connect(content, &QQuickItem::childrenChanged, this, [this] {
                    if (!restoring) pending.start(0);
                });
            }
            listChrome(content);
            return;
        }
        // Do not descend into delegates, previews, popups or editable fields.
        if (item->inherits("QQuickItemView") || item->inherits("QQuickAbstractButton")
            || item->inherits("QQuickPopupItem") || item->inherits("QQuickOverlay")) return;

        // Watch only structural loaders and stacks. Changes inside a gallery
        // or a scroll animation should not trigger another tree walk.
        if (!items.contains(item) && (item == root || item->inherits("QQuickLoader")
            || item->inherits("QQuickStackView") || type == "ContentItem"
            || item->inherits("QQuickPage"))) {
            remember(item);
            connect(item, &QQuickItem::childrenChanged, this, [this] { pending.start(0); });
        }

        if (type.startsWith("Separator_QMLTYPE_")) {
            const auto color = item->property("color").value<QColor>();
            if (color.alpha() == 255 && color.red() == color.green() && color.red() == color.blue()
                && qAbs(color.red() - theme::surface) < 48)
                paint(item, color, ink(parent == root || header(parent) || tabHeader(parent) ? 0 : theme::divider));
        } else if (item != root && (item->inherits("QQuickRectangle") || component(item, "ApplicationItem_QMLTYPE_"))) {
            const auto color = item->property("color").value<QColor>();
            const int gray = color.red();
            if (color.isValid() && color.alpha() == 255 && gray == color.green() && gray == color.blue()) {
                const bool background = parent->property("background").value<QObject *>() == item;
                // Inactive headers and sidebars use an alternate neutral
                // palette. Their colour changes again on activation.
                const int tolerance = embedded ? 16 : 1;
                if (qAbs(gray - theme::surface) <= tolerance && ((parent == root && named(item, "app"))
                    || (embedded && parent == root && item->width() <= 1 && named(root, "root"))
                    || (background && (parent->inherits("QQuickPage") || component(parent, "PageRow_QMLTYPE_")))
                    || (named(item, "background") && header(parent->parentItem())))) {
                    paint(item, color, Qt::transparent);
                } else if (gray == theme::canvas && background && named(parent, "categoriesScroll")) {
                    paint(item, color, Qt::transparent);
                } else if (embedded && background && qAbs(gray - theme::canvas) <= 16
                           && (component(parent, "CategoriesPage_QMLTYPE_")
                               || component(parent, "SubCategoryPage_QMLTYPE_"))) {
                    paint(item, color, Qt::transparent);
                } else if (embedded && qAbs(gray - theme::surface) <= tolerance
                           && ((named(item, "screenContainer") && parent->inherits("QQuickColumnLayout"))
                               || (background && component(parent, "ScreenView_QMLTYPE_")))) {
                    // Clear the layout canvas without hiding the displays.
                    paint(item, color, Qt::transparent);
                } else if (embedded && component(parent, "Output_QMLTYPE_") && named(item, "outline")
                           && qAbs(gray - theme::surface) <= tolerance) {
                    // Keep the output number, selected edge and primary
                    // marker solid. Only the screen interior is glass.
                    paint(item, color, controlWash(theme::selected));
                } else if (background && component(parent, "InlineViewHeader_QMLTYPE_")
                           && qAbs(gray - theme::surface) <= 6) {
                    paint(item, color, Qt::transparent);
                } else if (embedded && gray == theme::canvas && component(parent->parentItem(), "AbstractKCM_QMLTYPE_")
                           && parent->parentItem()->property("contentItem").value<QObject *>() == parent
                           && item->size() == parent->size()) {
                    // AbstractKCM adds a second, full-size view rectangle.
                    paint(item, color, Qt::transparent);
                } else if (gray == theme::canvas && component(parent->parentItem(), "ThumbnailsComponent_QMLTYPE_")) {
                    paint(item, color, Qt::transparent);
                }
            }
        }
        for (auto *child : item->childItems()) visit(child, root);
    }

    void sync()
    {
        if (!embedded && (!window->isVisible() || !window->color().isValid() || window->color().alpha() != 0
            || window->format().alphaBufferSize() <= 0)) return;
        for (auto *root : window->contentItem()->childItems()) {
            if (root->inherits("QQuickOverlay")) {
                menus(root);
                continue;
            }
            if (embedded) {
                // System Settings has two independent scenes, the sidebar
                // and the module. Never touch a preview's own Quick scene.
                QQuickItem *app = nullptr;
                if (component(root, "ApplicationItem_QMLTYPE_")) {
                    app = root;
                } else if (named(root, "root")) {
                    for (auto *child : root->childItems())
                        if (component(child, "SideBarItem_QMLTYPE_")) app = child;
                }
                if (!app) continue;
                const auto color = app->property("color").value<QColor>();
                if (!(color.alpha() == 255 && color.red() == color.green() && color.red() == color.blue()
                      && qAbs(color.red() - theme::surface) <= 16)
                    && !(items.contains(app) && color == items.value(app).applied)) continue;
                // This sidebar has a dedicated, non-overlapping widget.
                // Compose its texture over the host to keep the base tint
                // across fractional pixel boundaries. Leave module stacking
                // alone so QWidget overlays can still cover those pages.
                if (app != root && window->rendererInterface()->graphicsApi() != QSGRendererInterface::Software
                    && !embedded->testAttribute(Qt::WA_AlwaysStackOnTop)) {
                    raisedSidebar = true;
                    embedded->setAttribute(Qt::WA_AlwaysStackOnTop);
                    embedded->window()->update();
                }
                if (!clearColor.isValid()) clearColor = window->color();
                if (window->color().alpha() != 0) window->setColor(Qt::transparent);
                visit(root, root);
                const int paper = 255 - theme::ink;
                paint(app, color, QColor(paper, paper, paper, theme::sidebar));
                continue;
            }
            if (!component(root, "AppletConfiguration_QMLTYPE_")) continue;
            const auto original = root->property("color").value<QColor>();
            const QColor surface(theme::surface, theme::surface, theme::surface);
            const QColor glass(theme::surface, theme::surface, theme::surface, theme::alpha);
            if (original != surface && original != glass) continue;
            if (!blurred) {
                KWindowEffects::enableBlurBehind(window, true);
                blurred = true;
            }
            visit(root, root);
            paint(root, original, glass);
        }
    }

public:
    explicit ConfigGlass(QQuickWindow *w, QQuickWidget *widget) : QObject(w), window(w), embedded(widget)
    {
        pending.setSingleShot(true);
        connect(&pending, &QTimer::timeout, this, &ConfigGlass::sync);
        connect(window->contentItem(), &QQuickItem::childrenChanged, this, [this] { pending.start(0); });
    }

    void show()
    {
        blurred = false;
        sync();
        pending.start(0);
    }

    void setLayer(int value)
    {
        if (layer == value) return;
        layer = value;
        pending.start(0);
    }

    void detach()
    {
        restoring = true;
        pending.stop();
        if (raisedSidebar && embedded) {
            embedded->setAttribute(Qt::WA_AlwaysStackOnTop, false);
            embedded->window()->update();
        }
        if (clearColor.isValid() && window->color() == Qt::transparent) window->setColor(clearColor);
        if (blurred && window->handle()) KWindowEffects::enableBlurBehind(window, false);
        for (auto it = items.cbegin(); it != items.cend(); ++it) {
            if (it->striped && !it.key()->property("alternatingRows").toBool())
                it.key()->setProperty("alternatingRows", true);
            if (it->opacity.isValid() && qFuzzyCompare(it.key()->opacity(), 1.))
                it.key()->setOpacity(it->opacity.toReal());
            if (it->borderWidth.isValid()) {
                if (auto *border = it.key()->property("border").value<QObject *>(); border && !border->property("width").toReal())
                    border->setProperty("width", it->borderWidth);
            }
            if (it->shadowSize.isValid()) {
                if (auto *shadow = it.key()->property("shadow").value<QObject *>(); shadow && !shadow->property("size").toReal())
                    shadow->setProperty("size", it->shadowSize);
            }
            if (it->radius.isValid()) {
                it.key()->setProperty("radius", it->radius);
                if (auto *border = it.key()->property("border").value<QObject *>())
                    border->setProperty("color", it->border);
            }
            if (it->original.isValid() && it.key()->property("color").value<QColor>() == it->applied)
                it.key()->setProperty("color", it->original);
        }
    }
};
}
