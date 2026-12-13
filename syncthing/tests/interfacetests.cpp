#include "../interface.h"

#include <c++utilities/chrono/datetime.h>
#include <c++utilities/chrono/timespan.h>
#include <c++utilities/conversion/stringbuilder.h>
#include <c++utilities/conversion/stringconversion.h>
#include <c++utilities/io/path.h>
#include <c++utilities/tests/testutils.h>

#include <cppunit/TestFixture.h>
#include <cppunit/extensions/HelperMacros.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <thread>

#ifdef PLATFORM_WINDOWS
#include <windows.h>
#endif

using namespace std;
using namespace CppUtilities;
using namespace LibSyncthing;

using namespace CPPUNIT_NS;

/*!
 * \brief The InterfaceTests class tests the C++ interface of "libsyncthing".
 */
class InterfaceTests : public TestFixture {
    CPPUNIT_TEST_SUITE(InterfaceTests);
    CPPUNIT_TEST(testInitialState);
    CPPUNIT_TEST(testVersion);
    CPPUNIT_TEST(testRunWithoutConfig);
    CPPUNIT_TEST(testRunWithConfig);
    CPPUNIT_TEST(testRunCli);
    CPPUNIT_TEST(testRunCommand);
    CPPUNIT_TEST(testVerify);
    CPPUNIT_TEST(testVerifyPlain);
    CPPUNIT_TEST_SUITE_END();

public:
    InterfaceTests();

    void testInitialState();
    void testVersion();
    void testRunWithoutConfig();
    void testRunWithConfig();
    void testRunCli();
    void testRunCommand();
    void testVerify();
    void testVerifyPlain();

    void setUp() override;
    void tearDown() override;

private:
    std::string setupTestConfigDir();
    void testRun(const std::function<long long(void)> &runFunction, bool assertTestConfig);
};

CPPUNIT_TEST_SUITE_REGISTRATION(InterfaceTests);

InterfaceTests::InterfaceTests()
{
#ifdef PLATFORM_WINDOWS
    SetEnvironmentVariableW(L"STNOUPGRADE", L"1");
#else
    setenv("STNOUPGRADE", "1", 1);
#endif
}

void InterfaceTests::setUp()
{
}

void InterfaceTests::tearDown()
{
}

/*!
 * \brief Initializes the Syncthing config for this fixture (currently using same config as in connector test).
 * \returns Returns the config directory.
 */
string InterfaceTests::setupTestConfigDir()
{
    // setup Syncthing config (currently using same config as in connector test)
    const auto configFilePath(workingCopyPath("testconfig/config.xml"));
    if (configFilePath.empty()) {
        throw runtime_error("Unable to setup Syncthing config directory.");
    }

    // clean database
    const auto configDir(directory(configFilePath));
    try {
        const auto dirIterator = filesystem::directory_iterator(configDir);
        for (const auto &dir : dirIterator) {
            const auto dirPath = dir.path();
            if (!dir.is_directory() || dirPath == "." || dirPath == "..") {
                continue;
            }
            const auto subdirIterator = filesystem::directory_iterator(dirPath);
            for (const auto &file : subdirIterator) {
                if (file.is_directory()) {
                    continue;
                }
                const auto toRemove = file.path().string();
                CPPUNIT_ASSERT_EQUAL_MESSAGE("removing " + toRemove, 0, remove(toRemove.data()));
            }
        }

    } catch (const filesystem::filesystem_error &error) {
        CPPUNIT_FAIL(argsToString("Unable to clean config dir ", configDir, ": ", error.what()));
    }
    return configDir;
}

/*!
 * \brief Tests behavior in initial state, when Syncthing isn't supposed to be running.
 */
void InterfaceTests::testInitialState()
{
    CPPUNIT_ASSERT_MESSAGE("initially not running", !isSyncthingRunning());

    // stopping Syncthing when not running should not cause any trouble
    stopSyncthing();
}

/*!
 * \brief Tests whether the version() functions at least return something.
 */
