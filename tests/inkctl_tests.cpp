#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>
#include <functional>
#include <memory>

#include "backend.h"
#include "cli.h"
#include "cupsrunner.h"
#include "escp2.h"
#include "theme.h"
#include "translator.h"

namespace {

struct RecordedCall {
    QString program;
    QStringList args;
    QByteArray stdIn;
};

class FakeCommandRunner : public CommandRunner {
public:
    QVector<RecordedCall> calls;
    std::function<CommandResult(const QString &, const QStringList &, const QByteArray &)> handler;

    CommandResult run(const QString &program, const QStringList &args,
                      const QByteArray &stdIn = {}, int = 10000) override {
        calls.append({program, args, stdIn});
        if (handler)
            return handler(program, args, stdIn);
        CommandResult res;
        res.started = true;
        res.exitCode = 0;
        return res;
    }
};

QByteArray fromHexSpaces(const char *hex) {
    return QByteArray::fromHex(QByteArray(hex).simplified().replace(' ', ""));
}

} // namespace

class InkctlTests : public QObject {
    Q_OBJECT

private slots:
    void nozzleCheckPayloadMatchesEscputilSpec() {
        QByteArray expected;
        // Exit packet mode: 00 00 00 1b 01 @EJL 1284.4\n@EJL     \n 1b 40
        expected.append(fromHexSpaces("00 00 00 1b 01"));
        expected.append("@EJL 1284.4\n@EJL     \n");
        expected.append(fromHexSpaces("1b 40"));
        // Start remote: 1b 40 1b 28 52 08 00 00 REMOTE1
        expected.append(fromHexSpaces("1b 40 1b 28 52 08 00 00"));
        expected.append("REMOTE1");
        // Commands: VI 02 00 00 00 + NC 02 00 00 10 + NC 02 00 00 00
        expected.append("VI").append(fromHexSpaces("02 00 00 00"));
        expected.append("NC").append(fromHexSpaces("02 00 00 10"));
        expected.append("NC").append(fromHexSpaces("02 00 00 00"));
        // End + trailer: 1b 00 00 00 1b 00 0c 1b 00 1b 00
        expected.append(fromHexSpaces("1b 00 00 00 1b 00 0c 1b 00 1b 00"));

        const QByteArray actual = Escp2::nozzleCheckPayload();
        QCOMPARE(actual.size(), 73);
        QCOMPARE(actual.toHex(), expected.toHex());
    }

    void headCleanPayloadMatchesEscputilSpec() {
        QByteArray expected;
        expected.append(fromHexSpaces("00 00 00 1b 01"));
        expected.append("@EJL 1284.4\n@EJL     \n");
        expected.append(fromHexSpaces("1b 40"));
        expected.append(fromHexSpaces("1b 40 1b 28 52 08 00 00"));
        expected.append("REMOTE1");
        // Command: CH 02 00 00 00
        expected.append("CH").append(fromHexSpaces("02 00 00 00"));
        expected.append(fromHexSpaces("1b 00 00 00 1b 00 0c 1b 00 1b 00"));

        const QByteArray actual = Escp2::headCleanPayload();
        QCOMPARE(actual.size(), 61);
        QCOMPARE(actual.toHex(), expected.toHex());
    }

    void parsesLpstatPrintersAndStates() {
        const QString sample = QStringLiteral(
            "printer Epson_L385 is idle.  enabled since Sat 28 Nov 2026 02:59:22 PM +07\n"
            "printer Office_Laser now printing Office_Laser-42.  enabled since Sat 28 Nov 2026 03:00:00 PM +07\n"
            "printer Broken_Jet disabled since Sat 28 Nov 2026 01:00:00 PM +07 -\n"
            "\tUnable to locate printer\n"
            "system default destination: Epson_L385\n"
        );
        QVector<PrinterInfo> printers;
        QString defaultPrinter;
        Backend::parseLpstatPrinters(sample, printers, defaultPrinter);

        QCOMPARE(defaultPrinter, QString("Epson_L385"));
        QCOMPARE(printers.size(), 3);
        QCOMPARE(printers[0].name, QString("Epson_L385"));
        QCOMPARE(printers[0].state, QString("idle"));
        QCOMPARE(printers[1].name, QString("Office_Laser"));
        QCOMPARE(printers[1].state, QString("printing"));
        QCOMPARE(printers[2].name, QString("Broken_Jet"));
        QCOMPARE(printers[2].state, QString("error"));
        QVERIFY(printers[2].statusText.contains("Unable to locate printer"));
    }

