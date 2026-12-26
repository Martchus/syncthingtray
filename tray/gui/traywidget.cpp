#include "./traywidget.h"
#include "./helper.h"
#include "./trayicon.h"
#include "./traymenu.h"

#include <syncthingwidgets/misc/internalerrorsdialog.h>
#include <syncthingwidgets/misc/otherdialogs.h>
#include <syncthingwidgets/misc/syncthinglauncher.h>
#include <syncthingwidgets/misc/textviewdialog.h>
#include <syncthingwidgets/misc/utils.h>
#include <syncthingwidgets/settings/settingsdialog.h>
#include <syncthingwidgets/settings/wizard.h>
#include <syncthingwidgets/webview/webviewdialog.h>

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
#include <syncthingwidgets/quick/helpers.h>
#endif

#include <syncthingmodel/syncthingicons.h>

#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
#include <syncthingconnector/syncthingservice.h>
#endif
#include <syncthingconnector/runtimecondition.h>
#include <syncthingconnector/utils.h>

// use meta-data of syncthingtray application here
#include "resources/../../tray/resources/config.h"
#include "resources/../../tray/resources/qtconfig.h"

#include "ui_traywidget.h"

#include <qtforkawesome/icon.h>

#include <qtutilities/aboutdialog/aboutdialog.h>
#include <qtutilities/misc/desktoputils.h>
#include <qtutilities/misc/dialogutils.h>
#include <qtutilities/resources/qtconfigarguments.h>
#include <qtutilities/resources/resources.h>
#include <qtutilities/settingsdialog/qtsettings.h>

#ifdef SYNCTHINGTRAY_SETUP_TOOLS_ENABLED
#include <qtutilities/setup/updater.h>
#endif

#include <c++utilities/application/argumentparser.h>
#include <c++utilities/conversion/stringconversion.h>

#include <QActionGroup>
#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QMessageBox>
#include <QPalette>
#include <QStringBuilder>
#include <QTextBrowser>

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
// uncomment "TRAY_WIDGET_USE_QUICK_VIEW" to experiment with QQuickView
// - QQuickView has better performance and would be preferable if there were no problems with it.
// - Initial focus for keyboard events does not work with QQuickView, at least under Wayland. (Keyboard events only work after clicking once
//   into the QQuickView.
// - Triggering a system move only works on every 2nd attempt with QQuickView, at least under Wayland.
// - QQuickView has only been tested under Wayland so far.
//#define TRAY_WIDGET_USE_QUICK_VIEW
#ifdef TRAY_WIDGET_USE_QUICK_VIEW
#include <QQuickView>
#else
#include <QQuickWidget>
#endif
#endif

#ifdef TRAY_WIDGET_HANDLE_WINDOWS11_STYLE
#include <QStyle>
#endif

#include <algorithm>
#include <cstdlib>
#include <functional>

using namespace CppUtilities;
using namespace QtUtilities;
using namespace Data;
using namespace std;