void InterfaceTests::testVersion()
{
    const auto version(syncthingVersion());
    const auto longVersion(longSyncthingVersion());
    cout << "\nversion: " << version;
    cout << "\nlong version: " << longVersion << endl;
    CPPUNIT_ASSERT(!version.empty());
    CPPUNIT_ASSERT(!longVersion.empty());
}

/*!
 * \brief Test helper for running Syncthing and checking log (according the the test configuration).
 */
void InterfaceTests::testRun(const std::function<long long()> &runFunction, bool assertTestConfig)
{
    // keep track of certain log messages
    const auto startTime(DateTime::gmtNow());
    bool myIdAnnounced = false, performanceAnnounced = false, guiAnnounced = false;
    bool testDir1Ready = false, testDir2Ready = false; // don't wait on dir2 as it is paused
    bool testDev1Ready = false, testDev2Ready = false;
    bool shuttingDown = false, shutDownLogged = false;

    setLoggingCallback([&](LogLevel logLevel, const char *message, std::size_t messageSize) {
        // ignore debug/verbose messages
        if (logLevel < LogLevel::Info) {
            return;
        }

        CPPUNIT_ASSERT_MESSAGE("Syncthing should be running right now", isSyncthingRunning());

        // check whether the usual log messages appear
        const string msg(message, messageSize);
        if (startsWith(msg, "My ID: ") || startsWith(msg, "Calculated our device ID")) {
            myIdAnnounced = true;
        } else if (startsWith(msg, "Single thread SHA256 performance is") || startsWith(msg, "Hashing performance is")
            || startsWith(msg, "Measured hashing performance")) {
            performanceAnnounced = true;
        } else if (startsWith(msg, "GUI and API listening")) {
            guiAnnounced = true;
        } else if (msg == "Ready to synchronize test1 (sendreceive)"
            || startsWith(msg, "Ready to synchronize (folder.id=test1 folder.type=sendreceive")) {
            testDir1Ready = true;
        } else if (msg == "Ready to synchronize test2 (sendreceive)" || msg == "Ready to synchronize \"Test dir 2\" (test2) (sendreceive)"
            || startsWith(msg, "Ready to synchronize (folder.id=test2 folder.type=sendreceive")) {
            testDir2Ready = true;
        } else if (msg == "Device 6EIS2PN-J2IHWGS-AXS3YUL-HC5FT3K-77ZXTLL-AKQLJ4C-7SWVPUS-AZW4RQ4 is \"Test dev 1\" at [dynamic]"
            || startsWith(msg, "Loaded peer device configuration (device=6EIS2PN name=\"Test dev 1\" address=\"[dynamic]\"")) {
            testDev1Ready = true;
        } else if (startsWith(msg, "Device MMGUI6U-WUEZQCP-XZZ6VYB-LCT4TVC-ER2HAVX-QYT6X7D-S6ZSG2B-323KLQ7 is \"Test dev 2\" at [tcp://192.168.2.2")
            || startsWith(msg, "Loaded peer device configuration (device=MMGUI6U name=\"Test dev 2\" address=\"[tcp://192.168.2.2")) {
            testDev2Ready = true;
        } else if (startsWith(msg, "Exiting")) {
            shutDownLogged = true;
        }

        // print the message on cout (which results in duplicated messages, but allows to check whether we've got everything)
        cout << "logging callback (" << static_cast<std::underlying_type<LogLevel>::type>(logLevel) << "): ";
        cout.write(message, static_cast<std::streamsize>(messageSize));
        cout << endl;

        // stop Syncthing again if the messages we've been looking for were logged or we've timed out
        const auto timeout((DateTime::gmtNow() - startTime) > TimeSpan::fromSeconds(30));
        if (!timeout
            && (!myIdAnnounced || !performanceAnnounced || !guiAnnounced
                || (assertTestConfig && (!testDir1Ready || !testDev1Ready || !testDev2Ready)))) {
            // log status
            cout << "still waiting for:";
            if (!myIdAnnounced) {
                cout << " myIdAnnounced";
            }
            if (!performanceAnnounced) {
                cout << " performanceAnnounced";
            }
            if (!guiAnnounced) {
                cout << " guiAnnounced";
            }
            if (assertTestConfig) {
                if (!testDir1Ready) {
                    cout << " testDir1Ready";
                }
                if (!testDir2Ready) {
                    cout << " testDir2Ready";
                }
                if (!testDev1Ready) {
                    cout << " testDev1Ready";
                }
                if (!testDev2Ready) {
                    cout << " testDev2Ready";
                }
            }
            cout << endl;
            return;
        }
        if (!shuttingDown) {
            cerr << "stopping Syncthing again" << endl;
            shuttingDown = true;
            std::thread(stopSyncthing).detach();
        }
    });

    CPPUNIT_ASSERT_EQUAL_MESSAGE("Syncthing exited without error", 0ll, runFunction());

    // assert whether all expected log messages were present
    CPPUNIT_ASSERT(myIdAnnounced);
    CPPUNIT_ASSERT(performanceAnnounced);
    if (assertTestConfig) {
        CPPUNIT_ASSERT(testDir1Ready);
        CPPUNIT_ASSERT(!testDir2Ready);
        CPPUNIT_ASSERT(testDev1Ready);
        CPPUNIT_ASSERT(testDev2Ready);
    }
    CPPUNIT_ASSERT(shutDownLogged);

    // check for random crashes afterwards
    if (assertTestConfig) {
        cerr << "\nkeep running a bit longer to check whether the application would not crash in the next few seconds"
                "\n(could happen if Syncthing's extra threads haven't been stopped correctly)";
        std::this_thread::sleep_for(std::chrono::seconds(5));
    }
}