    void parsesLpstatQueueJobs() {
        const QString sample = QStringLiteral(
            "Epson_L385-12           mrnv             2048   Sat 28 Nov 2026 03:05:12 PM +07\n"
            "Office_Laser-99         alice           65536   Sat 28 Nov 2026 03:06:01 PM +07\n"
        );
        const auto jobs = Backend::parseLpstatJobs(sample);
        QCOMPARE(jobs.size(), 2);
        QCOMPARE(jobs[0].jobId, QString("Epson_L385-12"));
        QCOMPARE(jobs[0].printer, QString("Epson_L385"));
        QCOMPARE(jobs[0].user, QString("mrnv"));
        QCOMPARE(jobs[0].sizeBytes, 2048);
        QCOMPARE(jobs[1].printer, QString("Office_Laser"));
    }

    void parsesLpoptionsAndFiltersQuickOptions() {
        const QString sample = QStringLiteral(
            "MediaType/Print Quality: PLAIN_HIGH *PLAIN_NORMAL PMPHOTO_HIGH\n"
            "Ink/Grayscale: *COLOR MONO\n"
            "PageSize/Media Size: *A4 Letter Legal\n"
            "Brightness/Brightness: -25 -24 -23 -22 -21 -20 -19 -18 -17 -16 -15 -14 -13 -12 -11 -10 -9 -8 -7 -6 -5 -4 -3 -2 -1 *0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25\n"
        );
        const auto parsed = Backend::parseLpoptions(sample);
        QCOMPARE(parsed.size(), 4);
        QCOMPARE(parsed[0].key, QString("MediaType"));
        QCOMPARE(parsed[0].currentValue, QString("PLAIN_NORMAL"));
        QCOMPARE(parsed[1].key, QString("Ink"));
        QCOMPARE(parsed[1].currentValue, QString("COLOR"));
        QCOMPARE(parsed[2].key, QString("PageSize"));
        QCOMPARE(parsed[2].currentValue, QString("A4"));
    }

    void parsesAvahiWebUrlAndPrefersIPv4() {
        const QString sample = QStringLiteral(
            "+;wlan0;IPv4;EPSON\\032L385\\032Series;Web Site;local\n"
            "=;wlan0;IPv6;EPSON\\032L385\\032Series;Web Site;local;EPSON8B5011.local;fe80::1;80;\n"
            "=;wlan0;IPv4;EPSON\\032L385\\032Series;Web Site;local;EPSON8B5011.local;192.168.77.82;80;\n"
        );
        QCOMPARE(Backend::parseAvahiWebUrl(sample, "Epson_L385"), QString("http://EPSON8B5011.local/"));
        QCOMPARE(Backend::parseAvahiWebUrl("", "Epson_L385"), QString());
    }

