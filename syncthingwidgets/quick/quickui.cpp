#ifndef QT_UTILITIES_GUI_QTQUICK
#define QT_UTILITIES_GUI_QTQUICK
#endif

#include "./quickui.h"
#include "./helpers.h"

#if defined(SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP)
#if !defined(SYNCTHINGWIDGETS_QUICK_GUI_CONTROLS_STYLE)
#define SYNCTHINGWIDGETS_ALLOW_QQC_STYLE_OVERRIDE
#endif
#include "../settings/settings.h"
#endif

#include <qtutilities/misc/desktoputils.h>

#include <QGuiApplication>
#include <QQmlComponent>
#include <QQuickItem>
#include <QtLogging>

#ifdef SYNCTHING_APP_DYNAMIC_STYLE
#include <QQuickStyle>
#endif

#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
#include <QCursor>
#include <QHash>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QQmlProperty>
#include <QQuickWindow>
#endif

#ifdef Q_OS_ANDROID
#include <QFontDatabase>
#include <QJniEnvironment>
#include <QJniObject>

#include <android/font.h>
#include <android/font_matcher.h>

#include <dlfcn.h>
#endif

#include <syncthingmodel/syncthingicons.h>

#include <syncthingconnector/utils.h>

#include <qtquickforkawesome/imageprovider.h>
#include <qtquickutilities/utils.h>

#include <qtutilities/misc/desktoputils.h>
#include <qtutilities/settingsdialog/qtsettings.h>

#include <c++utilities/conversion/stringconversion.h>
#include <c++utilities/io/ansiescapecodes.h>

#include <iostream>

#include "resources/config.h"

