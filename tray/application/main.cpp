#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP) && defined(SYNCTHING_APP_DYNAMIC_STYLE)
#define QT_UTILITIES_GUI_QTQUICK
#endif

#ifdef GUI_QTWIDGETS
#include "./singleinstance.h"

#include "../gui/trayicon.h"
#include "../gui/traywidget.h"
#ifdef SYNCTHINGTRAY_SETUP_TOOLS_ENABLED
#include "../gui/helper.h"
#endif
#endif

#include <syncthingwidgets/misc/syncthinglauncher.h>
#if defined(GUI_QTWIDGETS)
#include <syncthingwidgets/settings/settings.h>
#include <syncthingwidgets/settings/settingsdialog.h>
#include <syncthingwidgets/webview/webviewdialog.h>
#endif
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_APP)
#include <syncthingwidgets/quick/app.h>
#include <syncthingwidgets/quick/appservice.h>
#if !defined(Q_OS_ANDROID)
#include <syncthingwidgets/quick/helpers.h>
#endif
#endif
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
#include <syncthingwidgets/quick/quickui.h>
#endif

#include <syncthingmodel/syncthingicons.h>

#include <syncthingconnector/syncthingconfig.h>
#include <syncthingconnector/syncthingprocess.h>
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
#include <syncthingconnector/syncthingservice.h>
#endif

#ifdef SYNCTHINGTRAY_USE_LIBSYNCTHING
#include <syncthing/interface.h>
#endif

#include "resources/config.h"
#include "resources/qtconfig.h"

#include <c++utilities/application/argumentparser.h>
#include <c++utilities/application/commandlineutils.h>
#include <c++utilities/io/ansiescapecodes.h>
#include <c++utilities/misc/parseerror.h>

#include <qtutilities/misc/dialogutils.h>
#include <qtutilities/resources/importplugin.h>
#include <qtutilities/resources/qtconfigarguments.h>
#include <qtutilities/resources/resources.h>
#include <qtutilities/settingsdialog/qtsettings.h>

#ifdef SYNCTHINGTRAY_SETUP_TOOLS_ENABLED
#include <c++utilities/misc/signingkeys.h>
#include <c++utilities/misc/verification.h>
#include <qtutilities/setup/updater.h>
#endif

#include <QNetworkAccessManager>
#include <QSettings>
#include <QStringBuilder>

#ifdef GUI_QTWIDGETS
#include <QApplication>
#include <QMessageBox>
using QtApp = QApplication;
#else
#include <QGuiApplication>
using QtApp = QGuiApplication;
#endif

#ifdef SYNCTHINGWIDGETS_HAS_SCHEME_HANDLER
#include <QWebEngineUrlScheme>
#endif

#include <cstdlib>
#include <iostream>

#ifdef Q_OS_ANDROID
#include <QDebug>
#include <QLocale>
#include <QSslSocket>
#include <QtCore/private/qandroidextras_p.h>
#endif

using namespace std;
using namespace CppUtilities;
using namespace Data;

#if defined(GUI_QTWIDGETS) || defined(GUI_QTQUICK)
using namespace QtGui;
#endif

// import static plugins
#include <QtPlugin>
#if defined(QT_FORK_AWESOME_ICON_ENGINE_STATIC)
Q_IMPORT_PLUGIN(ForkAwesomeIconEnginePlugin)
#endif
#if defined(SYNCTHINGWIDGETS_STATIC) && defined(GUI_QTQUICK)
Q_IMPORT_PLUGIN(MainPlugin)
#endif
ENABLE_QT_RESOURCES_OF_STATIC_DEPENDENCIES

#ifdef GUI_QTWIDGETS

#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
static void handleServiceError(const QString &context, const QString &name, const QString &message)
{
    auto *const msgBox = new QMessageBox;
    msgBox->setAttribute(Qt::WA_DeleteOnClose);
    msgBox->setIcon(QMessageBox::Critical);
    msgBox->setText(QCoreApplication::translate("main", "Unable to ") + context);
    msgBox->setInformativeText(name % QStringLiteral(":\n") % message);
    msgBox->show();
}
#endif