    void backendActionsUseFakeRunnerWithoutPrinting() {
        QTemporaryDir dir;
        const QString fakeTestPage = dir.filePath("testprint");
        writeFile(fakeTestPage, "#CUPS-BANNER\n");

        auto runner = std::make_shared<FakeCommandRunner>();
        runner->handler = [](const QString &program, const QStringList &args, const QByteArray &) {
            CommandResult res;
            res.started = true;
            res.exitCode = 0;
            if (program == "lpstat" && args == QStringList{"-p", "-d"}) {
                res.stdOut = "printer Epson_L385 is idle.  enabled since Sat 28 Nov 2026\n"
                             "system default destination: Epson_L385\n";
            } else if (program == "lpstat" && args == QStringList{"-o"}) {
                res.stdOut = "Epson_L385-7 mrnv 1024 Sat 28 Nov 2026\n";
            } else if (program == "lpoptions" && args.contains("-l")) {
                res.stdOut = "MediaType/Print Quality: PLAIN_HIGH *PLAIN_NORMAL\n"
                             "Ink/Grayscale: *COLOR MONO\n"
                             "PageSize/Media Size: *A4 Letter\n"
                             "Brightness/Brightness: -25 -24 -23 -22 -21 -20 -19 -18 -17 -16 -15 -14 -13 -12 -11 -10 -9 -8 -7 -6 -5 -4 -3 -2 -1 *0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25\n";
            } else if (program == "avahi-browse") {
                res.stdOut = "=;wlan0;IPv4;EPSON\\032L385\\032Series;Web Site;local;EPSON8B5011.local;192.168.77.82;80;\n";
            } else if (program == "lp") {
                res.stdOut = "request id is Epson_L385-88 (1 file(s))\n";
            }
            return res;
        };

        Backend backend(runner, false, fakeTestPage);
        QVERIFY(backend.refreshSync());
        QCOMPARE(backend.selectedPrinter(), QString("Epson_L385"));
        QCOMPARE(backend.printerState(), QString("idle"));
        QCOMPARE(backend.jobCount(), 1);
        QCOMPARE(backend.options().size(), 3); // Brightness range filtered out
        QCOMPARE(backend.webUrl(), QString("http://EPSON8B5011.local/"));
        QCOMPARE(backend.cupsUrl(), QString("http://localhost:631/printers/Epson_L385"));

        // Verify nozzle check sends exact raw bytes over lp -d Epson_L385 -o raw
        runner->calls.clear();
        const auto nozzleRes = backend.runNozzleCheckSync();
        QVERIFY(nozzleRes.ok);
        QCOMPARE(nozzleRes.jobId, QString("Epson_L385-88"));
        QCOMPARE(runner->calls.size(), 1);
        QCOMPARE(runner->calls[0].program, QString("lp"));
        QCOMPARE(runner->calls[0].args, (QStringList{"-d", "Epson_L385", "-o", "raw"}));
        QCOMPARE(runner->calls[0].stdIn, Escp2::nozzleCheckPayload());

        // Verify head cleaning sends exact raw bytes over lp -d Epson_L385 -o raw
        runner->calls.clear();
        const auto cleanRes = backend.runHeadCleanSync();
        QVERIFY(cleanRes.ok);
        QCOMPARE(runner->calls.size(), 1);
        QCOMPARE(runner->calls[0].program, QString("lp"));
        QCOMPARE(runner->calls[0].args, (QStringList{"-d", "Epson_L385", "-o", "raw"}));
        QCOMPARE(runner->calls[0].stdIn, Escp2::headCleanPayload());

        // Verify test page sends testprint path
        runner->calls.clear();
        const auto testRes = backend.printTestPageSync();
        QVERIFY(testRes.ok);
        QCOMPARE(runner->calls.size(), 1);
        QCOMPARE(runner->calls[0].program, QString("lp"));
        QCOMPARE(runner->calls[0].args, (QStringList{"-d", "Epson_L385", fakeTestPage}));

        // Verify cancel job calls cancel <job-id>
        runner->calls.clear();
        const auto cancelRes = backend.cancelJobSync("Epson_L385-7");
        QVERIFY(cancelRes.ok);
        QCOMPARE(runner->calls.size(), 1);
        QCOMPARE(runner->calls[0].program, QString("cancel"));
        QCOMPARE(runner->calls[0].args, (QStringList{"Epson_L385-7"}));

        // Verify modifying and saving defaults calls lpoptions -p Epson_L385 -o ...
        QVERIFY(!backend.hasUnsavedOptions());
        backend.setOptionValue("Ink", "MONO");
        QVERIFY(backend.hasUnsavedOptions());
        runner->calls.clear();
        const auto saveRes = backend.saveOptionsSync();
        QVERIFY(saveRes.ok);
        QVERIFY(!backend.hasUnsavedOptions());
        QCOMPARE(runner->calls.size(), 1);
        QCOMPARE(runner->calls[0].program, QString("lpoptions"));
        QCOMPARE(runner->calls[0].args, (QStringList{"-p", "Epson_L385", "-o", "Ink=MONO"}));
    }

