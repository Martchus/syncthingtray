#include "../runtimecondition.h"
#include "../syncthingconfig.h"
#include "../syncthingconnection.h"
#include "../syncthingconnectionsettings.h"
#include "../syncthingprocess.h"
#include "../syncthingservice.h"
#include "../utils.h"

#include <c++utilities/chrono/datetime.h>
#include <c++utilities/chrono/format.h>
#include <c++utilities/chrono/timespan.h>
#include <c++utilities/tests/testutils.h>

#include "../../testhelper/helper.h"

#include <cppunit/TestFixture.h>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QUrl>

#include <filesystem>
#include <iostream>

using namespace std;
using namespace Data;
using namespace CppUtilities;
using namespace CppUtilities::Literals;

using namespace CPPUNIT_NS;

/*!
 * \brief The MiscTests class tests various features of the connector library.
 */
class MiscTests : public TestFixture {
    CPPUNIT_TEST_SUITE(MiscTests);
    CPPUNIT_TEST(testParsingConfig);
    CPPUNIT_TEST(testParsingConfigWithDetails);
    CPPUNIT_TEST(testSplittingArguments);
    CPPUNIT_TEST(testUtils);
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    CPPUNIT_TEST(testService);
#endif
    CPPUNIT_TEST(testConnectionSettingsAndLoadingSelfSignedCert);
    CPPUNIT_TEST(testSyncthingDir);
    CPPUNIT_TEST(testDirInsertion);
    CPPUNIT_TEST(testFindDirInfoByPath);
    CPPUNIT_TEST(testDevInsertionWithoutMyId);
    CPPUNIT_TEST(testDevInsertionWithMyId);
    CPPUNIT_TEST(testRuntimeCondition);
    CPPUNIT_TEST_SUITE_END();

public:
    MiscTests();

    void testParsingConfig();
    void testParsingConfigWithDetails();
    void testSplittingArguments();
    void testUtils();
#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
    void testService();
#endif
#ifndef QT_NO_SSL
    void testConnectionSettingsAndLoadingSelfSignedCert();
#endif
    void testSyncthingDir();
    void testDirInsertion();
    void testFindDirInfoByPath();
    void testDevInsertionWithoutMyId();
    void testDevInsertionWithMyId();
    void testRuntimeCondition();

    void setUp() override;
    void tearDown() override;

private:
};

CPPUNIT_TEST_SUITE_REGISTRATION(MiscTests);

MiscTests::MiscTests()
{
}

//
// test setup
//

void MiscTests::setUp()
{
}

void MiscTests::tearDown()
{
}

//
// actual test
//

/*!
 * \brief Tests basic behaviour of the SyncthingConnection class.
 */
void MiscTests::testParsingConfig()
{
    auto config = SyncthingConfig();
    CPPUNIT_ASSERT(!config.restore(QStringLiteral("non-existant-file")));
    CPPUNIT_ASSERT(config.restore(QString::fromLocal8Bit(testFilePath("testconfig/config.xml").data())));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("address", QStringLiteral("127.0.0.1:4001"), config.guiAddress);
    CPPUNIT_ASSERT_EQUAL_MESSAGE("API key", QStringLiteral("syncthingconnectortest"), config.guiApiKey);
    CPPUNIT_ASSERT_EQUAL_MESSAGE("user", QStringLiteral("nobody"), config.guiUser);
    CPPUNIT_ASSERT_EQUAL_MESSAGE("password", QStringLiteral("$2a$12$35MnbsQgQNn1hzPYK/lWXOaP.U5D2TO0nuuQy2M4gsqJB4ff4q2RK"), config.guiPasswordHash);
    CPPUNIT_ASSERT_MESSAGE("TLS", !config.guiEnforcesSecureConnection);
    CPPUNIT_ASSERT_EQUAL_MESSAGE("url", QStringLiteral("http://127.0.0.1:4001"), config.syncthingUrl());
    config.guiEnforcesSecureConnection = true;
    CPPUNIT_ASSERT_EQUAL_MESSAGE("url", QStringLiteral("https://127.0.0.1:4001"), config.syncthingUrl());
    const QString configFile(SyncthingConfig::locateConfigFile());
    CPPUNIT_ASSERT(configFile.isEmpty() || QFile::exists(configFile));
    const QString httpsCert(SyncthingConfig::locateHttpsCertificate());
    CPPUNIT_ASSERT(httpsCert.isEmpty() || QFile::exists(httpsCert));
}

/*!
 * \brief Tests basic behaviour of the SyncthingConnection class including parsing of folders and devices.
 */
