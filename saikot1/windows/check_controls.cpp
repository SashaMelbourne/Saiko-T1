// SPDX-License-Identifier: GPL-2.0-or-later
// Request native style passes without requiring a running desktop or portal.
#include <QApplication>
#include <QCalendarWidget>
#include <QDateEdit>
#include <QDialog>
#include <QDockWidget>
#include <QGraphicsView>
#include <QListWidget>
#include <QMainWindow>
#include <QTreeWidget>
#include <QHeaderView>
#include <QPlainTextEdit>
#include <QTabWidget>
#include <QPainter>
#include <QPushButton>
#include <QQuickItem>
#include <QQuickWindow>
#include <QScrollBar>
#include <QStyleFactory>
#include <QStyleOption>
#include <QTest>
#include <QTextCharFormat>
#include <QVBoxLayout>
#include <cmath>

namespace PlasmaQuick { class ConfigView : public QQuickWindow { Q_OBJECT }; }
class KQuickStyleItem : public QQuickItem { Q_OBJECT };
class KMainWindow : public QMainWindow { Q_OBJECT };
class KItemListContainerViewport : public QGraphicsView { Q_OBJECT };
class KDEPlatformFileDialog : public QDialog { Q_OBJECT };
class KFileFilterCombo : public QWidget { Q_OBJECT public: using QWidget::QWidget; };

