// Static Qt fixture. No file models, documents, real paths, or connections to applications.
#include <QtWidgets>
#include <QTest>

static QIcon glyph(const QString &name) { return QIcon::fromTheme(name); }
static QToolButton *actionButton(QString name, QString title) {
    auto *button = new QToolButton;
    button->setAutoRaise(true);
    button->setIcon(glyph(name));
    button->setIconSize(QSize(20,20));
    button->setFixedSize(32,32);
    button->setToolTip(title);
    button->setAccessibleName(title);
    return button;
}

static QLabel *caption(const QString &text) {
    auto *title = new QLabel(text);
    auto font = title->font();
    font.setWeight(QFont::DemiBold);
    font.setPointSize(9);
    title->setFont(font);
    title->setForegroundRole(QPalette::PlaceholderText);
    title->setContentsMargins(10,4,0,4);
    return title;
}

class ItemDelegate final : public QStyledItemDelegate {
    const bool tiles;
    const qreal radius = QCoreApplication::arguments().at(1).toDouble();
public:
    ItemDelegate(QListWidget *parent, bool grid): QStyledItemDelegate(parent), tiles(grid) {}
    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &item) const override {
        p->save();
        const auto area = tiles ? opt.rect.adjusted(9,4,-9,-5) : opt.rect.adjusted(0,1,0,-1);
        p->setRenderHint(QPainter::Antialiasing);
        if (opt.state.testFlag(QStyle::State_Selected) || opt.state.testFlag(QStyle::State_MouseOver)) {
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(255,255,255,opt.state.testFlag(QStyle::State_Selected) ? 34 : 22));
            p->drawRoundedRect(area,radius,radius);
        }
        if (opt.state.testFlag(QStyle::State_HasFocus)) {
            p->setBrush(Qt::NoBrush);
            p->setPen(QPen(QColor("#828282"),1));
            p->drawRoundedRect(QRectF(area).adjusted(.5,.5,-.5,-.5),radius,radius);
        }
        const int edge=tiles ? 64 : 19;
        const auto topLeft=tiles ? QPoint(area.center().x()-edge/2,area.y()+12) :
                                   QPoint(area.x()+10,area.center().y()-edge/2);
        auto image = qvariant_cast<QIcon>(item.data(Qt::DecorationRole));
        image.paint(p,QRect(topLeft,QSize(edge,edge)));
        p->setPen(opt.palette.color(QPalette::Text));
        const auto label = tiles ? area.adjusted(4,77,-4,-7) : area.adjusted(38,0,-4,0);
        const auto align = tiles ? Qt::AlignCenter : Qt::AlignVCenter|Qt::AlignLeft;
        p->drawText(label, align, opt.fontMetrics.elidedText(item.data().toString(),Qt::ElideMiddle,label.width()));
        p->restore();
    }
};

using Entries = std::initializer_list<std::pair<QString,QString>>;
static QListWidget *items(Entries entries, bool tiles=false) {
    auto *view = new QListWidget;
    view->setFrameShape(QFrame::NoFrame);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setItemDelegate(new ItemDelegate(view, tiles));
    if (tiles) {
        view->setViewMode(QListWidget::IconMode);
        view->setMovement(QListWidget::Static);
        view->setGridSize(QSize(149,117));
        view->setIconSize(QSize(64,64));
    } else {
        view->setFixedHeight(34*int(entries.size()));
        auto palette=view->palette();
        palette.setColor(QPalette::Base,palette.color(QPalette::Window));
        view->setPalette(palette);
    }
    for (const auto &[name,label] : entries) {
        auto *item = new QListWidgetItem(glyph(name),label,view);
        item->setSizeHint(tiles ? QSize(149,117) : QSize(160,34));
    }
    return view;
}