// define public key and signature extension depending on verification backend
#ifdef SYNCTHINGTRAY_SETUP_TOOLS_ENABLED
#ifdef SYNCTHINGTRAY_USE_LIBSYNCTHING
#define SYNCTHINGTRAY_SIGNATURE_EXTENSION ".stsigtool.sig"
#define SYNCTHINGTRAY_SIGNING_KEYS SigningKeys::stsigtool
#else
#define SYNCTHINGTRAY_SIGNATURE_EXTENSION ".openssl.sig"
#define SYNCTHINGTRAY_SIGNING_KEYS SigningKeys::openssl
#endif
#endif

QObject *parentObject = nullptr;

/*!
 * \brief Configures the connection for the local Syncthing instance (e.g. one started via Homebrew or systemd) on first launch.
 * \returns Returns whether a usable local Syncthing config was found so the wizard does not need to be shown.
 */
static bool configureLocalSyncthingOnFirstLaunch(Settings::Settings &settings)
{
    if (!settings.firstLaunch || settings.fakeFirstLaunch) {
        return false;
    }
    const auto configFilePath = Data::SyncthingConfig::locateConfigFile();
    auto config = Data::SyncthingConfig();
    if (configFilePath.isEmpty() || !config.restore(configFilePath) || config.guiAddress.isEmpty() || config.guiApiKey.isEmpty()) {
        return false;
    }
    settings.connection.addConfigFromWizard(config);
    settings.firstLaunch = false;
    Settings::save();
    return true;
}

static int initSyncthingTray(bool windowed, bool waitForTray, const Argument &connectionConfigArg)
{
    // get settings
    auto &settings = Settings::values();
    configureLocalSyncthingOnFirstLaunch(settings);
    static const auto defaultConnection = std::vector<const char *>({ "" });
    const auto &connectionConfigurations
        = connectionConfigArg.isPresent() && !connectionConfigArg.values().empty() ? connectionConfigArg.values() : defaultConnection;

    // handle "windowed" case
    if (windowed) {
        // launch Syncthing if configured
        settings.launcher.autostart();

        // show a window for each connection
        for (const auto *const connectionConfig : connectionConfigurations) {
            auto *const trayWidget = new TrayWidget(nullptr);
            trayWidget->setAttribute(Qt::WA_DeleteOnClose);
            trayWidget->show();
            trayWidget->applySettings(QString::fromLocal8Bit(connectionConfig));
        }
        return 0;
    }

#ifndef QT_NO_SYSTEMTRAYICON
    // check whether system tray is available
    if (!QSystemTrayIcon::isSystemTrayAvailable() && !waitForTray) {
        QMessageBox::critical(nullptr, QApplication::applicationName(),
            QApplication::translate("main",
                "The system tray is (currently) not available. You could open the tray menu as a regular window using the --windowed flag, though."
                "It is also possible to start Syncthing Tray with --wait to wait until the system tray becomes available instead of showing this "
                "message."));
        return -1;
    }

    // launch Syncthing if configured
    settings.launcher.autostart();

    // show a tray icon for each connection
    TrayWidget *widget = nullptr;
    for (const auto *const connectionConfig : connectionConfigurations) {
        auto *const trayIcon = new TrayIcon(QString::fromLocal8Bit(connectionConfig), parentObject);
        trayIcon->show();
        widget = &trayIcon->trayMenu().widget();
    }

    // show wizard on first launch
    if (widget && (settings.firstLaunch || settings.fakeFirstLaunch)) {
        widget->showWizard();
    }
    return 0;

#else
    // show error if system tray is not supported by Qt
    QMessageBox::critical(nullptr, QApplication::applicationName(),
        QApplication::translate("main",
            "The Qt libraries have not been built with tray icon support. You could open the tray menu as a regular "
            "window using the -w flag, though."));
    return -2;
#endif
}

static void trigger(bool tray, bool webUi, bool wizard, bool quickGui)
{
    if (TrayWidget::instances().empty() || !(tray || webUi || wizard || quickGui)) {
        return;
    }
    auto *const trayWidget = TrayWidget::instances().front();
    if (webUi) {
        trayWidget->showWebUI();
    }
    if (tray) {
        trayWidget->showUsingPositioningSettings();
    }
    if (wizard) {
        trayWidget->showWizard();
    }
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    if (quickGui) {
        trayWidget->showQtQuickGui();
    }
#else
    Q_UNUSED(quickGui)
#endif
}

