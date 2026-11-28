#include "./settings.h"

#include "../misc/syncthingkiller.h"
#include "../misc/syncthinglauncher.h"

#include <syncthingconnector/qstringhash.h>
#include <syncthingconnector/syncthingconfig.h>
#include <syncthingconnector/syncthingconnection.h>
#include <syncthingconnector/syncthingconnectionsettings.h>
#include <syncthingconnector/syncthingnotifier.h>
#include <syncthingconnector/syncthingprocess.h>
#include <syncthingconnector/utils.h>
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
#include <syncthingconnector/syncthingservice.h>
#endif

// use meta-data of syncthingtray application here
#include "resources/../../tray/resources/config.h"

#include <qtutilities/resources/resources.h>
#include <qtutilities/settingsdialog/qtsettings.h>
#ifdef QT_UTILITIES_SUPPORT_DBUS_NOTIFICATIONS
#include <qtutilities/misc/dbusnotification.h>
#endif

#include <c++utilities/application/commandlineutils.h>
#include <c++utilities/io/ansiescapecodes.h>

#include <QApplication>
#include <QCursor>
#include <QFile>
#include <QMessageBox>
#include <QSettings>
#include <QStringBuilder>
#include <QVersionNumber>
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
#if QT_CONFIG(opengl)
#include <QOpenGLContext>
#endif
#if QT_CONFIG(vulkan)
#include <QVulkanFunctions>
#include <QVulkanInstance>
#if !__has_include(<vulkan/vulkan.h>)
#error "Vulkan headers are needed to probe Vulkan availability."
#endif
#endif
#endif

#include <iostream>
#include <type_traits>
#include <unordered_map>

using namespace std;
using namespace Data;
using namespace CppUtilities::EscapeCodes;
using namespace QtUtilities;

