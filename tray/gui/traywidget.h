#ifndef TRAY_WIDGET_H
#define TRAY_WIDGET_H

#include <syncthingwidgets/misc/syncthingmodels.h>
#include <syncthingwidgets/misc/utils.h>
#include <syncthingwidgets/settings/settings.h>
#include <syncthingwidgets/webview/webviewdefs.h>

#include <syncthingmodel/syncthingdownloadmodel.h>

#include <syncthingconnector/syncthingprocess.h>

#include <QWidget>

#include <memory>

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
#include <optional>
#include <syncthingwidgets/quick/quickui.h>
#endif

QT_FORWARD_DECLARE_CLASS(QFrame)
QT_FORWARD_DECLARE_CLASS(QMenu)
QT_FORWARD_DECLARE_CLASS(QActionGroup)
QT_FORWARD_DECLARE_CLASS(QPushButton)
QT_FORWARD_DECLARE_CLASS(QTreeView)
QT_FORWARD_DECLARE_CLASS(QQuickItem)

namespace CppUtilities {
class QtConfigArguments;
}

namespace QtUtilities {
class AboutDialog;
}

#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK
#include <QJSValue>
#include <QtQmlIntegration/qqmlintegration.h>

QT_FORWARD_DECLARE_CLASS(QQmlEngine)
QT_FORWARD_DECLARE_CLASS(QJSEngine)
QT_FORWARD_DECLARE_CLASS(QQuickView)
#endif

#if defined(Q_OS_WINDOWS) && (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
#define TRAY_WIDGET_HANDLE_WINDOWS11_STYLE
#endif

namespace QtGui {

#ifdef SYNCTHINGWIDGETS_NO_WEBVIEW
using WebViewDialog = void;
#else
class WebViewDialog;
#endif
class SettingsDialog;
class Wizard;
class TrayMenu;

namespace Ui {
class TrayWidget;
}

#ifdef TRAY_WIDGET_HANDLE_WINDOWS11_STYLE
bool isWindows11Style(const QWidget *widget);
#endif

class TrayWidget : public QWidget {
    Q_OBJECT
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK
    QML_ELEMENT
    QML_SINGLETON
#endif
    Q_PROPERTY(TrayMenu *menu READ menu CONSTANT)
    Q_PROPERTY(Data::SyncthingLauncher *launcher READ launcher CONSTANT)
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    Q_PROPERTY(Data::SyncthingService *service READ service CONSTANT)
#endif
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    Q_PROPERTY(bool startStopEnabled READ isStartStopEnabled NOTIFY startStopEnabledChanged)
    Q_PROPERTY(QObject *startStopButtonTarget READ startStopButtonTarget NOTIFY startStopButtonTargetChanged)
    Q_PROPERTY(bool hasMultipleConnections READ hasMultipleConnections NOTIFY hasMultipleConnectionsChanged)
    Q_PROPERTY(QString currentConnectionConfigName READ currentConnectionConfigName NOTIFY currentConnectionConfigNameChanged)
#endif

public:
    enum class Style : int { Traditional, Modern };

    explicit TrayWidget(TrayMenu *parent);
    ~TrayWidget() override;
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK
    static TrayWidget *create(QQmlEngine *, QJSEngine *engine);
#endif