static void shutdownSyncthingTray()
{
    Settings::save();
    if (const auto &error = Settings::values().error; !error.isEmpty()) {
        QMessageBox::critical(nullptr, QCoreApplication::applicationName(), error);
    }
    Settings::Launcher::terminate();
}

#endif

#if defined(Q_OS_WIN) && defined(LIB_SYNCTHING_CONNECTOR_SUPPORT_WINDOWS_SERVICE)
static QString serviceNameFromArg(ConfigValueArgument &arg)
{
    return QString::fromUtf8(arg.firstValueOr("syncthing")).trimmed();
}
#endif

static int runApplication(int argc, const char *const *argv)
{
    // setup argument parser
    auto parser = ArgumentParser();
    auto qtConfigArgs = QT_CONFIG_ARGUMENTS();
    auto insecureArg = ConfigValueArgument("insecure", '\0', "allow any self-signed certificate");
    insecureArg.setFlags(Argument::Flags::Deprecated, true); // hide as it is only for development
#ifdef GUI_QTWIDGETS
    auto windowedArg = ConfigValueArgument("windowed", 'w', "opens the tray menu as a regular window");
    auto showWebUiArg = ConfigValueArgument("webui", '\0', "instantly shows the web UI - meant for creating shortcut to web UI");
    auto triggerArg = ConfigValueArgument("trigger", '\0', "instantly shows the left-click tray menu - meant for creating a shortcut");
    auto showWizardArg = ConfigValueArgument("show-wizard", '\0', "instantly shows the setup wizard");
    auto assumeFirstLaunchArg = ConfigValueArgument("assume-first-launch", '\0', "assumes first launch");
    assumeFirstLaunchArg.setFlags(Argument::Flags::Deprecated, true); // hide as it is debug-only
    auto wipArg = ConfigValueArgument("wip", '\0', "enables WIP features");
    wipArg.setFlags(Argument::Flags::Deprecated, true); // hide as it is debug-only
    auto waitForTrayArg = ConfigValueArgument("wait", '\0',
        "wait until the system tray becomes available instead of showing an error message if the system tray is not available on start-up");
    auto connectionArg = ConfigValueArgument("connection", '\0', "specifies one or more connection configurations to be used", { "config name" });
    connectionArg.setRequiredValueCount(Argument::varValueCount);
    auto configPathArg = ConfigValueArgument("config-dir-path", '\0', "specifies the path to the configuration directory", { "path" });
    configPathArg.setEnvironmentVariable(PROJECT_VARNAME_UPPER "_CONFIG_DIR");
    auto singleInstanceArg = Argument("single-instance", '\0', "does nothing if a tray icon is already shown");
    auto newInstanceArg = Argument("new-instance", '\0', "disable the usual single-process behavior");
    auto replaceArg = Argument("replace", '\0', "replaces a currently running instance");
    auto quitArg = OperationArgument("quit", '\0', "quits the currently running instance");
    quitArg.setFlags(Argument::Flags::Deprecated, true); // hide as only used internally for --replace
    auto &widgetsGuiArg = qtConfigArgs.qtWidgetsGuiArg();
    widgetsGuiArg.setDescription("shows a tray icon for Syncthing");
    widgetsGuiArg.addSubArguments({ &windowedArg, &showWebUiArg, &triggerArg, &waitForTrayArg, &connectionArg, &configPathArg, &singleInstanceArg,
        &newInstanceArg, &replaceArg, &showWizardArg, &assumeFirstLaunchArg, &wipArg, &insecureArg });
#endif
#ifdef GUI_QTQUICK
    auto &quickGuiArg = qtConfigArgs.qtQuickGuiArg();
    quickGuiArg.setDescription("opens an additional UI to run and access Syncthing");
    auto modeArg = ConfigValueArgument("mode", '\0', "whether to start the mobile-optimized app or the regular desktop UI", { "mode" });
    modeArg.setPreDefinedCompletionValues(QuickUI::modes().data());
    quickGuiArg.addSubArgument(&modeArg);
    quickGuiArg.addSubArgument(&insecureArg);
#ifdef GUI_QTWIDGETS
    // add argument for QML debugger to widgetsGuiArg as well if both GUI types are enabled for using QQuickWidget
    if (quickGuiArg.subArguments().size() > 1) {
        widgetsGuiArg.addSubArgument(quickGuiArg.subArguments()[1]);
    }
#endif
#endif
#ifdef SYNCTHINGTRAY_USE_LIBSYNCTHING
    auto cliArg = OperationArgument("cli", 'c', "runs Syncthing's CLI");
    auto cliHelp = ConfigValueArgument("help", 'h', "shows help for Syncthing's CLI");
    cliArg.setRequiredValueCount(Argument::varValueCount);
    cliArg.setFlags(Argument::Flags::Greedy, true);
    cliArg.setValueCompletionBehavior(ValueCompletionBehavior::PreDefinedValues | ValueCompletionBehavior::InvokeCallback);
    cliArg.setCallback([](const ArgumentOccurrence &occurrence) { std::exit(static_cast<int>(LibSyncthing::runCli(occurrence.values))); });
    cliArg.setSubArguments({ &cliHelp });
    auto syncthingArg = OperationArgument("syncthing", '\0', "runs Syncthing");
    auto syncthingHelp = ConfigValueArgument("help", 'h', "lists Syncthing's top-level commands");
#if defined(Q_OS_WIN) && defined(LIB_SYNCTHING_CONNECTOR_SUPPORT_WINDOWS_SERVICE)
    auto asServiceHelp = ConfigValueArgument("as-service", '\0', "runs Syncthing as a Windows service");
#endif
    syncthingArg.setRequiredValueCount(Argument::varValueCount);
    syncthingArg.setFlags(Argument::Flags::Greedy, true);
    syncthingArg.setValueCompletionBehavior(ValueCompletionBehavior::PreDefinedValues | ValueCompletionBehavior::InvokeCallback);
    syncthingArg.setCallback([](const ArgumentOccurrence &occurrence) {
        auto values = occurrence.values;
#if defined(Q_OS_WIN) && defined(LIB_SYNCTHING_CONNECTOR_SUPPORT_WINDOWS_SERVICE)
        auto asService = false;
        if (const auto it = std::find_if(values.begin(), values.end(), [](const char *arg) { return std::strcmp(arg, "--as-service") == 0; });
            it != values.end()) {
            asService = true;
            values.erase(it);
        } else if (qEnvironmentVariableIsSet("SYNCTHINGTRAY_AS_SERVICE")) {
            asService = true;
        }
        if (asService && !qEnvironmentVariableIsSet("STMONITORED")) {
            qputenv("STMONITORED", "yes");
            qputenv("STNORESTART", "yes");
            std::exit(runAsWindowsService(
                [values] {
#ifdef SYNCTHINGTRAY_USE_LIBSYNCTHING
                    return static_cast<int>(LibSyncthing::runCommand(values));
#endif
                },
                [] {
#ifdef SYNCTHINGTRAY_USE_LIBSYNCTHING
                    LibSyncthing::stopSyncthing();
#endif
                }));
        }
#endif
        std::exit(static_cast<int>(LibSyncthing::runCommand(values)));
    });
#if defined(Q_OS_WIN) && defined(LIB_SYNCTHING_CONNECTOR_SUPPORT_WINDOWS_SERVICE)
    syncthingArg.setSubArguments({ &syncthingHelp, &asServiceHelp });
#else
    syncthingArg.setSubArguments({ &syncthingHelp });
#endif
#endif
#if defined(Q_OS_WIN) && defined(LIB_SYNCTHING_CONNECTOR_SUPPORT_WINDOWS_SERVICE)
    auto installServiceArg = OperationArgument("install-service", '\0', "installs Syncthing as a Windows service");
    auto uninstallServiceArg = OperationArgument("uninstall-service", '\0', "uninstalls Syncthing Windows service");
    auto enableServiceArg = OperationArgument("enable-service", '\0', "enables Syncthing Windows service auto-start");
    auto disableServiceArg = OperationArgument("disable-service", '\0', "disables Syncthing Windows service auto-start");
    auto startServiceArg = OperationArgument("start-service", '\0', "starts Syncthing Windows service");
    auto stopServiceArg = OperationArgument("stop-service", '\0', "stops Syncthing Windows service");
    auto serviceNameArg = ConfigValueArgument("name", '\0', "service name (default: \"syncthing\")", { "name" });
    auto homeDirArg = ConfigValueArgument("home", '\0', "path to Syncthing configuration and data directory", { "path" });
    auto logFileArg = ConfigValueArgument("log-file", '\0', "path to Syncthing log file", { "path" });
    installServiceArg.setSubArguments({ &serviceNameArg, &homeDirArg, &logFileArg });
    uninstallServiceArg.setSubArguments({ &serviceNameArg });
    enableServiceArg.setSubArguments({ &serviceNameArg });
    disableServiceArg.setSubArguments({ &serviceNameArg });
    startServiceArg.setSubArguments({ &serviceNameArg });
    stopServiceArg.setSubArguments({ &serviceNameArg });
    installServiceArg.setCallback([argc, argv, &serviceNameArg, &homeDirArg, &logFileArg](const ArgumentOccurrence &) mutable {
        auto app = QCoreApplication(argc, const_cast<char **>(argv));
        const auto serviceName = serviceNameFromArg(serviceNameArg);
        const auto homeDir = QString(homeDirArg.isPresent() ? QString::fromLocal8Bit(homeDirArg.firstValue()) : QString());
        const auto logFile = QString(logFileArg.isPresent() ? QString::fromLocal8Bit(logFileArg.firstValue()) : QString());
        std::exit(handleInstallService(serviceName, homeDir, logFile));
    });
    uninstallServiceArg.setCallback(
        [&serviceNameArg](const ArgumentOccurrence &) { std::exit(handleUninstallService(serviceNameFromArg(serviceNameArg))); });
    enableServiceArg.setCallback(
        [&serviceNameArg](const ArgumentOccurrence &) { std::exit(handleEnableService(serviceNameFromArg(serviceNameArg), true)); });
    disableServiceArg.setCallback(
        [&serviceNameArg](const ArgumentOccurrence &) { std::exit(handleEnableService(serviceNameFromArg(serviceNameArg), false)); });
    startServiceArg.setCallback([&serviceNameArg](const ArgumentOccurrence &) { std::exit(handleStartService(serviceNameFromArg(serviceNameArg))); });
    stopServiceArg.setCallback([&serviceNameArg](const ArgumentOccurrence &) { std::exit(handleStopService(serviceNameFromArg(serviceNameArg))); });
#endif
#ifdef Q_OS_ANDROID
    auto serviceArg = OperationArgument("service", '\0', "runs service");
#endif

    parser.setMainArguments({
#ifdef GUI_QTWIDGETS
        &widgetsGuiArg,
#endif
#ifdef GUI_QTQUICK
        &quickGuiArg,
#endif
#ifdef SYNCTHINGTRAY_USE_LIBSYNCTHING
        &cliArg, &syncthingArg,
#endif
#if defined(Q_OS_WIN) && defined(LIB_SYNCTHING_CONNECTOR_SUPPORT_WINDOWS_SERVICE)
        &installServiceArg, &uninstallServiceArg, &enableServiceArg, &disableServiceArg, &startServiceArg, &stopServiceArg,
#endif
#ifdef Q_OS_ANDROID
        &serviceArg,
#endif
        &parser.noColorArg(), &parser.helpArg(),
#ifdef GUI_QTWIDGETS
        &quitArg
#endif
    });

    // parse arguments
#if defined(Q_OS_ANDROID)
    qDebug() << "Parsing CLI arguments";
    parser.setExitFunction([](int status) {
        qWarning() << "Unable to parse CLI arguments, exiting early";
        std::exit(status);
    });
#endif
    parser.parseArgs(argc, argv);
    if (parser.helpArg().isPresent()) {
        return EXIT_SUCCESS;
    }

    // configure Qt Widgets GUI and Qt Quick GUI desktop mode
#if defined(GUI_QTWIDGETS)
    const auto widgetsGuiPresent = widgetsGuiArg.isPresent();
#else
    constexpr auto widgetsGuiPresent = false;
#endif
#if defined(GUI_QTQUICK)
    const auto mode = std::string_view(modeArg.firstValueOr(QuickUI::primaryMode().data()));
#endif
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
#ifndef GUI_QTWIDGETS
#error "Qt Widgets GUI needs to be enabled to compile with desktop mode support of Qt Quick GUI."
#endif
    const auto quickDesktopGuiPresent = quickGuiArg.isPresent() && mode == "desktop";
#else
    constexpr auto quickDesktopGuiPresent = false;
#endif

#ifdef GUI_QTWIDGETS
    // quit already running application if quit is present
    static auto firstRun = true;
    if (quitArg.isPresent() && !firstRun) {
        std::cerr << EscapeCodes::Phrases::Info << "Quitting as told by another instance" << EscapeCodes::Phrases::EndFlush;
        QCoreApplication::quit();
        return EXIT_SUCCESS;
    }
#endif

#if defined(Q_OS_ANDROID) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_APP)
    if (serviceArg.isPresent()) {
        qDebug() << "Initializing service";
        SET_QT_APPLICATION_INFO;
        auto androidService = QAndroidService(argc, const_cast<char **>(argv));
#ifdef SYNCTHINGTRAY_GUI_CODE_IN_SERVICE
        qputenv("QT_QPA_PLATFORM", "minimal"); // cannot use android platform as it would get stuck without activity
        auto guiApp = QGuiApplication(argc, const_cast<char **>(argv)); // need GUI app for using QIcon and such
#endif

        qDebug() << "Qt locale (service): " << QLocale();
        LOAD_QT_TRANSLATIONS;

        auto serviceApp = AppService(insecureArg.isPresent());
        qDebug() << "Executing service";
        const auto res = androidService.exec();
        qDebug() << "Qt service event loop exited with return code " << res;
        return res;
    }
#endif

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_APP)
    if (quickGuiArg.isPresent() && mode == "app") {
        qDebug() << "Initializing Qt Quick GUI to launch app";
#ifdef SYNCTHINGTRAY_FORCE_VULKAN
        // force Vulkan RHI backend to test it on Android or other platforms where setting an env variable is not so easy
        qputenv("QSG_RHI_BACKEND", "vulkan");
        qputenv("QSG_INFO", "1");
#endif
        SET_QT_APPLICATION_INFO;
        auto app = QtApp(argc, const_cast<char **>(argv));
#if defined(Q_OS_ANDROID)
        qDebug() << "Qt locale: " << QLocale();
#endif
        LOAD_QT_TRANSLATIONS;
#if defined(Q_OS_ANDROID) && !defined(QT_NO_SSL)
        qDebug() << "TLS support available: " << QSslSocket::supportsSsl();
#endif
        qtConfigArgs.applySettings(true);
#if !defined(Q_OS_ANDROID)
        auto appService = AppService(insecureArg.isPresent());
#endif
        auto quickApp = App(insecureArg.isPresent());
#if !defined(Q_OS_ANDROID)
        connectAppAndService(quickApp, appService);
        appService.broadcastLauncherStatus();
#endif
        const auto res = app.exec();
#if defined(Q_OS_ANDROID)
        qDebug() << "Qt UI event loop exited with return code " << res;
#endif
        return res;
    }
