// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <QDialog>
#include <QFileSystemModel>
#include <QSortFilterProxyModel>
#include <QListView>
#include <QStyledItemDelegate>
#include <QPushButton>
#include <QLabel>
#include <QStandardPaths>
#include <QPointer>
#include <QScrollBar>
#include <QSet>
#include <QKeyEvent>
#include <QShortcut>
#include <KWindowEffects>
#include "scroll.h"

// No directory enumeration or path persistence in the UI. Qt owns the model,
// explicit selection and local URL conversion. This dialog is save-only.
namespace PickerUI {
class Search final : public QSortFilterProxyModel {
    QString folder, phrase;

  public:
    using QSortFilterProxyModel::QSortFilterProxyModel;
    void search(QString dir, QString text) {
        beginFilterChange();
        folder = dir;
        phrase = text;
        endFilterChange(Direction::Rows);
    }
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override {
        const auto *fs = static_cast<QFileSystemModel *>(sourceModel());
        if (!parent.isValid() || phrase.isEmpty() || fs->filePath(parent) != folder)
            return true;
        return fs->fileName(fs->index(row, 0, parent)).contains(phrase, Qt::CaseInsensitive);
    }
};

class Item final : public QStyledItemDelegate {
  public:
    Theme &t;
    bool grid = true, keyboard = false;
    int width = 150;
    QHash<QString, QImage> icons;
    explicit Item(Theme &theme, QObject *parent) : QStyledItemDelegate(parent), t(theme) {
        for (auto id :
             {"places/folder", "mimetypes/text-plain", "mimetypes/image-png", "mimetypes/application-pdf"})
            icons[id] = QIcon::fromTheme(QString::fromLatin1(id).section('/', -1)).pixmap(128, 128).toImage();
    }
    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &) const override {
        return grid ? QSize(width, 132) : QSize(width, 44);
    }
    void paint(QPainter *p, const QStyleOptionViewItem &o, const QModelIndex &index) const override {
        const auto *proxy = static_cast<const Search *>(index.model());
        const auto *fs = static_cast<const QFileSystemModel *>(proxy->sourceModel());
        const auto file = fs->fileInfo(proxy->mapToSource(index));
        const auto id = file.isDir()             ? "places/folder"
                        : file.suffix() == "png" ? "mimetypes/image-png"
                        : file.suffix() == "pdf" ? "mimetypes/application-pdf"
                                                 : "mimetypes/text-plain";
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setRenderHint(QPainter::SmoothPixmapTransform);
        const auto r = QRectF(o.rect);
        const auto face = r.adjusted(3, 2, -3, -2);
        const bool selected = o.state & QStyle::State_Selected;
        if (selected || (o.state & QStyle::State_MouseOver))
            p->fillPath(SaikoCorners::outline(face, t.item), selected ? t.selected : t.over);
        if (keyboard && (o.state & QStyle::State_HasFocus)) {
            p->setPen(QPen(t.ink, 1.5));
            p->drawPath(SaikoCorners::outline(face.adjusted(1, 1, -1, -1), t.item));
        }
        const int edge = grid ? 87 : 30;
        const QRectF target(grid ? r.center().x() - edge / 2. : r.left() + 12,
                            grid ? r.top() + 10 : r.center().y() - edge / 2., edge, edge);
        p->drawImage(target, icons.value(id));
        p->setFont(t.role("navigation"));
        p->setPen(t.ink);
        const QRectF label =
            grid ? QRectF(r.left() + 6, r.top() + 99, r.width() - 12, 24) : r.adjusted(52, 0, -184, 0);
        const auto text = p->fontMetrics().elidedText(file.fileName(), Qt::ElideMiddle, label.width());
        p->drawText(label, (grid ? Qt::AlignHCenter : Qt::AlignLeft) | Qt::AlignVCenter, text);
        if (!grid) {
            p->setFont(t.role("caption"));
            p->setPen(t.sub);
            if (!file.isDir())
                p->drawText(r.adjusted(0, 0, -124, 0), Qt::AlignRight | Qt::AlignVCenter,
                            QLocale(QLocale::Russian).formattedDataSize(file.size()));
            p->drawText(r.adjusted(0, 0, -14, 0), Qt::AlignRight | Qt::AlignVCenter,
                        file.lastModified().toString("dd.MM.yyyy"));
        }
        p->restore();
    }
};