void MiscTests::testParsingConfigWithDetails()
{
    auto config = SyncthingConfig();
    CPPUNIT_ASSERT(config.restore(QString::fromLocal8Bit(testFilePath("testconfig/config.xml").data()), true));
    CPPUNIT_ASSERT(config.details.has_value());

    const auto folders = config.details.value().folders;
    CPPUNIT_ASSERT_EQUAL(static_cast<QJsonArray::size_type>(2), folders.size());

    const auto folder1 = folders.at(0).toObject();
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("test1"), folder1.value(QLatin1String("id")).toString());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("/tmp/some/path/1/"), folder1.value(QLatin1String("path")).toString());
    CPPUNIT_ASSERT_EQUAL(7200.0, folder1.value(QLatin1String("rescanIntervalS")).toDouble());
    CPPUNIT_ASSERT_EQUAL(QJsonValue::Bool, folder1.value(QLatin1String("fsWatcherEnabled")).type());
    CPPUNIT_ASSERT_EQUAL(false, folder1.value(QLatin1String("fsWatcherEnabled")).toBool());
    CPPUNIT_ASSERT_EQUAL(QJsonValue::Bool, folder1.value(QLatin1String("autoNormalize")).type());
    CPPUNIT_ASSERT_EQUAL(true, folder1.value(QLatin1String("autoNormalize")).toBool());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("basic"), folder1.value(QLatin1String("filesystemType")).toString());

    const auto folder1Devs = folder1.value(QStringLiteral("devices")).toArray();
    CPPUNIT_ASSERT_EQUAL(static_cast<QJsonArray::size_type>(2), folder1Devs.size());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("MMGUI6U-WUEZQCP-XZZ6VYB-LCT4TVC-ER2HAVX-QYT6X7D-S6ZSG2B-323KLQ7"),
        folder1Devs.at(0).toObject().value(QLatin1String("deviceID")).toString());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("6EIS2PN-J2IHWGS-AXS3YUL-HC5FT3K-77ZXTLL-AKQLJ4C-7SWVPUS-AZW4RQ4"),
        folder1Devs.at(1).toObject().value(QLatin1String("deviceID")).toString());

    const auto folder2 = folders.at(1).toObject();
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("test2"), folder2.value(QLatin1String("id")).toString());

    const auto folder2Devs = folder2.value(QStringLiteral("devices")).toArray();
    CPPUNIT_ASSERT_EQUAL(static_cast<QJsonArray::size_type>(1), folder2Devs.size());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("MMGUI6U-WUEZQCP-XZZ6VYB-LCT4TVC-ER2HAVX-QYT6X7D-S6ZSG2B-323KLQ7"),
        folder2Devs.at(0).toObject().value(QLatin1String("deviceID")).toString());

    const auto devices = config.details.value().devices;
    CPPUNIT_ASSERT_EQUAL(static_cast<QJsonArray::size_type>(2), devices.size());

    const auto device1 = devices.at(0).toObject();
    const auto device1Addresses = device1.value(QLatin1String("addresses")).toArray();
    CPPUNIT_ASSERT_EQUAL(
        QStringLiteral("MMGUI6U-WUEZQCP-XZZ6VYB-LCT4TVC-ER2HAVX-QYT6X7D-S6ZSG2B-323KLQ7"), device1.value(QLatin1String("deviceID")).toString());
    CPPUNIT_ASSERT_EQUAL(static_cast<QJsonArray::size_type>(2), device1Addresses.size());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("tcp://192.168.2.2:22001"), device1Addresses.first().toString());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("tcp://192.168.2.2:22002"), device1Addresses.last().toString());
    CPPUNIT_ASSERT_EQUAL(false, device1.contains(QStringLiteral("address")));
    CPPUNIT_ASSERT_EQUAL(true, device1.value(QLatin1String("paused")).toBool());

    const auto device2 = devices.at(1).toObject();
    const auto device2Addresses = device2.value(QLatin1String("addresses")).toArray();
    CPPUNIT_ASSERT_EQUAL(
        QStringLiteral("6EIS2PN-J2IHWGS-AXS3YUL-HC5FT3K-77ZXTLL-AKQLJ4C-7SWVPUS-AZW4RQ4"), device2.value(QLatin1String("deviceID")).toString());
    CPPUNIT_ASSERT_EQUAL(static_cast<QJsonArray::size_type>(1), device2Addresses.size());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("dynamic"), device2Addresses.first().toString());
    CPPUNIT_ASSERT_EQUAL(false, device2.contains(QStringLiteral("address")));
    CPPUNIT_ASSERT_EQUAL(false, device2.value(QLatin1String("paused")).toBool());
}

/*!
 * \brief Test splitting arguments via SyncthingProcess::splitArguments().
 */
