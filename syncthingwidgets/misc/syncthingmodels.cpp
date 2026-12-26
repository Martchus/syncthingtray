#include "./syncthingmodels.h"

#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK
#include "../quick/helpers.h"
#endif

#include <qtutilities/misc/desktoputils.h>

#include <QClipboard>
#include <QDesktopServices>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QNetworkReply>
#include <QStringList>
#include <QUrlQuery>

#ifdef Q_OS_ANDROID
#include <QDebug>
#include <QJniEnvironment>
#include <QJniObject>
#else
#include <QSet>
#include <QStorageInfo>
#endif

#include <syncthingmodel/syncthingerrormodel.h>
#include <syncthingmodel/syncthingfilemodel.h>
#include <syncthingmodel/syncthingicons.h>

#include <syncthingconnector/syncthingconfig.h>
#include <syncthingconnector/utils.h>

#include <qtutilities/misc/desktoputils.h>
#include <qtutilities/settingsdialog/qtsettings.h>

#include <c++utilities/conversion/stringconversion.h>

#include <memory>

namespace QtGui {

/*!
 * \class SyncthingModels
 * \brief The SyncthingModels class contains models and helper functions for accessing Syncthing data and
 *        functions.
 * \remarks
 * - An instance of this class is used in most UI components to avoid specifying these fields repeatedly in all
 *   those places.
 * - This class is available as singleton in Qml code.
 */

SyncthingModels::SyncthingModels(Data::SyncthingConnection &connection, QQmlEngine *engine, QObject *parent)
    : QObject(parent)
    , m_connection(connection)
    , m_dirModel(connection)
    , m_sortFilterDirModel(&m_dirModel)
    , m_devModel(connection)
    , m_sortFilterDevModel(&m_devModel)
    , m_recentChangesModel(connection)
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK
    , m_engine(engine)
#endif
{
#ifndef SYNCTHINGWIDGETS_GUI_QTQUICK
    Q_UNUSED(engine)
#endif

    // set SD card paths to show SD card icons via directory model
#ifdef Q_OS_ANDROID
    qDebug() << "Loading external storage paths";
    auto extStoragePaths = externalStoragePaths();
    auto sdCardPaths = QStringList();
    if (extStoragePaths.size() > 1) {
        static constexpr auto storagePrefix = QLatin1String("/storage/");
        sdCardPaths.reserve(extStoragePaths.size() - 1);
        for (auto i = extStoragePaths.begin() + 1, end = extStoragePaths.end(); i != end; ++i) {
            if (const auto &path = *i; path.startsWith(storagePrefix)) {
                if (const auto volumeEnd = path.indexOf(QChar('/'), storagePrefix.size()); volumeEnd > 0) {
                    sdCardPaths.emplace_back(QStringView(path.data(), volumeEnd + 1));
                }
            }
        }
    }
    m_dirModel.setSdCardPaths(sdCardPaths);
#endif

    m_sortFilterDirModel.sort(0, Qt::AscendingOrder);
    m_sortFilterDevModel.sort(0, Qt::AscendingOrder);

    // show info when override/revert has been triggered
#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK
    connect(&m_connection, &Data::SyncthingConnection::overrideTriggered, this,
        [this](const QString &dirId) { emit info(tr("Triggered override of \"%1\"").arg(dirDisplayName(dirId))); });
    connect(&m_connection, &Data::SyncthingConnection::revertTriggered, this,
        [this](const QString &dirId) { emit info(tr("Triggered revert of \"%1\"").arg(dirDisplayName(dirId))); });
#endif
}

SyncthingModels::SyncthingModels(SyncthingData &data, QQmlEngine *engine, QObject *parent)
    : SyncthingModels(*data.connection(), engine, parent)
{
}

SyncthingModels::~SyncthingModels()
{
}

QString SyncthingModels::formatDataSize(quint64 size) const
{
    return QString::fromStdString(CppUtilities::dataSizeToString(size));
}

bool SyncthingModels::openPath(const QString &path)
{
    if (QtUtilities::openLocalFileOrDir(path)) {
        return true;
    }
    emit error(tr("Unable to open \"%1\"").arg(path));
    return false;
}

bool SyncthingModels::openPath(const QString &dirId, const QString &relativePath)
{
    const auto fullPath = m_connection.fullPath(dirId, relativePath);
    if (fullPath.isEmpty()) {
        emit error(tr("Unable to open \"%1\"").arg(relativePath));
    } else if (openPath(fullPath)) {
        return true;
    }
    return false;
}

/*!
 * \brief Opens the folder containing the specified \a path in the default file manager.
 */
bool SyncthingModels::openContainingFolder(const QString &path)
{
    return openPath(QFileInfo(path).dir().path());
}

/*!
 * \brief Opens the folder containing the relative path within the directory specified by \a dirId in the default file manager.
 */
bool SyncthingModels::openContainingFolder(const QString &dirId, const QString &relativePath)
{
    const auto fullPath = m_connection.fullPath(dirId, relativePath);
    if (fullPath.isEmpty()) {
        emit error(tr("Unable to open \"%1\"").arg(relativePath));
    } else if (openContainingFolder(fullPath)) {
        return true;
    }
    return false;
}

bool SyncthingModels::copyText(const QString &text)
{
    if (auto *const clipboard = QGuiApplication::clipboard()) {
        clipboard->setText(text);
#ifdef Q_OS_ANDROID
        // do not emit info as Android will show a message about it automatically
        emit hapticFeedbackRequested();
#else
        emit info(tr("Copied value"));
#endif
        return true;
    }
    emit info(tr("Unable to copy value"));
    return false;
}

bool SyncthingModels::copyPath(const QString &dirId, const QString &relativePath)
{
    const auto fullPath = m_connection.fullPath(dirId, relativePath);
    if (fullPath.isEmpty()) {
        emit error(tr("Unable to copy \"%1\"").arg(relativePath));
    } else if (copyText(fullPath)) {
        return true;
    }
    return false;
}

#ifdef SYNCTHINGWIDGETS_GUI_QTQUICK
SyncthingModels *SyncthingModels::create(QQmlEngine *qmlEngine, QJSEngine *engine)
{
    return dataObjectFromProperty<SyncthingModels>(qmlEngine, engine);
}

QString SyncthingModels::externalFilesDir() const
{
#ifdef Q_OS_ANDROID
    return QJniObject(QNativeInterface::QAndroidApplication::context()).callMethod<jstring>("externalFilesDir").toString();
#else
    return QString();
#endif
}

QStringList SyncthingModels::externalStoragePaths() const
{
    auto paths = QStringList();
#ifdef Q_OS_ANDROID
    auto env = QJniEnvironment();
    const auto pathArray
        = QJniObject(QNativeInterface::QAndroidApplication::context()).callMethod<jobjectArray>("externalStoragePaths", "()[Ljava/lang/String;");
    const auto pathArrayObj = pathArray.object<jobjectArray>();
    const auto pathArrayLength = env->GetArrayLength(pathArrayObj);
    paths.reserve(pathArrayLength);
    for (int i = 0; i != pathArrayLength; ++i) {
        paths.append((QJniObject::fromLocalRef(env->GetObjectArrayElement(pathArrayObj, i)).toString()));
    }
#endif
    return paths;
}

bool SyncthingModels::openSyncthingConfigFile()
{
    if (const auto configPath = Data::SyncthingConfig::locateConfigFile(); !configPath.isEmpty()) {
        return openPath(configPath);
    }
    emit error(tr("Unable to find configuration file of local Syncthing instance under its default location."));
    return false;
}

/*!
 * \brief Triggers a scan of \a path via the underlying OS.
 * \remarks So far only supported under Android where it is used to discover media files.
 */
bool SyncthingModels::scanPath(const QString &path)
{
#ifdef Q_OS_ANDROID
    if (QJniObject(QNativeInterface::QAndroidApplication::context())
            .callMethod<jboolean>("scanPath", "(Ljava/lang/String;)Z", QJniObject::fromString(path))) {
        return true;
    }
#else
    Q_UNUSED(path)
#endif
    emit error(tr("Scanning is not supported."));
    return false;
}

QString SyncthingModels::getClipboardText() const
{
    if (auto *const clipboard = QGuiApplication::clipboard()) {
        return clipboard->text();
    }
    return QString();
}

bool SyncthingModels::loadDirErrors(const QString &dirId, const QJSValue &callback)
{
    const auto connection = std::make_shared<QMetaObject::Connection>();
    connect(this, &QObject::destroyed, [connection]() { disconnect(*connection); });
    *connection = connect(
        &m_connection, &Data::SyncthingConnection::dirStatusChanged, this, [this, dirId, callback, connection](const Data::SyncthingDir &dir) {
            if (dir.id != dirId) {
                return;
            }
            disconnect(*connection);
            if (!m_engine || !callback.isCallable()) {
                return;
            }
            auto array = m_engine->newArray(static_cast<quint32>(dir.itemErrors.size()));
            auto index = quint32();
            for (const auto &itemError : dir.itemErrors) {
                auto error = m_engine->newObject();
                error.setProperty(QStringLiteral("path"), itemError.path);
                error.setProperty(QStringLiteral("message"), itemError.message);
                array.setProperty(index++, error);
            }
            callback.call(QJSValueList{ array });
        });
    m_connection.requestDirPullErrors(dirId);
    return true;
}

bool SyncthingModels::loadIgnorePatterns(const QString &dirId, const QJSValue &callback)
{
    auto query = m_connection.ignores(dirId, [this, callback](Data::SyncthingIgnores &&ignores, QString &&error) {
        if (!error.isEmpty()) {
            emit this->error(tr("Unable to load ignore patterns: ") + error);
        }
        if (m_engine && callback.isCallable()) {
            callback.call(QJSValueList{ ignores.ignore.join(QChar('\n')), error });
        }
    });
    connect(this, &QObject::destroyed, query.reply, &QNetworkReply::deleteLater);
    connect(this, &QObject::destroyed, [c = query.connection]() mutable { disconnect(c); });
    return true;
}

bool SyncthingModels::saveIgnorePatterns(const QString &dirId, const QString &text, const QJSValue &callback)
{
    auto query = m_connection.setIgnores(
        dirId, Data::SyncthingIgnores{ .ignore = text.split(QChar('\n')), .expanded = QStringList() }, [this, callback](QString &&error) {
            if (!error.isEmpty()) {
                emit this->error(tr("Unable to save ignore patterns: ") + error);
            }
            if (m_engine && callback.isCallable()) {
                callback.call(QJSValueList{ error });
            }
        });
    connect(this, &QObject::destroyed, query.reply, &QNetworkReply::deleteLater);
    connect(this, &QObject::destroyed, [c = query.connection]() mutable { disconnect(c); });
    return true;
}

bool SyncthingModels::openIgnorePatterns(const QString &dirId)
{
    return openPath(dirId, QStringLiteral(".stignore"));
}

bool SyncthingModels::loadErrors(const QJSValue &callback)
{
    if (!m_engine || !callback.isCallable()) {
        return false;
    }
    auto *const model = new Data::SyncthingErrorModel(m_connection);
    m_engine->setObjectOwnership(model, QQmlEngine::JavaScriptOwnership);
    callback.call(QJSValueList{ m_engine->toScriptValue(model) });
    return true;
}

bool SyncthingModels::showQrCode(const QJSValue &callback)
{
    if (m_connection.myId().isEmpty() || !callback.isCallable()) {
        return false;
    }
    const auto connection = std::make_shared<QMetaObject::Connection>();
    connect(this, &QObject::destroyed, [connection]() { disconnect(*connection); });
    *connection = connect(&m_connection, &Data::SyncthingConnection::qrCodeAvailable, this,
        [this, callback, requestedId = m_connection.myId(), connection](const QString &id, const QByteArray &data) {
            if (id == requestedId) {
                disconnect(*connection);
                if (m_engine && callback.isCallable()) {
                    callback.call(QJSValueList{ m_engine->toScriptValue(QImage::fromData(data)) });
                }
            }
        });
    m_connection.requestQrCode(m_connection.myId());
    return true;
}

Data::SyncthingFileModel *SyncthingModels::createFileModel(const QString &dirId, QObject *parent)
{
    auto row = int();
    auto dirInfo = m_connection.findDirInfo(dirId, row);
    if (!dirInfo) {
        return nullptr;
    }
    auto model = new Data::SyncthingFileModel(m_connection, *dirInfo, parent);
    connect(model, &Data::SyncthingFileModel::notification, this,
        [this](const QString &type, const QString &message, const QString &details = QString()) {
            type == QStringLiteral("error") ? emit error(message, details) : emit info(message, details);
        });
    return model;
}

DiffHighlighter *SyncthingModels::createDiffHighlighter(QTextDocument *parent)
{
    return new DiffHighlighter(parent);
}

QString SyncthingModels::resolveUrl(const QUrl &url)
{
#if defined(Q_OS_ANDROID)
    const auto urlString = url.toString(QUrl::FullyEncoded);
    const auto path = QJniObject(QNativeInterface::QAndroidApplication::context()).callMethod<jstring>("resolveUri", urlString).toString();
    if (path.isEmpty()) {
        emit error(tr("Unable to resolve URL \"%1\".").arg(urlString));
    }
    return path.isEmpty() ? urlString : path;
#elif defined(Q_OS_WINDOWS)
    auto path = url.path();
    while (path.startsWith(QChar('/'))) {
        path.remove(0, 1);
    }
    return path;
#else
    return url.path();
#endif
}

bool SyncthingModels::saveSupportBundle(const QUrl &url, const QJSValue &callback)
{
    const auto debuggingSetting = m_connection.rawConfig().value(QLatin1String("gui")).toObject().value(QLatin1String("debugging"));
    if (!debuggingSetting.isUndefined() && !debuggingSetting.toBool()) {
        emit error(QCoreApplication::translate("QtGui::App", "Debugging needs to be enabled under advanced GUI settings first."));
        return false;
    }
    const auto path = resolveUrl(url);
    if (path.isEmpty()) {
        emit error(QCoreApplication::translate("QtGui::App", "No destination or file or directory specified/configured."));
        return false;
    }

    const bool started = saveSupportBundle(path, callback, [this, callback](const QString &message, bool success) {
        if (success) {
            emit info(QCoreApplication::translate("QtGui::App", "Support bundle saved"));
        } else {
            emit error(message);
        }
        if (callback.isCallable()) {
            callback.call(QJSValueList{ QJSValue(message), QJSValue(success) });
        }
    });

    return started;
}

bool SyncthingModels::saveSupportBundle(
    const QString &path, const QJSValue &callback, const std::function<void(const QString &message, bool success)> &onFinished)
{
    auto file = std::make_shared<QFile>(path);
    if (!file->open(QFile::WriteOnly | QFile::Truncate)) {
        onFinished(QCoreApplication::translate("QtGui::App", "Unable to open output file under \"%1\": %2").arg(path, file->errorString()), false);
        return false;
    }

    auto *const reply = m_connection.downloadSupportBundle().reply;
    QObject::connect(reply, &QNetworkReply::readyRead, this, [file, reply] {
        file->write(reply->readAll());
        if (file->error() != QFile::NoError) {
            reply->abort();
        }
    });
    QObject::connect(reply, &QNetworkReply::finished, this, [file, reply, callback, onFinished] {
        reply->deleteLater();
        file->write(reply->readAll());
        file->flush();
        auto errors = QStringList();
        auto message = QString();
        if (file->error() != QFile::NoError) {
            errors << QCoreApplication::translate("QtGui::App", "Unable to write bundle: %1").arg(file->errorString());
        }
        if (const auto replyError = reply->error(); replyError != QNetworkReply::NoError && replyError != QNetworkReply::OperationCanceledError) {
            errors << QCoreApplication::translate("QtGui::App", "Unable to download bundle: %1").arg(reply->errorString());
        }
        const bool success = errors.isEmpty();
        if (!success) {
            message = errors.join(QChar('\n'));
        }
        onFinished(message, success);
    });
    return true;
}

bool SyncthingModels::shouldIgnorePermissions(const QString &path)
{
#ifdef Q_OS_ANDROID
    // QStorageInfo only returns "fuse" on Android but we can assume that permissions should be generally ignored
    Q_UNUSED(path)
    return true;
#else
    static const auto problematicFileSystems = QSet<QByteArray>({ QByteArrayLiteral("fat"), QByteArrayLiteral("vfat"), QByteArrayLiteral("exfat") });
    const auto storageInfo = QStorageInfo(path);
    return storageInfo.isValid() && problematicFileSystems.contains(storageInfo.fileSystemType());
#endif
}

bool SyncthingModels::postSyncthingConfig(const QJsonObject &rawConfig, const QJSValue &callback)
{
    if (m_pendingConfigChange.reply) {
        emit error(tr("Another config change is still pending."));
        return false;
    }
    m_pendingConfigChange = m_connection.postConfigFromJsonObject(rawConfig, [this, callback](QString &&error) {
        m_pendingConfigChange.reply = nullptr;
        emit savingConfigChanged(false);
        if (callback.isCallable()) {
            callback.call(QJSValueList{ error });
        }
    });
    connect(this, &QObject::destroyed, m_pendingConfigChange.reply, &QNetworkReply::deleteLater);
    connect(this, &QObject::destroyed, [c = m_pendingConfigChange.connection]() mutable { disconnect(c); });
    emit savingConfigChanged(true);
    return true;
}

bool SyncthingModels::invokeDirAction(const QString &dirId, const QString &action)
{
    if (action == QLatin1String("override")) {
        m_connection.requestOverride(dirId);
        return true;
    } else if (action == QLatin1String("revert")) {
        m_connection.requestRevert(dirId);
        return true;
    }
    return false;
}

bool SyncthingModels::requestFromSyncthing(const QString &verb, const QString &path, const QVariantMap &parameters, const QJSValue &callback)
{
    auto params = QUrlQuery();
    for (const auto &parameter : parameters.asKeyValueRange()) {
        params.addQueryItem(parameter.first, parameter.second.toString());
    }
    auto query = m_connection.requestJsonData(verb.toUtf8(), path, params, QByteArray(), [this, callback](QJsonDocument &&doc, QString &&error) {
        if (m_engine && callback.isCallable()) {
            callback.call(QJSValueList({ m_engine->toScriptValue(doc.object()), QJSValue(std::move(error)) }));
        }
    });
    connect(this, &QObject::destroyed, query.reply, &QNetworkReply::deleteLater);
    connect(this, &QObject::destroyed, [c = query.connection]() mutable { disconnect(c); });
    return true;
}

bool SyncthingModels::loadStatistics(const QJSValue &callback)
{
    if (!callback.isCallable()) {
        return false;
    }
    auto query = m_connection.requestJsonData(
        QByteArrayLiteral("GET"), QStringLiteral("svc/report"), QUrlQuery(), QByteArray(), [this, callback](QJsonDocument &&doc, QString &&error) {
            auto report = doc.object().toVariantMap();
            report[QStringLiteral("uptime")] = QString::fromStdString(CppUtilities::TimeSpan::fromSeconds(report[QStringLiteral("uptime")].toDouble())
                    .toString(CppUtilities::TimeSpanOutputFormat::WithMeasures));
            report[QStringLiteral("memoryUsage")] = QString::fromStdString(
                CppUtilities::dataSizeToString(static_cast<std::uint64_t>(report.take(QStringLiteral("memoryUsageMiB")).toDouble() * 1024 * 1024)));
            report[QStringLiteral("processRSS")] = QString::fromStdString(
                CppUtilities::dataSizeToString(static_cast<std::uint64_t>(report.take(QStringLiteral("processRSSMiB")).toDouble() * 1024 * 1024)));
            report[QStringLiteral("memorySize")] = QString::fromStdString(
                CppUtilities::dataSizeToString(static_cast<std::uint64_t>(report[QStringLiteral("memorySize")].toDouble() * 1024 * 1024)));
            report[QStringLiteral("totSize")] = QString::fromStdString(
                CppUtilities::dataSizeToString(static_cast<std::uint64_t>(report.take(QStringLiteral("totMiB")).toDouble() * 1024 * 1024)));
            report[QStringLiteral("sslBackends")] = QtUtilities::sslBackendInfo();
#ifdef Q_OS_ANDROID
            report[QStringLiteral("extFilesDir")] = externalFilesDir();
            report[QStringLiteral("extStoragePaths")] = externalStoragePaths();
#endif
            if (m_statisticsFunction) {
                m_statisticsFunction(report);
            }
            callback.call(QJSValueList({ m_engine->toScriptValue(report), QJSValue(std::move(error)) }));
        });
    connect(this, &QObject::destroyed, query.reply, &QNetworkReply::deleteLater);
    connect(this, &QObject::destroyed, [c = query.connection]() mutable { disconnect(c); });
    return true;
}

QString SyncthingModels::formatTraffic(quint64 total, double rate) const
{
    return Data::trafficString(total, rate);
}

bool SyncthingModels::hasDevice(const QString &id)
{
    auto row = 0;
    return m_connection.findDevInfo(id, row) != nullptr;
}

bool SyncthingModels::hasDir(const QString &id)
{
    auto row = 0;
    return m_connection.findDirInfo(id, row) != nullptr;
}

QString SyncthingModels::deviceDisplayName(const QString &id) const
{
    auto row = 0;
    auto info = m_connection.findDevInfo(id, row);
    return info != nullptr ? info->displayName() : id;
}

QString SyncthingModels::dirDisplayName(const QString &id) const
{
    auto row = 0;
    auto info = m_connection.findDirInfo(id, row);
    return info != nullptr ? info->displayName() : id;
}

QVariantList SyncthingModels::computeDirsNeedingItems(const QModelIndex &devProxyModelIndex) const
{
    const auto *const devInfo = m_devModel.devInfo(m_sortFilterDevModel.mapToSource(devProxyModelIndex));
    auto dirs = QVariantList();
    if (!devInfo) {
        return dirs;
    }
    dirs.reserve(static_cast<QStringList::size_type>(devInfo->completionByDir.size()));
    for (const auto &[dirId, completion] : devInfo->completionByDir) {
        if (completion.needed.items < 1) {
            continue;
        }
        auto row = 0;
        auto dirNeedInfo = QVariantMap();
        auto *const dirInfo = m_connection.findDirInfo(dirId, row);
        dirNeedInfo.insert(QStringLiteral("dirId"), dirId);
        dirNeedInfo.insert(QStringLiteral("dirName"), dirInfo ? dirInfo->displayName() : dirId);
        dirNeedInfo.insert(QStringLiteral("items"), completion.needed.items);
        dirNeedInfo.insert(QStringLiteral("bytes"), completion.needed.bytes);
        dirs.emplace_back(std::move(dirNeedInfo));
    }
    return dirs;
}

/*!
 * \brief Opens the specified \a url externally, e.g. using an external web browser or a custom browser tab.
 */
bool SyncthingModels::openUrlExternally(const QUrl &url, bool viaQt)
{
#ifdef Q_OS_ANDROID
    if (!viaQt) {
        return QJniObject(QNativeInterface::QAndroidApplication::context()).callMethod<jboolean>("openUrl", url.toString());
    }
#else
    Q_UNUSED(viaQt)
#endif
    return QDesktopServices::openUrl(url);
}

/*!
 * \brief Returns whether \a path is populated if it points to a directory usable as Syncthing home.
 */
QVariant SyncthingModels::isPopulated(const QString &path) const
{
    auto ec = std::error_code();
    const auto stdPath = std::filesystem::path(SYNCTHING_APP_STRING_CONVERSION(path));
    const auto status = std::filesystem::symlink_status(stdPath, ec);
    const auto existing = std::filesystem::exists(status);
    return (existing && !std::filesystem::is_directory(status)) ? QVariant() : QVariant(existing && !std::filesystem::is_empty(stdPath, ec));
}
#endif

} // namespace QtGui