class Button final : public QPushButton {
    Theme &t;
    bool primary;
    QVariantAnimation animate;

  public:
    Button(QWidget *parent, Theme &theme, QString label, bool positive)
        : QPushButton(label, parent), t(theme), primary(positive) {
        setAutoDefault(false);
        setFont(t.role("action"));
        animate.setDuration(t.feedback);
        animate.setEasingCurve(QEasingCurve::OutCubic);
        connect(&animate, &QVariantAnimation::valueChanged, this, [this] { update(); });
    }
    void transition(bool on) {
        animate.stop();
        animate.setStartValue(animate.currentValue().toReal());
        animate.setEndValue(on ? 1. : 0.);
        animate.start();
    }
    void enterEvent(QEnterEvent *e) override {
        transition(true);
        QPushButton::enterEvent(e);
    }
    void leaveEvent(QEvent *e) override {
        transition(false);
        QPushButton::leaveEvent(e);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const auto role = t.tokens["button"]
                              .toObject()[!isEnabled() ? "disabled"
                                          : primary    ? "primary"
                                                       : "secondary"]
                              .toObject();
        const auto a = role["alpha"].toArray();
        const auto fill = alpha(QColor(role["paint"].toString()),
                                isDown() ? a[2].toDouble()
                                         : a[0].toDouble() + (a[1].toDouble() - a[0].toDouble()) *
                                                                 animate.currentValue().toReal());
        const auto ink = alpha(QColor(role["ink"].toString()), role["inkAlpha"].toDouble(1.));
        p.fillPath(SaikoCorners::outline(rect(), t.item), fill);
        p.setPen(ink);
        p.drawText(rect(), Qt::AlignCenter, text());
        if (hasFocus() && testAttribute(Qt::WA_KeyboardFocusChange)) {
            p.setPen(QPen(ink, 2));
            p.drawPath(SaikoCorners::outline(QRectF(rect()).adjusted(3, 3, -3, -3), qMax(1, t.item - 3)));
        }
    }
};
} // namespace PickerUI

class FocusPicker final : public QDialog {
    Theme t;
    Browser *owner;
    const QString origin;
    const QString home = QDir::homePath();
    using Paths = QStandardPaths;
    const QString downloads = Paths::writableLocation(Paths::DownloadLocation);
    struct Place {
        QString name, dir, symbol;
        Tool *button = nullptr;
    };
    QList<Place> places{
        {"Домашняя папка", home, "go-home"},
        {"Рабочий стол", Paths::writableLocation(Paths::DesktopLocation), "../places/user-desktop-symbolic"},
        {"Документы", Paths::writableLocation(Paths::DocumentsLocation),
         "../places/folder-documents-symbolic"},
        {"Загрузки", downloads, "../places/folder-downloads-symbolic"},
        {"Изображения", Paths::writableLocation(Paths::PicturesLocation),
         "../places/folder-pictures-symbolic"},
        {"Музыка", Paths::writableLocation(Paths::MusicLocation), "../places/folder-music-symbolic"},
        {"Видео", Paths::writableLocation(Paths::MoviesLocation), "../places/folder-videos-symbolic"}};
    QString dir;
    QStringList past, next;
    QFileSystemModel files;
    PickerUI::Search proxy;
    QListView list{this};
    PickerUI::Item item;
    Tool *prev, *ahead, *layout, *closeButton, *heading;
    QLineEdit search{this}, location{this};
    QLabel empty{this}, status{this}, recipient{this};
    PickerUI::Button acceptButton, cancelButton;
    QList<QUrl> picked;
    QRect canvas;
    bool glass = false;
    const int side = 220;
    using Reservation = FocusDownloadDetail::Reservation;
    std::shared_ptr<Reservation> authorized;
    QPointer<QMessageBox> question;
    QLineEdit filename{this};
    bool withdrawn = false;
    QString problem;