namespace QtGui {

SettingsDialog *TrayWidget::s_settingsDlg = nullptr;
Wizard *TrayWidget::s_wizard = nullptr;
QtUtilities::AboutDialog *TrayWidget::s_aboutDlg = nullptr;
vector<TrayWidget *> TrayWidget::s_instances;

#ifdef TRAY_WIDGET_HANDLE_WINDOWS11_STYLE
bool isWindows11Style(const QWidget *widget)
{
    const auto *const s = widget->style();
    return s && s->name().compare(QLatin1String("windows11"), Qt::CaseInsensitive) == 0;
}
#endif

/*!
 * \brief Instantiates a new tray widget.
 * \remarks Doesn't apply the settings (and won't connect according to settings). This must be done manually by calling
 *          TrayWidget::applySettings(). This allows postponing connecting until all signals of the TrayWidget::connection()
 *          are connected as required.
 */
TrayWidget::TrayWidget(TrayMenu *parent)
    : QWidget(parent)
    , m_menu(parent)
    , m_ui(new Ui::TrayWidget)
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    , m_quickWidget(nullptr)
    , m_quickView(nullptr)
#endif
    , m_webViewDlg(nullptr)
    , m_notificationsDlg(nullptr)
    , m_internalErrorsButton(nullptr)
    , m_data(nullptr)
    , m_models(m_data)
    , m_dlModel(*m_data.connection())
    , m_selectedConnection(nullptr)
    , m_startStopButtonTarget(StartStopButtonTarget::None)
    , m_tabTextsShown(true)
    , m_applyingSettingsForWizard(false)
#ifdef TRAY_WIDGET_HANDLE_WINDOWS11_STYLE
    , m_isWindows11Style(false)
#endif
{
    // configure whether to show Qt Quick GUI
    const auto &settings = Settings::values();
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    const auto useQtQuick = settings.appearance.style == static_cast<int>(Style::Modern);
#else
    constexpr auto useQtQuick = false;
#endif

    // don't show connection status within connection settings if there are multiple tray widgets/icons (would be ambiguous)
    if (!s_instances.empty() && s_settingsDlg) {
        s_settingsDlg->hideConnectionStatus();
    }

    // take record of the newly created instance
    s_instances.push_back(this);

    // tweak behavior to deal with the presence of more than one tray widgets
    switch (s_instances.size()) {
    case 1:
        // show notifications about new versions only via the first instance (and not all at the same time)
        connectWithUpdateNotifier();
        break;
    case 2:
        // show the connection configuration in the previous icon's tooltip as soon as there's a 2nd icon
        s_instances.front()->updateIconAndTooltip();
        break;
    }

    m_ui->setupUi(this);
    const auto tabCount = m_ui->tabWidget->count();
    const auto appearance = settings.appearance;
    if (appearance.defaultTab > 0 && appearance.defaultTab < tabCount) {
        m_ui->tabWidget->setCurrentIndex(appearance.defaultTab);
    } else if (appearance.lastTab > 0 && appearance.lastTab < tabCount) {
        m_ui->tabWidget->setCurrentIndex(appearance.lastTab);
    }
    m_tabTexts.reserve(tabCount);
    for (decltype(m_ui->tabWidget->count()) i = 0; i != tabCount; ++i) {
        m_tabTexts << m_ui->tabWidget->tabText(i);
    }

    // configure connection
    m_data.connection()->setInsecure(settings.connection.insecure);

    // setup models and views
    m_ui->dirsTreeView->header()->setSortIndicator(0, Qt::AscendingOrder);
    m_ui->devsTreeView->header()->setSortIndicator(0, Qt::AscendingOrder);
    m_ui->recentChangesTreeView->setModel(m_models.changesModel());
    m_ui->recentChangesTreeView->setContextMenuPolicy(Qt::CustomContextMenu);
    setBrightColorsOfModelsAccordingToPalette();
    if (!useQtQuick) {
        setupWidgetsGui();
    }

    // setup sync-all button
    m_cornerFrame = new QFrame(this);
    auto *cornerFrameLayout = new QHBoxLayout(m_cornerFrame);
    cornerFrameLayout->setSpacing(0);
    cornerFrameLayout->setContentsMargins(0, 0, 0, 0);
    m_cornerFrame->setLayout(cornerFrameLayout);
    auto *viewIdButton = new QPushButton(m_cornerFrame);
    viewIdButton->setToolTip(tr("View own device ID"));
    viewIdButton->setIcon(QIcon(QStringLiteral("qrcode.fa")));
    viewIdButton->setFlat(true);
    cornerFrameLayout->addWidget(viewIdButton);
    auto *restartButton = new QPushButton(m_cornerFrame);
    restartButton->setToolTip(tr("Restart Syncthing"));
    restartButton->setIcon(QIcon(QStringLiteral("power-off.fa")));
    restartButton->setFlat(true);
    cornerFrameLayout->addWidget(restartButton);
    auto *showLogButton = new QPushButton(m_cornerFrame);
    showLogButton->setToolTip(tr("Show Syncthing log"));
    showLogButton->setIcon(QIcon(QStringLiteral("file-text.fa")));
    showLogButton->setFlat(true);
    cornerFrameLayout->addWidget(showLogButton);
    auto *scanAllButton = new QPushButton(m_cornerFrame);
    scanAllButton->setToolTip(tr("Rescan all folders"));
    scanAllButton->setIcon(QIcon(QStringLiteral("refresh.fa")));
    scanAllButton->setFlat(true);
    cornerFrameLayout->addWidget(scanAllButton);
    m_ui->tabWidget->setCornerWidget(m_cornerFrame, Qt::BottomRightCorner);

    // setup connection menu
    m_connectionsActionGroup = new QActionGroup(m_connectionsMenu = new QMenu(tr("Connection"), this));
    m_connectionsMenu->setIcon(
        QIcon::fromTheme(QStringLiteral("network-connect-symbolic"), QIcon(QStringLiteral(":/icons/hicolor/scalable/actions/network-connect.svg"))));
    m_ui->connectionsPushButton->setMenu(m_connectionsMenu);

    // setup notifications menu
    m_notificationsMenu = new QMenu(tr("New notifications"), this);
    m_notificationsMenu->addAction(m_ui->actionShowNotifications);
    m_notificationsMenu->addAction(m_ui->actionDismissNotifications);
    m_ui->notificationsPushButton->setMenu(m_notificationsMenu);

    // setup other widgets
    m_ui->notificationsPushButton->setHidden(true);
    updateTrafficText();
    updateContentMargins();
    setTrafficPixmaps(true);
    setLabelPixmaps();

    // add actions from right-click menu if it is not available
#ifndef SYNCTHINGTRAY_UNIFY_TRAY_MENUS
    if (!m_menu) {
#endif
        m_internalErrorsButton = new QPushButton(m_cornerFrame);
        m_internalErrorsButton->setToolTip(tr("Show internal errors"));
        m_internalErrorsButton->setIcon(
            QIcon::fromTheme(QStringLiteral("emblem-error-symbolic"), QIcon(QStringLiteral(":/icons/hicolor/scalable/emblems/8/emblem-error.svg"))));
        m_internalErrorsButton->setFlat(true);
        m_internalErrorsButton->setVisible(false);
        connect(m_internalErrorsButton, &QPushButton::clicked, this, &TrayWidget::showInternalErrorsDialog);
        cornerFrameLayout->addWidget(m_internalErrorsButton);
        if (!m_menu) {
            connect(m_data.connection(), &SyncthingConnection::error, this, &TrayWidget::showInternalError);
        }
#ifndef SYNCTHINGTRAY_UNIFY_TRAY_MENUS
    }
#endif
#ifdef SYNCTHINGTRAY_UNIFY_TRAY_MENUS
    auto *quitButton = new QPushButton(m_cornerFrame);
    quitButton->setToolTip(tr("Quit Syncthing Tray"));
    quitButton->setIcon(
        QIcon::fromTheme(QStringLiteral("window-close-symbolic"), QIcon(QStringLiteral(":/icons/hicolor/scalable/actions/window-close.svg"))));
    quitButton->setFlat(true);
    connect(quitButton, &QPushButton::clicked, this, &TrayWidget::quitTray);
    cornerFrameLayout->addWidget(quitButton);
#endif

    // connect signals and slots
    connect(m_ui->statusPushButton, &QPushButton::clicked, m_data.connection(), &SyncthingConnection::changeStatus);
    connect(m_ui->aboutPushButton, &QPushButton::clicked, this, &TrayWidget::showAboutDialog);
    connect(m_ui->webUiPushButton, &QPushButton::clicked, this, &TrayWidget::showWebUI);
    connect(m_ui->settingsPushButton, &QPushButton::clicked, this, &TrayWidget::showSettingsDialog);
    connect(m_data.connection(), &SyncthingConnection::statusChanged, this, &TrayWidget::handleStatusChanged);
    connect(m_data.connection()->runtimeCondition(), &RuntimeCondition::enabledConditionsChanged, this,
        [this] { handleStatusChanged(m_data.connection()->status()); });
    connect(m_data.connection(), &SyncthingConnection::trafficChanged, this, &TrayWidget::updateTraffic);
    connect(m_data.connection(), &SyncthingConnection::dirStatisticsChanged, this, &TrayWidget::updateOverallStatistics);
    connect(m_data.connection(), &SyncthingConnection::newErrors, this, &TrayWidget::handleNewErrors);
    connect(m_ui->dirsTreeView, &DirView::openDir, this, &TrayWidget::openDir);
    connect(m_ui->dirsTreeView, &DirView::scanDir, this, &TrayWidget::scanDir);
    connect(m_ui->dirsTreeView, &DirView::pauseResumeDir, this, &TrayWidget::pauseResumeDir);
    connect(m_ui->devsTreeView, &DevView::pauseResumeDev, this, &TrayWidget::pauseResumeDev);
    connect(m_ui->dirsTreeView, &DirView::browseRemoteFiles, this, &TrayWidget::browseRemoteFiles);
    connect(m_ui->dirsTreeView, &DirView::showIgnorePatterns, this, &TrayWidget::showIgnorePatterns);
    connect(m_ui->downloadsTreeView, &DownloadView::openDir, this, &TrayWidget::openDir);
    connect(m_ui->downloadsTreeView, &DownloadView::openItemDir, this, &TrayWidget::openItemDir);
    connect(m_ui->recentChangesTreeView, &QTreeView::customContextMenuRequested, this, &TrayWidget::showRecentChangesContextMenu);
    connect(&m_models, &SyncthingModels::error, this, [this](const QString &errorMessage, const QString &details) {
        QMessageBox::warning(this, QCoreApplication::applicationName(),
            details.isEmpty() ? errorMessage : (errorMessage % QStringLiteral("\n\n") % details));
    });
    connect(m_ui->tabWidget, &QTabWidget::currentChanged, this, &TrayWidget::handleCurrentTabChanged);
    connect(scanAllButton, &QPushButton::clicked, m_data.connection(), &SyncthingConnection::rescanAllDirs);
    connect(viewIdButton, &QPushButton::clicked, this, &TrayWidget::showOwnDeviceId);
    connect(showLogButton, &QPushButton::clicked, this, &TrayWidget::showLog);
    connect(m_ui->notificationsPushButton, &QPushButton::clicked, this, &TrayWidget::showNotifications);
    connect(restartButton, &QPushButton::clicked, this, &TrayWidget::restartSyncthing);
    connect(m_connectionsActionGroup, &QActionGroup::triggered, this, &TrayWidget::handleConnectionSelected);
    connect(m_ui->actionShowNotifications, &QAction::triggered, this, &TrayWidget::showNotifications);
    connect(m_ui->actionDismissNotifications, &QAction::triggered, m_data.connection(), &Data::SyncthingConnection::requestClearingErrors);
    connect(m_ui->startStopPushButton, &QPushButton::clicked, this, &TrayWidget::toggleRunning);
    if (const auto *const launcher = SyncthingLauncher::mainInstance()) {
        connect(launcher, &SyncthingLauncher::runningChanged, this, &TrayWidget::handleLauncherStatusChanged);
        connect(launcher, &SyncthingLauncher::guiUrlChanged, this, &TrayWidget::handleLauncherGuiAddressChanged);
    }
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    if (const auto *const service = SyncthingService::mainInstance()) {
        connect(service, &SyncthingService::serviceManagerAvailableChanged, this, &TrayWidget::handleServiceStatusChanged);
        connect(service, &SyncthingService::stateChanged, this, &TrayWidget::handleServiceStatusChanged);
    }
#endif

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    if (useQtQuick) {
        setupQuickGui();
    }
#endif
}

TrayWidget::~TrayWidget()
{
#ifndef SYNCTHINGWIDGETS_NO_WEBVIEW
    if (m_webViewDlg) {
        disconnect(m_webViewDlg, &WebViewDialog::destroyed, this, &TrayWidget::handleWebViewDeleted);
    }
#endif
    auto i = std::find(s_instances.begin(), s_instances.end(), this);
    auto wasFirst = i == s_instances.begin();
    if (i != s_instances.end()) {
        s_instances.erase(i);
    }
    if (s_instances.empty()) {
        delete s_settingsDlg;
        delete s_aboutDlg;
        s_settingsDlg = nullptr;
        s_aboutDlg = nullptr;
        Settings::values().appearance.lastTab = m_ui->tabWidget->currentIndex();
        QCoreApplication::quit();
    } else {
        auto *const remainingInstance = s_instances.front();
        if (wasFirst) {
            remainingInstance->connectWithUpdateNotifier();
        }
        if (s_instances.size() == 1) {
            remainingInstance->updateIconAndTooltip();
        }
    }
}

#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK
TrayWidget *TrayWidget::create(QQmlEngine *qmlEngine, QJSEngine *engine)
{
    Q_UNUSED(qmlEngine)
    if (s_instances.empty()) {
        return nullptr;
    }
    engine->setObjectOwnership(s_instances.front(), QJSEngine::CppOwnership);
    return s_instances.front();
}
#endif

SettingsDialog *TrayWidget::settingsDialog()
{
    if (!s_settingsDlg) {
        s_settingsDlg = new SettingsDialog(s_instances.size() < 2 ? m_data.connection() : nullptr);
        connect(s_settingsDlg, &SettingsDialog::wizardRequested, this, &TrayWidget::showWizard);
        connect(s_settingsDlg, &SettingsDialog::applied, &TrayWidget::applySettingsOnAllInstances);
        if (m_menu) {
            connect(m_menu, &TrayMenu::positioningSettingsChanged, s_settingsDlg, &SettingsDialog::resetPositioningSettings);
        }

        // save settings to disk when applied
        // note: QCoreApplication::aboutToQuit() does not work reliably but terminating only at the
        //       end of the session is a common use-case for the tray application. So we work around this
        //       by saving the settings immediately.
        connect(s_settingsDlg, &SettingsDialog::applied, this, &TrayWidget::saveSettings);
    }
    return s_settingsDlg;
}

Data::SyncthingLauncher *TrayWidget::launcher() const
{
    return Data::SyncthingLauncher::mainInstance();
}

Data::SyncthingService *TrayWidget::service() const
{
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    return Data::SyncthingService::mainInstance();
#else
    return nullptr;
#endif
}

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
QuickGuiEngine &TrayWidget::quickGui()
{
    if (!m_quickUI.has_value()) {
        // use dense variant of Material style
        if (!qEnvironmentVariableIsSet("QT_QUICK_CONTROLS_MATERIAL_VARIANT")) {
            qputenv("QT_QUICK_CONTROLS_MATERIAL_VARIANT", "Dense");
        }

        auto &settings = Settings::values();
        auto &quickUI = m_quickUI.emplace(qGuiApp, settings.qt);
        auto *const engine = &quickUI.engine;
        quickUI.ui.setSyncthingIconsVisible(settings.appearance.showStIcons);
        dataObjectToProperty(engine, &m_data);
        dataObjectToProperty(engine, &m_models);
        dataObjectToProperty(engine, &quickUI.ui);
        connect(&quickUI.ui, &QuickUI::changesWindowVisibleChanged, this, &TrayWidget::handleChangesWindowVisibleChanged);
        connect(&quickUI.ui, &QuickUI::openingUrlRequested, &m_models, [this](const QUrl &url) { m_models.openUrlExternally(url); });
    }
    return *m_quickUI;
}

bool TrayWidget::isStartStopEnabled() const
{
    return m_showStartStopButton;
}

bool TrayWidget::hasMultipleConnections() const
{
    return m_hasMultipleConnections;
}

QString TrayWidget::currentConnectionConfigName() const
{
    return m_selectedConnection ? m_selectedConnection->label : QString();
}

void TrayWidget::showConnectionsMenu(QQuickItem *parent)
{
    if (m_connectionsMenu) {
        m_connectionsMenu->popup(parent ? parent->mapToGlobal(parent->boundingRect().bottomLeft()).toPoint() : QCursor::pos());
    }
}

/*!
 * \brief Starts a system move of the window.
 * \remarks Used by the Qt Quick GUI:
 * - When using QQuickView, no events end up in TrayMenu and we rely on this function being called from QML code.
 * - When using QQuickWidget, the TapHandler in QML code ends up triggering this function depending on the focus. It still does not seem to
 *   interfere with the handling in TrayMenu.
 */
void TrayWidget::startSystemMove()
{
    if (auto *const window = m_menu ? m_menu->windowHandle() : windowHandle()) {
        window->startSystemMove();
    }
}
#endif


void TrayWidget::showSettingsDialog()
{
    auto *const dlg = settingsDialog();
    // show settings dialog centered or maximized if the relatively big windows would overflow
    showDialog(dlg, centerWidgetAvoidingOverflow(dlg));
}

void TrayWidget::showLauncherSettings()
{
    showSettingsDialog();
    settingsDialog()->selectLauncherSettings();
}

void TrayWidget::showUpdateSettings()
{
    showSettingsDialog();
    settingsDialog()->selectUpdateSettings();
}

void TrayWidget::showAppearanceSettings()
{
    showSettingsDialog();
    settingsDialog()->selectAppearanceSettings();
}

void TrayWidget::showWizard()
{
    if (!s_wizard) {
        s_wizard = Wizard::instance();
        connect(s_wizard, &Wizard::destroyed, this, [] { s_wizard = nullptr; });
        connect(s_wizard, &Wizard::settingsDialogRequested, this, &TrayWidget::showSettingsDialog);
        connect(s_wizard, &Wizard::openLauncherSettingsRequested, this, &TrayWidget::showLauncherSettings);
        connect(s_wizard, &Wizard::openSyncthingRequested, this, &TrayWidget::showWebUI);
        connect(s_wizard, &Wizard::settingsChanged, this, &TrayWidget::applySettingsChangesFromWizard);
    }
    showDialog(s_wizard, centerWidgetAvoidingOverflow(s_wizard));
}

void TrayWidget::applySettingsChangesFromWizard()
{
    // reset possibly opened settings dialog to be consistent with new configuration
    if (s_settingsDlg) {
        s_settingsDlg->reset();
    }

    // consider the settings applied instantly if there's no tray widget instance
    if (s_instances.empty()) {
        if (s_wizard) {
            s_wizard->handleConfigurationApplied(QString(), m_data.connection());
        }
        return;
    }

    // apply settings on all tray widgets using the normal re-connect logic
    // note: Ensure at least one tray widget has the primary config selected as this is the config changed
    //       by the wizard we need to keep track of.
    const auto &primaryConnectionName = Settings::values().connection.primary.label;
    TrayWidget *relevantInstance = nullptr;
    for (auto *const instance : s_instances) {
        auto index = instance->m_connectionsMenu->actions().indexOf(instance->m_connectionsActionGroup->checkedAction());
        if (index == 0) {
            instance->m_applyingSettingsForWizard = true;
            relevantInstance = instance;
            break;
        }
    }
    for (auto *const instance : s_instances) {
        if (!relevantInstance) {
            instance->m_applyingSettingsForWizard = true;
            instance->applySettings(primaryConnectionName);
            relevantInstance = instance;
        } else {
            instance->applySettings();
        }
    }
}

void TrayWidget::saveSettings()
{
    Settings::save();
    if (const auto &error = Settings::values().error; !error.isEmpty()) {
        QMessageBox::critical(nullptr, QCoreApplication::applicationName(), error);
    }
}

void TrayWidget::showAboutDialog()
{
    if (!s_aboutDlg) {
        s_aboutDlg
            = new AboutDialog(nullptr, QString(), aboutDialogAttribution(), QString(), {}, QStringLiteral(APP_URL), QString(), aboutDialogImage());
        s_aboutDlg->setWindowTitle(tr("About") + QStringLiteral(" - " APP_NAME));
        s_aboutDlg->setWindowIcon(QIcon(QStringLiteral(":/icons/hicolor/scalable/app/syncthingtray.svg")));
    }
    centerWidget(s_aboutDlg);
    showDialog(s_aboutDlg);
}

void TrayWidget::showSyncthingUI(bool noQuickUI)
{
    auto *const dlg = QtGui::showWebUI(m_data.connection()->syncthingUrl(), m_selectedConnection, m_webViewDlg, this, m_data.connection(), noQuickUI);
#ifndef SYNCTHINGWIDGETS_NO_WEBVIEW
    if (!dlg) {
        return;
    }
    if (!m_webViewDlg) {
        m_webViewDlg = dlg;
        connect(m_webViewDlg, &WebViewDialog::destroyed, this, &TrayWidget::handleWebViewDeleted);
    }
    showDialog(m_webViewDlg);
#else
    Q_UNUSED(dlg)
#endif
}

void TrayWidget::showWebUI()
{
    showSyncthingUI();
}

void TrayWidget::showOwnDeviceId()
{
    auto *const dlg = ownDeviceIdDialog(*m_data.connection());
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    showDialog(dlg, centerWidgetAvoidingOverflow(dlg));
}

void TrayWidget::showLog()
{
    auto *const dlg = TextViewDialog::forLogEntries(*m_data.connection(), this);
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    showDialog(dlg, centerWidgetAvoidingOverflow(dlg));
}

void TrayWidget::showNotifications()
{
    if (!m_notificationsDlg) {
        m_notificationsDlg = errorNotificationsDialog(*m_data.connection());
        m_notificationsDlg->setAttribute(Qt::WA_DeleteOnClose, true);
        connect(m_notificationsDlg, &QDialog::destroyed, this, &TrayWidget::handleNotificationsDialogDeleted);
    }
    showDialog(m_notificationsDlg, centerWidgetAvoidingOverflow(m_notificationsDlg));
}

void TrayWidget::showUsingPositioningSettings()
{
    if (m_menu) {
        m_menu->showUsingPositioningSettings();
        return;
    }
    if (const auto pos = Settings::values().appearance.positioning.positionToUse(); pos.has_value()) {
        move(pos.value());
    }
    show();
}

void TrayWidget::showInternalError(
    const QString &errorMessage, SyncthingErrorCategory category, int networkError, const QNetworkRequest &request, const QByteArray &response)
{
    if (!InternalError::isRelevant(*m_data.connection(), category, errorMessage, networkError)) {
        return;
    }
    InternalErrorsDialog::addError(errorMessage, request.url(), response);
    showInternalErrorsButton();
}

void TrayWidget::showInternalErrorsButton()
{
    if (m_internalErrorsButton) {
        m_internalErrorsButton->setVisible(true);
    }
}

void TrayWidget::showInternalErrorsDialog()
{
    auto *const errorViewDlg = InternalErrorsDialog::instance();
    if (m_internalErrorsButton) {
        connect(errorViewDlg, &InternalErrorsDialog::errorsCleared, m_internalErrorsButton, &QWidget::hide);
    }
    showDialog(errorViewDlg, centerWidgetAvoidingOverflow(errorViewDlg));
}

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
void TrayWidget::showQtQuickGui()
{
    quickGui().ui.showMainWindow();
    closeMenu();
}

bool TrayWidget::showFileBrowser(const QString &dirId)
{
    auto row = 0;
    const auto *const dirInfo = m_data.connection()->findDirInfo(dirId, row);
    if (!dirInfo) {
        return false;
    }
    browseRemoteFiles(*dirInfo);
    return true;
}
#endif

void TrayWidget::restartSyncthing()
{
    if (QMessageBox::warning(
            this, QCoreApplication::applicationName(), tr("Do you really want to restart Syncthing?"), QMessageBox::Yes, QMessageBox::No)
        == QMessageBox::Yes) {
        m_data.connection()->restart();
    }
}

void TrayWidget::quitTray()
{
    QObject *parent;
    if (m_menu) {
        if (m_menu->icon()) {
            parent = m_menu->icon();
        } else {
            parent = m_menu;
        }
    } else {
        parent = this;
    }
    parent->deleteLater();
}

void TrayWidget::handleStatusChanged(SyncthingStatus status)
{
    const auto updateButton = !m_ui->buttonsFrame->isHidden();
    switch (status) {
    case SyncthingStatus::Disconnected:
    case SyncthingStatus::Reconnecting:
        if (status == SyncthingStatus::Reconnecting || m_data.connection()->isConnecting()) {
            if (updateButton) {
                m_ui->statusPushButton->setText(tr("Connecting …"));
                m_ui->statusPushButton->setToolTip(tr("Establishing connection to Syncthing …"));
                m_ui->statusPushButton->setIcon(QIcon(QStringLiteral("refresh.fa")));
                m_ui->statusPushButton->setEnabled(false);
            }
        } else {
            if (updateButton) {
                m_ui->statusPushButton->setText(tr("Connect"));
                m_ui->statusPushButton->setToolTip(tr("Not connected to Syncthing, click to connect"));
                m_ui->statusPushButton->setIcon(QIcon(QStringLiteral("refresh.fa")));
                m_ui->statusPushButton->setEnabled(true);
            }
            updateTraffic(); // ensure previous traffic statistics are no longer shown
            if (m_applyingSettingsForWizard) {
                concludeWizard(tr("Unable to establish connection to Syncthing."));
            }
        }
        return;
    default: {
        if (updateButton) {
            const bool isForceSuspend = m_data.connection()->runtimeCondition()->enabledConditions() && RuntimeCondition::Conditions::ForceSuspend;
            if (isForceSuspend) {
                m_ui->statusPushButton->setText(tr("Continue"));
                m_ui->statusPushButton->setToolTip(tr("Syncthing is force-paused, click to resume"));
                m_ui->statusPushButton->setIcon(QIcon(QStringLiteral("play.fa")));
                m_ui->statusPushButton->setEnabled(true);
            } else {
                m_ui->statusPushButton->setText(tr("Pause"));
                m_ui->statusPushButton->setToolTip(tr("Syncthing is running, click to pause all devices, discovery and relaying"));
                m_ui->statusPushButton->setIcon(QIcon(QStringLiteral("pause.fa")));
                m_ui->statusPushButton->setEnabled(true);
            }
        }
        break;
    }
    }
    concludeWizard();
}

void TrayWidget::applySettings(const QString &connectionConfig)
{
    // update connections menu
    int connectionIndex = 0;
    auto &settings = Settings::values();
    auto &primaryConnectionSettings = settings.connection.primary;
    auto &secondaryConnectionSettings = settings.connection.secondary;
    const int connectionCount = static_cast<int>(1 + secondaryConnectionSettings.size());
    const QList<QAction *> connectionActions = m_connectionsActionGroup->actions();
    m_selectedConnection = nullptr;
    bool specifiedConnectionConfigFound = false;
    for (; connectionIndex < connectionCount; ++connectionIndex) {
        SyncthingConnectionSettings &connectionSettings
            = (connectionIndex == 0 ? primaryConnectionSettings : secondaryConnectionSettings[static_cast<size_t>(connectionIndex - 1)]);
        QAction *action;
        if (connectionIndex < connectionActions.size()) {
            action = connectionActions.at(connectionIndex);
            action->setText(connectionSettings.label);
            if (action->isChecked() && !m_selectedConnection) {
                m_selectedConnection = &connectionSettings;
            }
        } else {
            action = m_connectionsMenu->addAction(connectionSettings.label);
            action->setCheckable(true);
            m_connectionsActionGroup->addAction(action);
        }
        if (!connectionConfig.isEmpty() && !connectionSettings.label.compare(connectionConfig, Qt::CaseInsensitive)) {
            m_selectedConnection = &connectionSettings;
            specifiedConnectionConfigFound = true;
            action->setChecked(true);
        }
    }
    for (; connectionIndex < connectionActions.size(); ++connectionIndex) {
        delete connectionActions.at(connectionIndex);
    }
    if (!m_selectedConnection) {
        m_selectedConnection = &primaryConnectionSettings;
        m_connectionsMenu->actions().at(0)->setChecked(true);
    }
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    emit currentConnectionConfigNameChanged();
#endif
    const auto hasMultipleConnections = !secondaryConnectionSettings.empty();
    if (m_hasMultipleConnections != hasMultipleConnections) {
        m_hasMultipleConnections = hasMultipleConnections;
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
        emit hasMultipleConnectionsChanged();
#endif
    }
    if (!m_ui->buttonsFrame->isHidden()) {
        m_ui->connectionsPushButton->setText(m_selectedConnection->label);
        m_ui->connectionsPushButton->setHidden(secondaryConnectionSettings.empty());
    }
    const bool reconnectRequired = m_data.connection()->applySettings(*m_selectedConnection);

    // apply notification settings
    settings.apply(*m_data.notifier());

    // apply systemd and launcher settings enforcing a reconnect if required and possible
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    const auto systemdStatus = applyServiceSettings(reconnectRequired);
    const auto launcherStatus = applyLauncherSettings(reconnectRequired, systemdStatus.consideredForReconnect, systemdStatus.showStartStopButton);
    const auto showStartStopButton = systemdStatus.showStartStopButton || launcherStatus.showStartStopButton;
    const auto systemdOrLauncherRelevantForReconnect = systemdStatus.relevant || launcherStatus.relevant;
#else
    const auto launcherStatus = applyLauncherSettings(reconnectRequired);
    const auto showStartStopButton = launcherStatus.showStartStopButton;
    const auto systemdOrLauncherRelevantForReconnect = launcherStatus.relevant;
#endif
    m_showStartStopButton = showStartStopButton;
    if (!m_ui->buttonsFrame->isHidden()) {
        m_ui->startStopPushButton->setVisible(showStartStopButton);
    }
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    emit startStopEnabledChanged();
#endif
    if (reconnectRequired && !systemdOrLauncherRelevantForReconnect) {
        // simply enforce the reconnect for this connection if the systemd or launcher status are relevant for it
        m_data.connection()->reconnect();
    }

#ifndef SYNCTHINGWIDGETS_NO_WEBVIEW
    // web view
    if (m_webViewDlg) {
        m_webViewDlg->applySettings(*m_selectedConnection, false, m_data.connection());
    }
#endif

    // update visual appearance
    m_ui->trafficFormWidget->setVisible(settings.appearance.showTraffic);
    m_ui->trafficHorizontalSpacer->changeSize(
        0, 20, settings.appearance.showTraffic ? QSizePolicy::Expanding : QSizePolicy::Ignored, QSizePolicy::Minimum);
    if (settings.appearance.showTraffic) {
        updateTraffic();
    }
    m_ui->infoFrame->setFrameStyle(settings.appearance.frameStyle);
    m_ui->buttonsFrame->setFrameStyle(settings.appearance.frameStyle);
    if (QApplication::style() && !QApplication::style()->objectName().compare(QLatin1String("adwaita"), Qt::CaseInsensitive)) {
        m_cornerFrame->setFrameStyle(QFrame::NoFrame);
    } else {
        m_cornerFrame->setFrameStyle(settings.appearance.frameStyle);
    }
    if (settings.appearance.tabPosition >= QTabWidget::North && settings.appearance.tabPosition <= QTabWidget::East) {
        m_ui->tabWidget->setTabPosition(static_cast<QTabWidget::TabPosition>(settings.appearance.tabPosition));
    }
    const auto &iconSettings = settings.icons;
    IconManager::instance().applySettings(&iconSettings.status, iconSettings.distinguishTrayIcons ? &iconSettings.tray : nullptr,
        iconSettings.usePaletteForStatus, iconSettings.usePaletteForTray);
    if (m_tabTextsShown != settings.appearance.showTabTexts) {
        const auto tabCount = m_ui->tabWidget->count();
        if ((m_tabTextsShown = settings.appearance.showTabTexts)) {
            for (decltype(m_ui->tabWidget->count()) i = 0; i != tabCount; ++i) {
                m_ui->tabWidget->setTabText(i, m_tabTexts[i]);
                m_ui->tabWidget->setTabToolTip(i, QString());
            }
        } else {
            for (decltype(m_ui->tabWidget->count()) i = 0; i != tabCount; ++i) {
                m_ui->tabWidget->setTabText(i, QString());
                m_ui->tabWidget->setTabToolTip(i, m_tabTexts[i]);
            }
        }
    }
    m_ui->tabWidget->setTabVisible(3, settings.appearance.showDownloads);
    if (m_menu) {
        m_menu->setWindowType(settings.appearance.windowType);
    }
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    switchGuiStyle(settings);
    if (m_quickUI.has_value()) {
        m_quickUI->ui.setSyncthingIconsVisible(settings.appearance.showStIcons);
    }
#endif

    // update status icon and text of tray icon because reconnect interval might have changed
    updateIconAndTooltip();

    // show warning when explicitly specified connection configuration was not found
    if (!specifiedConnectionConfigFound && !connectionConfig.isEmpty()) {
        auto *const msgBox = new QMessageBox(QMessageBox::Warning, QCoreApplication::applicationName(),
            tr("The specified connection configuration <em>%1</em> is not defined and hence ignored.").arg(connectionConfig.toHtmlEscaped()));
        msgBox->setTextFormat(Qt::RichText);
        msgBox->setAttribute(Qt::WA_DeleteOnClose);
        msgBox->show();
    }

    // conclude wizard immediately if no re-connect was required anyway
    if (!reconnectRequired) {
        concludeWizard();
    }
}

bool TrayWidget::event(QEvent *event)
{
    const auto res = QWidget::event(event);
    switch (event->type()) {
    case QEvent::StyleChange:
#ifdef TRAY_WIDGET_HANDLE_WINDOWS11_STYLE
        m_isWindows11Style = isWindows11Style(this);
        updateContentMargins();
#endif
        break;
    case QEvent::PaletteChange: {
        const auto palette = QPalette();
        IconManager::instance(&palette).setPalette(palette);
        setBrightColorsOfModelsAccordingToPalette();
        setLabelPixmaps();
        setTrafficPixmaps(true);
        break;
    }
    case QEvent::LanguageChange:
        m_ui->retranslateUi(this);
        applyLauncherSettings(false, true, false);
        handleStatusChanged(m_data.connection()->status());
        updateIconAndTooltip();
        break;
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    case QEvent::DevicePixelRatioChange:
        setLabelPixmaps();
        setTrafficPixmaps(true);
        IconManager::instance().update();
        break;
#endif
    default:;
    }
    return res;
}

void TrayWidget::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    QtGui::handleRelevantControlsChanged(m_visibleControls += VisibleControls::TrayWidget, m_ui->tabWidget->currentIndex(), *m_data.connection());
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    if (m_quickWidget) {
        m_quickWidget->setFocus();
        auto *const rootObject =
#ifdef TRAY_WIDGET_USE_QUICK_VIEW
            m_quickView ? m_quickView->rootObject() : nullptr
#else
            static_cast<QQuickWidget *>(m_quickWidget)->rootObject()
#endif
            ;
        if (rootObject) {
            rootObject->forceActiveFocus();
        }
    }
#endif
}