/*!
 * \brief Tests whether Syncthing can be started (and stopped again) when the config directory has not been created yet.
 * \remarks It is expected that Syncthing creates the config directory automatically with a default config and new certs.
 */
void InterfaceTests::testRunWithoutConfig()
{
    RuntimeOptions options;
    options.configDir = TestApplication::instance()->workingDirectory() + "/does/not/exist";
    options.dataDir = TestApplication::instance()->workingDirectory() + "/does/also/not/exist";
    filesystem::remove_all(TestApplication::instance()->workingDirectory() + "/does");
    testRun(bind(static_cast<std::int64_t (*)(const RuntimeOptions &)>(&runSyncthing), cref(options)), false);
}

/*!
 * \brief Tests whether Syncthing can be started (and stopped again).
 * \remarks This test uses the usual test config (same as for connector and CLI) and runs some checks against it.
 */
void InterfaceTests::testRunWithConfig()
{
    RuntimeOptions options;
    options.configDir = options.dataDir = setupTestConfigDir();
    testRun(bind(static_cast<std::int64_t (*)(const RuntimeOptions &)>(&runSyncthing), cref(options)), true);
}

/*!
 * \brief Tests running Syncthing's CLI.
 */
void InterfaceTests::testRunCli()
{
    CPPUNIT_ASSERT_EQUAL_MESSAGE("run arbitrary CLI command", 0ll, runCli({ "config", "version", "--help" }));
}

/*!
 * \brief Tests running Syncthing command.
 */
void InterfaceTests::testRunCommand()
{
    CPPUNIT_ASSERT_EQUAL_MESSAGE("run arbitrary CLI command", 0ll, runCommand({ "--help" }));
}

/*!
 * \brief Tests the signature verification.
 */