void MiscTests::testSplittingArguments()
{
    CPPUNIT_ASSERT_EQUAL_MESSAGE("empty arguments", QStringList(), SyncthingProcess::splitArguments(QString()));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("one argument without special characters", QStringList({ QStringLiteral("-simple") }),
        SyncthingProcess::splitArguments(QStringLiteral("-simple")));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("simple quoted path", QStringList({ QStringLiteral("path with whitespace") }),
        SyncthingProcess::splitArguments(QStringLiteral("\"path with whitespace\"")));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("multiple arguments without special characters",
        QStringList({ QStringLiteral("-home"), QStringLiteral("some dir"), QStringLiteral("-no-restart") }),
        SyncthingProcess::splitArguments(QStringLiteral("-home \"some dir\" -no-restart")));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("quotation", QStringList({ QStringLiteral("-home"), QStringLiteral("some  dir"), QStringLiteral("-no-restart") }),
        SyncthingProcess::splitArguments(QStringLiteral(" -home \"some  dir\"   -no-restart ")));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("escaped quotation",
        QStringList({ QStringLiteral("-home"), QStringLiteral("\"some"), QStringLiteral("dir\""), QStringLiteral("-no-restart") }),
        SyncthingProcess::splitArguments(QStringLiteral("-home \\\"some dir\\\" -no-restart")));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("escaped spaces",
        QStringList({ QStringLiteral("-home"), QStringLiteral("some dir"), QStringLiteral("-no-restart") }),
        SyncthingProcess::splitArguments(QStringLiteral("-home \\ some\\ dir  -no-restart")));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("spaces at the beginning through quotes", QStringList({ QStringLiteral("foo"), QStringLiteral(" bar") }),
        SyncthingProcess::splitArguments(QStringLiteral("foo \" bar\"")));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("spaces at the end through quotes", QStringList({ QStringLiteral("-home"), QStringLiteral("-no-restart ") }),
        SyncthingProcess::splitArguments(QStringLiteral("-home \"-no-restart \"")));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("don't care about missing quote at the end", QStringList({ QStringLiteral("foo"), QStringLiteral(" bar") }),
        SyncthingProcess::splitArguments(QStringLiteral("foo \" bar")));
}

/*!
 * \brief Tests utils.
 */
void MiscTests::testUtils()
{
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("right now"), agoString(DateTime::now()));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("5 h ago"), agoString(DateTime::now() - TimeSpan::fromHours(5.0)));
    CPPUNIT_ASSERT(isLocal(QUrl(QStringLiteral("http://127.0.0.1"))));
    CPPUNIT_ASSERT(isLocal(QUrl(QStringLiteral("http://[::1]"))));
    CPPUNIT_ASSERT(isLocal(QUrl(QStringLiteral("http://localhost/"))));
    CPPUNIT_ASSERT(!isLocal(QUrl(QStringLiteral("http://157.3.52.34"))));
    CPPUNIT_ASSERT_EQUAL(
        QStringLiteral("/some/path"), substituteTilde(QStringLiteral("/some/path"), QStringLiteral("/home/foo"), QStringLiteral("/")));
    CPPUNIT_ASSERT_EQUAL(
        QStringLiteral("/home/foo/some/path"), substituteTilde(QStringLiteral("~/some/path"), QStringLiteral("/home/foo"), QStringLiteral("/")));
    CPPUNIT_ASSERT_EQUAL(
        QStringLiteral("~bar/some/path"), substituteTilde(QStringLiteral("~bar/some/path"), QStringLiteral("/home/foo"), QStringLiteral("/")));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("/home/foobar/some/path"),
        substituteTilde(QStringLiteral("~bar/some/path"), QStringLiteral("/home/foo"), QStringLiteral("bar/")));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("/home/foo"), substituteTilde(QStringLiteral("~"), QStringLiteral("/home/foo"), QStringLiteral("\\")));
}

#ifdef LIB_SYNCTHING_CONNECTOR_SUPPORT_SERVICE
/*!
 * \brief Tests SyncthingService class, but only error cases with a non-existent service so far.
 */
void MiscTests::testService()
{
    SyncthingService service;
    service.isServiceManagerAvailable();
    service.setUnitName(QStringLiteral("non-existent.service"));
    CPPUNIT_ASSERT(!service.isUnitAvailable());
    CPPUNIT_ASSERT_EQUAL(QString(), service.description());
    CPPUNIT_ASSERT(!service.isRunning());
    CPPUNIT_ASSERT(!service.isEnabled());
    service.toggleRunning();
    service.setEnabled(true);

    auto errorOccurredContext = QString();
    auto errorOccurredName = QString();
    auto errorOccurredMessage = QString();
    const auto conn
        = QObject::connect(&service, &SyncthingService::errorOccurred, [&](const QString &context, const QString &name, const QString &message) {
              errorOccurredContext = context;
              errorOccurredName = name;
              errorOccurredMessage = message;
          });
    service.setUnitName(QString());
    service.openLogs();
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("open logs"), errorOccurredContext);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Invalid configuration"), errorOccurredName);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("No unit name configured."), errorOccurredMessage);
    QObject::disconnect(conn);
}
#endif

