// Run only from test_installer.py, in a disposable tree with a stub backend.
#define SAIKOT1_SETUP_TEST
#include "setup.cpp"
#include <QTest>
#include <cassert>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    configureStyle(app);
    if (!QFile::exists("stub-backend")) return 2;
    for (QString mode : {"dark", "light", "install-only"}) {
        Setup dialog;
        dialog.show();
        auto action = dialog.findChild<QPushButton *>("action");
        auto progress = dialog.findChild<QProgressBar *>();
        auto log = dialog.findChild<QPlainTextEdit *>();
        if (mode == "light") {
            dialog.findChild<QAbstractButton *>("Light")->click();
            dialog.findChild<QCheckBox *>("dock")->click();
        } else if (mode == "install-only") {
            dialog.findChild<QCheckBox *>("apply")->click();
        }
        action->click();
        assert(!action->isEnabled());
        dialog.close();
        assert(dialog.isVisible());
        assert(QTest::qWaitFor([&]{ return action->isEnabled(); }, 5000));
        if (mode == "dark") {
            assert(log->isVisible() && log->toPlainText().contains("failed"));
            action->click();
            assert(QTest::qWaitFor([&]{ return action->isEnabled(); }, 5000));
        }
        assert(progress->value() == 100);
        assert(readFile("args") == ("--" + mode + (mode == "light" ? " --keep-layout" : " --t1-layout")).toUtf8());
        action->click();
        assert(!dialog.isVisible());
    }
}