static void menuExample() {
    QMenu menu;
    auto command = [&menu](QString icon, QString text, QKeySequence key={}){
        auto *action=menu.addAction(glyph(icon),text);
        action->setShortcut(key);
        action->setShortcutVisibleInContextMenu(true);
        return action;
    };
    auto *open=command("document-open","Открыть",QKeySequence(Qt::Key_Enter));
    auto *newTab=command("tab-new","Открыть в новой вкладке",QKeySequence("Ctrl+Enter"));
    menu.addSeparator();
    command("edit-copy","Копировать",QKeySequence::Copy);
    command("edit-rename","Переименовать",QKeySequence(Qt::Key_F2));
    command("user-trash-empty-symbolic","Переместить в корзину",QKeySequence(Qt::Key_Delete));
    menu.addSeparator();
    command("document-properties","Свойства",QKeySequence("Alt+Return"));
    menu.popup({0,0});
    QApplication::processEvents();
    if (menu.actionGeometry(open).left()!=6 || menu.actionGeometry(open).top()!=6)
        qFatal("Expected six logical pixels of menu padding");
    menu.setActiveAction(open);
    QTest::keyClick(&menu,Qt::Key_Down);
    if (menu.activeAction()!=newTab) qFatal("Keyboard selection failed");
    QTest::qWait(220);
    QImage shot(menu.size()*menu.devicePixelRatioF(),QImage::Format_ARGB32_Premultiplied);
    shot.setDevicePixelRatio(menu.devicePixelRatioF());
    shot.fill(Qt::transparent);
    menu.render(&shot,QPoint(),QRegion(),QWidget::DrawChildren);
    if (!shot.save("menu.png")) qFatal("Menu export failed");
    QTest::keyClick(&menu,Qt::Key_Escape);
    if (menu.isVisible()) qFatal("Escape did not dismiss the menu");
}