#ifndef QT_NO_SSL
void MiscTests::testConnectionSettingsAndLoadingSelfSignedCert()
{
    SyncthingConnectionSettings settings;
    settings.syncthingUrl = QStringLiteral("http://localhost:8080");
    settings.apiKey = QByteArrayLiteral("foo");
    settings.httpsCertPath = SyncthingConfig::locateHttpsCertificate();
    if (!settings.httpsCertPath.isEmpty() && settings.loadHttpsCert()) {
        CPPUNIT_ASSERT_GREATER(static_cast<decltype(settings.expectedSslErrors.size())>(0), settings.expectedSslErrors.size());
    } else {
        CPPUNIT_ASSERT_EQUAL(static_cast<decltype(settings.expectedSslErrors.size())>(0), settings.expectedSslErrors.size());
    }
    SyncthingConnection connection;
    CPPUNIT_ASSERT(connection.applySettings(settings));
    CPPUNIT_ASSERT(!connection.loadSelfSignedCertificate());
    settings.syncthingUrl = QStringLiteral("https://localhost:8080");
    CPPUNIT_ASSERT(connection.applySettings(settings));
    connection.m_configDir = QStringLiteral("some-non/existent-dir");
    connection.clearSelfSignedCertificate();
    const auto expectedErrorMessage = QStringLiteral("Unable to load certificate");
    auto expectedErrorOccured = false;
    auto errorHandler = [&expectedErrorOccured, &expectedErrorMessage](const QString &message) {
        std::cout << "\n - error: " << message.toLocal8Bit().data() << '\n';
        expectedErrorOccured |= message.contains(expectedErrorMessage);
    };
    auto errorConn = signalInfo(&connection, &SyncthingConnection::error, errorHandler, &expectedErrorOccured);
    waitForSignals(bind(&SyncthingConnection::loadSelfSignedCertificate, &connection, QUrl()), 1000, errorConn);
    settings.expectedSslErrors.clear();
    settings.httpsCertPath.clear();
    CPPUNIT_ASSERT(!connection.applySettings(settings));
}
#endif

