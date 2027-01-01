// SPDX-License-Identifier: GPL-2.0-or-later
#include "../engine/web.h"
#include <KDBusService>
#include <KWindowSystem>
#include <QWebEngineProfileBuilder>
#include <QWebEngineCookieStore>
#include <QDir>
#include <QIcon>
#include <QLockFile>
#include <QStyle>
#include <QStyleHints>
#include <QSettings>
#include <QAccessible>
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
#include <QAccessibilityHints>
#endif
#include <QTextStream>
#include <sys/stat.h>
#include <unistd.h>
#include "tint.h"
#include "recovery.h"

namespace {
bool privateDirectory(const QString &path) {
    if (!QDir().mkpath(path))
        return false;
    QFileInfo f(path);
    if (!f.isDir() || f.isSymLink() || f.ownerId() != getuid() || f.canonicalFilePath() != path)
        return false;
    return QFile::setPermissions(path,
                                 QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
}
bool validLink(const QUrl &url) {
    return WebTrial::allowed(url) && url.toEncoded().size() <= 2 * 1024 * 1024;
}
bool linksFromArguments(const QStringList &arguments, QList<QUrl> &links) {
    if (arguments.size() > 32)
        return false;
    for (const auto &arg : arguments) {
        if (arg.isEmpty() || arg.startsWith('-') || arg.contains('\\') || arg.contains(QChar::Null))
            return false;
        // Parse external URLs as URLs only. No path, command or search fallback.
        QUrl url(arg, QUrl::StrictMode);
        if (!validLink(url))
            return false;
        links.append(url);
    }
    return true;
}
void openLinks(WebTrial::Window &w, const QList<QUrl> &links, bool initial) {
    if (links.size() > 32 || !std::all_of(links.cbegin(), links.cend(), validLink))
        return;
    if (!initial) {
        if (w.isMinimized())
            w.setWindowState(w.windowState() & ~Qt::WindowMinimized);
        if (w.isFullScreen())
            w.fullscreen();
        w.show();
        KWindowSystem::updateStartupId(w.windowHandle());
        KWindowSystem::activateWindow(w.windowHandle());
    }
    if (links.isEmpty()) {
        if (initial || w.page().site == Blank)
            w.startEdit();
        else
            w.newTab();
        return;
    }
    bool useBlank = initial || (w.page().site == Blank && !w.edit.isModified());
    for (const auto &url : links) {
        w.dismiss();
        const int opener = useBlank ? 0 : w.state.current().id;
        if (!useBlank) {
            w.beforeTabChange();
            w.state.open();
        }
        w.navigate(url, opener);
        useBlank = false;
    }
}
} // namespace

int main(int argc, char **argv) {
    if (getuid() == 0 || geteuid() != getuid())
        return 2;
    umask(0077);
    if (argc == 2 && QByteArray(argv[1]) == "--version") {
        QTextStream(stdout) << "Saiko Focus " FOCUS_VERSION " | Qt WebEngine " << qWebEngineVersion()
                            << " Chromium " << qWebEngineChromiumVersion() << " patches "
                            << qWebEngineChromiumSecurityPatchVersion() << Qt::endl;
        return 0;
    }
    for (const auto key :
         {"QTWEBENGINE_DISABLE_SANDBOX", "QTWEBENGINE_CHROMIUM_FLAGS", "QTWEBENGINE_REMOTE_DEBUGGING",
          "QTWEBENGINEPROCESS_PATH", "QTWEBENGINE_RESOURCES_PATH", "QTWEBENGINE_LOCALES_PATH"})
        if (qEnvironmentVariableIsSet(key)) {
            qCritical("Focus requires an unmodified Qt WebEngine runtime.");
            return 2;
        }
    QStringList args;
    for (int i = 1; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    QList<QUrl> links;
    if (!linksFromArguments(args, links)) {
        qCritical("Focus only accepts HTTP(S) links without credentials.");
        return 2;
    }
    QApplication app(argc, argv);
    app.setApplicationName("Focus");
    app.setOrganizationDomain("saiko.org");
    app.setDesktopFileName("org.saiko.Focus");
    app.setApplicationDisplayName("Saiko Focus Preview");
    app.setApplicationVersion(FOCUS_VERSION);
    app.setWindowIcon(QIcon(":/assets/focus/focus.svg"));
    app.setQuitOnLastWindowClosed(true);
    KDBusService service(KDBusService::Unique);
    const auto root = QDir::homePath() + "/.local/share/org.saiko.Focus.RC1";
    const auto data = root + "/Profile";
    if (!privateDirectory(root) || !privateDirectory(data))
        return 3;
    QLockFile lock(root + "/instance.lock");
    lock.setStaleLockTime(0);
    if (!lock.tryLock(0))
        return 3;
    const auto config = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    const QSettings kde(config + "/kdeglobals", QSettings::IniFormat);
    const qreal motionFactor = kde.value("KDE/AnimationDurationFactor", 1.).toDouble();
    bool animate = app.style()->styleHint(QStyle::SH_Widget_Animate) && motionFactor > 0.;
    bool persistentBar = kde.value("SaikoT1/AlwaysShowScrollBars", false).toBool() ||
                         QAccessible::isActive();
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
    if (const auto *a = app.styleHints()->accessibility()) {
        persistentBar |= a->contrastPreference() == Qt::ContrastPreference::HighContrast;
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
        animate &= a->motionPreference() != Qt::MotionPreference::ReducedMotion;
#endif
    }
#endif
    // Built-in presentation features only. External flags remain forbidden.
    // Set these before the first profile initializes Qt WebEngine.
    QByteArrayList presentation;
    if (!persistentBar)
        presentation << "--enable-features=FluentOverlayScrollbar";
    if (!animate)
        presentation << "--force-prefers-reduced-motion";
    if (!presentation.isEmpty())
        qputenv("QTWEBENGINE_CHROMIUM_FLAGS", presentation.join(' '));
    WebTrial::RequestPolicy policy{QUrl()};
    using Profile = QWebEngineProfile;
    QWebEngineProfileBuilder builder;
    builder.setPersistentStoragePath(data)
        .setCachePath(root + "/Cache")
        .setHttpCacheType(Profile::MemoryHttpCache)
        .setPersistentCookiesPolicy(Profile::OnlyPersistentCookies)
        .setPersistentPermissionsPolicy(Profile::PersistentPermissionsPolicy::AskEveryTime);
    std::unique_ptr<Profile> profile(builder.createProfile("Focus"));
    if (!profile || profile->isOffTheRecord() || profile->persistentStoragePath() != data ||
        profile->persistentCookiesPolicy() != Profile::OnlyPersistentCookies ||
        profile->httpCacheType() != Profile::MemoryHttpCache ||
        !profile->additionalTrustedCertificates().empty())
        return 4;
    const bool light = app.palette().window().color().lightnessF() > .5;
    WebTrial::configure(*profile, policy, animate);
    profile->setPushServiceEnabled(false);
    profile->setSpellCheckEnabled(false);
    profile->settings()->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, true);
    profile->settings()->setAttribute(QWebEngineSettings::WebRTCPublicInterfacesOnly, true);
    profile->cookieStore()->setCookieFilter(
        [](const QWebEngineCookieStore::FilterRequest &r) { return !r.thirdParty; });
    DeepSeekProvider deepSeek;
    WebTrial::Window window(*profile, light, false, animate);
    // QVariantAnimation does not apply the KDE multiplier itself.
    window.sheet.expansionMs = animate ? qRound(140. * qMin(motionFactor,10.)) : 0;
    // Declare the Quick rendering backend before the first Wayland mapping.
    // The first actual WebEngine view must not replace the visible toplevel.
    QQuickWidget backend(&window);
    backend.setFocusPolicy(Qt::NoFocus);
    backend.setAttribute(Qt::WA_TransparentForMouseEvents);
    backend.resize(1,1);
    backend.hide();
    MetaTint tint(window);
    window.sites.attach(root);
    window.attachProvider(root);
    window.attachDeepSeek(&deepSeek);
    Resume::Controller recovery(window,root);
    window.optics.useWindowMaterial(true);
    window.optics.start(true);
    QObject::connect(&service, &KDBusService::activateRequested, &window,
                     [&](const QStringList &arguments, const QString &) {
                         QList<QUrl> incoming;
                         if (linksFromArguments(arguments.mid(1), incoming))
                             openLinks(window, incoming, false);
                     });
    QObject::connect(&service, &KDBusService::openRequested, &window,
                     [&](const QList<QUrl> &urls) { openLinks(window, urls, false); });
    window.show();
    if (!recovery.resume(links))
        openLinks(window, links, true);
    return app.exec();
}