void TrayWidget::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    QtGui::handleRelevantControlsChanged(m_visibleControls -= VisibleControls::TrayWidget, m_ui->tabWidget->currentIndex(), *m_data.connection());
}

void TrayWidget::applySettingsOnAllInstances()
{
    auto &qtSettings = Settings::values().qt;
    qtSettings.apply();
    if (qtSettings.hasLocaleChanged()) {
        QtUtilities::TranslationFiles::clearTranslationFiles();
        LOAD_QT_TRANSLATIONS;
    }
    for (TrayWidget *instance : s_instances) {
        instance->applySettings();
    }
}

void TrayWidget::openDir(const SyncthingDir &dir)
{
    const auto path = substituteTilde(dir.path, m_data.connection()->tilde(), m_data.connection()->pathSeparator());
    if (QDir(path).exists()) {
        openLocalFileOrDir(path);
    } else {
        QMessageBox::warning(this, QCoreApplication::applicationName(), tr("The folder \"%1\" does not exist on the local machine.").arg(path));
    }
}

void TrayWidget::openItemDir(const SyncthingItemDownloadProgress &item)
{
    const QDir containingDir(item.fileInfo.absoluteDir());
    if (containingDir.exists()) {
        openLocalFileOrDir(containingDir.path());
    } else {
        QMessageBox::warning(this, QCoreApplication::applicationName(),
            tr("The containing folder \"%1\" does not exist on the local machine.").arg(item.fileInfo.filePath()));
    }
}