    void testPageReportsMissingFile() {
        auto runner = std::make_shared<FakeCommandRunner>();
        Backend backend(runner, false, "/nonexistent/path/testprint");
        const auto res = backend.printTestPageSync("Epson_L385");
        QVERIFY(!res.ok);
        QVERIFY(res.error.contains("not found"));
        QCOMPARE(runner->calls.size(), 0);
    }

    void cliDispatchAndExecution() {
        QVERIFY(!Cli::isCliCommand({"inkctl"}));
        QVERIFY(!Cli::isCliCommand({"inkctl", "open"}));
        QVERIFY(Cli::isCliCommand({"inkctl", "status", "--json"}));
        QVERIFY(Cli::isCliCommand({"inkctl", "nozzle"}));
        QVERIFY(Cli::isCliCommand({"inkctl", "clean"}));
        QVERIFY(Cli::isCliCommand({"inkctl", "testpage"}));

        auto runner = std::make_shared<FakeCommandRunner>();
        runner->handler = [](const QString &program, const QStringList &args, const QByteArray &) {
            CommandResult res;
            res.started = true;
            res.exitCode = 0;
            if (program == "lpstat" && args == QStringList{"-p", "-d"})
                res.stdOut = "printer Epson_L385 is idle.  enabled since Sat 28 Nov 2026\nsystem default destination: Epson_L385\n";
            else if (program == "lp")
                res.stdOut = "request id is Epson_L385-55 (1 file(s))\n";
            return res;
        };

        QCOMPARE(Cli::run({"inkctl", "status", "--json"}, runner), 0);
        QCOMPARE(Cli::run({"inkctl", "nozzle", "-p", "Epson_L385", "--json"}, runner), 0);
        QCOMPARE(Cli::run({"inkctl", "clean", "-p", "Epson_L385", "--json"}, runner), 0);
    }

    void themeFallsBackAndReadsAccent() {
        QTemporaryDir dir;
        Theme fallback(dir.path());
        QCOMPARE(fallback.accent(), QString("#FFD60A"));
        QCOMPARE(fallback.accentForeground(), QString("black"));

        QDir(dir.path()).mkpath("theme");
        writeFile(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\n");
        Theme custom(dir.path());
        QCOMPARE(custom.accent(), QString("#112233"));
        QCOMPARE(custom.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding() {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json");
        const QString command = dir.filePath("hyprctl");
        writeFile(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        writeFile(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        writeFile(response, "{\"int\":8}");
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorLoadsThaiAndEnglishPlurals() {
        QTemporaryDir dir;
        Translator en(dir.path() + "/language", ":/i18n");
        QCOMPARE(en.language(), QString("en"));
        QCOMPARE(en.translate("Main", "%n jobs", nullptr, 1), QString("%n job"));
        QCOMPARE(en.translate("Main", "%n jobs", nullptr, 3), QString("%n jobs"));

        writeFile(dir.path() + "/language", "th\n");
        Translator th(dir.path() + "/language", ":/i18n");
        QCOMPARE(th.language(), QString("th"));
        QCOMPARE(th.translate("Main", "Nozzle Check"), QString("เช็กหัวฉีด"));
        QCOMPARE(th.translate("Main", "Head Cleaning"), QString("ล้างหัวพิมพ์"));
        QCOMPARE(th.translate("Main", "%n jobs", nullptr, 2), QString("%n งาน"));
    }

private:
    static void writeFile(const QString &path, const QByteArray &contents) {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(contents), contents.size());
    }
};

QTEST_MAIN(InkctlTests)
#include "inkctl_tests.moc"