void MiscTests::testSyncthingDir()
{
    SyncthingDir dir;
    dir.status = SyncthingDirStatus::Unknown;

    auto updateEvent = static_cast<SyncthingEventId>(42);
    auto updateTime = DateTime(DateTime::fromDate(2005, 2, 3));
    CPPUNIT_ASSERT(dir.assignStatus(SyncthingDirStatus::Idle, updateEvent, updateTime));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("status updated", QStringLiteral("Unshared"), dir.statusString());
    CPPUNIT_ASSERT_EQUAL_MESSAGE("event updated", updateEvent, dir.lastStatusUpdateEvent);
    CPPUNIT_ASSERT_EQUAL_MESSAGE("time updated", updateTime, dir.lastStatusUpdateTime);

    dir.deviceIds << QStringLiteral("dev1") << QStringLiteral("dev2");

    CPPUNIT_ASSERT(!dir.assignStatus(SyncthingDirStatus::Scanning, updateEvent - 1, updateTime + TimeSpan::fromDays(1.0)));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("status not updated", QStringLiteral("Up to Date"), dir.statusString());
    CPPUNIT_ASSERT_EQUAL_MESSAGE("event not updated", updateEvent, dir.lastStatusUpdateEvent);
    CPPUNIT_ASSERT_EQUAL_MESSAGE("time not updated", updateTime, dir.lastStatusUpdateTime);

    const auto lastScanTime = DateTime(DateTime::now());
    CPPUNIT_ASSERT(dir.assignStatus(SyncthingDirStatus::WaitingToScan, updateEvent += 1, updateTime += TimeSpan::fromSeconds(5)));
    CPPUNIT_ASSERT(dir.lastScanTime.isNull());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Waiting to Scan"), dir.statusString());

    CPPUNIT_ASSERT(dir.assignStatus(SyncthingDirStatus::Scanning, updateEvent += 1, updateTime += TimeSpan::fromSeconds(5)));
    CPPUNIT_ASSERT(dir.lastScanTime.isNull());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Scanning"), dir.statusString());

    CPPUNIT_ASSERT(dir.assignScanProgress(99, 1000.0, updateEvent += 1, updateTime += TimeSpan::fromSeconds(1)));
    CPPUNIT_ASSERT_EQUAL(99, dir.scanningPercentage);
    CPPUNIT_ASSERT_EQUAL(1000.0, dir.scanningRate);
    CPPUNIT_ASSERT(dir.statusString().startsWith(QStringLiteral("Scanning (99 %")));

    CPPUNIT_ASSERT(!dir.assignScanProgress(50, 500.0, updateEvent - 1, updateTime));
    CPPUNIT_ASSERT_EQUAL(99, dir.scanningPercentage);

    CPPUNIT_ASSERT(dir.assignStatus(SyncthingDirStatus::Idle, updateEvent += 1, updateTime += TimeSpan::fromSeconds(2)));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("event updated", updateEvent, dir.lastStatusUpdateEvent);
    CPPUNIT_ASSERT_EQUAL_MESSAGE("time updated", updateTime, dir.lastStatusUpdateTime);
    CPPUNIT_ASSERT_EQUAL(0, dir.scanningPercentage);
    CPPUNIT_ASSERT_EQUAL(0.0, dir.scanningRate);
    CPPUNIT_ASSERT(dir.lastScanTime >= lastScanTime);

    dir.status = SyncthingDirStatus::Unknown;
    dir.lastSyncStartedTime = DateTime(1);
    dir.itemErrors.emplace_back(QStringLiteral("message"), QStringLiteral("path"));
    CPPUNIT_ASSERT(dir.assignStatus(SyncthingDirStatus::Idle, updateEvent += 1, updateTime += TimeSpan::fromMinutes(1.5)));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Up to Date"), dir.statusString());
    CPPUNIT_ASSERT_EQUAL(1_st, dir.itemErrors.size());
    dir.lastSyncStartedTime = DateTime();
    CPPUNIT_ASSERT(!dir.assignStatus(SyncthingDirStatus::Idle, updateEvent += 1, updateTime += TimeSpan::fromMinutes(1.5)));
    CPPUNIT_ASSERT_EQUAL(updateTime, dir.lastSyncStartedTime);
    const auto lastSyncTime = updateTime += TimeSpan::fromMinutes(1.5);
    dir.itemErrors.emplace_back();
    CPPUNIT_ASSERT(dir.assignStatus(SyncthingDirStatus::Synchronizing, updateEvent += 1, lastSyncTime));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Syncing"), dir.statusString());
    CPPUNIT_ASSERT_EQUAL(0_st, dir.itemErrors.size());
    CPPUNIT_ASSERT_EQUAL(lastSyncTime, dir.lastSyncStartedTime);
    const auto lastSyncTime2 = updateTime += TimeSpan::fromMinutes(2.0);
    dir.itemErrors.emplace_back();
    CPPUNIT_ASSERT(dir.assignStatus(SyncthingDirStatus::PreparingToSync, updateEvent += 1, lastSyncTime2));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Preparing to Sync"), dir.statusString());
    CPPUNIT_ASSERT_EQUAL(0_st, dir.itemErrors.size());
    CPPUNIT_ASSERT_EQUAL(lastSyncTime2, dir.lastSyncStartedTime);

    CPPUNIT_ASSERT(dir.assignStatus(SyncthingDirStatus::Idle, updateEvent += 1, updateTime += TimeSpan::fromMinutes(1.5)));
    CPPUNIT_ASSERT_EQUAL(lastSyncTime2, dir.lastSyncStartedTime);
    CPPUNIT_ASSERT(dir.assignStatus(QStringLiteral("syncing"), updateEvent += 1, updateTime += TimeSpan::fromMinutes(1.5)));
    CPPUNIT_ASSERT_EQUAL(updateTime, dir.lastSyncStartedTime);

    dir.itemErrors.clear();
    CPPUNIT_ASSERT(dir.assignStatus(QStringLiteral("error"), updateEvent += 1, updateTime += TimeSpan::fromMinutes(1.5)));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Out of Sync"), dir.statusString());

    CPPUNIT_ASSERT_MESSAGE("older status discarded", !dir.assignStatus(QStringLiteral("scanning"), updateEvent - 1, updateTime));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Out of Sync"), dir.statusString());

    dir.deviceIds.clear();
    CPPUNIT_ASSERT(dir.assignStatus(QStringLiteral("idle"), updateEvent += 1, updateTime += TimeSpan::fromMinutes(1.5)));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("dir considered unshared when no devs present", QStringLiteral("Unshared"), dir.statusString());
    CPPUNIT_ASSERT(!dir.assignStatus(SyncthingDirStatus::Idle, updateEvent += 1, updateTime += TimeSpan::fromMinutes(1.5)));
    CPPUNIT_ASSERT_EQUAL_MESSAGE("dir considered unshared when no devs present", QStringLiteral("Unshared"), dir.statusString());
    CPPUNIT_ASSERT_MESSAGE("same status again not considered an update",
        !dir.assignStatus(QStringLiteral("idle"), updateEvent += 1, updateTime += TimeSpan::fromMinutes(1.5)));
}