void TrayWidget::scanDir(const SyncthingDir &dir)
{
    m_data.connection()->rescan(dir.id);
}

void TrayWidget::pauseResumeDev(const SyncthingDev &dev)
{
    if (dev.paused) {
        m_data.connection()->resumeDevice(QStringList(dev.id));
    } else {
        m_data.connection()->pauseDevice(QStringList(dev.id));
    }
}

void TrayWidget::pauseResumeDir(const SyncthingDir &dir)
{
    if (dir.paused) {
        m_data.connection()->resumeDirectories(QStringList(dir.id));
    } else {
        m_data.connection()->pauseDirectories(QStringList(dir.id));
    }
}

void TrayWidget::browseRemoteFiles(const Data::SyncthingDir &dir)
{
    showCenteredDialog(browseRemoteFilesDialog(*m_data.connection(), dir, this), QSize(600, 500));
}

void TrayWidget::showIgnorePatterns(const Data::SyncthingDir &dir)
{
    showCenteredDialog(ignorePatternsDialog(*m_data.connection(), dir, this), QSize(600, 500));
}

void TrayWidget::showRecentChangesContextMenu(const QPoint &position)
{
    const auto *const selectionModel = m_ui->recentChangesTreeView->selectionModel();
    const auto indexes = selectionModel ? selectionModel->selectedRows() : QModelIndexList();
    if (indexes.size() != 1) {
        return;
    }
    const auto copyRole = [this](SyncthingRecentChangesModel::SyncthingRecentChangesModelRole role) {
        return [this, role] {
            const auto *const selectionModelToCopy = m_ui->recentChangesTreeView->selectionModel();
            const auto indexesToCopy = selectionModelToCopy ? selectionModelToCopy->selectedRows() : QModelIndexList();
            if (indexesToCopy.size() == 1) {
                auto &indexToCopy = indexesToCopy.front();
                auto toCopy = indexToCopy.data(role).toString();
                if (role == SyncthingRecentChangesModel::Path) {
                    if (const auto fullPath
                        = m_data.connection()->fullPath(indexToCopy.data(SyncthingRecentChangesModel::DirectoryId).toString(), toCopy);
                        !fullPath.isEmpty()) {
                        toCopy = fullPath;
                    }
                }
                QGuiApplication::clipboard()->setText(toCopy);
            }
        };
    };
    auto menu = QMenu(this);
    const auto &index = indexes.front();
    const auto dirId = index.data(SyncthingRecentChangesModel::DirectoryId).toString();
    const auto relPath = index.data(SyncthingRecentChangesModel::Path).toString();
    if (index.data(SyncthingRecentChangesModel::Action).toString() != QLatin1String("deleted")) {
        if (const auto fullPath = m_data.connection()->fullPath(dirId, relPath); !fullPath.isEmpty()) {
            connect(menu.addAction(QIcon::fromTheme(QStringLiteral("document-open-symbolic"),
                                       QIcon(QStringLiteral(":/icons/hicolor/scalable/actions/document-open.svg"))),
                        tr("Open item")),
                &QAction::triggered, this, std::bind(&openLocalFileOrDir, fullPath));
        }
    }
    connect(menu.addAction(QIcon::fromTheme(QStringLiteral("folder-open-symbolic"),
                               QIcon(QStringLiteral(":/icons/hicolor/scalable/places/folder-open.svg"))),
                tr("Open containing folder")),
        &QAction::triggered, this, [this, dirId, relPath] { m_models.openContainingFolder(dirId, relPath); });
    connect(menu.addAction(
                QIcon::fromTheme(QStringLiteral("edit-copy-symbolic"), QIcon(QStringLiteral(":/icons/hicolor/scalable/actions/edit-copy.svg"))),
                tr("Copy path")),
        &QAction::triggered, this, copyRole(SyncthingRecentChangesModel::Path));
    connect(menu.addAction(QIcon::fromTheme(QStringLiteral("network-server-symbolic"),
                               QIcon(QStringLiteral(":/icons/hicolor/scalable/places/network-workgroup.svg"))),
                tr("Copy device ID")),
        &QAction::triggered, this, copyRole(SyncthingRecentChangesModel::ModifiedBy));
    connect(menu.addAction(QIcon::fromTheme(QStringLiteral("folder-symbolic"), QIcon(QStringLiteral(":/icons/hicolor/scalable/places/folder.svg"))),
                tr("Copy folder ID")),
        &QAction::triggered, this, copyRole(SyncthingRecentChangesModel::DirectoryId));
    showViewMenu(position, *m_ui->recentChangesTreeView, menu);
}