namespace QtGui {

#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK
/*!
 * \class QuickUI
 * \brief The QuickUI class contains helper functions for the Qt Quick GUI.
 * \remarks This class is available as singleton in Qml code.
 */

#ifdef SYNCTHINGWIDGETS_QUICK_GUI_CONTROLS_STYLE
#define DETERMINE_STYLE QStringLiteral(SYNCTHINGWIDGETS_QUICK_GUI_CONTROLS_STYLE)
#else
#define DETERMINE_STYLE QQuickStyle::name()
#endif

QuickUI::QuickUI(QGuiApplication *app, QtUtilities::QtSettings &qtSettings, QQmlEngine *engine, const QString &mode, QObject *parent)
    : QObject(parent)
    , m_app(app)
    , m_engine(engine)
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
    , m_mainWindow(nullptr)
    , m_recentChangesWindow(nullptr)
#endif
    , m_qtSettings(qtSettings)
    , m_faUrlBase(QStringLiteral("image://fa/"))
    , m_mode(mode)
    , m_style(DETERMINE_STYLE)
    , m_imageProvider(nullptr)
    , m_densityScale(isDesktop() ? 0.6 : 1.0)
    , m_densityScaleIconButtons(m_style == QStringLiteral("FluentWinUI3") || m_style == QStringLiteral("Material")
              ? 1.0
              : (m_style == QStringLiteral("Universal") ? 0.8 : m_densityScale))
    , m_iconSize(SYNCTHING_APP_ICON_SIZE)
    , m_iconWidthDelegate(SYNCTHING_APP_ICON_WIDTH_DELEGATE)
    , m_darkmodeEnabled(false)
    , m_darkColorScheme(false)
    , m_darkPalette(app ? QT_UTILITIES_IS_PALETTE_DARK(app->palette()) : false)
    , m_syncthingIconsVisible(true)
{
    QtUtilities::initQuick();
#ifdef SYNCTHINGWIDGETS_ALLOW_QQC_STYLE_OVERRIDE
    if (const auto style = qEnvironmentVariable(PROJECT_VARNAME_UPPER "_QT_QUICK_CONTROLS_STYLE"); !style.isEmpty()) {
        if (Settings::values().isPlasmoid) {
            using namespace CppUtilities::EscapeCodes;
            std::cerr << Phrases::Warning
                      << "The Plasmoid does not support " PROJECT_VARNAME_UPPER "_QT_QUICK_CONTROLS_STYLE. Use QT_QUICK_CONTROLS_STYLE instead."
                      << Phrases::End;
        } else {
            QQuickStyle::setStyle(m_style = style);
        }
    }
#endif
    if (app) {
        app->setWindowIcon(QIcon(QStringLiteral(":/icons/hicolor/scalable/app/syncthingtray.svg")));
        app->installEventFilter(this);

#ifdef QT_UTILITIES_DARK_MODE_FROM_COLOR_SCHEME
        QtUtilities::onDarkModeChanged([this](bool darkColorScheme) { applyDarkmodeChange(darkColorScheme, m_darkPalette); }, this);
#else
        applyDarkmodeChange(m_darkColorScheme, m_darkPalette);
#endif
    }
}

QuickUI::~QuickUI()
{
}

QuickUI *QuickUI::create(QQmlEngine *qmlEngine, QJSEngine *engine)
{
    auto *const quickUI = dataObjectFromProperty<QuickUI>(qmlEngine, engine);
    if (quickUI) {
        auto *const imageProvider = new QtForkAwesome::QuickImageProvider(Data::IconManager::instance().forkAwesomeRenderer());
        connect(quickUI->m_imageProvider = imageProvider, &QObject::destroyed, quickUI, [quickUI]() { quickUI->m_imageProvider = nullptr; });
        qmlEngine->addImageProvider(QStringLiteral("fa"), imageProvider);
    }
    return quickUI;
}

/*!
 * \brief Returns a space-separated list of available Qt Quick GUI modes.
 * \remarks The underlying string is null-terminated.
 */
std::string_view QuickUI::modes()
{
    return GUI_QTQUICK_MODES;
}

/*!
 * \brief Returns the primary/default mode of the Qt Quick GUI.
 * \remarks The underlying string is null-terminated.
 */
std::string_view QuickUI::primaryMode()
{
    return GUI_QTQUICK_PRIMARY_MODE;
}

#if !(defined(Q_OS_ANDROID))
int QuickUI::popupType() const
{
    static const auto popupTypeInt = [] {
        auto ok = false;
        auto intValue = qEnvironmentVariableIntValue(PROJECT_VARNAME_UPPER "_POPUP_TYPE", &ok);
        return ok ? intValue : 1;
    }();
    return popupTypeInt;
}
#endif

void QuickUI::addDialog(QObject *dialog)
{
    m_dialogs.append(dialog);
    connect(dialog, &QObject::destroyed, this, &QuickUI::removeDialog);
}

void QuickUI::removeDialog(QObject *dialog)
{
    disconnect(dialog, &QObject::destroyed, this, &QuickUI::removeDialog);
    m_dialogs.removeAll(dialog);
}

#ifdef Q_OS_ANDROID
#define REQUIRES_ANDROID_API(x) __attribute__((__availability__(android, introduced = x)))
#define ANDROID_API_AT_LEAST(x) __builtin_available(android x, *)

struct FontFunctions {
    explicit FontFunctions(void *libandroid) REQUIRES_ANDROID_API(29)
        : FontMatcher_create(reinterpret_cast<decltype(&AFontMatcher_create)>(dlsym(libandroid, "AFontMatcher_create")))
        , FontMatcher_destroy(reinterpret_cast<decltype(&AFontMatcher_destroy)>(dlsym(libandroid, "AFontMatcher_destroy")))
        , FontMatcher_match(reinterpret_cast<decltype(&AFontMatcher_match)>(dlsym(libandroid, "AFontMatcher_match")))
        , FontMatcher_setStyle(reinterpret_cast<decltype(&AFontMatcher_setStyle)>(dlsym(libandroid, "AFontMatcher_setStyle")))
        , Font_getFontFilePath(reinterpret_cast<decltype(&AFont_getFontFilePath)>(dlsym(libandroid, "AFont_getFontFilePath")))
        , Font_close(reinterpret_cast<decltype(&AFont_close)>(dlsym(libandroid, "AFont_close")))
    {
    }
    operator bool() const REQUIRES_ANDROID_API(29)
    {
        return FontMatcher_create && FontMatcher_destroy && FontMatcher_match && FontMatcher_setStyle && Font_getFontFilePath && Font_close;
    }
    decltype(&AFontMatcher_create) FontMatcher_create REQUIRES_ANDROID_API(29);
    decltype(&AFontMatcher_destroy) FontMatcher_destroy REQUIRES_ANDROID_API(29);
    decltype(&AFontMatcher_match) FontMatcher_match REQUIRES_ANDROID_API(29);
    decltype(&AFontMatcher_setStyle) FontMatcher_setStyle REQUIRES_ANDROID_API(29);
    decltype(&AFont_getFontFilePath) Font_getFontFilePath REQUIRES_ANDROID_API(29);
    decltype(&AFont_close) Font_close REQUIRES_ANDROID_API(29);
};

static void loadSystemFont(std::string_view fontPath, QString &fontFamily)
{
    auto fontFile = QFile(QString::fromUtf8(fontPath.data(), static_cast<qsizetype>(fontPath.size())));
    if (!fontFile.open(QFile::ReadOnly)) {
        qDebug() << "Unable to open font file: " << fontPath;
        return;
    }
    if (const auto fontID = QFontDatabase::addApplicationFontFromData(fontFile.readAll()); fontID != -1) {
        if (const auto families = QFontDatabase::applicationFontFamilies(fontID); !families.isEmpty() && fontFamily.isEmpty()) {
            qDebug() << "Loaded font file: " << fontPath;
            fontFamily = families.front();
        }
    } else {
        qDebug() << "Unable to load font file: " << fontPath;
    }
}

static void matchAndLoadDefaultFont(const FontFunctions &fontFn, AFontMatcher *matcher, std::uint16_t weight, QString &fontFamily)
    REQUIRES_ANDROID_API(34)
{
    fontFn.FontMatcher_setStyle(matcher, weight, false);
    if (auto *const font = fontFn.FontMatcher_match(matcher, "FontFamily.Default", reinterpret_cast<const uint16_t *>(u"foobar"), 3, nullptr)) {
        auto path = std::string_view(fontFn.Font_getFontFilePath(font));
        qDebug() << "Found system font: " << path;
        loadSystemFont(path, fontFamily);
        fontFn.Font_close(font);
    }
}

/*!
 * \brief Loads the default system font on Android 14 and newer.
 * \remarks The API would be available as of Android 10 (API 29) but using it leads to crashes. Not sure about
 *          Android 11, 12 and 13 so only enabling this as of Android 14.
 */
static QString loadDefaultSystemFonts()
{
    auto defaultSystemFontFamily = QString();
    if (ANDROID_API_AT_LEAST(34)) {
        qDebug() << "Loading default system fonts";
        auto *const libandroid = dlopen("libandroid.so", RTLD_LOCAL);
        if (!libandroid) {
            qDebug() << "Failed to open libandroid.so: " << dlerror();
            return defaultSystemFontFamily;
        }
        const auto fontFn = FontFunctions(libandroid);
        if (!fontFn) {
            qDebug() << "Failed loading font functions in libandroid.so.";
            dlclose(libandroid);
            return defaultSystemFontFamily;
        }
        if (auto *const m = fontFn.FontMatcher_create()) {
            qDebug() << "Instantiated matcher";
            matchAndLoadDefaultFont(fontFn, m, AFONT_WEIGHT_NORMAL, defaultSystemFontFamily);
            matchAndLoadDefaultFont(fontFn, m, AFONT_WEIGHT_THIN, defaultSystemFontFamily);
            matchAndLoadDefaultFont(fontFn, m, AFONT_WEIGHT_LIGHT, defaultSystemFontFamily);
            matchAndLoadDefaultFont(fontFn, m, AFONT_WEIGHT_MEDIUM, defaultSystemFontFamily);
            matchAndLoadDefaultFont(fontFn, m, AFONT_WEIGHT_BOLD, defaultSystemFontFamily);
            fontFn.FontMatcher_destroy(m);
        }
        dlclose(libandroid);
    }
    return defaultSystemFontFamily;
}
#endif

QString QuickUI::fontFamily() const
{
#ifdef Q_OS_ANDROID
    static const auto defaultSystemFontFamily = loadDefaultSystemFonts();
    if (defaultSystemFontFamily.isEmpty()) {
        qDebug() << "Unable to determine/load system font family.";
    } else {
        qDebug() << "System font family: " << defaultSystemFontFamily;
        return defaultSystemFontFamily;
    }
#endif
    return QString();
}

qreal QuickUI::fontScale() const
{
#ifdef Q_OS_ANDROID
    return qreal(QJniObject(QNativeInterface::QAndroidApplication::context()).callMethod<jfloat>("fontScale", "()F"));
#else
    return qreal(1.0);
#endif
}

int QuickUI::fontWeightAdjustment() const
{
#ifdef Q_OS_ANDROID
    return QJniObject(QNativeInterface::QAndroidApplication::context()).callMethod<jint>("fontWeightAdjustment", "()I");
#else
    return 0;
#endif
}

/*!
 * \brief Return the font applying extra settings where necessary.
 * \remarks On some platforms like on Android this is required because Qt does not read these settings.
 */
QFont QuickUI::font() const
{
    auto f = QFont();
    if (const auto family = fontFamily(); !family.isEmpty()) {
        f.setFamily(family);
    }
    if (const auto scale = fontScale(); scale != qreal(1.0)) {
        f.setPixelSize(static_cast<int>(static_cast<qreal>(f.pixelSize()) * scale));
        f.setPointSizeF(f.pointSizeF() * scale);
    }
    if (const auto weightAdjustment = fontWeightAdjustment(); weightAdjustment != 0) {
        f.setWeight(static_cast<QFont::Weight>(f.weight() + weightAdjustment));
    }
    return f;
}

void QuickUI::setPalette(const QColor &foreground, const QColor &background)
{
#ifdef QT_UTILITIES_DARK_MODE_FROM_COLOR_SCHEME
    if (m_app) {
        auto palette = m_app->palette();
        palette.setColor(QPalette::Active, QPalette::Text, foreground);
        palette.setColor(QPalette::Active, QPalette::Base, background);
        palette.setColor(QPalette::Active, QPalette::WindowText, foreground);
        palette.setColor(QPalette::Active, QPalette::Window, background);
        m_app->setPalette(palette);
    }
#else
    Q_UNUSED(foreground)
    Q_UNUSED(background)
#endif
}

void QuickUI::applyDarkmodeChange(const QPalette &palette)
{
    applyDarkmodeChange(m_darkColorScheme, QT_UTILITIES_IS_PALETTE_DARK(palette));
}

void QuickUI::applyDarkmodeChange(bool isDarkColorSchemeEnabled, bool isDarkPaletteEnabled)
{
    m_darkColorScheme = isDarkColorSchemeEnabled;
    m_darkPalette = isDarkPaletteEnabled;
    const auto isDarkmodeEnabled = m_darkColorScheme || m_darkPalette;
    m_qtSettings.reapplyDefaultIconTheme(isDarkmodeEnabled);
    if (isDarkmodeEnabled == m_darkmodeEnabled) {
        return;
    }
    qDebug() << "Darkmode has changed: " << isDarkmodeEnabled;
    m_darkmodeEnabled = isDarkmodeEnabled;
    emit darkmodeEnabledChanged(isDarkmodeEnabled);
}

bool QuickUI::performHapticFeedback()
{
    return QtUtilities::performHapticFeedback();
}

bool QuickUI::showError(const QString &errorMessage)
{
    emit error(errorMessage);
    return true;
}

bool QuickUI::showToast(const QString &message)
{
    return QtUtilities::showToast(message);
}

bool QuickUI::showMainWindow()
{
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
    if (m_mainWindow) {
        m_mainWindow->show();
        m_mainWindow->raise();
        m_mainWindow->requestActivate();
        return true;
    } else if ((m_mainWindow = qobject_cast<QQuickWindow *>(loadComponent("Main", "DesktopWindow", m_engine)))) {
        connect(m_mainWindow, &QQuickWindow::sceneGraphError, this, &QuickUI::handleSceneGraphError);
        m_mainWindow->show();
        m_mainWindow->raise();
        m_mainWindow->requestActivate();
        return true;
    } else {
        return false;
    }
#else
    return false;
#endif
}

bool QuickUI::showPage(
    QAnyStringView uri, QAnyStringView typeName, const QVariantMap &initialProperties, QQuickItem *stackView, QQuickWindow **window)
{
    if (stackView) {
        // create a component and pass that to "pushItem" so the StackView will create an item itself and take ownership
        auto pageComponent = QQmlComponent(m_engine, uri, typeName, m_engine);
        auto properties = initialProperties;
        properties.insert(QStringLiteral("stackView"), QVariant::fromValue(stackView));
        return QMetaObject::invokeMethod(stackView, "pushItem", Qt::DirectConnection, &pageComponent, properties);
    }
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
    auto *const page = qobject_cast<QQuickItem *>(loadComponent(uri, typeName, m_engine, initialProperties));
    if (!page) {
        return false;
    }
    auto *const pageWindow
        = qobject_cast<QQuickWindow *>(loadComponent("Main", "PageWindow", m_engine, { { QStringLiteral("page"), QVariant::fromValue(page) } }));
    if (!pageWindow) {
        return false;
    }
    static_cast<QObject *>(page)->setParent(pageWindow);
    connect(pageWindow, &QQuickWindow::sceneGraphError, this, &QuickUI::handleSceneGraphError);
    pageWindow->show();
    pageWindow->raise();
    pageWindow->requestActivate();
    if (window) {
        *window = pageWindow;
    }
    invokeWidgetFunction("closeMenu");
    return true;
#else
    return false;
#endif
}

static inline QAnyStringView dirComp(bool advanced)
{
    return QAnyStringView(advanced ? "AdvancedDirConfigPage" : "DirConfigPage");
}

static inline QAnyStringView devComp(bool advanced)
{
    return QAnyStringView(advanced ? "AdvancedDevConfigPage" : "DevConfigPage");
}

bool QuickUI::editDir(const QString &dirId, const QString &dirName, QQuickItem *stackView, bool advanced)
{
    return showPage("Main", dirComp(advanced), { { QStringLiteral("dirId"), dirId }, { QStringLiteral("dirName"), dirName } }, stackView);
}

bool QuickUI::editDev(const QString &devId, const QString &devName, QQuickItem *stackView, bool advanced)
{
    return showPage("Main", devComp(advanced), { { QStringLiteral("devId"), devId }, { QStringLiteral("devName"), devName } }, stackView);
}

bool QtGui::QuickUI::addDir(
    const QString &dirId, const QString &dirName, const QVariant &shareWithDeviceIds, bool existing, QQuickItem *stackView, bool advanced)
{
    return showPage("Main", dirComp(advanced),
        { { QStringLiteral("dirId"), dirId }, { QStringLiteral("dirName"), dirName }, { QStringLiteral("shareWithDeviceIds"), shareWithDeviceIds },
            { QStringLiteral("existing"), existing } },
        stackView);
}

bool QuickUI::addDev(const QString &devId, const QString &devName, QQuickItem *stackView, bool advanced)
{
    return showPage("Main", devComp(advanced),
        { { QStringLiteral("devId"), devId }, { QStringLiteral("devName"), devName }, { QStringLiteral("existing"), false } }, stackView);
}

bool QuickUI::showNeededItems(const QString &dirId, const QString &dirLabel, QQuickItem *stackView)
{
    return showPage("Main", "NeededPage", { { QStringLiteral("dirId"), dirId }, { QStringLiteral("dirLabel"), dirLabel } }, stackView);
}

bool QtGui::QuickUI::showLocallyChangedItems(const QString &dirId, const QString &dirLabel, QQuickItem *stackView)
{
    return showPage("Main", "NeededPage",
        { { QStringLiteral("dirId"), dirId }, { QStringLiteral("dirLabel"), dirLabel }, { QStringLiteral("localChanged"), true } }, stackView);
}

bool QuickUI::showOutOfSyncDirs(const QString &devId, const QString &devLabel, int devIndex, QObject *devFilterModel, QQuickItem *stackView)
{
    return showPage("Main", "OutOfSyncDirs",
        { { QStringLiteral("devId"), devId }, { QStringLiteral("devLabel"), devLabel }, { QStringLiteral("devIndex"), devIndex },
            { QStringLiteral("devFilterModel"), QVariant::fromValue(devFilterModel) } },
        stackView);
}

bool QuickUI::showDirErrors(const QString &dirId, const QString &dirName, QQuickItem *stackView)
{
    return showPage("Main", "DirErrorsPage", { { QStringLiteral("dirId"), dirId }, { QStringLiteral("dirName"), dirName } }, stackView);
}

bool QuickUI::editIgnorePatterns(const QString &dirId, const QString &dirName, QQuickItem *stackView)
{
    return showPage("Main", "IgnorePatternPage", { { QStringLiteral("dirId"), dirId }, { QStringLiteral("dirName"), dirName } }, stackView);
}

bool QuickUI::showSettings(QQuickItem *stackView)
{
    return showPage("Main", "AdvancedMainPage", { { QStringLiteral("mainTitle"), tr("Settings") } }, stackView);
}

bool QuickUI::showRecentChanges(QQuickItem *stackView)
{
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
    if (m_recentChangesWindow) {
        m_recentChangesWindow->show();
        emit changesWindowVisibleChanged(true);
        return true;
    }
#endif
    const auto res = showPage("Main", "ChangesPage", {}, stackView
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
        ,
        &m_recentChangesWindow
#endif
    );
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
    if (m_recentChangesWindow) {
        emit changesWindowVisibleChanged(true);
        connect(m_recentChangesWindow, &QObject::destroyed, this, [this] {
            m_recentChangesWindow = nullptr;
            emit changesWindowVisibleChanged(false);
        });
    }
#endif
    return res;
}

bool QuickUI::showStats(QQuickItem *stackView)
{
    return showPage("Main", "StatisticsPage", {}, stackView);
}

bool QuickUI::browseFiles(const QString &dirId, const QString &dirName, QQuickItem *stackView)
{
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
    if (auto retVal = false; !stackView && invokeWidgetFunction("showFileBrowser", Q_RETURN_ARG(bool, retVal), Q_ARG(QString, dirId))) {
        return retVal;
    }
#endif
    return showPage("Main", "FilesPage", { { QStringLiteral("dirId"), dirId }, { QStringLiteral("dirName"), dirName } }, stackView);
}

QObject *QuickUI::loadComponent(QAnyStringView uri, QAnyStringView typeName, QObject *parent, const QVariantMap &initialProperties)
{
    auto component = QQmlComponent(m_engine, uri, typeName, m_engine);
    auto *const object = component.createWithInitialProperties(initialProperties);
    if (object) {
        object->setParent(parent);
        m_engine->setObjectOwnership(object, QJSEngine::JavaScriptOwnership);
    } else {
        const auto message = QStringLiteral("Unable to load component \"%1\" of Qt Quick UI: %2").arg(typeName, component.errorString());
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
        QMessageBox::critical(nullptr, QCoreApplication::applicationName(), message);
#else
        qWarning() << message;
#endif
    }
    return object;
}

QQuickItem *QuickUI::makePageBackground(QQuickWindow *pageWindow)
{
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
    if (pageWindow && isDesktop()) {
        return qobject_cast<QQuickItem *>(
            loadComponent("Main", "PageWindowBackground", pageWindow, { { QStringLiteral("pageWindow"), QVariant::fromValue(pageWindow) } }));
    }
#endif
    return nullptr;
}

#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
void QuickUI::handleSceneGraphError(QQuickWindow::SceneGraphError error, const QString &message)
{
    Q_UNUSED(error)
    m_mainWindow->deleteLater();
    m_mainWindow = nullptr;
    qWarning().noquote() << "Qt Quick scene graph error:" << message;
    if (auto *const win = qobject_cast<QQuickWindow *>(sender())) {
        win->hide();
    }
    auto messageBox = QMessageBox(QMessageBox::Critical, QCoreApplication::applicationName(),
        tr("Failed to initialize graphics backend for the modern UI: %1\n\n"
           "You can try to select a different graphics backend in the appearance settings or switch back to showing the web-based UI.")
            .arg(message));
    connect(messageBox.addButton(tr("Appearance settings"), QMessageBox::AcceptRole), &QPushButton::clicked, this,
        [this] { invokeWidgetFunction("showAppearanceSettings"); });
    connect(messageBox.addButton(tr("Use web-based UI"), QMessageBox::AcceptRole), &QPushButton::clicked, this, [this] {
        // use browser even if built with support for the built-in web view as it will probably not work as well
        Settings::values().webView.mode = Settings::WebView::Mode::Browser;
        invokeWidgetFunction("showSyncthingUI");
    });
    messageBox.addButton(QMessageBox::Cancel);
    messageBox.exec();
}
#endif

#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
template <typename ReturnArg, typename... Args>
bool QuickUI::invokeWidgetFunction(const char *member, QTemplatedMetaMethodReturnArgument<ReturnArg> r, Args &&...args)
{
    if (auto *const widget = m_engine->singletonInstance<QObject *>("Tray", "TrayWidget")) {
        return QMetaObject::invokeMethod(widget, member, Qt::DirectConnection, r, std::forward<Args>(args)...);
    }
    return false;
}

template <typename... Args> bool QuickUI::invokeWidgetFunction(const char *member, Args &&...args)
{
    if (auto *const widget = m_engine->singletonInstance<QObject *>("Tray", "TrayWidget")) {
        return QMetaObject::invokeMethod(widget, member, Qt::DirectConnection, std::forward<Args>(args)...);
    }
    return false;
}
#endif

void QuickUI::showMenu(QObject *menu, QQuickItem *parent, qreal x, qreal y, const QObject *event)
{
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK_MODE_DESKTOP
    if (m_mode == QLatin1String("desktop")) {
        auto widgetsMenu = new QMenu();
        widgetsMenu->setWindowModality(Qt::ApplicationModal);
        widgetsMenu->setAttribute(Qt::WA_DeleteOnClose, true);
        auto hasItems = false;
        for (auto i = 0, count = menu->property("count").toInt(); i != count; ++i) {
            QQuickItem *item = nullptr;
            if (!QMetaObject::invokeMethod(menu, "itemAt", Q_RETURN_ARG(QQuickItem *, item), Q_ARG(int, i))) {
                break;
            }
            if (!item) {
                continue;
            }
            hasItems = true;
            const auto *className = item->metaObject()->className();
            if (std::string_view(className).starts_with("MenuSeparator")) {
                widgetsMenu->addSeparator();
                continue;
            }
            if (!item->property("enabled").toBool()) {
                continue;
            }
            static constexpr auto faStart = QLatin1StringView("image://fa/");
            const auto iconSource = QQmlProperty(item, "icon.source").read().toString();
            const auto iconName
                = !iconSource.startsWith(faStart) ? QString() : (QStringView(iconSource).slice(faStart.size()) + QStringLiteral(".fa"));
            const auto icon = [&] {
                if (iconName.isEmpty()) {
                    return QIcon();
                }
                static const auto iconThemeMapping = QHash<QString, QString>({
                    { QStringLiteral("refresh.fa"), QStringLiteral("view-refresh-symbolic") },
                    { QStringLiteral("play.fa"), QStringLiteral("media-playback-start-symbolic") },
                    { QStringLiteral("pause.fa"), QStringLiteral("media-playback-pause-symbolic") },
                    { QStringLiteral("folder.fa"), QStringLiteral("folder-open-symbolic") },
                    { QStringLiteral("pencil.fa"), QStringLiteral("document-edit-symbolic") },
                    { QStringLiteral("filter.fa"), QStringLiteral("view-filter-symbolic") },
                    { QStringLiteral("exchange.fa"), QStringLiteral("item-symbolic") },
                    { QStringLiteral("undo.fa"), QStringLiteral("edit-undo-symbolic") },
                    { QStringLiteral("redo.fa"), QStringLiteral("edit-redo-symbolic") },
                    { QStringLiteral("repeat.fa"), QStringLiteral("edit-redo-symbolic") },
                    { QStringLiteral("eraser.fa"), QStringLiteral("edit-clear-all-symbolic") },
                    { QStringLiteral("exclamation-triangle.fa"), QStringLiteral("dialog-warning-symbolic") },
                    { QStringLiteral("folder-open.fa"), QStringLiteral("document-open-symbolic") },
                    { QStringLiteral("folder-open-o.fa"), QStringLiteral("document-open-remote-symbolic") },
                    { QStringLiteral("cogs.fa"), QStringLiteral("settings-configure-symbolic") },
                    { QStringLiteral("music.fa"), QStringLiteral("view-media-playlist-symbolic") },
                    { QStringLiteral("sitemap.fa"), QStringLiteral("network-server-symbolic") },
                    { QStringLiteral("files-o.fa"), QStringLiteral("edit-copy-symbolic") },
                    { QStringLiteral("clipboard.fa"), QStringLiteral("edit-paste-symbolic") },
                    { QStringLiteral("minus.fa"), QStringLiteral("list-remove-symbolic") },
                    { QStringLiteral("plus.fa"), QStringLiteral("list-add-symbolic") },
                });
                if (const auto iconThemeName = iconThemeMapping.find(iconName); iconThemeName != iconThemeMapping.end()) {
                    return QIcon::fromTheme(*iconThemeName);
                }
                return QIcon(iconName);
            }();
            auto *const action = widgetsMenu->addAction(icon, item->property("text").toString());
            connect(action, SIGNAL(triggered()), item, SIGNAL(clicked()));
        }
        if (hasItems) {
            if (parent && event && event->property("key").isValid()) {
                // show centered over parent item (menu button) when triggered via key event
                widgetsMenu->popup(parent->mapToGlobal(parent->width() / 2, parent->height() / 2).toPoint());
            } else {
                // show at current cursor position when triggered via mouse events or any other event
                widgetsMenu->popup(QCursor::pos());
            }
            if (parent) {
                parent->forceActiveFocus();
            }
            return;
        }
        delete widgetsMenu;
    }
#endif
    // clang-format off
    QMetaObject::invokeMethod(menu, "popup", Q_ARG(QQuickItem*, parent), Q_ARG(qreal, x), Q_ARG(qreal, y));
    // clang-format on
}

bool QuickUI::eventFilter(QObject *object, QEvent *event)
{
    if (object != m_app) {
        return false;
    }
    switch (event->type()) {
    case QEvent::ApplicationPaletteChange:
        if (m_app) {
            const auto palette = m_app->palette();
            if (m_imageProvider) {
                m_imageProvider->setDefaultColor(palette.color(QPalette::Normal, QPalette::Text));
            }
#ifndef QT_UTILITIES_DARK_MODE_FROM_COLOR_SCHEME
            applyDarkmodeChange(palette);
#endif
        }
        break;
    case QEvent::LanguageChange:
        m_engine->retranslate();
        break;
    default:;
    }
    return false;
}

#endif

} // namespace QtGui