void MiscTests::testDirInsertion()
{
    auto connection = SyncthingConnection();
    auto &dirs = connection.m_dirs;
    dirs.emplace_back(QStringLiteral("foo"), QStringLiteral("Foo"), QStringLiteral("/foo"));
    dirs.emplace_back(QStringLiteral("bar"), QStringLiteral("Bar"), QStringLiteral("/bar"));

    auto newFoo = QJsonObject({ { QStringLiteral("id"), QStringLiteral("foo") }, { QStringLiteral("label"), QStringLiteral("Foo changed") },
        { QStringLiteral("path"), QStringLiteral("/foo-changed") } });
    auto newBar = QJsonObject({ { QStringLiteral("id"), QStringLiteral("bar") }, { QStringLiteral("label"), QStringLiteral("Bar changed") },
        { QStringLiteral("path"), QStringLiteral("/bar-changed") } });

    CPPUNIT_ASSERT_MESSAGE("different size", connection.hasListOfDirsChanged({ newFoo }));
    CPPUNIT_ASSERT_MESSAGE("different order/IDs", connection.hasListOfDirsChanged({ newBar, newFoo }));
    CPPUNIT_ASSERT_MESSAGE("same order/IDs", !connection.hasListOfDirsChanged({ newFoo, newBar }));

    connection.readDirs({ newFoo, newBar }, true);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("foo"), dirs.at(0).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Foo changed"), dirs.at(0).label);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("/foo-changed"), dirs.at(0).path);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("bar"), dirs.at(1).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Bar changed"), dirs.at(1).label);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("/bar-changed"), dirs.at(1).path);

    connection.readDirs({ newBar, newFoo }, false);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("bar"), dirs.at(0).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Bar changed"), dirs.at(0).label);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("/bar-changed"), dirs.at(0).path);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("foo"), dirs.at(1).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Foo changed"), dirs.at(1).label);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("/foo-changed"), dirs.at(1).path);

    dirs.at(0).lastStatusUpdateEvent = 100;
    dirs.at(0).lastStatisticsUpdateEvent = 100;
    dirs.at(0).status = SyncthingDirStatus::Scanning;
    dirs.at(0).scanningPercentage = 99;
    connection.m_lastEventId = 100;
    connection.resetEventTracking();
    CPPUNIT_ASSERT_EQUAL(static_cast<SyncthingEventId>(0), connection.m_lastEventId);
    CPPUNIT_ASSERT_EQUAL(static_cast<SyncthingEventId>(0), dirs.at(0).lastStatusUpdateEvent);
    CPPUNIT_ASSERT_EQUAL(static_cast<SyncthingEventId>(0), dirs.at(0).lastStatisticsUpdateEvent);
    CPPUNIT_ASSERT_EQUAL(0, dirs.at(0).scanningPercentage);
    CPPUNIT_ASSERT_EQUAL(SyncthingDirStatus::Unknown, dirs.at(0).status);
}

/*!
 * \brief Tests looking up Syncthing directory info objects by path.
 */
void MiscTests::testFindDirInfoByPath()
{
    auto connection = SyncthingConnection();
    auto relativePath = QString();

    // empty or non-matching paths
    CPPUNIT_ASSERT(!connection.findDirInfoByPath(QString(), relativePath));
    CPPUNIT_ASSERT(!connection.findDirInfoByPath(QStringLiteral("/some/path"), relativePath));

    auto &dirs = connection.m_dirs;
    dirs.emplace_back(QStringLiteral("dir1"), QStringLiteral("Dir 1"), QStringLiteral("/path/to/folder"));
    dirs.emplace_back(QStringLiteral("dir2"), QStringLiteral("Dir 2"), QStringLiteral("/path/to/second_folder"));
    dirs.emplace_back(QStringLiteral("empty"), QStringLiteral("Empty"), QString());

    // exact matches
    CPPUNIT_ASSERT_EQUAL(&dirs[0], connection.findDirInfoByPath(QStringLiteral("/path/to/folder"), relativePath));
    CPPUNIT_ASSERT_EQUAL(QString(), relativePath);
    CPPUNIT_ASSERT_EQUAL(&dirs[0], connection.findDirInfoByPath(QStringLiteral("/path/to/folder/"), relativePath));
    CPPUNIT_ASSERT_EQUAL(QString(), relativePath);
    CPPUNIT_ASSERT_EQUAL(&dirs[1], connection.findDirInfoByPath(QStringLiteral("/path/to/second_folder"), relativePath));
    CPPUNIT_ASSERT_EQUAL(QString(), relativePath);

    // subdirectories and files
    CPPUNIT_ASSERT_EQUAL(&dirs[0], connection.findDirInfoByPath(QStringLiteral("/path/to/folder/sub"), relativePath));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("sub"), relativePath);
    CPPUNIT_ASSERT_EQUAL(&dirs[0], connection.findDirInfoByPath(QStringLiteral("/path/to/folder/sub/item.txt"), relativePath));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("sub/item.txt"), relativePath);

    // path normalization (. and .. and redundant slashes)
    CPPUNIT_ASSERT_EQUAL(&dirs[0], connection.findDirInfoByPath(QStringLiteral("/path/to/../to/folder//sub/./item.txt"), relativePath));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("sub/item.txt"), relativePath);

    // prefix false-positive check: /path/to/folder_extra must not match /path/to/folder
    CPPUNIT_ASSERT(!connection.findDirInfoByPath(QStringLiteral("/path/to/folder_extra"), relativePath));
    CPPUNIT_ASSERT(!connection.findDirInfoByPath(QStringLiteral("/path/to/folder_extra/sub"), relativePath));

    // empty path query or empty folder in m_dirs must not match
    CPPUNIT_ASSERT(!connection.findDirInfoByPath(QString(), relativePath));

    // symlink resolution
    auto tempDir = QTemporaryDir();
    CPPUNIT_ASSERT(tempDir.isValid());
    const auto tempDirPath = QDir::cleanPath(tempDir.path());
    const auto realPath = tempDirPath + QStringLiteral("/real_folder");
    const auto symlinkPath = tempDirPath + QStringLiteral("/symlink_folder");
    auto tempQDir = QDir(tempDirPath);
    CPPUNIT_ASSERT(tempQDir.mkdir(QStringLiteral("real_folder")));
    CPPUNIT_ASSERT(tempQDir.mkdir(QStringLiteral("real_folder/sub")));

    auto testFile = QFile(realPath + QStringLiteral("/sub/file.txt"));
    CPPUNIT_ASSERT(testFile.open(QIODevice::WriteOnly));
    testFile.close();

