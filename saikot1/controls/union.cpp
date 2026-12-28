// Offscreen probe for the installed Union style using synthetic widgets only.
#include <QApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QStyle>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    if (app.style()->objectName().compare("union", Qt::CaseInsensitive) != 0)
        return 2;

    QMenu menu;
    menu.addAction("Выделить");
    QAction *current = menu.addAction("Копировать");
    menu.addSeparator();
    menu.addAction("Свойства");
    menu.addAction("Свойства")->setDisabled(true);
    menu.addMenu("Действия")->addAction("Опция");
    menu.ensurePolished();
    menu.adjustSize();
    menu.setActiveAction(current);
    menu.show();
    app.processEvents();
    if (!menu.grab().save("menu.png"))
        return 3;
    menu.hide();

    QWidget window;
    window.resize(486, 114);
    QPushButton normal("Применить", &window), checked("Папки", &window);
    QLineEdit plain("Директория", &window), focused("Поиск", &window);
    normal.setGeometry(10, 8, 224, 40);
    checked.setGeometry(252, 8, 224, 40);
    plain.setGeometry(10, 64, 224, 40);
    focused.setGeometry(252, 64, 224, 40);
    checked.setCheckable(true);
    checked.setChecked(true);
    window.show();
    focused.setFocus(Qt::TabFocusReason);
    app.processEvents();
    if (!window.grab().save("union.png"))
        return 4;

    // Union distinguishes Tab navigation from a focus change caused by code.
    for (QPushButton *target : {&normal, &checked}) {
        if (!app.focusWidget())
            return 5;
        QKeyEvent tab(QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier);
        QApplication::sendEvent(app.focusWidget(), &tab);
        app.processEvents();
        if (!target->hasFocus())
            return 6;
    }
    checked.setAttribute(Qt::WA_UnderMouse);
    app.processEvents();
    return window.grab().save("focused.png") ? 0 : 7;
}