static void checkGlass(bool light)
{
    const QColor base(light ? "#fafafa" : "#1b1b1b");
    const QColor custom("#9b5525"), chrome("#853728");
    KMainWindow main;
    auto palette = main.palette();
    palette.setColor(QPalette::Base, base);
    main.setPalette(palette);
    auto *content = new QWidget;
    auto *layout = new QVBoxLayout(content);
    QDateEdit edit(QDate(2026, 1, 16));
    edit.setCalendarPopup(true);
    QTreeWidget tree;
    QListWidget list;
    KItemListContainerViewport files;
    layout->addWidget(&edit);
    layout->addWidget(&tree);
    layout->addWidget(&list);
    layout->addWidget(&files);
    main.setCentralWidget(content);
    main.resize(460, 450);
    main.show();
    QApplication::processEvents();

    const auto openCalendar = [](QDateEdit &field) {
        QTest::mouseClick(&field, Qt::LeftButton, Qt::NoModifier, QPoint(field.width() - 13, field.height()/2));
        QApplication::processEvents();
        auto *popup = field.calendarWidget()->window();
        if (!popup->isVisible() || popup->windowType() != Qt::Popup) qFatal("date picker not opened");
        return popup;
    };
    auto *popup = openCalendar(edit);
    auto *view = edit.calendarWidget()->findChild<QAbstractItemView *>("qt_calendar_calendarview");
    if (!view) qFatal("calendar view missing");
    const auto checkPopup = [&] {
        const auto image = popup->grab().toImage();
        for (auto point : {image.rect().topLeft(), image.rect().topRight(),
                           image.rect().bottomLeft(), image.rect().bottomRight()})
            if (qAlpha(image.pixel(point))) qFatal("square calendar corner");
        int glass = 0;
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                if (qAlpha(image.pixel(x,y)) == (light ? 199 : 191)) ++glass;
        if (glass * 4 < image.width() * image.height() * 3) qFatal("opaque calendar or double fill");
        const auto ink = edit.calendarWidget()->weekdayTextFormat(Qt::Saturday).foreground().color();
        const auto luminance = [](QColor c) {
            auto channel = [](qreal v) { return v <= .04045 ? v/12.92 : std::pow((v+.055)/1.055, 2.4); };
            return .05 + .2126 * channel(c.redF()) + .7152 * channel(c.greenF()) + .0722 * channel(c.blueF());
        };
        const auto foreground = luminance(ink);
        for (int gray : {light ? 193 : 83, light ? 218 : 54}) {
            const auto backdrop = luminance(QColor(gray, gray, gray));
            if (qMax(foreground, backdrop) / qMin(foreground, backdrop) < 4.5)
                qFatal("insufficient weekend contrast");
        }
    };
    checkPopup();
    QTest::keyClick(view, Qt::Key_Right);
    QTest::keyClick(view, Qt::Key_Escape);
    if (popup->isVisible()) qFatal("Escape did not close the calendar");
    openCalendar(edit);
    const auto next = edit.calendarWidget()->selectedDate().addMonths(1);
    QTest::keyClick(view, Qt::Key_PageDown);
    checkPopup();
    QTest::keyClick(view, Qt::Key_Return);
    if (popup->isVisible() || edit.date() != next) qFatal("date selection broken");
    QTextCharFormat sunday;
    sunday.setForeground(custom);
    edit.calendarWidget()->setWeekdayTextFormat(Qt::Sunday, sunday);

    QDateEdit styled;
    styled.setCalendarPopup(true);
    auto *customCalendar = new QCalendarWidget;
    auto colors = customCalendar->palette();
    colors.setColor(QPalette::Base, custom);
    customCalendar->setPalette(colors);
    styled.setCalendarWidget(customCalendar);
    styled.show();
    auto *other = openCalendar(styled);
    if (customCalendar->palette().base().color() != custom || !customCalendar->autoFillBackground()
        || other->testAttribute(Qt::WA_TranslucentBackground)) qFatal("custom calendar changed");
    other->hide();
    QCalendarWidget standalone;
    standalone.show();
    if (!standalone.autoFillBackground()) qFatal("standalone calendar changed");

    for (QAbstractItemView *item : {static_cast<QAbstractItemView *>(&tree), static_cast<QAbstractItemView *>(&list)}) {
        auto *vp = item->viewport();
        if (vp->autoFillBackground()) qFatal("opaque stock view");
        auto p = item->palette();
        p.setColor(QPalette::Base, custom);
        item->setPalette(p);
        QApplication::processEvents();
        if (!vp->autoFillBackground() || vp->grab().toImage().pixelColor(8, 8) != custom)
            qFatal("custom view background lost after Show");
    }
    if (files.palette().alternateBase().color().alpha()) qFatal("duplicate Dolphin row backing");
    auto scene = files.palette();
    scene.setColor(QPalette::AlternateBase, custom);
    files.setPalette(scene);
    if (files.palette().alternateBase().color() != custom) qFatal("custom Dolphin row overwritten");
    auto active = main.palette();
    active.setColor(QPalette::Active, QPalette::Window, chrome);
    active.setColor(QPalette::Link, custom);
    main.setPalette(active);
    if (!QApplication::setStyle("Breeze")) qFatal("missing Breeze");
    QApplication::processEvents();
    const auto after = main.palette();
    if (after.color(QPalette::Active, QPalette::Window) != chrome || after.link().color() != custom
        || after.isBrushSet(QPalette::Inactive, QPalette::Window)
        || files.palette().alternateBase().color() != custom
        || edit.calendarWidget()->weekdayTextFormat(Qt::Saturday).foreground().color() != Qt::red
        || edit.calendarWidget()->weekdayTextFormat(Qt::Sunday) != sunday
        || edit.calendarWidget()->palette().base().color() != base
        || !edit.calendarWidget()->autoFillBackground()) qFatal("lost palette changes on style switch");
}