#ifdef Q_OS_WIN
    const auto realFsPath = std::filesystem::path(realPath.toStdWString());
    const auto symlinkFsPath = std::filesystem::path(symlinkPath.toStdWString());
#else
    const auto realFsPath = std::filesystem::path(realPath.toStdString());
    const auto symlinkFsPath = std::filesystem::path(symlinkPath.toStdString());
#endif
    auto ec = std::error_code();
    std::filesystem::create_directory_symlink(realFsPath, symlinkFsPath, ec);
    if (ec || QFileInfo(symlinkPath).canonicalFilePath() != QFileInfo(realPath).canonicalFilePath()) {
        std::cout << "\n - Skipping symlink test: symlink creation not supported or permitted (" << ec.message() << ")\n";
        return;
    }

    dirs.clear();
    // folder configured with symlink path, query with real path
    dirs.emplace_back(QStringLiteral("sym"), QStringLiteral("Symlink"), symlinkPath);
    CPPUNIT_ASSERT_EQUAL(&dirs[0], connection.findDirInfoByPath(realPath, relativePath));
    CPPUNIT_ASSERT_EQUAL(QString(), relativePath);
    CPPUNIT_ASSERT_EQUAL(&dirs[0], connection.findDirInfoByPath(realPath + QStringLiteral("/sub/file.txt"), relativePath));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("sub/file.txt"), relativePath);

    dirs.clear();
    // folder configured with real path, query with symlink path
    dirs.emplace_back(QStringLiteral("real"), QStringLiteral("Real"), realPath);
    CPPUNIT_ASSERT_EQUAL(&dirs[0], connection.findDirInfoByPath(symlinkPath, relativePath));
    CPPUNIT_ASSERT_EQUAL(QString(), relativePath);
    CPPUNIT_ASSERT_EQUAL(&dirs[0], connection.findDirInfoByPath(symlinkPath + QStringLiteral("/sub/file.txt"), relativePath));
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("sub/file.txt"), relativePath);
}

void MiscTests::testDevInsertionWithoutMyId()
{
    auto connection = SyncthingConnection();
    connection.m_myId.clear();
    auto &devs = connection.m_devs;
    devs.emplace_back(QStringLiteral("foo"), QStringLiteral("Foo"));
    devs.emplace_back(QStringLiteral("bar"), QStringLiteral("Bar"));

    auto newFoo = QJsonObject({ { QStringLiteral("deviceID"), QStringLiteral("foo") }, { QStringLiteral("name"), QStringLiteral("Foo changed") } });
    auto newBar = QJsonObject({ { QStringLiteral("deviceID"), QStringLiteral("bar") }, { QStringLiteral("name"), QStringLiteral("Bar changed") } });

    CPPUNIT_ASSERT_MESSAGE("different size", connection.hasListOfDevsChanged({ newFoo }));
    CPPUNIT_ASSERT_MESSAGE("different order/IDs", connection.hasListOfDevsChanged({ newBar, newFoo }));
    CPPUNIT_ASSERT_MESSAGE("same order/IDs", !connection.hasListOfDevsChanged({ newFoo, newBar }));

    connection.readDevs({ newFoo, newBar }, true);
    CPPUNIT_ASSERT_EQUAL(2_st, devs.size());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("foo"), devs.at(0).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Foo changed"), devs.at(0).name);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("bar"), devs.at(1).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Bar changed"), devs.at(1).name);

    connection.readDevs({ newBar, newFoo }, false);
    CPPUNIT_ASSERT_EQUAL(2_st, devs.size());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("bar"), devs.at(0).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Bar changed"), devs.at(0).name);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("foo"), devs.at(1).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Foo changed"), devs.at(1).name);
}