void TrayWidget::handleCurrentTabChanged(int index)
{
    QtGui::handleRelevantControlsChanged(m_visibleControls, index, *m_data.connection());
}

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
void TrayWidget::handleMainWindowVisibleChanged(bool visible)
{
    CppUtilities::modFlagEnum(m_visibleControls, VisibleControls::MainWindow, visible);
    QtGui::handleRelevantControlsChanged(m_visibleControls, m_ui->tabWidget->currentIndex(), *m_data.connection());
}

void TrayWidget::handleChangesWindowVisibleChanged(bool visible)
{
    CppUtilities::modFlagEnum(m_visibleControls, VisibleControls::RecentChangesWindow, visible);
    QtGui::handleRelevantControlsChanged(m_visibleControls, m_ui->tabWidget->currentIndex(), *m_data.connection());
}
#endif

void TrayWidget::updateTraffic()
{
    if (updateTrafficText()) {
        setTrafficPixmaps();
    }
}

bool TrayWidget::updateTrafficText()
{
    if (m_ui->infoFrame->isHidden() || m_ui->trafficFormWidget->isHidden()) {
        return false;
    }

    // update text and whether to use active/inactive icons
    m_ui->inTrafficLabel->setText(m_data.formatIncomingTraffic());
    m_ui->outTrafficLabel->setText(m_data.formatOutgoingTraffic());
    return true;
}

