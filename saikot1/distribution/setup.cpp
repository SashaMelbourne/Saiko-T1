// Qt Widgets front end for the same installer used in the terminal.
#include <QApplication>
#include <QAbstractButton>
#include <QButtonGroup>
#include <QCheckBox>
#include <QCloseEvent>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLayout>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>

// Only Russian has a translation. Do not select a third language from Qt's
// fallback list when the message locale is neither Russian nor English.
static QString uiText(const QString &english, const QString &russian) {
    return QLocale::system().language() == QLocale::Russian ? russian : english;
}

static QByteArray readFile(const QString &path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed() : QByteArray();
}

class ThemeCard : public QAbstractButton {
    QPixmap desktop;
public:
    ThemeCard(const QString &name) : desktop("saikot1/kit/examples/desktop-" + name.toLower() + ".png") {
        setText(name);
        setObjectName(name);
        setAccessibleName("Saiko T1 " + name);
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setAttribute(Qt::WA_Hover);
    }
    QSize sizeHint() const override { return {336, 237}; }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        const bool selected = isChecked();
        const QColor accent("#89dfd2");
        QRectF box = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
        QPainterPath shape;
        shape.addRoundedRect(box, 14, 14);
        p.setClipPath(shape);
        p.fillPath(shape, selected ? QColor("#293837") : QColor("#282a2d"));
        auto shot = box.adjusted(0, 0, 0, -46);
        auto crop = QSizeF(desktop.size()).scaled(shot.size(), Qt::KeepAspectRatioByExpanding);
        QRectF image(QPointF(), crop);
        image.moveCenter(shot.center());
        p.save();
        p.setClipRect(shot, Qt::IntersectClip);
        p.drawPixmap(image, desktop, desktop.rect());
        p.restore();
        p.setClipping(false);
        p.setPen(QPen(hasFocus() ? QColor("#efffff") : selected ? accent :
                     isEnabled() && underMouse() ? QColor("#969da1") : QColor("#43464a"), selected || hasFocus() ? 2 : 1));
        p.drawPath(shape);
        QFont label = font();
        label.setPixelSize(16);
        label.setWeight(QFont::DemiBold);
        p.setFont(label);
        p.setPen(QColor("#f5f6f7"));
        p.drawText(box.adjusted(17, box.height()-46, -46, 0), Qt::AlignVCenter, text());
        const QPointF mark(box.right()-25, box.bottom()-23);
        p.setPen(QPen(selected ? accent : QColor("#85888c"), 1.5));
        p.setBrush(selected ? accent : Qt::transparent);
        p.drawEllipse(mark, 9.5, 9.5);
        if (selected) {
            p.setPen(QPen(QColor("#142524"), 2, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(mark+QPointF(-4, 0), mark+QPointF(-1, 3));
            p.drawLine(mark+QPointF(-1, 3), mark+QPointF(5, -3));
        }
    }
};

class Setup : public QDialog {
    QProcess worker;
    ThemeCard *dark = new ThemeCard("Dark"), *light = new ThemeCard("Light");
    QCheckBox *apply = new QCheckBox(uiText("Apply the theme now", "Применить тему сразу"));
    QCheckBox *dock = new QCheckBox(uiText("Add the Saiko T1 dock and top panels", "Добавить док и верхние панели Saiko T1"));
    QLabel *subtitle = new QLabel, *note = new QLabel;
    QProgressBar *progress = new QProgressBar;
    QPlainTextEdit *log = new QPlainTextEdit;
    QPushButton *details = new QPushButton(uiText("Details", "Подробности")), *cancel = new QPushButton(uiText("Cancel", "Отмена"));
    QPushButton *action = new QPushButton, *settings = new QPushButton(uiText("Saiko T1 Settings", "Настройки Saiko T1"));
    bool busy = false, done = false;
    const QJsonObject versions = QJsonDocument::fromJson(qgetenv("SAIKOT1_VERSIONS")).object();
    const QString installed = versions["installed"].toString();
    const QString package = versions["package"].toString();
    bool updating() const { return !installed.isEmpty() && !apply->isChecked(); }
    QString warning;
    QString theme() const { return light->isChecked() ? "Light" : "Dark"; }
    void updateChoice() {
        apply->setText(uiText("Apply %1 now", "Сразу применить %1").arg(theme()));
        if (updating())
            action->setText(installed == package ? uiText("Reinstall ", "Переустановить ") + package : uiText("Update to ", "Обновить до ") + package);
        else
            action->setText(apply->isChecked() ? uiText("Install and apply", "Установить и применить") : uiText("Install both themes", "Установить обе темы"));
    }
    void start() {
        if (busy) return;
        if (done) return accept();
        busy = true;
        warning.clear();
        log->clear();
        note->hide();
        cancel->hide();
        apply->hide();
        dock->hide();
        details->show();
        progress->setValue(0);
        progress->show();
        action->setEnabled(false);
        action->setText(updating() ? uiText("Updating…", "Обновление…") : uiText("Installing…", "Установка…"));
        dark->setEnabled(false);
        light->setEnabled(false);
        subtitle->setText(updating() ? uiText("Preparing the update", "Подготовка к обновлению") : uiText("Preparing the installation", "Подготовка к установке"));
        QStringList args{"-B", "-u", "saikot1/install.py"};
        if (updating()) {
            args << "--update";
        } else {
            args << (apply->isChecked() ? "--" + theme().toLower() : "--install-only");
            if (dock->isEnabled()) args << (dock->isChecked() ? "--t1-layout" : "--keep-layout");
        }
        const auto tools = qEnvironmentVariable("SAIKOT1_NIX_TOOLS");
        worker.start(tools.isEmpty() ? QStringLiteral("/usr/bin/python3") : tools + "/bin/saiko-t1-python", args);
    }
    void output() {
        constexpr QLatin1StringView prefix("::saikot1::");
        while (worker.canReadLine() || (worker.state() == QProcess::NotRunning && worker.bytesAvailable())) {
            QString line = QString::fromUtf8(worker.readLine()).trimmed();
            if (line.startsWith(prefix)) {
                bool ok = false;
                const int percent = line.section(' ', 0, 0).mid(prefix.size()).toInt(&ok);
                const QString message = line.section(' ', 1).trimmed();
                if (ok && percent >= 0 && percent <= 100 && !message.isEmpty()) {
                    line = message;
                    subtitle->setText(line);
                    progress->setValue(percent);
                }
            }
            if (line.startsWith("Saiko T1 Glass needs vulkan-headers") || line.startsWith("Для Saiko T1 Glass нужен пакет vulkan-headers"))
                warning = uiText("Using KWin blur. Install vulkan-headers to enable Saiko T1 Glass.", "Используется штатное размытие KWin. Для Saiko T1 Glass нужен пакет vulkan-headers.");
            else if (line.startsWith("Keeping the current Saiko T1 Glass") || line.startsWith("Сохранена текущая сборка Saiko T1 Glass"))
                warning = uiText("Kept the current Saiko T1 Glass effect. Install vulkan-headers to update it.", "Сохранена текущая версия Saiko T1 Glass. Для обновления нужен пакет vulkan-headers.");
            else if (warning.isEmpty() && (line.contains("unavailable") || line.contains("недоступ", Qt::CaseInsensitive)))
                warning = uiText("Some optional components are unavailable. Open Details for more information.", "Некоторые дополнения недоступны. Откройте подробности.");
            if (!line.isEmpty()) log->appendPlainText(line);
        }
    }
    void finish(bool success) {
        if (!busy) return;
        output();
        busy = false;
        done = success;
        action->setEnabled(true);
        note->show();
        if (success) {
            progress->setValue(100);
            subtitle->setText(updating() ? uiText("Saiko T1 %1 is installed. Your current theme is unchanged.", "Установлена Saiko T1 %1. Текущая тема сохранена.").arg(package)
                                : apply->isChecked() ? uiText("Both themes are installed. %1 is active.", "Обе темы установлены. Выбрана %1.").arg(theme())
                                                 : uiText("Both themes are installed. Your current theme is unchanged.", "Обе темы установлены. Текущая тема сохранена."));
            note->setText((warning.isEmpty() ? QString() : warning+"\n") +
                          uiText("Sign out and back in to reload the styles and widgets.", "Чтобы обновить стили и виджеты, выйдите из сеанса и войдите снова."));
            settings->setVisible(QFile::exists(QDir::homePath()+"/.local/bin/saikot1-settings"));
            action->setText(uiText("Done", "Готово"));
        } else {
            subtitle->setText(updating() ? uiText("Could not finish the update", "Не удалось завершить обновление") : uiText("Could not finish the installation", "Не удалось завершить установку"));
            note->setText(uiText("Check the messages below and try again.", "Проверьте сообщения ниже и повторите попытку."));
            progress->hide();
            cancel->show();
            details->setChecked(true);
            action->setText(uiText("Try again", "Повторить"));
        }
        action->setFocus();
    }
    void reject() override { if (!busy) QDialog::reject(); }
    void closeEvent(QCloseEvent *event) override {
        if (busy) event->ignore();
        else QDialog::closeEvent(event);
    }
public:
    Setup() {
        setWindowTitle(uiText("Install Saiko T1", "Установка Saiko T1"));
        setWindowIcon(QIcon("saikot1/desktop/SaikoT1.svg"));
        setObjectName("installer");
        setStyleSheet(R"(
            #installer { background:#191a1c; }
            QWidget { color:#f6f7f8; font:14px "Inter","Noto Sans"; }
            #title { font-size:26px; font-weight:650; }
            #subtitle, #note { color:#bfc3c8; }
            #note { font-size:13px; }
            QCheckBox { spacing:10px; padding:3px 0; }
            QCheckBox:disabled { color:#a3a6ac; }
            QCheckBox::indicator { width:17px; height:17px; }
            QPushButton { border-radius:9px; border:1px solid #44474b; padding:10px 18px; background:#2b2d30; }
            QPushButton:hover { background:#383b3f; }
            QPushButton:focus { border-color:#edfafa; }
            QPushButton#action { background:#89dfd2; color:#102523; border-color:transparent; font-weight:600; }
            QPushButton#action:hover { background:#a7eee4; }
            QPushButton#action:focus { border-color:#edfffc; }
            QPushButton#action:disabled { background:#354342; color:#b0d1cc; }
            QProgressBar { background:#34373b; border:0; border-radius:3px; }
            QProgressBar::chunk { background:#89dfd2; border-radius:3px; }
            QPlainTextEdit { background:#101113; border:1px solid #3d4145; border-radius:8px; padding:6px; font:12px monospace; }
        )");
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(26, 24, 26, 24);
        layout->setSpacing(10);
        auto header = new QHBoxLayout;
        auto logo = new QLabel;
        logo->setPixmap(windowIcon().pixmap(QSize(54, 54), devicePixelRatioF()));
        header->addWidget(logo);
        header->addSpacing(6);
        auto heading = new QVBoxLayout;
        heading->setSpacing(2);
        auto title = new QLabel("Saiko T1");
        title->setObjectName("title");
        subtitle->setObjectName("subtitle");
        subtitle->setText(installed.isEmpty() ? uiText("Both themes will be installed for Plasma 6. Choose one for your desktop.", "Установим обе темы для Plasma 6. Выберите оформление рабочего стола.")
                                              : uiText("Installed version %1. Package version %2.", "Установлена версия %1. Версия в пакете — %2.").arg(installed, package));
        heading->addWidget(title);
        heading->addWidget(subtitle);
        header->addLayout(heading, 1);
        layout->addLayout(header);
        const QString notice = qEnvironmentVariable("SAIKOT1_DISTRO_WARNING");
        if (!notice.isEmpty()) {
            auto *label = new QLabel(notice);
            label->setObjectName("distributionWarning");
            label->setTextFormat(Qt::PlainText);
            label->setWordWrap(true);
            label->setStyleSheet("color:#ffd492");
            layout->addWidget(label);
        }
        layout->addSpacing(6);
        auto cards = new QHBoxLayout;
        cards->setSpacing(16);
        auto group = new QButtonGroup(this);
        for (auto *card : {dark, light}) {
            cards->addWidget(card);
            group->addButton(card);
            connect(card, &QAbstractButton::clicked, this, [this]{ apply->setChecked(true); updateChoice(); });
        }
        layout->addLayout(cards);
        const auto config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
        const auto state = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation)+"/saiko-t1-desktop/";
        QString current = QString::fromUtf8(readFile(config+"/kdedefaults/package"));
        if (current.isEmpty()) current = QSettings(config+"/kdeglobals", QSettings::IniFormat).value("KDE/LookAndFeelPackage").toString();
        (current == "org.saiko.t1.light" ? light : dark)->setChecked(true);
        const bool active = QFile::exists(state+"active.json");
        const auto prefs = QJsonDocument::fromJson(readFile(state+"layout.json")).object();
        dock->setChecked(!prefs.value("keep").toBool());
        dock->setEnabled(!active && installed.isEmpty());
        dock->setVisible(dock->isEnabled());
        apply->setObjectName("apply");
        dock->setObjectName("dock");
        apply->setChecked(installed.isEmpty());
        connect(apply, &QCheckBox::toggled, this, [this]{ updateChoice(); });
        updateChoice();
        layout->addSpacing(4);
        layout->addWidget(apply);
        layout->addWidget(dock);
        note->setObjectName("note");
        note->setText(!installed.isEmpty() ? uiText("Both themes will be updated. Leave the selection unchanged to keep your theme, wallpaper, icons and panels.", "Обновятся обе темы. Чтобы сохранить текущую тему, обои, значки и панели, оставьте выбор без изменений.") :
                       active ? uiText("The update keeps your wallpaper and panel layout.", "При обновлении сохранятся обои и расположение панелей.") :
                       uiText("The dock only replaces the stock bottom panel. Your wallpaper and pinned apps stay in place.", "Док заменит только стандартную нижнюю панель. Обои и закреплённые приложения сохранятся."));
        if (versions["older"].toBool()) {
            note->setText(uiText("This package is older than your installed version. Download the latest Saiko T1 release.", "Этот пакет старее установленной версии. Загрузите последний выпуск Saiko T1."));
            action->setEnabled(false);
        }
        note->setWordWrap(true);
        layout->addWidget(note);
        progress->setTextVisible(false);
        progress->setFixedHeight(6);
        progress->hide();
        layout->addWidget(progress);
        log->setReadOnly(true);
        log->setMaximumBlockCount(1200);
        log->setFixedHeight(112);
        log->hide();
        layout->addWidget(log);
        layout->addStretch();
        auto buttons = new QHBoxLayout;
        details->setCheckable(true);
        details->hide();
        settings->hide();
        action->setObjectName("action");
        buttons->addWidget(details);
        buttons->addStretch();
        buttons->addWidget(settings);
        buttons->addWidget(cancel);
        buttons->addWidget(action);
        layout->addLayout(buttons);
        connect(cancel, &QPushButton::clicked, this, &Setup::reject);
        connect(action, &QPushButton::clicked, this, &Setup::start);
        connect(details, &QPushButton::toggled, log, &QPlainTextEdit::setVisible);
        connect(settings, &QPushButton::clicked, this, []{
            QProcess::startDetached(QDir::homePath()+"/.local/bin/saikot1-settings", {}, QDir::homePath());
        });
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("SAIKOT1_SETUP", "1");
        worker.setProcessEnvironment(env);
        worker.setProcessChannelMode(QProcess::MergedChannels);
        connect(&worker, &QProcess::readyReadStandardOutput, this, &Setup::output);
        connect(&worker, &QProcess::finished, this, [this](int code, QProcess::ExitStatus exit){
            finish(exit == QProcess::NormalExit && code == 0);
        });
        connect(&worker, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error){
            if (error == QProcess::FailedToStart) { log->appendPlainText(worker.errorString()); finish(false); }
        });
        action->setDefault(true);
        action->setFocus();
        resize(744, 525);
    }
};

static void configureStyle(QApplication &app) {
    app.setStyle("Fusion");
    auto palette = app.palette();
    palette.setColor(QPalette::Highlight, QColor("#89dfd2"));
    palette.setColor(QPalette::Base, QColor("#2c3033"));
    palette.setColor(QPalette::Text, Qt::white);
    palette.setColor(QPalette::Window, QColor("#191a1c"));
    app.setPalette(palette);
}

#ifndef SAIKOT1_SETUP_TEST
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    configureStyle(app);
    Setup dialog;
    dialog.show();
    return app.exec();
}
#endif