void MiscTests::testDevInsertionWithMyId()
{
    auto connection = SyncthingConnection();
    connection.m_myId = QStringLiteral("my_id");
    auto &devs = connection.m_devs;

    auto newMyId = QJsonObject({ { QStringLiteral("deviceID"), QStringLiteral("my_id") }, { QStringLiteral("name"), QStringLiteral("My Device") } });
    auto newFoo = QJsonObject({ { QStringLiteral("deviceID"), QStringLiteral("foo") }, { QStringLiteral("name"), QStringLiteral("Foo") } });
    auto newBar = QJsonObject({ { QStringLiteral("deviceID"), QStringLiteral("bar") }, { QStringLiteral("name"), QStringLiteral("Bar") } });

    // test with empty m_devs calling readDevs with inPlace = false
    // note: Even if input devs don't contain "my_id", readDevs(..., false) will insert "this" device at index 0.
    connection.readDevs({ newFoo, newBar }, false);
    CPPUNIT_ASSERT_EQUAL(3_st, devs.size());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("my_id"), devs.at(0).id);
    CPPUNIT_ASSERT_EQUAL(SyncthingDevStatus::ThisDevice, devs.at(0).status);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("foo"), devs.at(1).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("bar"), devs.at(2).id);

    // test hasListOfDevsChanged with different JSON inputs
    // note: Relative order of non-this devices: "foo", "bar"
    CPPUNIT_ASSERT_MESSAGE("same relative order, this device in middle", !connection.hasListOfDevsChanged({ newFoo, newMyId, newBar }));
    CPPUNIT_ASSERT_MESSAGE("same relative order, this device at end", !connection.hasListOfDevsChanged({ newFoo, newBar, newMyId }));
    CPPUNIT_ASSERT_MESSAGE("same relative order, this device at start", !connection.hasListOfDevsChanged({ newMyId, newFoo, newBar }));
    CPPUNIT_ASSERT_MESSAGE("different relative order (bar, then foo)", connection.hasListOfDevsChanged({ newMyId, newBar, newFoo }));
    CPPUNIT_ASSERT_MESSAGE("different size (missing bar)", connection.hasListOfDevsChanged({ newMyId, newFoo }));
    auto newBaz = QJsonObject({ { QStringLiteral("deviceID"), QStringLiteral("baz") }, { QStringLiteral("name"), QStringLiteral("Baz") } });
    CPPUNIT_ASSERT_MESSAGE("this device missing", connection.hasListOfDevsChanged({ newFoo, newBar, newBaz }));

    // test inPlace update with different order
    // current m_devs: my_id, foo, bar
    auto newFooChanged
        = QJsonObject({ { QStringLiteral("deviceID"), QStringLiteral("foo") }, { QStringLiteral("name"), QStringLiteral("Foo changed") } });
    auto newMyIdChanged
        = QJsonObject({ { QStringLiteral("deviceID"), QStringLiteral("my_id") }, { QStringLiteral("name"), QStringLiteral("My Device changed") } });
    auto newBarChanged
        = QJsonObject({ { QStringLiteral("deviceID"), QStringLiteral("bar") }, { QStringLiteral("name"), QStringLiteral("Bar changed") } });

    connection.readDevs({ newFooChanged, newMyIdChanged, newBarChanged }, true);
    CPPUNIT_ASSERT_EQUAL(3_st, devs.size());
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("my_id"), devs.at(0).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("My Device changed"), devs.at(0).name);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("foo"), devs.at(1).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Foo changed"), devs.at(1).name);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("bar"), devs.at(2).id);
    CPPUNIT_ASSERT_EQUAL(QStringLiteral("Bar changed"), devs.at(2).name);
}

/*!
 * \brief Tests RuntimeCondition.
 * \remarks This test is very basic that mainly ensures that it does not crash.
 */
void MiscTests::testRuntimeCondition()
{
    auto condition = RuntimeCondition(
        RuntimeCondition::Conditions::Metered | RuntimeCondition::Conditions::BatterySaving | RuntimeCondition::Conditions::OnBattery);
    auto meteredChangedEmitted = false;
    auto batterySavingChangedEmitted = false;
    auto onBatteryChangedEmitted = false;

    // register handlers to verify that calling getters from signal handlers does not lead to infinite recursion
    // note: Depending on the backend implementation, these might not be called at all in this test, though.
    QObject::connect(&condition, &RuntimeCondition::networkConnectionMeteredChanged, &condition, [&condition, &meteredChangedEmitted]() {
        meteredChangedEmitted = true;
        condition.isNetworkConnectionMetered();
    });
    QObject::connect(&condition, &RuntimeCondition::batterySavingChanged, &condition, [&condition, &batterySavingChangedEmitted]() {
        batterySavingChangedEmitted = true;
        condition.isBatterySaving();
    });
    QObject::connect(&condition, &RuntimeCondition::onBatteryChanged, &condition, [&condition, &onBatteryChangedEmitted]() {
        onBatteryChangedEmitted = true;
        condition.isOnBattery();
    });

    CPPUNIT_ASSERT_NO_THROW(condition.isBatterySaving());
    CPPUNIT_ASSERT_NO_THROW(condition.isBatterySaving());
    CPPUNIT_ASSERT_NO_THROW(condition.isOnBattery());
    CPPUNIT_ASSERT_NO_THROW(condition.isNetworkConnectionMetered());
}