    void selectStem() {
        filename.setFocus(Qt::ShortcutFocusReason);
        const auto dot = filename.text().lastIndexOf('.');
        if (dot > 0)
            filename.setSelection(0, dot);
        else
            filename.selectAll();
    }
    void updateName() {
        const auto name = filename.text();
        const auto valid = FocusDownloadDetail::acceptableName(name);
        QString error = problem;
        if (!valid)
            error =
                name.isEmpty() ? QStringLiteral("Укажите имя файла") : QStringLiteral("Проверьте имя файла");
        acceptButton.setEnabled(!withdrawn && !dir.isEmpty() && location.isHidden() && valid &&
                                problem.isEmpty());
        filename.setAccessibleDescription(error);
        // A short, high-contrast label stays next to the file name. Preserve
        // the complete reason for assistive technology even at minimum width.
        const auto message = error;
        const bool display = location.isHidden() && !error.isEmpty();
        const int room = status.fontMetrics().horizontalAdvance(message) + 24;
        const bool inlineError = display && filename.width() > room + 110;
        const QMargins inset(12, 0, inlineError ? room + 18 : 10, 0);
        if (filename.textMargins() != inset)
            filename.setTextMargins(inset);
        if (display) {
            if (inlineError)
                status.setGeometry(filename.geometry().right() - room - 10, filename.y(), room,
                                   filename.height());
            else
                status.setGeometry(side + 164, 9, width() - side - 410, 32);
            status.setText(status.fontMetrics().elidedText(message, Qt::ElideRight, status.width() - 17));
            status.raise();
        }
        status.setVisible(display);
        update();
    }
    void warnName(QString warning) {
        problem = std::move(warning);
        updateName();
        selectStem();
    }
    void confirmSave() {
        if (withdrawn || question || !location.isHidden() || !acceptButton.isEnabled())
            return;
        const QString name = filename.text();
        if (!FocusDownloadDetail::acceptableName(name))
            return;
        if (!available(dir)) {
            warnName("Проверьте папку");
            return;
        }
        const auto target = QUrl::fromLocalFile(dir + "/" + name);
        auto plan = std::make_shared<Reservation>();
        const auto error = plan->inspect(target);
        if (!error.isEmpty()) {
            warnName(error);
            return;
        }
        if (plan->existing()) {
            QMessageBox ask(QMessageBox::NoIcon, "Замена", {}, QMessageBox::NoButton, this);
            // The desktop helper in this session activated the destructive
            // choice on Return despite setDefaultButton(cancel). Keep the
            // standard Qt QMessageBox with Qt's own button dispatch.
            ask.setOption(QMessageBox::Option::DontUseNativeDialog);
            ask.setFont(t.role("navigation"));
            ask.setTextFormat(Qt::PlainText);
            ask.setWindowModality(Qt::WindowModal);
            ask.setText(QStringLiteral("Заменить файл «%1»?").arg(name));
            ask.setInformativeText(
                QStringLiteral("Прежний файл останется в этой папке как\n«%1».").arg(plan->backupName()));
            auto *cancel = new PickerUI::Button(&ask, t, "Отмена", false);
            auto *replace = new PickerUI::Button(&ask, t, "Заменить", true);
            cancel->setFixedSize(104, 36);
            replace->setFixedSize(112, 36);
            ask.addButton(cancel, QMessageBox::RejectRole);
            ask.addButton(replace, QMessageBox::DestructiveRole);
            cancel->setAutoDefault(true);
            ask.setDefaultButton(cancel);
            cancel->setFocus(Qt::OtherFocusReason);
            ask.setEscapeButton(cancel);
            question = &ask;
            ask.exec();
            question.clear();
            if (withdrawn)
                return;
            if (ask.clickedButton() != replace) {
                selectStem();
                return;
            }
        }
        if (withdrawn || target != QUrl::fromLocalFile(dir + "/" + filename.text()) || !plan->approve()) {
            warnName("Файл изменился");
            return;
        }
        authorized = std::move(plan);
        picked = {target};
        QDialog::accept();
    }
    Tool *tool(QString name, QString symbol, Action fn) {
        auto *b = new Tool(this, t);
        b->setAccessibleName(name);
        b->setToolTip(name);
        b->click = std::move(fn);
        b->paint = [this, symbol](QPainter &p, QRectF r, qreal hover) {
            highlight(p, r, t, hover);
            t.icon(p, symbol, r, 18);
        };
        return b;
    }
    QString placeName(const QString &path) const {
        for (auto &place : places)
            if (path == place.dir)
                return place.name;
        return QFileInfo(path).fileName();
    }
    // Use the same local-filesystem and ownership checks as the publisher.
    // Neither browsing nor a configured XDG entry authorizes a write.
    static bool available(const QString &path) {
        FocusDownloadDetail::Descriptor folder;
        return FocusDownloadDetail::openFolder(folder, path);
    }
    void go(const QString &path, bool history = true) {
        if (!available(path)) {
            if (location.isVisible())
                location.selectAll();
            return;
        }
        if (history && !dir.isEmpty() && path != dir) {
            past.append(dir);
            next.clear();
        }
        dir = path;
        problem.clear();
        prev->setEnabled(!past.isEmpty());
        ahead->setEnabled(!next.isEmpty());
        search.clear();
        location.hide();
        heading->show();
        heading->setAccessibleName("Текущая папка · " + placeName(dir));
        heading->update();
        for (auto &place : places)
            place.button->setChecked(place.dir == dir && place.button->isEnabled());
        proxy.search(dir, {});
        list.setRootIndex(proxy.mapFromSource(files.setRootPath(dir)));
        list.setCurrentIndex({});
        list.clearSelection();
        list.setFocus();
        refresh();
    }
    void step(QStringList &from, QStringList &to) {
        if (!from.isEmpty()) {
            to.append(dir);
            go(from.takeLast(), false);
        }
    }
    void configureView(bool grid) {
        item.grid = grid;
        list.setViewMode(grid ? QListView::IconMode : QListView::ListMode);
        list.setFlow(grid ? QListView::LeftToRight : QListView::TopToBottom);
        list.setMovement(QListView::Static);
        list.setWrapping(grid);
        list.setResizeMode(QListView::Adjust);
        list.setDragEnabled(false);
        list.setAcceptDrops(false);
        list.viewport()->setAcceptDrops(false);
        list.setDragDropMode(QAbstractItemView::NoDragDrop);
        list.setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        list.setSelectionMode(QAbstractItemView::SingleSelection);
        layout->setAccessibleName(grid ? "Показать списком" : "Показать сеткой");
        layout->setToolTip(layout->accessibleName());
        layout->update();
        spacing();
        if (list.currentIndex().isValid())
            list.scrollTo(list.currentIndex(), QAbstractItemView::EnsureVisible);
    }
    void spacing() {
        const int room = list.viewport()->width() - 2;
        item.width = item.grid ? qMax(1, room / qMax(1, room / 145)) : qMax(1, room);
        list.setGridSize(item.grid ? QSize(item.width, 132) : QSize());
        list.doItemsLayout();
        list.viewport()->update();
    }
    void refresh() {
        empty.setVisible(!list.model()->rowCount(list.rootIndex()));
        empty.setText(search.text().isEmpty() ? "Папка пуста" : "Совпадений нет");
        updateName();
    }
    void openEntry(const QModelIndex &index) {
        if (!index.isValid())
            return;
        const auto info = files.fileInfo(proxy.mapToSource(index));
        if (info.isDir())
            go(info.absoluteFilePath());
        else if (info.isFile() && !info.isSymLink()) {
            filename.setText(info.fileName());
            selectStem();
        }
    }
    void togglePath() {
        heading->hide();
        location.setText(dir);
        location.show();
        updateName();
        location.setFocus();
        location.selectAll();
    }

