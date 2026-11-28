#include "cli.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <cstdio>

#include "backend.h"
#include "cupsrunner.h"

namespace Cli {

namespace {

void printUsage(QTextStream &out) {
    out << "Usage:\n"
        << "  inkctl [open]                               Launch desktop GUI\n"
        << "  inkctl status   [-p|--printer NAME] [--json]\n"
        << "  inkctl nozzle   [-p|--printer NAME] [--json]\n"
        << "  inkctl clean    [-p|--printer NAME] [--json]\n"
        << "  inkctl testpage [-p|--printer NAME] [--json]\n"
        << "  inkctl --help | --version\n";
}

void writeJson(FILE *stream, const QJsonObject &obj) {
    const QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Indented);
    std::fwrite(bytes.constData(), 1, static_cast<size_t>(bytes.size()), stream);
}

} // namespace

bool isCliCommand(const QStringList &args) {
    if (args.size() < 2)
        return false;
    const QString &cmd = args.at(1);
    if (cmd == "open")
        return false;
    return cmd == "status" || cmd == "nozzle" || cmd == "clean" || cmd == "testpage" ||
           cmd == "--help" || cmd == "-h" || cmd == "help" ||
           cmd == "--version" || cmd == "-v" || cmd.startsWith('-');
}

int run(const QStringList &args, std::shared_ptr<CommandRunner> runner,
        const QString &testPagePath) {
    QTextStream out(stdout);
    QTextStream err(stderr);

    const QString cmd = args.size() >= 2 ? args.at(1) : QString();
    if (cmd == "--help" || cmd == "-h" || cmd == "help") {
        printUsage(out);
        return 0;
    }
    if (cmd == "--version" || cmd == "-v") {
        out << "inkctl 0.1.0\n";
        return 0;
    }

    QString printer;
    bool json = false;
    for (int i = 2; i < args.size(); ++i) {
        const QString &arg = args.at(i);
        if (arg == "--json") {
            json = true;
        } else if ((arg == "-p" || arg == "--printer") && i + 1 < args.size()) {
            printer = args.at(++i);
        } else if (arg.startsWith("--printer=")) {
            printer = arg.mid(QStringLiteral("--printer=").size());
        } else if (arg == "--help" || arg == "-h") {
            printUsage(out);
            return 0;
        } else {
            err << "Unknown argument: " << arg << "\n";
            printUsage(err);
            return 1;
        }
    }

    const QString pagePath = testPagePath.isEmpty()
        ? QString::fromLatin1(Backend::kDefaultTestPage)
        : testPagePath;
    Backend backend(runner ? std::move(runner) : std::make_shared<ProcessCommandRunner>(),
                    false, pagePath);

    if (cmd == "status") {
        if (!backend.refreshSync(printer)) {
            if (json) {
                QJsonObject obj;
                obj.insert("ok", false);
                obj.insert("error", backend.noticeDetail());
                writeJson(stderr, obj);
            } else {
                err << "Error: " << backend.noticeDetail() << "\n";
            }
            return 1;
        }
        if (json) {
            writeJson(stdout, backend.statusJson());
        } else {
            out << "Printer: " << backend.selectedPrinter() << " (" << backend.printerState() << ")\n";
            if (!backend.statusText().isEmpty())
                out << "Status:  " << backend.statusText() << "\n";
            out << "Queue:   " << backend.jobCount() << " job(s)\n";
            out << "Web:     " << backend.webUrl() << "\n";
            out << "CUPS:    " << backend.cupsUrl() << "\n";
        }
        return 0;
    }

    if (cmd == "nozzle" || cmd == "clean" || cmd == "testpage") {
        // Resolve default printer if caller did not pass -p.
        if (printer.isEmpty())
            backend.refreshSync();
        const QString target = printer.isEmpty() ? backend.selectedPrinter() : printer;

        ActionResult res;
        if (cmd == "nozzle")
            res = backend.runNozzleCheckSync(target);
        else if (cmd == "clean")
            res = backend.runHeadCleanSync(target);
        else
            res = backend.printTestPageSync(target);

        if (!res.ok) {
            if (json) {
                QJsonObject obj;
                obj.insert("ok", false);
                obj.insert("command", cmd);
                obj.insert("printer", target);
                obj.insert("error", res.error);
                writeJson(stderr, obj);
            } else {
                err << "Error: " << res.error << "\n";
            }
            return 1;
        }

        if (json) {
            QJsonObject obj;
            obj.insert("ok", true);
            obj.insert("command", cmd);
            obj.insert("printer", target);
            if (!res.jobId.isEmpty())
                obj.insert("jobId", res.jobId);
            if (cmd == "clean")
                obj.insert("note", "Wait until the printer Power light stops flashing.");
            writeJson(stdout, obj);
        } else {
            if (cmd == "nozzle")
                out << "Nozzle check sent to " << target;
            else if (cmd == "clean")
                out << "Head cleaning sent to " << target;
            else
                out << "Test page sent to " << target;
            if (!res.jobId.isEmpty())
                out << " (" << res.jobId << ")";
            out << "\n";
            if (cmd == "clean")
                out << "Wait until the Power light on the printer stops flashing.\n";
        }
        return 0;
    }

    err << "Unknown command: " << cmd << "\n";
    printUsage(err);
    return 1;
}

} // namespace Cli