int main(int argc, char **argv) {
    QApplication app(argc,argv);
    if (app.arguments().size()!=2 || app.arguments().at(1).toDouble()<=0)
        qFatal("Pass the delegate radius from tokens.json");
    app.setLayoutDirection(Qt::LeftToRight);
    if (app.style()->objectName().compare("union",Qt::CaseInsensitive)) qFatal("Expected Union");
    QMainWindow window;
    window.setFixedSize(836,478);
    auto *bar=window.addToolBar("Навигация");
    bar->setMovable(false);
    auto *navigation = new QWidget;
    auto *tools = new QHBoxLayout(navigation);
    tools->setContentsMargins(10,6,10,8);
    tools->setSpacing(6);
    tools->addWidget(actionButton("go-previous","Назад"));
    auto *next = actionButton("go-next","Вперёд");
    next->setEnabled(false);
    tools->addWidget(next);
    tools->addSpacing(14);
    tools->addWidget(actionButton("go-home-symbolic","Домашняя папка"));
    auto *arrow = actionButton("go-next","Следующая папка");
    arrow->setIconSize(QSize(14,14)); arrow->setFixedWidth(18); arrow->setEnabled(false);
    tools->addWidget(arrow);
    auto *title = new QLabel("Документы");
    auto font=title->font(); font.setWeight(QFont::DemiBold);
    title->setFont(font);
    tools->addWidget(title);
    tools->addStretch();
    auto *mode = actionButton("view-list-icons","Сетка");
    mode->setCheckable(true); mode->setChecked(true); tools->addWidget(mode);
    tools->addWidget(actionButton("view-list-details","Список"));
    tools->addSpacing(6);
    auto *search = new QLineEdit;
    search->setPlaceholderText("Поиск");
    search->setAccessibleName("Поиск");
    search->addAction(glyph("system-search"),QLineEdit::LeadingPosition);
    search->setFixedSize(185,31);
    tools->addWidget(search);
    tools->addWidget(actionButton("application-menu","Меню"));
    navigation->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    bar->addWidget(navigation);

    auto *body = new QWidget;
    window.setCentralWidget(body);
    auto *row = new QHBoxLayout(body);
    row->setSpacing(0);
    row->setContentsMargins(0,0,0,0);
    auto *side = new QWidget;
    side->setFixedWidth(194);
    auto *col = new QVBoxLayout(side);
    col->setContentsMargins(12,10,12,12);
    col->setSpacing(4);
    col->addWidget(caption("Места"));
    auto *places=items({{"go-home-symbolic","Домашняя папка"},{"user-desktop-symbolic","Рабочий стол"},
                        {"folder-documents-symbolic","Документы"},{"folder-download-symbolic","Загрузки"},
                        {"folder-pictures-symbolic","Изображения"},{"folder-music-symbolic","Музыка"}});
    places->setCurrentRow(2);
    col->addWidget(places);
    col->addSpacing(12);
    col->addWidget(caption("Система"));
    col->addWidget(items({{"drive-harddisk-symbolic","Диск"},{"network-workgroup-symbolic","Сеть"},{"user-trash-empty-symbolic","Корзина"}}));
    col->addStretch();
    row->addWidget(side);
    auto *main = new QWidget;
    main->setAutoFillBackground(true); main->setBackgroundRole(QPalette::Base);
    auto *files = new QVBoxLayout(main);
    files->setContentsMargins(21,10,21,12);
    files->setSpacing(0);
    auto *collection=items({{"folder-design","Дизайн"},{"folder-images","Фотографии"},{"folder-audio","Аудио"},{"folder-video","Видео"},
                            {"folder-code","Разработка"},{"folder-book","Библиотека"},{"folder-archive","Архив"},{"folder-chart","Отчёты"},
                            {"application-pdf","Инструкция.pdf"},{"image-png","Обложка.png"},{"text-markdown","Заметки.md"},{"application-zip","Макеты.zip"}},true);
    collection->setCurrentRow(0);
    files->addWidget(collection,1);
    auto *info = new QLabel("8 папок, 4 файла");
    info->setForegroundRole(QPalette::PlaceholderText);
    info->setContentsMargins(10,1,0,2);
    files->addWidget(info);
    row->addWidget(main);
    auto *find = window.addAction("Найти");
    find->setShortcut(QKeySequence::Find);
    QObject::connect(find,&QAction::triggered,search,[search]{
        search->setFocus(Qt::ShortcutFocusReason);
    });
    window.show();
    collection->setFocus();
    QTest::qWait(350);
    for (int i=0;i<collection->count();++i) {
        const auto bounds=collection->visualItemRect(collection->item(i));
        if (!collection->viewport()->rect().contains(bounds)) qFatal("Clipped tile %d",i);
    }
    const auto start=collection->currentRow();
    QTest::keyClick(collection,Qt::Key_Right);
    if (collection->currentRow()!=start+1) qFatal("Keyboard grid navigation failed");
    QTest::keyClick(collection,Qt::Key_Left);
    if (collection->currentRow()!=start) qFatal("Keyboard grid navigation failed");
    QTest::keyClick(collection,Qt::Key_F,Qt::ControlModifier);
    if (!search->hasFocus() || !collection->item(start)->isSelected())
        qFatal("Changing focus must preserve the selection");
    collection->setFocus(Qt::TabFocusReason);
    QTest::qWait(180);
    if (!window.grab().save("body.png")) return 1;
    QToolTip::showText(window.mapToGlobal(QPoint(50,50)),"Перейти в домашнюю папку",&window);
    QTest::qWait(220);
    bool foundTip=false;
    for (QWidget *widget: QApplication::topLevelWidgets()) {
        if (widget->windowType()!=Qt::ToolTip || !widget->isVisible()) continue;
        auto *label = qobject_cast<QLabel *>(widget);
        if (!label || label->fontMetrics().horizontalAdvance(label->text()) > label->width())
            qFatal("Clipped tooltip text");
        foundTip=widget->grab().save("tooltip-test.png");
    }
    if (!foundTip) qFatal("No tooltip rendered");
    QToolTip::hideText();
    menuExample();
}