  public:
    FocusPicker(Browser *browser, QString trusted, QString proposal)
        : QDialog(browser, Qt::Dialog | Qt::FramelessWindowHint), t(browser->t), owner(browser),
          origin(std::move(trusted)), item(t, this), acceptButton(this, t, "Сохранить", true),
          cancelButton(this, t, "Отмена", false) {
        setAttribute(Qt::WA_TranslucentBackground);
        setWindowTitle("Скачать с " + origin);
        setAccessibleName(windowTitle());
        setFont(t.role("navigation"));
        setMinimumSize(740, 470);
        resize(892, 532);
        const auto paletteFor = [this](QWidget &w, QColor text) {
            auto p = w.palette();
            p.setColor(QPalette::Text, text);
            p.setColor(QPalette::WindowText, text);
            p.setColor(QPalette::PlaceholderText, t.sub);
            p.setColor(QPalette::Base, Qt::transparent);
            p.setColor(QPalette::Window, Qt::transparent);
            w.setPalette(p);
        };
        for (auto *w : {&empty, &recipient, &status}) {
            w->setTextFormat(Qt::PlainText);
            paletteFor(*w, t.ink);
            w->setAttribute(Qt::WA_TransparentForMouseEvents);
        }
        empty.setAlignment(Qt::AlignCenter);
        recipient.setText("Источник загрузки\n" + origin);
        recipient.setFont(t.role("caption"));
        prev = tool("Назад", "go-previous", [this] { step(past, next); });
        ahead = tool("Вперёд", "go-next", [this] { step(next, past); });
        layout = tool("Сменить вид", "view-list-details", [this] { configureView(!item.grid); });
        layout->paint = [this](QPainter &p, QRectF r, qreal hover) {
            highlight(p, r, t, hover);
            t.icon(p, item.grid ? "view-list-details" : "view-list-icons", r, 18);
        };
        closeButton = tool("Закрыть", "window-close", [this] { reject(); });
        heading = tool("Расположение", "pan-down-symbolic", [this] { togglePath(); });
        heading->setToolTip("Изменить путь · Ctrl+L");
        heading->paint = [this](QPainter &p, QRectF r, qreal hover) {
            highlight(p, r, t, hover, true);
            p.setPen(t.ink);
            p.setFont(t.role("navigation"));
            p.drawText(r.adjusted(12, 0, -26, 0), Qt::AlignLeft | Qt::AlignVCenter,
                       p.fontMetrics().elidedText(placeName(dir), Qt::ElideMiddle, r.width() - 40));
            t.icon(p, "pan-down-symbolic", r.adjusted(r.width() - 30, 0, -4, 0), 13);
        };
        QSet<QString> seen;
        for (auto &place : places) {
            auto *b = place.button = tool(place.name, place.symbol, [this, path = place.dir] { go(path); });
            b->setCheckable(true);
            b->setEnabled(!seen.contains(place.dir) && available(place.dir));
            seen.insert(place.dir);
            b->setToolTip({});
            b->paint = [this, b, name = place.name, icon = place.symbol](QPainter &p, QRectF r, qreal hover) {
                highlight(p, r, t, hover, b->isChecked());
                t.icon(p, icon, r.adjusted(7, 0, 34 - r.width(), 0), 18);
                p.setPen(t.ink);
                p.setFont(t.role("navigation"));
                p.drawText(r.adjusted(37, 0, -8, 0), Qt::AlignLeft | Qt::AlignVCenter, name);
            };
        }
        for (auto *w : {&search, &location, &filename}) {
            w->setFrame(false);
            paletteFor(*w, t.ink);
            w->setFont(t.role("navigation"));
            w->setAcceptDrops(false);
            w->installEventFilter(this);
            connect(w, &QLineEdit::selectionChanged, this, [this] { update(); });
        }
        {
            filename.setText(proposal);
            filename.setAccessibleName("Имя файла");
            filename.setTextMargins(12, 0, 10, 0);
            filename.setPlaceholderText("Имя файла");
            auto palette = filename.palette();
            palette.setColor(QPalette::Highlight, t.light ? t.active : t.color("selection"));
            palette.setColor(QPalette::HighlightedText, t.ink);
            filename.setPalette(palette);
            paletteFor(status, t.ink);
            status.setFont(t.role("caption"));
            status.setToolTip({});
            status.setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        }
        search.setTextMargins(31, 0, 8, 0);
        search.setPlaceholderText("Поиск в папке");
        search.setAccessibleName("Поиск в папке");
        location.setTextMargins(9, 0, 8, 0);
        location.setAccessibleName("Путь к папке");
        location.hide();
        connect(&location, &QLineEdit::returnPressed, this, [this] { go(location.text()); });
        files.setOptions(QFileSystemModel::DontResolveSymlinks |
                         QFileSystemModel::DontUseCustomDirectoryIcons);
        files.setReadOnly(true);
        files.setFilter(QDir::AllDirs | QDir::AllEntries | QDir::NoSymLinks | QDir::NoDotAndDotDot);
        files.setNameFilterDisables(false);
        proxy.setSourceModel(&files);
        list.setVerticalScrollBar(new PickerScroll(t));
        list.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
        list.setModel(&proxy);
        list.setAccessibleName("Файлы и папки");
        list.setEditTriggers(QAbstractItemView::NoEditTriggers);
        list.setItemDelegate(&item);
        list.setMouseTracking(true);
        list.setContextMenuPolicy(Qt::NoContextMenu);
        list.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        list.setFrameShape(QFrame::NoFrame);
        list.setAutoFillBackground(false);
        list.viewport()->setAutoFillBackground(false);
        paletteFor(list, t.ink);
        list.installEventFilter(this);
        list.viewport()->installEventFilter(this);
        connect(&list, &QListView::doubleClicked, this, [this](QModelIndex i) { openEntry(i); });
        connect(list.selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { refresh(); });
        connect(&files, &QFileSystemModel::directoryLoaded, this, [this](QString path) {
            if (path != dir)
                return;
            list.setRootIndex(proxy.mapFromSource(files.index(dir)));
            refresh();
            spacing();
        });
        connect(&proxy, &QAbstractItemModel::rowsInserted, this, [this] { refresh(); });
        connect(&proxy, &QAbstractItemModel::rowsRemoved, this, [this] { refresh(); });
        connect(&search, &QLineEdit::textChanged, this, [this](QString s) {
            list.clearSelection();
            proxy.search(dir, s);
            refresh();
            spacing();
        });
        connect(&acceptButton, &QPushButton::clicked, this, [this] { confirmSave(); });
        connect(&cancelButton, &QPushButton::clicked, this, [this] { reject(); });
        auto shortcut = [this](QKeySequence k, Action a) { new QShortcut(k, this, std::move(a)); };
        shortcut(QKeySequence::Find, [this] {
            search.setFocus();
            search.selectAll();
        });
        shortcut(QKeySequence("Ctrl+L"), [this] { togglePath(); });
        shortcut(QKeySequence("Alt+Left"), prev->click);
        shortcut(QKeySequence("Alt+Right"), ahead->click);
        shortcut(QKeySequence("Alt+Up"), [this] {
            if (dir != home)
                go(QFileInfo(dir).absolutePath());
        });
        {
            connect(&filename, &QLineEdit::textChanged, this, [this] {
                problem.clear();
                updateName();
            });
            connect(&filename, &QLineEdit::returnPressed, this, [this] { confirmSave(); });
            connect(&list, &QListView::clicked, this, [this](QModelIndex i) {
                const auto f = files.fileInfo(proxy.mapToSource(i));
                if (f.isFile())
                    filename.setText(f.fileName());
            });
        }
        configureView(true);
        go(available(downloads) ? downloads : home);
    }
    bool ready() const { return !dir.isEmpty(); }
    void withdrawSave() {
        if (withdrawn)
            return;
        withdrawn = true;
        authorized.reset();
        if (question)
            question->reject();
        reject();
    }
    std::shared_ptr<Reservation> approval() const { return withdrawn ? nullptr : authorized; }
    QList<QUrl> selectedUrls() const { return picked; }