void TrayWidget::updateOverallStatistics()
{
    if (m_ui->infoFrame->isHidden()) {
        return;
    }
    const auto overallStats = m_data.connection()->computeOverallDirStatistics();
    m_ui->globalStatisticsLabel->setText(directoryStatusString(overallStats.global));
    m_ui->localStatisticsLabel->setText(directoryStatusString(overallStats.local));
}

void TrayWidget::updateIconAndTooltip()
{
    if (!m_menu) {
        return;
    }
    if (auto *const trayIcon = m_menu->icon()) {
        trayIcon->updateStatusIconAndText();
    }
}

void TrayWidget::toggleRunning()
{
    switch (m_startStopButtonTarget) {
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    case StartStopButtonTarget::Service:
        if (auto *const service = SyncthingService::mainInstance()) {
            service->toggleRunning();
        }
        break;
#endif
    case StartStopButtonTarget::Launcher:
        if (auto *const launcher = SyncthingLauncher::mainInstance()) {
            if (launcher->isRunning()) {
                launcher->terminate(m_data.connection());
            } else {
                launcher->launch(Settings::values().launcher);
            }
        }
        break;
    default:;
    }
}

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
QObject *TrayWidget::startStopButtonTarget()
{
    switch (m_startStopButtonTarget) {
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    case StartStopButtonTarget::Service:
        if (auto *const service = SyncthingService::mainInstance()) {
            return service;
        }
        break;
#endif
    case StartStopButtonTarget::Launcher:
        if (auto *const launcher = SyncthingLauncher::mainInstance()) {
            return launcher;
        }
        break;
    default:;
    }
    return nullptr;
}
#endif