    inline SyncthingData &data();
    inline QMenu *connectionsMenu();
    static inline const std::vector<TrayWidget *> &instances();
    inline Data::SyncthingConnectionSettings *selectedConnection();
    SettingsDialog *settingsDialog();
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    QuickGuiEngine &quickGui();
    inline QWidget *quickWidget();
    inline QQuickView *quickView();
    bool isStartStopEnabled() const;
    QObject *startStopButtonTarget();
    bool hasMultipleConnections() const;
    QString currentConnectionConfigName() const;
#endif
    inline TrayMenu *menu();
    Data::SyncthingLauncher *launcher() const;
    Data::SyncthingService *service() const;

public Q_SLOTS:
    void showSettingsDialog();
    void showLauncherSettings();
    void showUpdateSettings();
    void showAppearanceSettings();
    void showWizard();
    void showAboutDialog();
    void showSyncthingUI(bool noQuickUI = false);
    void showWebUI();
    void showOwnDeviceId();
    void showLog();
    void showNotifications();
    void showUsingPositioningSettings();
    void showInternalError(const QString &errorMessage, Data::SyncthingErrorCategory category, int networkError, const QNetworkRequest &request,
        const QByteArray &response);
    void showInternalErrorsButton();
    void showInternalErrorsDialog();
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    void showQtQuickGui();
    void showConnectionsMenu(QQuickItem *parent);
    void startSystemMove();
    bool showFileBrowser(const QString &dirId);
#endif
    void restartSyncthing();
    void quitTray();
    void applySettings(const QString &connectionConfig = QString());
    void applySettingsChangesFromWizard();
    void saveSettings();
    void handleCurrentTabChanged(int index);
    void toggleRunning();
    void closeMenu();
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    void handleMainWindowVisibleChanged(bool visible);
    void handleChangesWindowVisibleChanged(bool visible);
#endif

Q_SIGNALS:
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    void startStopEnabledChanged();
    void startStopButtonTargetChanged();
    void hasMultipleConnectionsChanged();
    void currentConnectionConfigNameChanged();
#endif

protected:
    bool event(QEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private Q_SLOTS:
    void handleStatusChanged(Data::SyncthingStatus status);
    static void applySettingsOnAllInstances();
    void openDir(const Data::SyncthingDir &dir);
    void openItemDir(const Data::SyncthingItemDownloadProgress &item);
    void scanDir(const Data::SyncthingDir &dir);
    void pauseResumeDev(const Data::SyncthingDev &dev);
    void pauseResumeDir(const Data::SyncthingDir &dir);
    void browseRemoteFiles(const Data::SyncthingDir &dir);
    void showIgnorePatterns(const Data::SyncthingDir &dir);
    void showRecentChangesContextMenu(const QPoint &position);
    void updateTraffic();
    bool updateTrafficText();
    void updateOverallStatistics();
    void updateIconAndTooltip();
    Settings::Launcher::LauncherStatus handleLauncherStatusChanged();
    Settings::Launcher::LauncherStatus handleLauncherGuiAddressChanged(const QUrl &guiAddress);
    Settings::Launcher::LauncherStatus applyLauncherSettings(
        bool reconnectRequired = false, bool skipApplyingToConnection = false, bool skipStartStopButton = false);
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    Settings::Service::ServiceStatus handleServiceStatusChanged();
    Settings::Service::ServiceStatus applyServiceSettings(bool reconnectRequired = false);
#endif
    void handleWebViewDeleted();
    void handleNotificationsDialogDeleted();
    void handleConnectionSelected(QAction *connectionAction);
    void handleNewErrors();
    void concludeWizard(const QString &errorMessage = QString());
    void showDialog(QWidget *dlg, bool maximized = false);
    void showCenteredDialog(QWidget *dlg, const QSize &size);
    void setBrightColorsOfModelsAccordingToPalette();
    void setLabelPixmaps();
    void setTrafficPixmaps(bool recompute = false);
    void connectWithUpdateNotifier();
    void updateContentMargins();

private:
    void setupWidgetsGui();
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    void setupQuickGui();
    void switchGuiStyle(Settings::Settings &settings);
    void handleSceneGraphError(QQuickWindow::SceneGraphError error, const QString &message);
#endif

    TrayMenu *m_menu;
    std::unique_ptr<Ui::TrayWidget> m_ui;
#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
    std::optional<QuickGuiEngine> m_quickUI;
    QWidget *m_quickWidget;
    QQuickView *m_quickView;
#endif
    static SettingsDialog *s_settingsDlg;
    static Wizard *s_wizard;
    static QtUtilities::AboutDialog *s_aboutDlg;
    WebViewDialog *m_webViewDlg;
    QDialog *m_notificationsDlg;
    QFrame *m_cornerFrame;
    QPushButton *m_internalErrorsButton;
    SyncthingData m_data;
    SyncthingModels m_models;
    Data::SyncthingDownloadModel m_dlModel;
    QMenu *m_connectionsMenu;
    QActionGroup *m_connectionsActionGroup;
    Data::SyncthingConnectionSettings *m_selectedConnection;
    QMenu *m_notificationsMenu;
    enum class StartStopButtonTarget { None, Service, Launcher } m_startStopButtonTarget;
    VisibleControls m_visibleControls = VisibleControls::None;
    QStringList m_tabTexts;
    struct {
        QPixmap uploadIconActive;
        QPixmap uploadIconInactive;
        QPixmap downloadIconActive;
        QPixmap downloadIconInactive;
    } m_trafficIcons;
    bool m_tabTextsShown;
    bool m_applyingSettingsForWizard;
    bool m_showStartStopButton = false;
    bool m_hasMultipleConnections = false;
#ifdef TRAY_WIDGET_HANDLE_WINDOWS11_STYLE
    bool m_isWindows11Style;
#endif
    static std::vector<TrayWidget *> s_instances;
};

inline SyncthingData &TrayWidget::data()
{
    return m_data;
}

inline QMenu *TrayWidget::connectionsMenu()
{
    return m_connectionsMenu;
}

inline const std::vector<TrayWidget *> &TrayWidget::instances()
{
    return s_instances;
}

inline Data::SyncthingConnectionSettings *TrayWidget::selectedConnection()
{
    return m_selectedConnection;
}

inline TrayMenu *TrayWidget::menu()
{
    return m_menu;
}

#if defined(GUI_QTQUICK) && defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
inline QWidget *TrayWidget::quickWidget()
{
    return m_quickWidget;
}

inline QQuickView *TrayWidget::quickView()
{
    return m_quickView;
}
#endif

} // namespace QtGui

#endif // TRAY_WIDGET_H