#endif

    // quit unless Qt Widgets GUI or Qt Quick GUI in desktop mode should be shown
    if (!widgetsGuiPresent && !quickDesktopGuiPresent) {
#ifdef GUI_QTQUICK
        if (quickGuiArg.isPresent()) {
            std::cerr << EscapeCodes::Phrases::Error << "The specified mode \"" << mode << "\" for the Qt Quick GUI is invalid."
                      << EscapeCodes::Phrases::EndFlush;
            std::cerr << "Valid modes are: " << QuickUI::modes() << '\n';
            return EXIT_FAILURE;
        }
#endif
        return EXIT_SUCCESS;
    }

#ifdef GUI_QTWIDGETS
    // handle override for config dir
    if (const char *const configPathDir = configPathArg.firstValue()) {
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, QString::fromLocal8Bit(configPathDir));
    }

    // do first-time initializations
    if (firstRun) {
        firstRun = false;
        SET_QT_APPLICATION_INFO;

#ifdef SYNCTHINGWIDGETS_HAS_SCHEME_HANDLER
        auto scheme = QWebEngineUrlScheme(QByteArrayLiteral("st"));
        scheme.setSyntax(QWebEngineUrlScheme::Syntax::Path);
        scheme.setFlags(QWebEngineUrlScheme::SecureScheme | QWebEngineUrlScheme::LocalScheme | QWebEngineUrlScheme::LocalAccessAllowed
            | QWebEngineUrlScheme::ViewSourceAllowed | QWebEngineUrlScheme::FetchApiAllowed);
        QWebEngineUrlScheme::registerScheme(scheme);
#endif

        auto application = QApplication(argc, const_cast<char **>(argv));
        QGuiApplication::setQuitOnLastWindowClosed(false);
#if defined(Q_OS_ANDROID)
        qDebug() << "Running Qt Widgets GUI";
#if !defined(QT_NO_SSL)
        qDebug() << "TLS support available: " << QSslSocket::supportsSsl();
#endif
#endif
        // stop possibly running instance if --replace is present
        if (replaceArg.isPresent()) {
            const char *const replaceArgs[] = { parser.executable(), quitArg.name() };
            SingleInstance::passArgsToRunningInstance(2, replaceArgs, SingleInstance::applicationId(), true);
        }
        auto singleInstance = SingleInstance(argc, argv, newInstanceArg.isPresent(), replaceArg.isPresent());
        QObject::connect(&singleInstance, &SingleInstance::newInstance, &runApplication);
        Settings::restore();
        auto &settings = Settings::values();
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
        settings.appearance.applyRhiBackend();
#endif
        settings.qt.disableNotices();
        settings.qt.apply();
        qtConfigArgs.applySettings(true);
#ifdef QT_UTILITIES_GUI_QTQUICK
        qtConfigArgs.applySettingsForQuickGui();
#endif
        if (assumeFirstLaunchArg.isPresent()) {
            settings.fakeFirstLaunch = true;
        }
        if (wipArg.isPresent()) {
            settings.enableWipFeatures = true;
        }
        if (insecureArg.isPresent()) {
            settings.connection.insecure = true;
        }
        if (newInstanceArg.isPresent()) {
            settings.isIndependentInstance = true;
        }
        LOAD_QT_TRANSLATIONS;
        if (!settings.error.isEmpty()) {
            QMessageBox::critical(nullptr, QCoreApplication::applicationName(), settings.error);
        }
        auto launcher = SyncthingLauncher();
        SyncthingLauncher::setMainInstance(&launcher);
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
        auto service = SyncthingService();
        SyncthingService::setMainInstance(&service);
        settings.service.setupService(service);
        QObject::connect(&service, &SyncthingService::errorOccurred, &handleServiceError);
#endif
        if (settings.icons.preferIconsFromTheme) {
            Data::setForkAwesomeThemeOverrides();
        }
#ifdef SYNCTHINGTRAY_SETUP_TOOLS_ENABLED
        auto verificationErrorMsgBox = QtUtilities::VerificationErrorMessageBox();
        auto updateNetworkAccessManager = QNetworkAccessManager();
        auto updateHandler = QtUtilities::UpdateHandler(
            QString(), QStringLiteral(SYNCTHINGTRAY_SIGNATURE_EXTENSION), &Settings::settings(), &updateNetworkAccessManager);
        updateHandler.updater()->setVerifier([&verificationErrorMsgBox](const QtUtilities::Updater::Update &update) {
            auto error = QString();
            if (update.signature.empty()) {
                error = QStringLiteral("empty/non-existent signature");
            } else {
#ifdef SYNCTHINGTRAY_USE_LIBSYNCTHING
                const auto res = CppUtilities::verifySignature(SYNCTHINGTRAY_SIGNING_KEYS, update.signature, update.data, &LibSyncthing::verify);
#else
                const auto res = CppUtilities::verifySignature(SYNCTHINGTRAY_SIGNING_KEYS, update.signature, update.data);
#endif
                error = QString::fromUtf8(res.data(), static_cast<QString::size_type>(res.size()));
            }
            if (!error.isEmpty()) {
                auto explanation = QCoreApplication::translate("main",
                    "<p>This can have different causes:</p>"
                    "<ul>"
                    "<li>Data corruption occurred during the download/extraction. In this case cancelling and retrying the update will "
                    "help.</li>"
                    "<li>The signing key or updating mechanism in general has changed. In this case an according release note will be present "
                    "on <a href=\"https://martchus.github.io/syncthingtray/#downloads-section\">the website</a> and <a "
                    "href=\"https://github.com/Martchus/syncthingtray/releases\">GitHub</a>.</li>"
                    "<li>A bug in the newly introduced updater, see <a "
                    "href=\"https://github.com/Martchus/syncthingtray/issues\">issues on GitHub</a> for potential bug reports.</li>"
                    "<li>Someone tries to distribute manipulated executables of Syncthing Tray.</li>"
                    "</ul>"
                    "<p>It is recommend to cancel the update and retry or cross-check the cause if the issue persists. If you ignore this "
                    "error you <i>may</i> install a corrupted/manipulated executable.</p>");
                verificationErrorMsgBox.execForError(error, explanation);
            }
            return error;
        });
        updateHandler.applySettings();
        QtUtilities::UpdateHandler::setMainInstance(&updateHandler);
#endif

        // init Syncthing Tray and immediately shutdown on failure
        auto parent = QObject();
        parentObject = &parent;
        if (const auto res = initSyncthingTray(windowedArg.isPresent(), waitForTrayArg.isPresent(), connectionArg)) {
            shutdownSyncthingTray();
            return res;
        }

        // trigger UI and enter event loop
        QObject::connect(&application, &QCoreApplication::aboutToQuit, &shutdownSyncthingTray);
        trigger(triggerArg.isPresent(), showWebUiArg.isPresent(), showWizardArg.isPresent(), quickDesktopGuiPresent);
        const auto res = application.exec();
#ifdef SYNCTHINGTRAY_SETUP_TOOLS_ENABLED
        SettingsDialog::respawnIfRestartRequested();
#endif
        return res;
    }