  protected:
    void showEvent(QShowEvent *e) override {
        QDialog::showEvent(e);
        glass = owner->sharedChrome && KWindowEffects::isEffectAvailable(KWindowEffects::BlurBehind);
        if (glass)
            KWindowEffects::enableBlurBehind(windowHandle(), true, FocusCanvas::input(size(), t.corner));
        selectStem();
        QTimer::singleShot(340, this, [this] {
            spacing();
            refresh();
        });
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && e->position().y() < 49 && windowHandle())
            windowHandle()->startSystemMove();
        else
            QDialog::mousePressEvent(e);
    }
    bool eventFilter(QObject *obj, QEvent *event) override {
        if (event->type() == QEvent::FocusIn || event->type() == QEvent::FocusOut)
            update();
        if (obj == &list && event->type() == QEvent::FocusIn) {
            auto reason = static_cast<QFocusEvent *>(event)->reason();
            item.keyboard = reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason ||
                            reason == Qt::ShortcutFocusReason;
            list.viewport()->update();
        }
        if (obj == list.viewport() && event->type() == QEvent::MouseButtonPress) {
            item.keyboard = false;
            list.viewport()->update();
        }
        if (event->type() == QEvent::KeyPress) {
            if (obj == &list && !item.keyboard) {
                item.keyboard = true;
                list.viewport()->update();
            }
            auto key = static_cast<QKeyEvent *>(event)->key();
            if (key == Qt::Key_Escape && obj == &location) {
                location.hide();
                heading->show();
                updateName();
                list.setFocus();
                return true;
            }
            if (key == Qt::Key_Escape && obj == &search && !search.text().isEmpty()) {
                search.clear();
                return true;
            }
            if (key == Qt::Key_Enter || key == Qt::Key_Return) {
                if (obj == &list) {
                    openEntry(list.currentIndex());
                    return true;
                }
                if (obj == &search) {
                    list.setFocus(Qt::ShortcutFocusReason);
                    if (proxy.rowCount(list.rootIndex()))
                        list.setCurrentIndex(proxy.index(0, 0, list.rootIndex()));
                    return true;
                }
            }
        }
        return QDialog::eventFilter(obj, event);
    }
    void resizeEvent(QResizeEvent *e) override {
        QDialog::resizeEvent(e);
        const int w = width(), h = height();
        prev->setGeometry(10, 9, 34, 32);
        ahead->setGeometry(44, 9, 34, 32);
        layout->setGeometry(82, 9, 34, 32);
        heading->setGeometry(side, 9, 155, 32);
        location.setGeometry(side, 9, w - side - 244, 32);
        search.setGeometry(w - 238, 9, 182, 32);
        closeButton->setGeometry(w - 44, 9, 34, 32);
        int y = 57;
        for (auto &place : places) {
            place.button->setGeometry(12, y, side - 24, 33);
            y += 36;
        }
        canvas = QRect(side, 49, w - side - 10, h - 49 - 58);
        const int reserved = list.verticalScrollBar()->sizeHint().width();
        list.setGeometry(canvas.adjusted(reserved + 2, 14, -2, -15));
        empty.setGeometry(canvas);
        const int end = qMax(side, 32 + recipient.fontMetrics().horizontalAdvance(origin));
        recipient.setGeometry(22, h - 59, end - 29, 46);
        if (end > w - 253 - status.fontMetrics().horizontalAdvance("Имя файла"))
            QTimer::singleShot(0, this, [this] { reject(); });
        acceptButton.setGeometry(w - 229, h - 46, 119, 34);
        cancelButton.setGeometry(w - 102, h - 46, 92, 34);
        {
            filename.setGeometry(end, h - 46, qMax(0, acceptButton.x() - end - 8), 34);
            status.setGeometry(side + 164, 9, w - side - 410, 32);
        }
        if (glass && windowHandle())
            KWindowEffects::enableBlurBehind(windowHandle(), true, FocusCanvas::input(size(), t.corner));
        spacing();
        refresh();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setCompositionMode(QPainter::CompositionMode_Source);
        p.fillRect(rect(), Qt::transparent);
        p.fillPath(SaikoCorners::outline(rect(), t.corner), glass ? t.windowSurface : QBrush(t.base));
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        const auto layers = t.tokens["window"].toObject();
        p.fillPath(SaikoCorners::outline(canvas, t.canvasRadius),
                   alpha(t.canvas, layers["canvasLayer"].toDouble()));
        for (auto *field : {&search, &location, &filename})
            if (field->isVisible()) {
                auto path = SaikoCorners::outline(field->geometry(), t.field);
                p.fillPath(path, alpha(t.color("highlight"), layers["fieldLayer"].toDouble()));
                if (field->hasFocus() && field != &filename) {
                    p.setPen(QPen(t.ink, 1));
                    p.drawPath(path);
                }
            }
        if (status.isVisible()) {
            p.setPen(Qt::NoPen);
            p.setBrush(t.color("danger"));
            p.drawEllipse(QPointF(status.x() + 7, status.y() + status.height() / 2.), 3., 3.);
        }
        t.icon(p, "edit-find", QRectF(search.x() + 8, search.y(), 19, search.height()), 16, t.sub);
    }
};