// Exercise the real slider layout even when the Saiko T1 Union CSS is absent.
class TestScrollBar : public QScrollBar
{
public:
    using QScrollBar::QScrollBar;
    void check(bool light)
    {
        const bool vertical = orientation() == Qt::Vertical;
        resize(vertical ? QSize(sizeHint().width(), 240) : QSize(240, sizeHint().height()));
        setPageStep(50);
        show();
        QApplication::processEvents();
        for (int end : {0, 100, 0, 1}) {
            setRange(0, end);
            setValue(end / 2);
            QStyleOptionSlider o;
            initStyleOption(&o);
            o.subControls = QStyle::SC_All;
            o.palette.setColor(QPalette::WindowText, light ? Qt::black : Qt::white);
            const auto thumb = style()->subControlRect(QStyle::CC_ScrollBar, &o, QStyle::SC_ScrollBarSlider, this);
            if (end && thumb.isEmpty()) qFatal("empty scrollbar thumb");
            for (qreal dpr : {1., 1.25, 1.5, 1.75, 2.}) {
                const auto checkPaint = [&](QStyle::State state, int alpha) {
                    o.state = state | (vertical ? QStyle::State_None : QStyle::State_Horizontal);
                    o.activeSubControls = QStyle::SC_ScrollBarSlider;
                    QImage img(size() * dpr, QImage::Format_ARGB32_Premultiplied);
                    img.setDevicePixelRatio(dpr);
                    img.fill(Qt::transparent);
                    QPainter p(&img);
                    style()->drawComplexControl(QStyle::CC_ScrollBar, &o, &p, this);
                    p.end();
                    if (!end) {
                        for (int y = 0; y < img.height(); ++y)
                            for (int x = 0; x < img.width(); ++x)
                                if (qAlpha(img.pixel(x, y))) qFatal("visible scrollbar without range");
                        return;
                    }
                    const auto fill = img.pixelColor(thumb.center() * dpr);
                    if (fill.alpha() != alpha || fill.red() != (light ? 0 : 255))
                        qFatal("scrollbar fill at %.2f: %s", dpr, qPrintable(fill.name(QColor::HexArgb)));
                    for (int i = 0; i < (vertical ? img.height() : img.width()); ++i)
                        if (qAlpha(vertical ? img.pixel(0, i) : img.pixel(i, 0)))
                            qFatal("scrollbar separator at %.2f", dpr);
                };
                checkPaint(QStyle::State_Enabled, 56);
                checkPaint(QStyle::State_Enabled | QStyle::State_MouseOver, 102);
                checkPaint(QStyle::State_Enabled | QStyle::State_Sunken, 102);
                checkPaint(QStyle::State_MouseOver, 28);
            }
        }
    }
};

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    const bool light = QByteArray(argv[1]).endsWith("Light");
    app.setApplicationName(argc > 2 ? QString::fromLocal8Bit(argv[2]) : QStringLiteral("systemsettings"));
    auto *style = QStyleFactory::create(QString::fromLocal8Bit(argv[1]));
    if (!style) return 2;
    app.setStyle(style);
    if (app.applicationName() == "saikot1-glass-test") {
        checkGlass(light);
        return 0;
    }
    for (auto orientation : {Qt::Vertical, Qt::Horizontal}) TestScrollBar(orientation).check(light);
    if (argc > 2) return 0;
    // A native handle can be requested while the shell is still assembling
    // docks and tabs. A later WA_TranslucentBackground would be too late.
    {
        KMainWindow main;
        auto palette = main.palette();
        const int base = light ? 250 : 27;
        const int button = light ? 245 : 32;
        palette.setColor(QPalette::Base, QColor(base, base, base));
        palette.setColor(QPalette::Button, QColor(button, button, button));
        main.setPalette(palette);
        auto *dock = new QDockWidget("Data", &main);
        auto *tree = new QTreeWidget;
        dock->setWidget(tree);
        main.addDockWidget(Qt::LeftDockWidgetArea, dock);
        auto *tabs = new QTabWidget;
        auto *editor = new QPlainTextEdit;
        tabs->addTab(editor, "Text");
        main.setCentralWidget(tabs);
        auto *custom = new QTreeWidget;
        auto customPalette = palette;
        customPalette.setColor(QPalette::Base, QColor(55, 80, 105));
        custom->setPalette(customPalette);
        tabs->addTab(custom, "Custom");
        if (!main.testAttribute(Qt::WA_TranslucentBackground)) qFatal("late glass setup");
        main.winId();
        main.show();
        app.processEvents();
        if (tree->viewport()->autoFillBackground() || tree->header()->viewport()->autoFillBackground())
            qFatal("opaque view or header in glass dock");
        if (!editor->viewport()->autoFillBackground()) qFatal("editor lost its canvas");
        tabs->setCurrentWidget(custom);
        app.processEvents();
        if (!custom->viewport()->autoFillBackground()) qFatal("custom palette overwritten");
        style->unpolish(tree->viewport());
        if (!tree->viewport()->autoFillBackground()) qFatal("viewport not restored");
    }
    PlasmaQuick::ConfigView config;
    config.resize(400, 200);
    KQuickStyleItem item;
    item.setParentItem(config.contentItem());
    config.show();
    app.processEvents();
    KDEPlatformFileDialog dialog;
    KFileFilterCombo filter(&dialog);
    QPushButton push(&dialog);
    using S = QStyle;
    constexpr QRect rect(0, 0, 164, 36);
    const auto normal = S::State_Enabled | S::State_Active;
    for (qreal dpr : {1., 1.25, 1.5, 2.}) {
        enum Control { Combo, File, Button, Spin };
        const auto paint = [&](Control control, S::State flags, S::SubControl step = S::SC_None) {
            QImage img(rect.size() * dpr, QImage::Format_ARGB32_Premultiplied);
            img.setDevicePixelRatio(dpr);
            img.fill(Qt::transparent);
            QPainter p(&img);
            if (control == Button) {
                QStyleOptionButton b;
                b.styleObject = &push;
                b.rect = rect;
                b.state = flags;
                style->drawControl(S::CE_PushButton, &b, &p, &push);
            } else if (control == Spin) {
                QStyleOptionSpinBox b;
                b.styleObject = &item;
                b.rect = rect;
                b.state = flags;
                b.stepEnabled = QAbstractSpinBox::StepUpEnabled | QAbstractSpinBox::StepDownEnabled;
                b.activeSubControls = step;
                style->drawComplexControl(S::CC_SpinBox, &b, &p);
            } else {
                QStyleOptionComboBox b;
                b.styleObject = &item;
                b.rect = rect;
                b.state = flags;
                style->drawComplexControl(S::CC_ComboBox, &b, &p, control == File ? &filter : nullptr);
            }
            p.end();
            return img;
        };
        for (auto control : {Combo, File, Button, Spin}) {
            const auto edge = [&](S::State flags) {
                const auto img = paint(control, flags);
                return img.pixelColor(img.width()/2, 0).alpha();
            };
            const auto pointer = normal | S::State_HasFocus;
            const auto keyboard = pointer | S::State_KeyboardFocusChange;
            if (!(edge(pointer) < edge(keyboard) && edge(keyboard) <= 144
                  && edge(keyboard & ~S::State_Enabled) < edge(normal)))
                qFatal("focus mismatch for %s control %d at %.2f", argv[1], control, dpr);
        }
        const auto hover = normal | S::State_MouseOver;
        const auto file = paint(File, hover);
        for (int y = 0; y < file.height(); ++y)
            for (int x = file.width()*3/4; x < file.width(); ++x)
                if (!qIsGray(file.pixel(x,y))) qFatal("coloured file filter arrow");
        if (paint(Spin, hover, S::SC_SpinBoxUp) == paint(Spin, hover, S::SC_SpinBoxDown))
            qFatal("missing individual spin hover");
        if (paint(Spin, hover & ~S::State_Enabled, S::SC_SpinBoxUp)
            != paint(Spin, hover & ~S::State_Enabled, S::SC_SpinBoxDown))
            qFatal("disabled spin hover");
        config.contentItem()->setProperty("visualFocus", true);
        if (paint(Combo, normal | S::State_HasFocus) == paint(Combo, normal))
            qFatal("keyboard navigation without a visible focus cue");
        config.contentItem()->setProperty("visualFocus", false);
        if (paint(Combo, normal | S::State_HasFocus | S::State_KeyboardFocusChange) != paint(Combo, normal))
            qFatal("pointer focus overrides visualFocus");
        config.contentItem()->setProperty("visualFocus", QVariant());
    }
}

#include "check_controls.moc"