Settings::Launcher::LauncherStatus TrayWidget::handleLauncherStatusChanged()
{
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    const auto serviceStatus = Settings::values().service.status(*m_data.connection());
    const auto launcherStatus = applyLauncherSettings(false, serviceStatus.consideredForReconnect, serviceStatus.showStartStopButton);
    const auto showStartStopButton = serviceStatus.showStartStopButton || launcherStatus.showStartStopButton;
#else
    const auto launcherStatus = applyLauncherSettings(false);
    const auto showStartStopButton = launcherStatus.showStartStopButton;
#endif
    m_showStartStopButton = showStartStopButton;
    if (!m_ui->buttonsFrame->isHidden()) {
        m_ui->startStopPushButton->setVisible(showStartStopButton);
    }
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    emit startStopEnabledChanged();
#endif
    return launcherStatus;
}

Settings::Launcher::LauncherStatus TrayWidget::handleLauncherGuiAddressChanged(const QUrl &guiAddress)
{
    Q_UNUSED(guiAddress)
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    return applyLauncherSettings(false, Settings::values().service.considerForReconnect, true);
#else
    return applyLauncherSettings(false);
#endif
}

Settings::Launcher::LauncherStatus TrayWidget::applyLauncherSettings(bool reconnectRequired, bool skipApplyingToConnection, bool skipStartStopButton)
{
    // update connection
    const auto &launcherSettings = Settings::values().launcher;
    const auto launcherStatus = skipApplyingToConnection ? launcherSettings.status(*m_data.connection())
                                                         : launcherSettings.apply(*m_data.connection(), m_selectedConnection, reconnectRequired);

    if (skipStartStopButton || !launcherStatus.showStartStopButton) {
        return launcherStatus;
    }

    // update start/stop button
    m_startStopButtonTarget = StartStopButtonTarget::Launcher;
    if (!m_ui->buttonsFrame->isHidden()) {
        if (launcherStatus.running) {
            m_ui->startStopPushButton->setText(tr("Stop"));
            m_ui->startStopPushButton->setToolTip(tr("Stop Syncthing instance launched via tray icon"));
            m_ui->startStopPushButton->setIcon(QIcon(QStringLiteral("stop.fa")));
        } else {
            m_ui->startStopPushButton->setText(tr("Start"));
            m_ui->startStopPushButton->setToolTip(tr("Start Syncthing with the built-in launcher configured in the settings"));
            m_ui->startStopPushButton->setIcon(QIcon(QStringLiteral("play.fa")));
        }
    }
    return launcherStatus;
}

#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
Settings::Service::ServiceStatus TrayWidget::handleServiceStatusChanged()
{
    const auto serviceStatus = applyServiceSettings();
    if (serviceStatus.showStartStopButton) {
        m_showStartStopButton = true;
        if (!m_ui->buttonsFrame->isHidden()) {
            m_ui->startStopPushButton->setVisible(true);
        }
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
        emit startStopEnabledChanged();
#endif
        return serviceStatus;
    }

    // update the start/stop button which might now control the internal launcher
    const auto launcherStatus = applyLauncherSettings(false, true, false);
    m_showStartStopButton = launcherStatus.showStartStopButton;
    if (!m_ui->buttonsFrame->isHidden()) {
        m_ui->startStopPushButton->setVisible(launcherStatus.showStartStopButton);
    }
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    emit startStopEnabledChanged();
#endif

    return serviceStatus;
}

Settings::Service::ServiceStatus TrayWidget::applyServiceSettings(bool reconnectRequired)
{
    // update connection
    const auto &serviceSettings = Settings::values().service;
    const auto serviceStatus = serviceSettings.apply(*m_data.connection(), m_selectedConnection, reconnectRequired);

    if (!serviceStatus.showStartStopButton) {
        return serviceStatus;
    }

    // update start/stop button
    m_startStopButtonTarget = StartStopButtonTarget::Service;
    if (!m_ui->buttonsFrame->isHidden()) {
        if (serviceStatus.running) {
            m_ui->startStopPushButton->setText(tr("Stop"));
            m_ui->startStopPushButton->setToolTip(
                (serviceStatus.userService ? QStringLiteral("systemctl --user stop ") : QStringLiteral("systemctl stop "))
                + serviceSettings.syncthingUnit);
            m_ui->startStopPushButton->setIcon(QIcon(QStringLiteral("stop.fa")));
        } else {
            m_ui->startStopPushButton->setText(tr("Start"));
            m_ui->startStopPushButton->setToolTip(
                (serviceStatus.userService ? QStringLiteral("systemctl --user start ") : QStringLiteral("systemctl start "))
                + serviceSettings.syncthingUnit);
            m_ui->startStopPushButton->setIcon(QIcon(QStringLiteral("play.fa")));
        }
    }
    return serviceStatus;
}
#endif

void TrayWidget::handleWebViewDeleted()
{
    m_webViewDlg = nullptr;
}

void TrayWidget::handleNotificationsDialogDeleted()
{
    m_notificationsDlg = nullptr;
}

void TrayWidget::handleConnectionSelected(QAction *connectionAction)
{
    auto index = m_connectionsMenu->actions().indexOf(connectionAction);
    if (index >= 0) {
        m_selectedConnection
            = (index == 0) ? &Settings::values().connection.primary : &Settings::values().connection.secondary[static_cast<size_t>(index - 1)];
        if (!m_ui->buttonsFrame->isHidden()) {
            m_ui->connectionsPushButton->setText(m_selectedConnection->label);
        }
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
        emit currentConnectionConfigNameChanged();
#endif
        m_data.connection()->reconnect(*m_selectedConnection);
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
        handleServiceStatusChanged();
#endif
#ifndef SYNCTHINGWIDGETS_NO_WEBVIEW
        if (m_webViewDlg) {
            m_webViewDlg->applySettings(*m_selectedConnection, false, m_data.connection());
        }
#endif
    }
}

void TrayWidget::handleNewErrors()
{
    if (!m_ui->infoFrame->isHidden()) {
        m_ui->notificationsPushButton->setVisible(m_data.connection()->hasErrors());
    }
    updateIconAndTooltip();
}

void TrayWidget::concludeWizard(const QString &errorMessage)
{
    if (!m_applyingSettingsForWizard) {
        return;
    }
    m_applyingSettingsForWizard = false;
    if (s_wizard) {
        s_wizard->handleConfigurationApplied(errorMessage, m_data.connection());
    }
}

void TrayWidget::closeMenu()
{
    if (m_menu && m_menu->windowType() != TrayMenu::WindowType::NormalWindow) {
        m_menu->close();
    }
}

void TrayWidget::showDialog(QWidget *dlg, bool maximized)
{
    closeMenu();
    if (maximized) {
        dlg->showMaximized();
    } else {
        dlg->show();
    }
    dlg->activateWindow();
}

void TrayWidget::showCenteredDialog(QWidget *dlg, const QSize &size)
{
    if (m_menu && m_menu->windowType() != TrayMenu::WindowType::NormalWindow) {
        m_menu->close();
    }
    dlg->resize(size);
    centerWidget(dlg);
    dlg->show();
}

