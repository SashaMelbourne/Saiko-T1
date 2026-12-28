// SPDX-License-Identifier: GPL-2.0-or-later
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QFontInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>

static QString ui(const char *english, const char *russian)
{
    return QString::fromUtf8(QLocale().language() == QLocale::Russian ? russian : english);
}

class Store final : public QObject {
    Q_OBJECT
    QDir dir;
public:
    explicit Store(const QString &path) : dir(path) {}
    Q_INVOKABLE QVariantMap read(bool selected) const {
        QFile f(dir.filePath(selected ? "selected.json" : "draft.json"));
        if (!f.open(QIODevice::ReadOnly)) return {};
        const auto obj = QJsonDocument::fromJson(f.read(65536)).object();
        return obj.value("schema").toInt() == 1 ? obj.toVariantMap() : QVariantMap{};
    }
    Q_INVOKABLE bool write(bool selected, QVariantMap state) {
        if (!dir.mkpath(".")) return false;
        QSaveFile f(dir.filePath(selected ? "selected.json" : "draft.json"));
        state.insert("schema", 1);
        state.insert("savedAt", QDateTime::currentDateTime().toString(Qt::ISODateWithMs));
        const auto data = QJsonDocument::fromVariant(state).toJson();
        return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit();
    }
};

static QString url(const QString &path) {
    return QFileInfo(path).isFile() ? QUrl::fromLocalFile(path).toString() : QString();
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setApplicationName("saiko-t1-clock-studio");
    app.setApplicationDisplayName(ui("Saiko T1 · Clock glass", "Saiko T1 · Стекло часов"));
    app.setWindowIcon(QIcon::fromTheme("preferences-system-time"));
    if (argc < 2) return 1;
    const auto args = app.arguments();
    QDir studio(args.at(1));
    QDir root(studio.absoluteFilePath("../.."));
    QQuickStyle::setStyle("org.kde.desktop");
    auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    auto config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    auto state = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
    const bool check = args.size() == 4 && args.at(2) == "--check";
    Store store(check ? args.at(3) + "/test-state" : state + "/saiko-t1/clock-studio");
    QSettings profile(config + "/saiko-t1/glass.ini", QSettings::IniFormat);
    const auto current = profile.value("SaikoT1/Image").toUrl().toLocalFile();
    QVariantList photos;
    int index = -1;
    bool day = false;
    auto add = [&](QString label, QString night, QString light) {
        if (night.isEmpty() && light.isEmpty()) return;
        if (!current.isEmpty() && (url(current) == night || url(current) == light)) {
            index = photos.size();
            day = url(current) == light && light != night;
        }
        photos.append(QVariantMap{{"name",label}, {"dark",night.isEmpty()?light:night},
                                  {"light",light.isEmpty()?night:light}});
    };
    QString packs = data + "/plasma/wallpapers/org.saiko.";
    auto pack = [&](QString label, QString id, QString ext) {
        const auto path = packs + id + "/contents/media/";
        add(label, url(path + "Dark." + ext), url(path + "Light." + ext));
    };
    pack(ui("White Stag", "Белый олень"),"whitestag","jpg");
    const auto paths = root.absoluteFilePath("wallpapers/Still/4K/");
    for (const auto &file : QDir(paths + "Тёмные").entryList({"*.png"}, QDir::Files, QDir::Name))
        add(QFileInfo(file).completeBaseName().section(" — ",-1),
            url(paths+"Тёмные/"+file),url(paths+"Светлые/"+file));
    pack(ui("Scarlet Gust", "Алый ветер"), "scarlet.gust.soft", "png");
    if (index < 0 && !url(current).isEmpty()) add(ui("My wallpaper", "Мои обои"),url(current),url(current));
    photos.append(QVariantMap{{"name",ui("Refraction test", "Проверка преломления")}, {"dark",""}, {"light",""}});
    profile.beginGroup("Clock");
    auto pct = [&](QString key, int fallback) {
        return qBound(0,profile.value(key, fallback).toInt(),100);
    };
    QVariantMap globals{{"glassDepth",pct("glassDepth",80)},
        {"refraction",pct("refraction",90)}, {"glassBlur",pct("glassBlur",35)},
        {"reflections",pct("reflections",65)},
        {"windowSaturation",qBound(0,profile.value("windowSaturation",120).toInt(),160)}};
    QQmlApplicationEngine engine;
    engine.setInitialProperties({{"storage",QVariant::fromValue(&store)}, {"photos",photos},
        {"globals",globals}, {"initialPhoto",qMax(0,index)}, {"initialDay",day},
        {"density",(pct("glass",75)-60)/80.}, {"hasGlint",bool(pct("glint",1))}});
    engine.load(QUrl::fromLocalFile(app.applicationDirPath()+"/Studio.qml"));
    if (engine.rootObjects().isEmpty()) return 2;
    std::unique_ptr<QObject> test;
    if (check) {
        auto *digits = engine.rootObjects().first()->findChild<QObject *>("previewDigits");
        if (!digits) return 6;
        QFontInfo info(qvariant_cast<QFont>(digits->property("font")));
        qInfo() << "Clock face:" << info.family() << info.styleName() << info.pixelSize();
        auto *date = engine.rootObjects().first()->findChild<QObject *>("previewDate");
        if (!date) return 6;
        QFontInfo dateFont(qvariant_cast<QFont>(date->property("font")));
        qInfo() << "Date face:" << dateFont.family() << dateFont.styleName() << dateFont.pixelSize();
        if (dateFont.pixelSize() != 22 || dateFont.weight() != QFont::Normal ||
            date->property("color").value<QColor>().alpha() != 153) return 8;
        QQmlComponent tests(&engine, QUrl::fromLocalFile(studio.filePath("Check.qml")));
        test.reset(tests.createWithInitialProperties({{"studio",QVariant::fromValue(engine.rootObjects().first())},
                                                      {"output",args.at(3)}}));
        if (!test) { qWarning() << tests.errors(); return 3; }
        QTimer::singleShot(45000,&app,[]{QCoreApplication::exit(4);});
    }
    const int result = app.exec();
    if (result != 0 || !check) return result;
    // A hidden glyph layer can silently render plain text. Detect that by
    // comparing the preview area only, without any of the changed controls.
    auto changed = [&](QString a, QString b) {
        QImage first(args.at(3) + "/" + a + ".png"), second(args.at(3) + "/" + b + ".png");
        if (first.isNull() || first.size() != second.size()) return false;
        int count = 0;
        for (int y = first.height()/6; y < first.height()*3/4; ++y)
            for (int x = first.width()/10; x < first.width()*11/20; ++x)
                if (qAbs(qGray(first.pixel(x,y))-qGray(second.pixel(x,y))) > 3) ++count;
        qInfo() << a << b << count << "changed pixels";
        return count > 100;
    };
    return changed("flat","installed") && changed("bend","straight") ? 0 : 7;
}
#include "main.moc"
