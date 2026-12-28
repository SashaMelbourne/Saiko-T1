// Run only from test_installer.py, in a disposable tree with a stub backend.
#define SAIKOT1_SETUP_TEST
#include "setup.cpp"
#include <QTest>
#include <cassert>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    configureStyle(app);
    if (!QFile::exists("stub-backend")) return 2;
    for (QString mode : {"dark", "light", "install-only", "update"}) {
        if (mode == "update") qputenv("SAIKOT1_VERSIONS", R"({"installed":"1.6.1","package":"1.6.2"})");
        if (mode == "light") qputenv("SAIKOT1_DISTRO_WARNING", "Ubuntu is unsupported.");
        else qunsetenv("SAIKOT1_DISTRO_WARNING");
        Setup dialog;
        dialog.show();
        const bool ru = qEnvironmentVariable("LANG").startsWith("ru");
        assert(dialog.windowTitle() == (ru ? "Установка Saiko T1" : "Install Saiko T1"));
        auto notice = dialog.findChild<QLabel *>("distributionWarning");
        if (mode == "light") assert(notice && notice->isVisible() && notice->text() == "Ubuntu is unsupported.");
        else assert(!notice);
        auto action = dialog.findChild<QPushButton *>("action");
        auto progress = dialog.findChild<QProgressBar *>();
        auto subtitle = dialog.findChild<QLabel *>("subtitle");
        QList<int> values;
        QObject::connect(progress, &QProgressBar::valueChanged, &dialog, [&](int value) {
            values.append(value);
            if (value == 3) assert(subtitle->text() == "Checking dependencies");
            if (value == 25) assert(subtitle->text() == "Copying files");
        });
        auto log = dialog.findChild<QPlainTextEdit *>();
        if (mode == "light") {
            dialog.findChild<QAbstractButton *>("Light")->click();
            dialog.findChild<QCheckBox *>("dock")->click();
        } else if (mode == "install-only") {
            dialog.findChild<QCheckBox *>("apply")->click();
        } else if (mode == "update") {
            assert(!dialog.findChild<QCheckBox *>("apply")->isChecked());
            assert(!dialog.findChild<QCheckBox *>("dock")->isVisible());
            assert(action->text().contains("1.6.2") && subtitle->text().contains("1.6.1"));
        }
        action->click();
        assert(!action->isEnabled());
        dialog.close();
        assert(dialog.isVisible());
        assert(QTest::qWaitFor([&]{ return action->isEnabled(); }, 5000));
        if (mode == "dark") {
            assert(log->isVisible() && log->toPlainText().contains("failed"));
            assert(values == QList<int>({0, 3, 25}));
            values.clear();
            action->click();
            assert(QTest::qWaitFor([&]{ return action->isEnabled(); }, 5000));
        }
        assert(values == QList<int>({0, 3, 25, 100}));
        assert(log->toPlainText().contains("::saikot1::oops invalid"));
        assert(progress->value() == 100);
        assert(action->text() == (ru ? "Готово" : "Done"));
        if (mode == "update") assert(readFile("args") == "--update");
        else assert(readFile("args") == ("--" + mode + (mode == "light" ? " --keep-layout" : " --t1-layout")).toUtf8());
        action->click();
        assert(!dialog.isVisible());
    }
}