void TrayWidget::setBrightColorsOfModelsAccordingToPalette()
{
    auto &qtSettings = Settings::values().qt;
    qtSettings.reevaluatePaletteAndDefaultIconTheme();
    const auto brightColors = qtSettings.isPaletteDark();
    m_models.setBrightColors(brightColors);
    m_dlModel.setBrightColors(brightColors);
}

void TrayWidget::setLabelPixmaps()
{
    if (m_ui->infoFrame->isHidden()) {
        return;
    }
    m_ui->globalTextLabel->setPixmap(QIcon(QStringLiteral("globe.fa")).pixmap(16));
    m_ui->localTextLabel->setPixmap(QIcon(QStringLiteral("home.fa")).pixmap(16));
}

void TrayWidget::setTrafficPixmaps(bool recompute)
{
    if (m_ui->infoFrame->isHidden()) {
        return;
    }
    if (recompute) {
        const auto size = QSize(16, 13);
        const auto &palette = m_ui->trafficFormWidget->palette();
        const auto colorBackground = palette.color(QPalette::Window);
        const auto colorActive = palette.color(QPalette::WindowText);
        const auto colorInactive = QColor((colorActive.red() + colorBackground.red()) / 2, (colorActive.green() + colorBackground.green()) / 2,
            (colorActive.blue() + colorBackground.blue()) / 2);
        const auto renderIcon
            = [&size](QtForkAwesome::Icon icon, const QColor &color) { return QtForkAwesome::Renderer::global().pixmap(icon, size, color); };
        m_trafficIcons.uploadIconActive = renderIcon(QtForkAwesome::Icon::CloudUpload, colorActive);
        m_trafficIcons.uploadIconInactive = renderIcon(QtForkAwesome::Icon::CloudUpload, colorInactive);
        m_trafficIcons.downloadIconActive = renderIcon(QtForkAwesome::Icon::CloudDownload, colorActive);
        m_trafficIcons.downloadIconInactive = renderIcon(QtForkAwesome::Icon::CloudDownload, colorInactive);
    }

    m_ui->trafficInTextLabel->setPixmap(
        m_data.connection()->totalIncomingRate() > 0.0 ? m_trafficIcons.downloadIconActive : m_trafficIcons.downloadIconInactive);
    m_ui->trafficOutTextLabel->setPixmap(
        m_data.connection()->totalOutgoingRate() > 0.0 ? m_trafficIcons.uploadIconActive : m_trafficIcons.uploadIconInactive);
}

void TrayWidget::connectWithUpdateNotifier()
{
#ifdef SYNCTHINGTRAY_SETUP_TOOLS_ENABLED
    if (!m_menu) {
        return;
    }
    if (auto *const updateHandler = QtUtilities::UpdateHandler::mainInstance(); updateHandler && m_menu->icon()) {
        connect(updateHandler->notifier(), &QtUtilities::UpdateNotifier::updateAvailable, m_menu->icon(), &TrayIcon::showNewVersionAvailable);
    }
#endif
}

void TrayWidget::updateContentMargins()
{
#ifdef TRAY_WIDGET_HANDLE_WINDOWS11_STYLE
    if (m_isWindows11Style) {
        m_ui->statisticsHorizontalLayout->setContentsMargins(QMargins(12, 0, 0, 0));
        return;
    }
#endif
    m_ui->statisticsHorizontalLayout->setContentsMargins(QMargins(4, 0, 0, 0));
}

/*!
 * \brief Initializes parts of the Qt Widgets GUI that are only needed if the Quick GUI is disabled.
 * \remarks Models are only assigned if we show the tab widget; otherwise the views would be needlessly updated.
 */
void TrayWidget::setupWidgetsGui()
{
    m_ui->dirsTreeView->setModel(m_models.sortFilterDirModel());
    m_ui->devsTreeView->setModel(m_models.sortFilterDevModel());
    m_ui->downloadsTreeView->setModel(&m_dlModel);
}

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
/*!
 * \brief Initializes the Qt Quick GUI.
 */
void TrayWidget::setupQuickGui()
{
#ifdef TRAY_WIDGET_USE_QUICK_VIEW
    auto *const quickWindow = m_quickView = new QQuickView(&quickGui().engine, windowHandle());
    auto *const quickWrapper = m_quickView;
    m_quickWidget = QWidget::createWindowContainer(m_quickView);
#else
    auto *const quickWrapper = new QQuickWidget(&quickGui().engine, this);
    auto *const quickWindow = quickWrapper->quickWindow();
    m_quickView = nullptr;
    m_quickWidget = quickWrapper;
#endif
    connect(quickWindow, &QQuickWindow::sceneGraphError, this, &TrayWidget::handleSceneGraphError);
    m_quickWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_quickWidget->setContextMenuPolicy(Qt::NoContextMenu);
    m_quickWidget->setFocusPolicy(Qt::StrongFocus);
    quickWrapper->loadFromModule("Main", "TrayView");
    m_ui->buttonsFrame->hide();
    m_ui->infoFrame->hide();
    m_ui->tabWidget->hide();
    m_ui->verticalLayout->addWidget(m_quickWidget);
}

/*!
 * \brief Enables or disables the Qt Quick GUI according to the specified \a settings.
 */
void TrayWidget::switchGuiStyle(Settings::Settings &settings)
{
    switch (static_cast<Style>(settings.appearance.style)) {
    case Style::Modern:
        if (!m_quickWidget) {
            m_ui->dirsTreeView->setModel(nullptr);
            m_ui->devsTreeView->setModel(nullptr);
            m_ui->downloadsTreeView->setModel(nullptr);
            setupQuickGui();
        }
        break;
    default:
        if (m_quickWidget) {
            m_ui->verticalLayout->removeWidget(m_quickWidget);
            delete m_quickWidget;
            m_quickView = nullptr;
            m_quickWidget = nullptr;
        }
        if (m_quickUI.has_value() && settings.webView.mode != Settings::WebView::Mode::QuickUI) {
            m_quickUI.reset();
        }
        setupWidgetsGui();
        m_ui->buttonsFrame->setHidden(false);
        m_ui->infoFrame->setHidden(false);
        m_ui->tabWidget->setHidden(false);
        setLabelPixmaps();
        handleStatusChanged(m_data.connection()->status());
        updateOverallStatistics();
        updateTrafficText();
        setTrafficPixmaps(true);
        handleNewErrors();
        m_ui->startStopPushButton->setVisible(m_showStartStopButton);
        if (m_selectedConnection) {
            m_ui->connectionsPushButton->setText(m_selectedConnection->label);
            m_ui->connectionsPushButton->setHidden(settings.connection.secondary.empty());
        }
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
        handleServiceStatusChanged();
#else
        handleLauncherStatusChanged();
#endif
    }
}

void TrayWidget::handleSceneGraphError(QQuickWindow::SceneGraphError error, const QString &message)
{
    Q_UNUSED(error)
    auto messageBox = QMessageBox(QMessageBox::Critical, QCoreApplication::applicationName(),
        tr("Failed to initialize graphics backend for the modern UI. "
           "You can try to select a different graphics backend in the appearance settings or switch back to the traditional UI."));
    connect(messageBox.addButton(tr("Appearance settings"), QMessageBox::AcceptRole), &QPushButton::clicked, this,
        &TrayWidget::showAppearanceSettings);
    connect(messageBox.addButton(tr("Restart with traditional UI"), QMessageBox::AcceptRole), &QPushButton::clicked, this, [] {
        Settings::values().appearance.style = static_cast<int>(TrayWidget::Style::Traditional);
        Settings::save();
        SettingsDialog::restartProcess();
    });
    messageBox.addButton(QMessageBox::Cancel);
    messageBox.setDetailedText(message);
    messageBox.exec();
    closeMenu();
}
#endif

} // namespace QtGui

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
#include "traywidget.moc"
#endif