namespace Settings {

/*!
 * \brief The minimum number of seconds the Syncthing service should be active before we try to connect.
 *
 * Because the REST-API is not instantly available after startup and we want to prevent connection errors.
 */
constexpr auto minActiveTimeInSeconds = 5;

/*!
 * \brief Returns the position to use.
 */
std::optional<QPoint> Appearance::Positioning::positionToUse() const
{
    return useCursorPosition ? std::optional<QPoint>(QCursor::pos())
                             : (useAssumedIconPosition ? std::optional<QPoint>(assumedIconPosition) : std::nullopt);
}

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
#if QT_CONFIG(vulkan)
static bool probeVulkan()
{
    if (!QGuiApplication::instance()) {
        return false;
    }
    auto inst = QVulkanInstance();
    if (!inst.create()) {
        return false;
    }
    if (auto *const funcs = inst.functions()) {
        auto count = std::uint32_t();
        if (funcs->vkEnumeratePhysicalDevices(inst.vkInstance(), &count, nullptr) != VK_SUCCESS || count == 0) {
            return false;
        }
    } else {
        return false;
    }
    return true;
}
#endif

#if QT_CONFIG(opengl)
static bool probeOpenGL()
{
    if (!QGuiApplication::instance()) {
        return false;
    }
    auto ctx = QOpenGLContext();
    return ctx.create();
}
#endif

/*!
 * \brief Checks whether the specified RHI \a backend is available on the current platform/build.
 */
bool Appearance::isRhiBackendAvailable(RhiBackend backend)
{
    switch (backend) {
    case RhiBackend::Automatic:
    case RhiBackend::Software:
        return true;
    case RhiBackend::Vulkan:
#if QT_CONFIG(vulkan)
        return true;
#else
        return false;
#endif
    case RhiBackend::OpenGL:
#if QT_CONFIG(opengl)
        return true;
#else
        return false;
#endif
    case RhiBackend::Direct3D11:
    case RhiBackend::Direct3D12:
#if defined(Q_OS_WIN)
        return true;
#else
        return false;
#endif
    case RhiBackend::Metal:
#if defined(Q_OS_MACOS) || defined(Q_OS_DARWIN)
        return true;
#else
        return false;
#endif
    default:
        return false;
    }
}

/*!
 * \brief Configures the QSG_RHI_BACKEND environment variable according to the appearance settings.
 */
void Appearance::applyRhiBackend() const
{
    static auto alreadyApplied = false;
    if (alreadyApplied) {
        return;
    }
    alreadyApplied = true;

    auto setRhiBackendEnv = [](const char *backend, bool override) {
        if (!override && qEnvironmentVariableIsSet("QSG_RHI_BACKEND")) {
            return;
        }
        qputenv("QSG_RHI_BACKEND", backend);
    };

    if (rhiBackend == RhiBackend::Software) {
        qputenv("QT_QUICK_BACKEND", "software");
        return;
    }
    if (qgetenv("QT_QUICK_BACKEND") == "software") {
        qunsetenv("QT_QUICK_BACKEND");
    }

    switch (rhiBackend) {
    case RhiBackend::Automatic:
#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
        // prefer Vulkan under GNU/Linux to avoid "eglSwapBuffers failed with 0x…, surface: 0x…" with NVIDIA
#if QT_CONFIG(vulkan)
        if (probeVulkan()) {
            setRhiBackendEnv("vulkan", false);
            break;
        }
#endif
#if QT_CONFIG(opengl)
        if (probeOpenGL()) {
            qWarning("Vulkan is not available on this system; falling back to OpenGL for Qt Quick GUI.");
            setRhiBackendEnv("opengl", false);
            break;
        }
#endif
        qWarning("Neither Vulkan nor OpenGL is available; falling back to software rendering.");
        qputenv("QT_QUICK_BACKEND", "software");
#endif
        break;
    case RhiBackend::Vulkan:
#if QT_CONFIG(vulkan)
        if (!probeVulkan()) {
            qWarning("Vulkan was explicitly configured as the graphics backend, but it does not appear to be functional.");
        }
#endif
        setRhiBackendEnv("vulkan", true);
        break;
    case RhiBackend::OpenGL:
#if QT_CONFIG(opengl)
        if (!probeOpenGL()) {
            qWarning("OpenGL was explicitly configured as the graphics backend, but it does not appear to be functional.");
        }
#endif
        setRhiBackendEnv("opengl", true);
        break;
    case RhiBackend::Software:
        break;
    case RhiBackend::Direct3D11:
        setRhiBackendEnv("d3d11", true);
        break;
    case RhiBackend::Direct3D12:
        setRhiBackendEnv("d3d12", true);
        break;
    case RhiBackend::Metal:
        setRhiBackendEnv("metal", true);
        break;
    }
}
#endif

/*!
 * \brief Contains the processes for launching extra tools.
 * \remarks Using std::unordered_map instead of QHash because SyncthingProcess can not be copied.
 */
static std::unordered_map<QString, SyncthingProcess> &toolProcesses()
{
    static auto toolProcesses = std::unordered_map<QString, SyncthingProcess>();
    return toolProcesses;
}

SyncthingProcess &Launcher::toolProcess(const QString &tool)
{
    return toolProcesses()[tool];
}

static bool isLocalAndMatchesPort(const Data::SyncthingConnectionSettings &settings, int port)
{
    if (settings.syncthingUrl.isEmpty() || settings.apiKey.isEmpty()) {
        return false;
    }
    const auto url = QUrl(settings.syncthingUrl);
    return ::Data::isLocal(url) && port == url.port(url.scheme() == QLatin1String("https") ? 443 : 80);
}

Data::SyncthingConnection *Launcher::connectionForLauncher(Data::SyncthingLauncher *launcher)
{
    const auto port = launcher->guiUrl().port(-1);
    if (port < 0) {
        return nullptr;
    }
    auto &connectionSettings = values().connection;
    auto *relevantSetting = isLocalAndMatchesPort(connectionSettings.primary, port) ? &connectionSettings.primary : nullptr;
    if (!relevantSetting) {
        for (auto &secondarySetting : connectionSettings.secondary) {
            if (isLocalAndMatchesPort(secondarySetting, port)) {
                relevantSetting = &secondarySetting;
                continue;
            }
        }
    }
    if (!relevantSetting) {
        return nullptr;
    }
    auto *const connection = new SyncthingConnection();
    connection->setParent(launcher);
    connection->applySettings(*relevantSetting);
    std::cerr << Phrases::Info << "Considering configured connection \"" << relevantSetting->label.toStdString()
              << "\" (URL: " << relevantSetting->syncthingUrl.toStdString() << ") to terminate Syncthing" << Phrases::End;
    return connection;
}

std::vector<QtGui::ProcessWithConnection> Launcher::allProcesses()
{
    auto &tools = toolProcesses();
    auto processes = std::vector<QtGui::ProcessWithConnection>();
    processes.reserve(1 + tools.size());
    if (auto *const launcher = SyncthingLauncher::mainInstance()) {
        processes.emplace_back(launcher->process(), connectionForLauncher(launcher));
    } else if (auto *const process = SyncthingProcess::mainInstance()) {
        processes.emplace_back(process);
    }
    for (auto &[tool, process] : tools) {
        processes.emplace_back(&process);
    }
    return processes;
}

/*!
 * \brief Starts all processes (Syncthing and tools) if autostart is enabled.
 */
void Launcher::autostart() const
{
    auto *const launcher(SyncthingLauncher::mainInstance());
    if (autostartEnabled && launcher && launcher->runtimeCondition()->isSupposedToRun(runtimeConditions())) {
        launcher->launch(*this);
    }
    auto &toolProcs = toolProcesses();
    for (auto i = tools.cbegin(), end = tools.cend(); i != end; ++i) {
        const ToolParameter &toolParams = i.value();
        if (toolParams.autostart && !toolParams.path.isEmpty()) {
            toolProcs[i.key()].startSyncthing(toolParams.path, SyncthingProcess::splitArguments(toolParams.args));
        }
    }
}

template <typename Settings> static RuntimeCondition::Conditions runtimeConditions(const Settings &settings)
{
    auto conds = RuntimeCondition::Conditions::None;
    CppUtilities::modFlagEnum(conds, RuntimeCondition::Conditions::Metered, settings.stopOnMeteredConnection);
    CppUtilities::modFlagEnum(conds, RuntimeCondition::Conditions::BatterySaving, settings.stopOnBatterySaving);
    CppUtilities::modFlagEnum(conds, RuntimeCondition::Conditions::OnBattery, settings.stopOnBattery);
    return conds;
}

RuntimeCondition::Conditions Launcher::runtimeConditions() const
{
    return ::Settings::runtimeConditions(*this);
}

/*!
 * \brief Terminates all launched processes.
 * \remarks Waits until all processes have terminated. If a process hangs, the user is asked to kill.
 */
void Launcher::terminate()
{
    // trigger termination of all pending processes
    // note: This covers the process launched via SyncthingLauncher and additional tool processes. It does *not* cover
    //       the built-in Syncthing instance.
    auto killer = QtGui::SyncthingKiller(allProcesses());
    // stop the built-in Syncthing instance and wait until it has terminated
#ifdef SYNCTHINGWIDGETS_USE_LIBSYNCTHING
    auto *const launcher = SyncthingLauncher::mainInstance();
    if (launcher) {
        launcher->stopLibSyncthing();
    }
#endif
    // wait until all pending processes have terminated, possibly ask user to kill a process if it does not react
    killer.waitForFinished();
}

/*!
 * \brief Configures the reconnect interval and establishes a connection according to the specified settings/status.
 */
template <typename SyncthingMonitor>
static inline void connectAccordingToSettings(Data::SyncthingConnection &connection, const SyncthingConnectionSettings *currentConnectionSettings,
    const SyncthingMonitor &monitor, bool reconnectRequired, bool considerForReconnect, bool isRelevant, bool isRunning, bool consideredForReconnect)
{
    // set reconnect interval and connect if auto-reconnect is configured
    if (currentConnectionSettings && (!considerForReconnect || !isRelevant || isRunning)) {
        // ensure reconnect interval is configured according to settings and connect if auto-connect is configured
        connection.setAutoReconnectInterval(currentConnectionSettings->reconnectInterval);
        if (!consideredForReconnect && currentConnectionSettings->autoConnect) {
            if (reconnectRequired) {
                connection.reconnect();
            } else {
                connection.connect();
            }
        }
    } else {
        // disable auto-reconnect regardless of the overall settings
        connection.setAutoReconnectInterval(0);
    }

    // connect instantly if service is running
    if (consideredForReconnect) {
        if (reconnectRequired) {
            if (monitor.isActiveWithoutSleepFor(minActiveTimeInSeconds)) {
                connection.reconnect();
            } else if (isRunning) {
                // give the service (which has just started) a few seconds to initialize
                connection.reconnectLater(minActiveTimeInSeconds * 1000);
            }
        } else if (isRunning && !connection.isConnected()) {
            if (monitor.isActiveWithoutSleepFor(minActiveTimeInSeconds)) {
                connection.connect();
            } else {
                // give the service (which has just started) a few seconds to initialize
                connection.connectLater(minActiveTimeInSeconds * 1000);
            }
        }
    }
}

/*!
 * \brief Applies the launcher settings to the specified \a connection considering the status of the main SyncthingLauncher instance.
 * \remarks
 * - Called by TrayWidget when the launcher settings have been changed.
 * - \a currentConnectionSettings might be nullptr.
 * - Currently this is only about the auto-reconnect interval and connecting instantly.
 * \returns Returns the launcher status with respect to the specified \a connection.
 */
Launcher::LauncherStatus Launcher::apply(
    Data::SyncthingConnection &connection, const SyncthingConnectionSettings *currentConnectionSettings, bool reconnectRequired) const
{
    auto *const launcher(SyncthingLauncher::mainInstance());
    if (!launcher) {
        return LauncherStatus{};
    }
    const auto isRelevant = connection.isLocal();
    const auto isRunning = launcher->isRunning() && !launcher->guiUrl().isEmpty();
    const auto consideredForReconnect = considerForReconnect && isRelevant;
    connectAccordingToSettings(
        connection, currentConnectionSettings, *launcher, reconnectRequired, considerForReconnect, isRelevant, isRunning, consideredForReconnect);
    return LauncherStatus{ isRelevant, isRunning, consideredForReconnect, showButton && isRelevant };
}

/*!
 * \brief Returns the launcher status with respect to the specified \a connection.
 */
Launcher::LauncherStatus Launcher::status(SyncthingConnection &connection) const
{
    auto *const launcher(SyncthingLauncher::mainInstance());
    if (!launcher) {
        return LauncherStatus{};
    }
    const auto isRelevant = connection.isLocal();
    return LauncherStatus{ isRelevant, launcher->isRunning(), considerForReconnect && isRelevant, showButton && isRelevant };
}

Settings &values()
{
    static Settings settings;
    return settings;
}

static void setVarFromEnv(bool &var, const char *envVar)
{
    if (const auto val = CppUtilities::isEnvVariableSet(envVar)) {
        var = val.value();
    }
}

QSettings &settings()
{
    static auto s = QtUtilities::getSettings(QStringLiteral(PROJECT_NAME));
    return *s;
}

bool restore()
{
    auto &settings = ::Settings::settings();
    auto &v = values();
    v.error = QtUtilities::errorMessageForSettings(settings);

    const auto version = QVersionNumber::fromString(settings.value(QStringLiteral("v")).toString());
    settings.beginGroup(QStringLiteral("tray"));
    const int connectionCount = settings.beginReadArray(QStringLiteral("connections"));
    auto &primaryConnectionSettings = v.connection.primary;
    using UnderlyingFlagType = std::underlying_type_t<Data::SyncthingStatusComputionFlags>;
    if (connectionCount > 0) {
        auto &secondaryConnectionSettings = v.connection.secondary;
        secondaryConnectionSettings.clear();
        secondaryConnectionSettings.reserve(static_cast<std::size_t>(connectionCount));
        for (int i = 0; i < connectionCount; ++i) {
            SyncthingConnectionSettings *const connectionSettings = i == 0 ? &primaryConnectionSettings : &secondaryConnectionSettings.emplace_back();
            settings.setArrayIndex(i);
            connectionSettings->label = settings.value(QStringLiteral("label")).toString();
            if (connectionSettings->label.isEmpty()) {
                connectionSettings->label = (i == 0 ? QStringLiteral("Primary instance") : QStringLiteral("Secondary instance %1").arg(i));
            }
            connectionSettings->syncthingUrl = settings.value(QStringLiteral("syncthingUrl"), connectionSettings->syncthingUrl).toString();
            connectionSettings->localPath = settings.value(QStringLiteral("localPath"), connectionSettings->localPath).toString();
            connectionSettings->authEnabled = settings.value(QStringLiteral("authEnabled"), connectionSettings->authEnabled).toBool();
            connectionSettings->userName = settings.value(QStringLiteral("userName")).toString();
            connectionSettings->password = settings.value(QStringLiteral("password")).toString();
            connectionSettings->apiKey = settings.value(QStringLiteral("apiKey")).toByteArray();
            connectionSettings->trafficPollInterval
                = settings.value(QStringLiteral("trafficPollInterval"), connectionSettings->trafficPollInterval).toInt();
            connectionSettings->devStatsPollInterval
                = settings.value(QStringLiteral("devStatsPollInterval"), connectionSettings->devStatsPollInterval).toInt();
            connectionSettings->errorsPollInterval
                = settings.value(QStringLiteral("errorsPollInterval"), connectionSettings->errorsPollInterval).toInt();
            connectionSettings->reconnectInterval
                = settings.value(QStringLiteral("reconnectInterval"), connectionSettings->reconnectInterval).toInt();
            connectionSettings->requestTimeout = settings.value(QStringLiteral("requestTimeout"), connectionSettings->requestTimeout).toInt();
            connectionSettings->longPollingTimeout
                = settings.value(QStringLiteral("longPollingTimeout"), connectionSettings->longPollingTimeout).toInt();
            connectionSettings->diskEventLimit = settings.value(QStringLiteral("diskEventLimit"), connectionSettings->diskEventLimit).toInt();
            connectionSettings->autoConnect = settings.value(QStringLiteral("autoConnect"), connectionSettings->autoConnect).toBool();
            connectionSettings->enabledConditions = Data::RuntimeCondition::Conditions::None;
            if (settings.contains(QStringLiteral("enabledConditions"))) {
                connectionSettings->enabledConditions
                    = static_cast<Data::RuntimeCondition::Conditions>(settings.value(QStringLiteral("enabledConditions")).toULongLong());
            } else {
                if (settings.value(QStringLiteral("pauseOnMetered"), false).toBool()) {
                    connectionSettings->enabledConditions += Data::RuntimeCondition::Conditions::Metered;
                }
                if (settings.value(QStringLiteral("pauseOnBatterySaving"), false).toBool()) {
                    connectionSettings->enabledConditions += Data::RuntimeCondition::Conditions::BatterySaving;
                }
                if (settings.value(QStringLiteral("forceSuspend"), false).toBool()) {
                    connectionSettings->enabledConditions += Data::RuntimeCondition::Conditions::ForceSuspend;
                }
            }
            const auto statusComputionFlags = settings.value(QStringLiteral("statusComputionFlags"),
                QVariant::fromValue(static_cast<UnderlyingFlagType>(connectionSettings->statusComputionFlags)));
            if (statusComputionFlags.canConvert<UnderlyingFlagType>()) {
                connectionSettings->statusComputionFlags
                    = static_cast<Data::SyncthingStatusComputionFlags>(statusComputionFlags.value<UnderlyingFlagType>());
                if (version < QVersionNumber(1, 2)) {
                    connectionSettings->statusComputionFlags
                        += Data::SyncthingStatusComputionFlags::OutOfSync | Data::SyncthingStatusComputionFlags::UnreadNotifications;
                }
            }
#ifndef QT_NO_SSL
            connectionSettings->httpsCertPath = settings.value(QStringLiteral("httpsCertPath")).toString();
            if (!connectionSettings->loadHttpsCert()) {
                QMessageBox::critical(nullptr, QCoreApplication::applicationName(),
                    QCoreApplication::translate("Settings::restore", "Unable to load certificate \"%1\" when restoring settings.")
                        .arg(connectionSettings->httpsCertPath));
            }
#endif
        }
    } else {
        v.firstLaunch = true;
        primaryConnectionSettings.label = QStringLiteral("Primary instance");
    }
    settings.endArray();

    auto &notifyOn = v.notifyOn;
    notifyOn.disconnect = settings.value(QStringLiteral("notifyOnDisconnect"), notifyOn.disconnect).toBool();
    notifyOn.internalErrors = settings.value(QStringLiteral("notifyOnErrors"), notifyOn.internalErrors).toBool();
    notifyOn.launcherErrors = settings.value(QStringLiteral("notifyOnLauncherErrors"), notifyOn.launcherErrors).toBool();
    notifyOn.localSyncComplete = settings.value(QStringLiteral("notifyOnLocalSyncComplete"), notifyOn.localSyncComplete).toBool();
    notifyOn.remoteSyncComplete = settings.value(QStringLiteral("notifyOnRemoteSyncComplete"), notifyOn.remoteSyncComplete).toBool();
    notifyOn.syncthingErrors = settings.value(QStringLiteral("showSyncthingNotifications"), notifyOn.syncthingErrors).toBool();
    notifyOn.newDeviceConnects = settings.value(QStringLiteral("notifyOnNewDeviceConnects"), notifyOn.newDeviceConnects).toBool();
    notifyOn.newDirectoryShared = settings.value(QStringLiteral("notifyOnNewDirectoryShared"), notifyOn.newDirectoryShared).toBool();
#ifdef QT_UTILITIES_SUPPORT_DBUS_NOTIFICATIONS
    v.dbusNotifications = settings.value(QStringLiteral("dbusNotifications"), DBusNotification::isAvailable()).toBool();
#endif
    v.ignoreInavailabilityAfterStart = settings.value(QStringLiteral("ignoreInavailabilityAfterStart"), v.ignoreInavailabilityAfterStart).toUInt();
    auto &appearance = v.appearance;
    appearance.showTraffic = settings.value(QStringLiteral("showTraffic"), appearance.showTraffic).toBool();
    appearance.showDownloads = settings.value(QStringLiteral("showDownloads"), appearance.showDownloads).toBool();
    appearance.showTabTexts = settings.value(QStringLiteral("showTabTexts"), appearance.showTabTexts).toBool();
    appearance.showStIcons = settings.value(QStringLiteral("showStIcons"), appearance.showStIcons).toBool();
    if (auto windowType = settings.value(QStringLiteral("windowType")); windowType.isValid()) {
        appearance.windowType = windowType.toInt();
    } else if (auto windowed = settings.value(QStringLiteral("windowed")); windowed.isValid()) {
        appearance.windowType = !windowed.toBool() ? 0 : 1;
    }
    appearance.initialStyle = appearance.style = settings.value(QStringLiteral("style"), appearance.style).toInt();
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    appearance.initialRhiBackend = appearance.rhiBackend
        = static_cast<Appearance::RhiBackend>(settings.value(QStringLiteral("rhiBackend"), static_cast<int>(appearance.rhiBackend)).toInt());
    if (!Appearance::isRhiBackendAvailable(appearance.rhiBackend)) {
        appearance.initialRhiBackend = appearance.rhiBackend = Appearance::RhiBackend::Automatic;
    }
#endif
    appearance.trayMenuSize = settings.value(QStringLiteral("trayMenuSize"), appearance.trayMenuSize).toSize();
    appearance.frameStyle = settings.value(QStringLiteral("frameStyle"), appearance.frameStyle).toInt();
    appearance.tabPosition = settings.value(QStringLiteral("tabPos"), appearance.tabPosition).toInt();
    appearance.defaultTab = settings.value(QStringLiteral("defaultTab"), appearance.defaultTab).toInt();
    appearance.lastTab = settings.value(QStringLiteral("lastTab"), appearance.lastTab).toInt();
    v.icons.status = StatusIconSettings(settings.value(QStringLiteral("statusIcons")).toString());
    v.icons.tray = StatusIconSettings(settings.value(QStringLiteral("trayIcons")).toString());
    v.icons.status.renderSize = settings.value(QStringLiteral("statusIconsRenderSize"), v.icons.status.renderSize).toSize();
    v.icons.tray.renderSize = settings.value(QStringLiteral("trayIconsRenderSize"), v.icons.tray.renderSize).toSize();
    v.icons.status.strokeWidth = static_cast<StatusIconStrokeWidth>(
        settings.value(QStringLiteral("statusIconsStrokeWidth"), static_cast<int>(v.icons.status.strokeWidth)).toInt());
    v.icons.tray.strokeWidth = static_cast<StatusIconStrokeWidth>(
        settings.value(QStringLiteral("trayIconsStrokeWidth"), static_cast<int>(v.icons.tray.strokeWidth)).toInt());
    v.icons.distinguishTrayIcons = settings.value(QStringLiteral("distinguishTrayIcons")).toBool();
    v.icons.preferIconsFromTheme = settings.value(QStringLiteral("preferIconsFromTheme")).toBool();
    v.icons.usePaletteForStatus = settings.value(QStringLiteral("usePaletteForStatusIcons")).toBool();
    v.icons.usePaletteForTray = settings.value(QStringLiteral("usePaletteForTrayIcons")).toBool();
    settings.beginGroup(QStringLiteral("positioning"));
    auto &positioning = appearance.positioning;
    positioning.useCursorPosition = settings.value(QStringLiteral("useCursorPos"), positioning.useCursorPosition).toBool();
    positioning.useAssumedIconPosition = settings.value(QStringLiteral("useAssumedIconPosition"), positioning.useAssumedIconPosition).toBool();
    positioning.assumedIconPosition = settings.value(QStringLiteral("assumedIconPos"), positioning.assumedIconPosition).toPoint();
    settings.endGroup();
    settings.endGroup();

    settings.beginGroup(QStringLiteral("startup"));
    auto &launcher = v.launcher;
    launcher.autostartEnabled = settings.value(QStringLiteral("syncthingAutostart"), launcher.autostartEnabled).toBool();
    launcher.useLibSyncthing = settings.value(QStringLiteral("useLibSyncthing"), launcher.useLibSyncthing).toBool();
#ifdef SYNCTHINGWIDGETS_USE_LIBSYNCTHING
    launcher.libSyncthing.configDir = settings.value(QStringLiteral("libSyncthingConfigDir"), launcher.libSyncthing.configDir).toString();
    launcher.libSyncthing.dataDir = settings.value(QStringLiteral("libSyncthingDataDir"), launcher.libSyncthing.dataDir).toString();
    launcher.libSyncthing.logLevel = static_cast<LibSyncthing::LogLevel>(
        settings.value(QStringLiteral("libSyncthing2LogLevel"), static_cast<int>(launcher.libSyncthing.logLevel)).toInt());
    launcher.libSyncthing.expandPaths = settings.value(QStringLiteral("libSyncthingExpandPaths")).toBool();
#endif
    launcher.syncthingPath = settings.value(QStringLiteral("syncthingPath"), launcher.syncthingPath).toString();
    launcher.syncthingArgs = settings.value(QStringLiteral("syncthingArgs"), launcher.syncthingArgs).toString();
    launcher.considerForReconnect = settings.value(QStringLiteral("considerLauncherForReconnect"), launcher.considerForReconnect).toBool();
    launcher.showButton = settings.value(QStringLiteral("showLauncherButton"), launcher.showButton).toBool();
    launcher.stopOnMeteredConnection = settings.value(QStringLiteral("stopOnMetered"), launcher.stopOnMeteredConnection).toBool();
    launcher.stopOnBatterySaving = settings.value(QStringLiteral("stopOnBatterySaving"), launcher.stopOnBatterySaving).toBool();
    launcher.stopOnBattery = settings.value(QStringLiteral("stopOnBattery"), launcher.stopOnBattery).toBool();
    launcher.stopOnBatteryMinPercentage = settings.value(QStringLiteral("stopOnBatteryMinPercentage"), launcher.stopOnBatteryMinPercentage).toInt();
    settings.beginGroup(QStringLiteral("tools"));
    const auto childGroups = settings.childGroups();
    for (const QString &tool : childGroups) {
        settings.beginGroup(tool);
        ToolParameter &toolParams = launcher.tools[tool];
        toolParams.autostart = settings.value(QStringLiteral("autostart"), toolParams.autostart).toBool();
        toolParams.path = settings.value(QStringLiteral("path"), toolParams.path).toString();
        toolParams.args = settings.value(QStringLiteral("args"), toolParams.args).toString();
        settings.endGroup();
    }
    settings.endGroup();
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    auto &service = v.service;
    service.syncthingUnit = settings.value(QStringLiteral("syncthingUnit"), service.syncthingUnit).toString();
    service.systemUnit = settings.value(QStringLiteral("systemUnit"), service.systemUnit).toBool();
    service.showButton = settings.value(QStringLiteral("showButton"), service.showButton).toBool();
    service.considerForReconnect = settings.value(QStringLiteral("considerForReconnect"), service.considerForReconnect).toBool();
    service.stopOnMeteredConnection = settings.value(QStringLiteral("stopServiceOnMetered"), service.stopOnMeteredConnection).toBool();
    service.stopOnBatterySaving = settings.value(QStringLiteral("stopServiceOnBatterySaving"), service.stopOnBatterySaving).toBool();
    service.stopOnBattery = settings.value(QStringLiteral("stopServiceOnBattery"), service.stopOnBattery).toBool();
    service.stopOnBatteryMinPercentage
        = settings.value(QStringLiteral("stopServiceOnBatteryMinPercentage"), service.stopOnBatteryMinPercentage).toInt();
#endif
    settings.endGroup();

    settings.beginGroup(QStringLiteral("webview"));
    auto &webView = v.webView;
    if (auto mode = settings.value(QStringLiteral("mode")); mode.isValid()) {
        webView.mode = static_cast<WebView::Mode>(mode.toInt());
    } else if (auto disabled = settings.value(QStringLiteral("disabled")); disabled.isValid()) {
        webView.mode = disabled.toBool() ? WebView::Mode::Browser : WebView::Mode::Builtin;
    }
    webView.customCommand = settings.value(QStringLiteral("customCommand"), webView.customCommand).toString();
#if defined(SYNCTHINGWIDGETS_USE_WEBENGINE) || defined(SYNCTHINGWIDGETS_USE_WEBKIT)
    webView.zoomFactor = settings.value(QStringLiteral("zoomFactor"), webView.zoomFactor).toDouble();
    webView.geometry = settings.value(QStringLiteral("geometry")).toByteArray();
    webView.keepRunning = settings.value(QStringLiteral("keepRunning"), webView.keepRunning).toBool();
#endif
    settings.endGroup();

    v.qt.restore(settings);

    // restore developer settings from environment variables
    setVarFromEnv(v.fakeFirstLaunch, PROJECT_VARNAME_UPPER "_FAKE_FIRST_LAUNCH");
    setVarFromEnv(v.enableWipFeatures, PROJECT_VARNAME_UPPER "_ENABLE_WIP_FEATURES");
    setVarFromEnv(v.connection.insecure, PROJECT_VARNAME_UPPER "_INSECURE");

    return v.error.isEmpty();
}

bool save()
{
    auto &settings = ::Settings::settings();
    auto &v = values();

    settings.setValue(QStringLiteral("v"), QStringLiteral(APP_VERSION));
    settings.beginGroup(QStringLiteral("tray"));
    const auto &primaryConnectionSettings = v.connection.primary;
    const auto &secondaryConnectionSettings = v.connection.secondary;
    const int connectionCount = static_cast<int>(1 + secondaryConnectionSettings.size());
    settings.beginWriteArray(QStringLiteral("connections"), connectionCount);
    for (int i = 0; i < connectionCount; ++i) {
        const SyncthingConnectionSettings *connectionSettings
            = (i == 0 ? &primaryConnectionSettings : &secondaryConnectionSettings[static_cast<size_t>(i - 1)]);
        settings.setArrayIndex(i);
        settings.setValue(QStringLiteral("label"), connectionSettings->label);
        settings.setValue(QStringLiteral("syncthingUrl"), connectionSettings->syncthingUrl);
        settings.setValue(QStringLiteral("localPath"), connectionSettings->localPath);
        settings.setValue(QStringLiteral("authEnabled"), connectionSettings->authEnabled);
        settings.setValue(QStringLiteral("userName"), connectionSettings->userName);
        settings.setValue(QStringLiteral("password"), connectionSettings->password);
        settings.setValue(QStringLiteral("apiKey"), connectionSettings->apiKey);
        settings.setValue(QStringLiteral("trafficPollInterval"), connectionSettings->trafficPollInterval);
        settings.setValue(QStringLiteral("devStatsPollInterval"), connectionSettings->devStatsPollInterval);
        settings.setValue(QStringLiteral("errorsPollInterval"), connectionSettings->errorsPollInterval);
        settings.setValue(QStringLiteral("reconnectInterval"), connectionSettings->reconnectInterval);
        settings.setValue(QStringLiteral("diskEventLimit"), connectionSettings->diskEventLimit);
        settings.setValue(QStringLiteral("requestTimeout"), connectionSettings->requestTimeout);
        settings.setValue(QStringLiteral("longPollingTimeout"), connectionSettings->longPollingTimeout);
        settings.setValue(QStringLiteral("autoConnect"), connectionSettings->autoConnect);
        settings.setValue(QStringLiteral("pauseOnMetered"), connectionSettings->enabledConditions && Data::RuntimeCondition::Conditions::Metered);
        settings.setValue(
            QStringLiteral("pauseOnBatterySaving"), connectionSettings->enabledConditions && Data::RuntimeCondition::Conditions::BatterySaving);
        settings.setValue(QStringLiteral("forceSuspend"), connectionSettings->enabledConditions && Data::RuntimeCondition::Conditions::ForceSuspend);
        settings.setValue(QStringLiteral("enabledConditions"),
            static_cast<std::underlying_type_t<Data::RuntimeCondition::Conditions>>(connectionSettings->enabledConditions));
        settings.setValue(QStringLiteral("statusComputionFlags"),
            QVariant::fromValue(static_cast<std::underlying_type_t<Data::SyncthingStatusComputionFlags>>(connectionSettings->statusComputionFlags)));
#ifndef QT_NO_SSL
        settings.setValue(QStringLiteral("httpsCertPath"), connectionSettings->httpsCertPath);
#endif
    }
    settings.endArray();

    const auto &notifyOn = v.notifyOn;
    settings.setValue(QStringLiteral("notifyOnDisconnect"), notifyOn.disconnect);
    settings.setValue(QStringLiteral("notifyOnErrors"), notifyOn.internalErrors);
    settings.setValue(QStringLiteral("notifyOnLauncherErrors"), notifyOn.launcherErrors);
    settings.setValue(QStringLiteral("notifyOnLocalSyncComplete"), notifyOn.localSyncComplete);
    settings.setValue(QStringLiteral("notifyOnRemoteSyncComplete"), notifyOn.remoteSyncComplete);
    settings.setValue(QStringLiteral("showSyncthingNotifications"), notifyOn.syncthingErrors);
    settings.setValue(QStringLiteral("notifyOnNewDeviceConnects"), notifyOn.newDeviceConnects);
    settings.setValue(QStringLiteral("notifyOnNewDirectoryShared"), notifyOn.newDirectoryShared);
#ifdef QT_UTILITIES_SUPPORT_DBUS_NOTIFICATIONS
    settings.setValue(QStringLiteral("dbusNotifications"), v.dbusNotifications);
#endif
    settings.setValue(QStringLiteral("ignoreInavailabilityAfterStart"), v.ignoreInavailabilityAfterStart);
    const auto &appearance = v.appearance;
    settings.setValue(QStringLiteral("showTraffic"), appearance.showTraffic);
    settings.setValue(QStringLiteral("showDownloads"), appearance.showDownloads);
    settings.setValue(QStringLiteral("showTabTexts"), appearance.showTabTexts);
    settings.setValue(QStringLiteral("showStIcons"), appearance.showStIcons);
    settings.setValue(QStringLiteral("windowType"), appearance.windowType);
    settings.setValue(QStringLiteral("style"), appearance.style);
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    settings.setValue(QStringLiteral("rhiBackend"), static_cast<int>(appearance.rhiBackend));
#endif
    settings.setValue(QStringLiteral("trayMenuSize"), appearance.trayMenuSize);
    settings.setValue(QStringLiteral("frameStyle"), appearance.frameStyle);
    settings.setValue(QStringLiteral("tabPos"), appearance.tabPosition);
    settings.setValue(QStringLiteral("defaultTab"), appearance.defaultTab);
    settings.setValue(QStringLiteral("lastTab"), appearance.lastTab);
    settings.setValue(QStringLiteral("statusIcons"), v.icons.status.toString());
    settings.setValue(QStringLiteral("trayIcons"), v.icons.tray.toString());
    settings.setValue(QStringLiteral("statusIconsRenderSize"), v.icons.status.renderSize);
    settings.setValue(QStringLiteral("trayIconsRenderSize"), v.icons.tray.renderSize);
    settings.setValue(QStringLiteral("statusIconsStrokeWidth"), static_cast<int>(v.icons.status.strokeWidth));
    settings.setValue(QStringLiteral("trayIconsStrokeWidth"), static_cast<int>(v.icons.tray.strokeWidth));
    settings.setValue(QStringLiteral("distinguishTrayIcons"), v.icons.distinguishTrayIcons);
    settings.setValue(QStringLiteral("preferIconsFromTheme"), v.icons.preferIconsFromTheme);
    settings.setValue(QStringLiteral("usePaletteForStatusIcons"), v.icons.usePaletteForStatus);
    settings.setValue(QStringLiteral("usePaletteForTrayIcons"), v.icons.usePaletteForTray);
    settings.beginGroup(QStringLiteral("positioning"));
    settings.setValue(QStringLiteral("useCursorPos"), appearance.positioning.useCursorPosition);
    settings.setValue(QStringLiteral("useAssumedIconPosition"), appearance.positioning.useAssumedIconPosition);
    settings.setValue(QStringLiteral("assumedIconPos"), appearance.positioning.assumedIconPosition);
    settings.endGroup();
    settings.endGroup();

    settings.beginGroup(QStringLiteral("startup"));
    const auto &launcher = v.launcher;
    settings.setValue(QStringLiteral("syncthingAutostart"), launcher.autostartEnabled);
    settings.setValue(QStringLiteral("useLibSyncthing"), launcher.useLibSyncthing);
#ifdef SYNCTHINGWIDGETS_USE_LIBSYNCTHING
    settings.setValue(QStringLiteral("libSyncthingConfigDir"), launcher.libSyncthing.configDir);
    settings.setValue(QStringLiteral("libSyncthingDataDir"), launcher.libSyncthing.dataDir);
    settings.setValue(QStringLiteral("libSyncthing2LogLevel"), static_cast<int>(launcher.libSyncthing.logLevel));
    settings.setValue(QStringLiteral("libSyncthingExpandPaths"), launcher.libSyncthing.expandPaths);
#endif
    settings.setValue(QStringLiteral("syncthingPath"), launcher.syncthingPath);
    settings.setValue(QStringLiteral("syncthingArgs"), launcher.syncthingArgs);
    settings.setValue(QStringLiteral("considerLauncherForReconnect"), launcher.considerForReconnect);
    settings.setValue(QStringLiteral("showLauncherButton"), launcher.showButton);
    settings.setValue(QStringLiteral("stopOnMetered"), launcher.stopOnMeteredConnection);
    settings.setValue(QStringLiteral("stopOnBatterySaving"), launcher.stopOnBatterySaving);
    settings.setValue(QStringLiteral("stopOnBattery"), launcher.stopOnBattery);
    settings.setValue(QStringLiteral("stopOnBatteryMinPercentage"), launcher.stopOnBatteryMinPercentage);
    settings.beginGroup(QStringLiteral("tools"));
    for (auto i = launcher.tools.cbegin(), end = launcher.tools.cend(); i != end; ++i) {
        const ToolParameter &toolParams = i.value();
        settings.beginGroup(i.key());
        settings.setValue(QStringLiteral("autostart"), toolParams.autostart);
        settings.setValue(QStringLiteral("path"), toolParams.path);
        settings.setValue(QStringLiteral("args"), toolParams.args);
        settings.endGroup();
    }
    settings.endGroup();
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    const auto &service = v.service;
    settings.setValue(QStringLiteral("syncthingUnit"), service.syncthingUnit);
    settings.setValue(QStringLiteral("systemUnit"), service.systemUnit);
    settings.setValue(QStringLiteral("showButton"), service.showButton);
    settings.setValue(QStringLiteral("considerForReconnect"), service.considerForReconnect);
    settings.setValue(QStringLiteral("stopServiceOnMetered"), service.stopOnMeteredConnection);
    settings.setValue(QStringLiteral("stopServiceOnBatterySaving"), service.stopOnBatterySaving);
    settings.setValue(QStringLiteral("stopServiceOnBattery"), service.stopOnBattery);
    settings.setValue(QStringLiteral("stopServiceOnBatteryMinPercentage"), service.stopOnBatteryMinPercentage);
#endif
    settings.endGroup();

    settings.beginGroup(QStringLiteral("webview"));
    const auto &webView = v.webView;
    settings.setValue(QStringLiteral("mode"), static_cast<int>(webView.mode));
    settings.setValue(QStringLiteral("customCommand"), webView.customCommand);
    settings.setValue(QStringLiteral("disabled"), webView.mode == WebView::Mode::Browser);
#if defined(SYNCTHINGWIDGETS_USE_WEBENGINE) || defined(SYNCTHINGWIDGETS_USE_WEBKIT)
    settings.setValue(QStringLiteral("zoomFactor"), webView.zoomFactor);
    settings.setValue(QStringLiteral("geometry"), webView.geometry);
    settings.setValue(QStringLiteral("keepRunning"), webView.keepRunning);
#endif
    settings.endGroup();

    v.qt.save(settings);

    QtUtilities::saveSettingsWithLogging(settings);
    v.error = QtUtilities::errorMessageForSettings(settings);
    return v.error.isEmpty();
}

/*!
 * \brief Applies the notification settings on the specified \a notifier.
 */
void Settings::apply(SyncthingNotifier &notifier) const
{
    auto notifications = SyncthingHighLevelNotification::None;
    auto integrations = SyncthingStartupIntegration::None;
    if (notifyOn.disconnect) {
        notifications |= SyncthingHighLevelNotification::ConnectedDisconnected;
    }
    if (notifyOn.localSyncComplete) {
        notifications |= SyncthingHighLevelNotification::LocalSyncComplete;
    }
    if (notifyOn.remoteSyncComplete) {
        notifications |= SyncthingHighLevelNotification::RemoteSyncComplete;
    }
    if (notifyOn.newDeviceConnects) {
        notifications |= SyncthingHighLevelNotification::NewDevice;
    }
    if (notifyOn.newDirectoryShared) {
        notifications |= SyncthingHighLevelNotification::NewDir;
    }
    if (notifyOn.launcherErrors) {
        notifications |= SyncthingHighLevelNotification::SyncthingProcessError;
    }
    if (launcher.considerForReconnect) {
        integrations |= SyncthingStartupIntegration::Process;
    }
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    if (service.considerForReconnect) {
        integrations |= SyncthingStartupIntegration::Service;
    }
#endif
    notifier.setEnabledNotifications(notifications);
    notifier.setConsideredIntegrations(integrations);
    notifier.setIgnoreInavailabilityAfterStart(ignoreInavailabilityAfterStart);
}

#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
RuntimeCondition::Conditions Service::runtimeConditions() const
{
    return ::Settings::runtimeConditions(*this);
}

/*!
 * \brief Sets the scope and unit name of the specified \a service according to the settings.
 */
void Service::setupService(SyncthingService &service) const
{
    service.runtimeCondition()->setBatteryPercentage(stopOnBatteryMinPercentage);
    service.runtimeCondition()->setEnabledConditions(runtimeConditions());
    service.setScopeAndUnitName(systemUnit ? ServiceScope::System : ServiceScope::User, syncthingUnit);
}

/*!
 * \brief Applies the systemd settings to the specified \a connection considering the status of the global SyncthingService instance.
 * \remarks
 * - Called by SyncthingApplet and TrayWidget when the status of the SyncthingService changes or the systemd settings have been changed.
 * - \a currentConnectionSettings might be nullptr.
 * - Currently this is only about the auto-reconnect interval and connecting instantly.
 * \returns Returns the service status with respect to the specified \a connection.
 */
Service::ServiceStatus Service::apply(
    Data::SyncthingConnection &connection, const SyncthingConnectionSettings *currentConnectionSettings, bool reconnectRequired) const
{
    auto *const service(SyncthingService::mainInstance());
    if (!service) {
        return ServiceStatus{};
    }
    const auto isRelevant = service->isServiceManagerAvailable() && connection.isLocal();
    const auto unitAvailable = service->isUnitAvailable();
    const auto isRunning = unitAvailable && service->isRunning();
    const auto consideredForReconnect = considerForReconnect && isRelevant;
    connectAccordingToSettings(
        connection, currentConnectionSettings, *service, reconnectRequired, considerForReconnect, isRelevant, isRunning, consideredForReconnect);
    return ServiceStatus{ isRelevant, isRunning, consideredForReconnect, showButton && isRelevant, service->isUserScope() };
}

/*!
 * \brief Returns the service status with respect to the specified \a connection.
 */
Service::ServiceStatus Service::status(SyncthingConnection &connection) const
{
    auto *const service(SyncthingService::mainInstance());
    if (!service) {
        return ServiceStatus{};
    }
    const auto isRelevant = service->isServiceManagerAvailable() && connection.isLocal();
    return ServiceStatus{ isRelevant, service->isRunning(), considerForReconnect && isRelevant, showButton && isRelevant, service->isUserScope() };
}
#endif

/*!
 * \brief Add the specified \a config as primary config possibly backing up the current primary config as secondary config.
 */
void Connection::addConfigFromWizard(const Data::SyncthingConfig &config)
{
    // skip if settings basically don't change
    const auto connectInfo = config.syncthingConnectInfo();
    const auto apiKey = config.guiApiKey.toUtf8();
    if (connectInfo.url == primary.syncthingUrl && connectInfo.path == primary.localPath && config.guiUser == primary.userName
        && config.guiApiKey == primary.apiKey) {
        primary.authEnabled = false; // just disable auth to solely rely on the API key
        primary.autoConnect = true; // ensure the connection is actually established when applying
        return;
    }

    // backup previous primary config unless fields going to be overridden are empty anyway
    if (!primary.syncthingUrl.isEmpty() || !primary.userName.isEmpty() || !primary.password.isEmpty() || !primary.apiKey.isEmpty()) {
        auto &backup = secondary.emplace_back(primary);
        backup.label = QCoreApplication::translate("Settings::Connection", "Backup of %1 (created by wizard)").arg(backup.label);
    }

    primary.syncthingUrl = connectInfo.url;
    primary.localPath = connectInfo.path;
    primary.userName = config.guiUser;
    primary.authEnabled = false;
    primary.password.clear();
    primary.apiKey = apiKey;
    primary.autoConnect = true; // ensure the connection is actually established when applying
#ifndef QT_NO_SSL
    primary.httpsCertPath = Data::SyncthingConfig::locateHttpsCertificate();
#endif
}

} // namespace Settings