void InterfaceTests::testVerify()
{
    const auto key = std::string_view(
        R"(-----BEGIN PUBLIC KEY-----
MIGbMBAGByqGSM49AgEGBSuBBAAjA4GGAAQBzGxkQSS43eE4r+A7HjlcEch5apsn
fKOgJWaRE2TOD9dNoBO2RSaJEAzzOXg2BPMsiPdr+Ty99FZtX8fmIcgJHGoB3sE1
PmSOaw3YWAXrHUYslrVRJI4iYCLuT4qjFMHgmqvphEE/zGDZ5Tyu6FwVlSjCO4Yy
FdsjpzKV6nrX6EsK++o=
-----END PUBLIC KEY-----)");
    const auto signature = std::string_view(
        R"(-----BEGIN SIGNATURE-----
MIGIAkIAzBD4hoa3O2V0PAwetDyU0/XyT3877ENN8VnOcpfIJDjNdHg5VErCZH1a
o+TV7g5vQt1o6UYBlw4h/cV7DS3y4I0CQgG5B5EfO/8lAA5+0KspBpZEEHDg99Jk
gACrHJpVPGnex+8fyo/y94wOi9y40tkItuNou136Z9DdfypZI4R/vNf0tA==
-----END SIGNATURE-----)");

    auto message = std::string("test message");
    CPPUNIT_ASSERT_EQUAL_MESSAGE("valid message", std::string(), LibSyncthing::verify(key, signature, message));

    message[5] = '?';
    CPPUNIT_ASSERT_EQUAL_MESSAGE("manipulated message", "incorrect signature"s, LibSyncthing::verify(key, signature, message));
}


/*!
 * \brief Tests signature verification using OpenSSL compatible signatures (ECDSA and ML-DSA-87).
 */
void InterfaceTests::testVerifyPlain()
{
    const auto ecKey = std::string_view(
        R"(-----BEGIN PUBLIC KEY-----
MIGbMBAGByqGSM49AgEGBSuBBAAjA4GGAAQAWJAn1E7ZE5Q6H69oaV5sqCIppJdg
4bXDan9dJv6GOg70/t7q2CvwcwUXhV4FvCZxCHo25+rWYINfqKU2Utul8koAx8tK
59ohfOzI63I+CC76GfX41uRGU0P5i6hS7o/hgBLiVXqT0FgS2BMfmnLMUvUjqnI2
YQM7C55/5BM5Vrblkow=
-----END PUBLIC KEY-----)");
    const auto ecSig = std::string_view(
        R"(-----BEGIN SIGNATURE-----
MIGIAkIB+LB01DduBFMVs7Ea2McD7/kXpP0XktDNR7WpVgkOn4+/ilR8b8lpO9dd
FGmxKj5UVr2GpcWX6I216PjaVL9tr5oCQgFMpvNjSgFQ/KFaE+0d+QCegr3V7Uz6
sWB0iGdPa+oXbRish7HoNCU/k0lD3ffXaf8ueC78Zme9NFO18Ol+NWXJDA==
-----END SIGNATURE-----)");

    const auto mlKey = std::string_view(
        R"(-----BEGIN PUBLIC KEY-----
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
03YBGh0EK2BZJTqo7kdSDCaabj/1TA==
-----END PUBLIC KEY-----)");
    const auto mlSig = std::string_view(
        R"(-----BEGIN SIGNATURE-----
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
AAAAAAAAAAAAAAADBw0WGyIpMw==
-----END SIGNATURE-----)");

    auto message = std::string("test message");
    CPPUNIT_ASSERT_EQUAL_MESSAGE("valid ECDSA message", std::string(), LibSyncthing::verifyPlain(ecKey, ecSig, message));

    message[5] = '?';
    CPPUNIT_ASSERT_EQUAL_MESSAGE("manipulated ECDSA message", "incorrect signature"s, LibSyncthing::verifyPlain(ecKey, ecSig, message));

    message = std::string("test message");
    CPPUNIT_ASSERT_EQUAL_MESSAGE("valid ML-DSA-87 message", std::string(), LibSyncthing::verifyPlain(mlKey, mlSig, message));

    message[5] = '?';
    CPPUNIT_ASSERT_EQUAL_MESSAGE("manipulated ML-DSA-87 message", "incorrect signature"s, LibSyncthing::verifyPlain(mlKey, mlSig, message));
}