#if defined(Q_OS_ANDROID)
    qDebug() << "Sending arguments to already running instance";
#endif

    // trigger actions if --webui or --trigger is present but don't create a new tray icon
    const auto firstInstance = TrayWidget::instances().empty();
    if (!firstInstance && (showWebUiArg.isPresent() || triggerArg.isPresent() || showWizardArg.isPresent() || quickDesktopGuiPresent)) {
        trigger(triggerArg.isPresent(), showWebUiArg.isPresent(), showWizardArg.isPresent(), quickDesktopGuiPresent);
        return 0;
    }

    // don't create a new instance if --single-instance has been specified
    if (!firstInstance && singleInstanceArg.isPresent()) {
        return 0;
    }

    // create new/additional tray icon
    const auto res = initSyncthingTray(windowedArg.isPresent(), waitForTrayArg.isPresent(), connectionArg);
    if (!res) {
        trigger(triggerArg.isPresent(), showWebUiArg.isPresent(), showWizardArg.isPresent(), quickDesktopGuiPresent);
    }
    return res;
#else
    return EXIT_SUCCESS;
#endif
}

CPP_UTILITIES_MAIN_EXPORT int main(int argc, char *argv[])
{
    SET_APPLICATION_INFO;
    CMD_UTILS_CONVERT_ARGS_TO_UTF8;
    CMD_UTILS_HANDLE_VIRTUAL_TERMINAL_PROCESSING;
    CMD_UTILS_START_CONSOLE;
#ifdef Q_OS_ANDROID
    // prevent crashes on exit, see https://doc.qt.io/qt-6/android-environment-variables.html
    qputenv("QT_ANDROID_NO_EXIT_CALL", "1");
#endif
    return runApplication(argc, argv);
}
