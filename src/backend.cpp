#include "backend.h"

#include <QDesktopServices>
#include <QFileInfo>
#include <QJsonArray>
#include <QMetaObject>
#include <QRegularExpression>
#include <QThreadPool>
#include <QUrl>
#include <QVariantMap>
#include <QtConcurrent>

#include "escp2.h"

namespace {

bool isQuickOption(const PrintOption &opt) {
    if (opt.key == "PageSize" || opt.key == "MediaType" || opt.key == "Ink" ||
        opt.key == "ColorModel" || opt.key == "Duplex" || opt.key == "InputSlot")
        return true;
    return opt.choices.size() >= 2 && opt.choices.size() <= 16;
}

int optionSortRank(const QString &key) {
    if (key == "PageSize") return 0;
    if (key == "MediaType") return 1;
    if (key == "Ink" || key == "ColorModel") return 2;
    if (key == "Duplex") return 3;
    if (key == "InputSlot") return 4;
    return 10;
}

QString unescapeAvahiName(QString text) {
    static const QRegularExpression oct(R"(\\([0-9]{3}))");
    QString out;
    int last = 0;
    auto it = oct.globalMatch(text);
    while (it.hasNext()) {
        const auto m = it.next();
        out.append(text.mid(last, m.capturedStart() - last));
        bool ok = false;
        const int ch = m.captured(1).toInt(&ok, 10);
        out.append(ok ? QChar(ch) : m.captured(0));
        last = m.capturedEnd();
    }
    out.append(text.mid(last));
    return out;
}

} // namespace

Backend::Backend(std::shared_ptr<CommandRunner> runner, bool asyncMode,
                 const QString &testPagePath, QObject *parent)
    : QObject(parent),
      m_runner(runner ? std::move(runner) : std::make_shared<ProcessCommandRunner>()),
      m_asyncMode(asyncMode),
      m_testPagePath(testPagePath),
      m_alive(std::make_shared<std::atomic<bool>>(true)) {}

Backend::~Backend() {
    m_alive->store(false);
    QThreadPool::globalInstance()->waitForDone(2000);
}

QStringList Backend::printers() const {
    QStringList names;
    names.reserve(m_printers.size());
    for (const auto &p : m_printers)
        names.append(p.name);
    return names;
}

QVariantList Backend::jobs() const {
    QVariantList list;
    for (const auto &job : m_jobs) {
        QVariantMap map;
        map.insert("jobId", job.jobId);
        map.insert("printer", job.printer);
        map.insert("user", job.user);
        map.insert("sizeBytes", job.sizeBytes);
        map.insert("submitted", job.submitted);
        list.append(map);
    }
    return list;
}

QVariantList Backend::options() const {
    QVector<PrintOption> filtered;
    for (const auto &opt : m_options) {
        if (isQuickOption(opt))
            filtered.append(opt);
    }
    std::stable_sort(filtered.begin(), filtered.end(), [](const PrintOption &a, const PrintOption &b) {
        return optionSortRank(a.key) < optionSortRank(b.key);
    });

    QVariantList list;
    for (const auto &opt : filtered) {
        QVariantMap map;
        map.insert("key", opt.key);
        map.insert("displayName", opt.displayName);
        map.insert("current", opt.currentValue);
        map.insert("pending", opt.pendingValue);
        map.insert("choices", opt.choices);
        list.append(map);
    }
    return list;
}

bool Backend::hasUnsavedOptions() const {
    for (const auto &opt : m_options) {
        if (opt.pendingValue != opt.currentValue)
            return true;
    }
    return false;
}

QString Backend::cupsUrl() const {
    const QString target = m_selectedPrinter.isEmpty() ? QString::fromLatin1(kPreferredPrinter) : m_selectedPrinter;
    return QStringLiteral("http://localhost:631/printers/%1").arg(QString::fromUtf8(QUrl::toPercentEncoding(target)));
}

void Backend::setBusy(bool value) {
    if (m_busy == value)
        return;
    m_busy = value;
    emit busyChanged();
}

void Backend::setNotice(const QString &kind, const QString &type, const QString &detail) {
    m_noticeKind = kind;
    m_noticeType = type;
    m_noticeDetail = detail;
    emit noticeChanged();
}

void Backend::clearNotice() {
    if (m_noticeKind.isEmpty() && m_noticeDetail.isEmpty())
        return;
    setNotice({}, {}, {});
}

QString Backend::resolveTargetPrinter(const QString &overridePrinter) const {
    if (!overridePrinter.isEmpty())
        return overridePrinter;
    if (!m_selectedPrinter.isEmpty())
        return m_selectedPrinter;
    if (!m_defaultPrinter.isEmpty())
        return m_defaultPrinter;
    return QString::fromLatin1(kPreferredPrinter);
}

void Backend::parseLpstatPrinters(const QString &output,
                                  QVector<PrinterInfo> &printers,
                                  QString &defaultPrinter) {
    printers.clear();
    defaultPrinter.clear();

    static const QRegularExpression printerRe(R"(^printer\s+(\S+)\s+(.*)$)");
    static const QRegularExpression defaultRe(R"(^system default destination:\s+(\S+))");

    const QStringList lines = output.split('\n');
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty())
            continue;

        const auto dm = defaultRe.match(line);
        if (dm.hasMatch()) {
            defaultPrinter = dm.captured(1);
            continue;
        }

        const auto pm = printerRe.match(line);
        if (pm.hasMatch()) {
            PrinterInfo info;
            info.name = pm.captured(1);
            const QString rest = pm.captured(2).trimmed();
            info.statusText = line;
            if (rest.startsWith("is idle", Qt::CaseInsensitive)) {
                info.state = "idle";
            } else if (rest.startsWith("now printing", Qt::CaseInsensitive)) {
                info.state = "printing";
            } else if (rest.startsWith("disabled", Qt::CaseInsensitive) ||
                       rest.contains("error", Qt::CaseInsensitive) ||
                       rest.contains("stopped", Qt::CaseInsensitive)) {
                info.state = "error";
            } else {
                info.state = "unknown";
            }
            printers.append(info);
        } else if (!printers.isEmpty() && (rawLine.startsWith('\t') || rawLine.startsWith("  "))) {
            // CUPS prints disabled/error reasons on an indented continuation line.
            printers.last().statusText += " — " + line;
            if (printers.last().state == "unknown")
                printers.last().state = "error";
        }
    }
}

QVector<PrintJob> Backend::parseLpstatJobs(const QString &output) {
    QVector<PrintJob> jobs;
    static const QRegularExpression jobRe(R"(^(\S+)\s+(\S+)\s+(\d+)\s+(.*)$)");
    for (const QString &rawLine : output.split('\n')) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty())
            continue;
        const auto m = jobRe.match(line);
        if (!m.hasMatch())
            continue;
        PrintJob job;
        job.jobId = m.captured(1);
        const int dash = job.jobId.lastIndexOf('-');
        job.printer = dash > 0 ? job.jobId.left(dash) : job.jobId;
        job.user = m.captured(2);
        job.sizeBytes = m.captured(3).toLongLong();
        job.submitted = m.captured(4).trimmed();
        jobs.append(job);
    }
    return jobs;
}

QVector<PrintOption> Backend::parseLpoptions(const QString &output) {
    QVector<PrintOption> options;
    static const QRegularExpression optRe(R"(^([^/:]+)(?:/([^:]+))?:\s*(.+)$)");
    for (const QString &rawLine : output.split('\n')) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty())
            continue;
        const auto m = optRe.match(line);
        if (!m.hasMatch())
            continue;

        PrintOption opt;
        opt.key = m.captured(1).trimmed();
        opt.displayName = m.captured(2).trimmed();
        if (opt.displayName.isEmpty())
            opt.displayName = opt.key;

        const QStringList tokens = m.captured(3).split(QRegularExpression(R"(\s+)"), Qt::SkipEmptyParts);
        for (const QString &tok : tokens) {
            if (tok.startsWith('*')) {
                const QString value = tok.mid(1);
                opt.currentValue = value;
                opt.pendingValue = value;
                opt.choices.append(value);
            } else {
                opt.choices.append(tok);
            }
        }
        if (opt.currentValue.isEmpty() && !opt.choices.isEmpty()) {
            opt.currentValue = opt.choices.first();
            opt.pendingValue = opt.choices.first();
        }
        if (!opt.choices.isEmpty())
            options.append(opt);
    }
    return options;
}

QString Backend::parseAvahiWebUrl(const QString &output, const QString &printerName) {
    QStringList tokens;
    QString normalized = printerName.toLower();
    normalized.replace('_', ' ');
    normalized.replace('-', ' ');
    for (const QString &tok : normalized.split(' ', Qt::SkipEmptyParts)) {
        if (tok.size() >= 2)
            tokens.append(tok);
    }

    int bestScore = -1;
    QString bestUrl;

    for (const QString &rawLine : output.split('\n')) {
        const QString line = rawLine.trimmed();
        if (!line.startsWith("=;"))
            continue;
        const QStringList fields = line.split(';');
        if (fields.size() < 9)
            continue;

        const QString proto = fields[2];
        const QString serviceName = unescapeAvahiName(fields[3]).toLower();
        const QString host = fields[6].trimmed();
        const int port = fields[8].toInt();
        if (host.isEmpty())
            continue;

        int score = 0;
        for (const QString &tok : tokens) {
            if (serviceName.contains(tok))
                score += 10;
        }
        if (serviceName.contains("epson"))
            score += 5;
        if (score == 0)
            continue;
        if (proto == "IPv4")
            score += 2;

        if (score > bestScore) {
            bestScore = score;
            const QString scheme = (port == 443) ? "https" : "http";
            if (port <= 0 || (scheme == "http" && port == 80) || (scheme == "https" && port == 443))
                bestUrl = QStringLiteral("%1://%2/").arg(scheme, host);
            else
                bestUrl = QStringLiteral("%1://%2:%3/").arg(scheme, host).arg(port);
        }
    }

    return bestUrl;
}

QString Backend::parseLpJobId(const QString &output) {
    static const QRegularExpression re(R"(request id is\s+(\S+))");
    const auto m = re.match(output);
    return m.hasMatch() ? m.captured(1) : QString();
}

Backend::RefreshSnapshot Backend::fetchSnapshot(const std::shared_ptr<CommandRunner> &runner,
                                                const QString &currentSelection) {
    RefreshSnapshot snap;

    const auto statRes = runner->run("lpstat", {"-p", "-d"}, {}, 5000);
    if (!statRes.started) {
        snap.error = statRes.errorString.isEmpty()
            ? QStringLiteral("CUPS lpstat command is not available.")
            : statRes.errorString;
        return snap;
    }

    parseLpstatPrinters(QString::fromUtf8(statRes.stdOut), snap.printers, snap.defaultPrinter);
    if (!statRes.ok() && snap.printers.isEmpty()) {
        const QString err = QString::fromUtf8(statRes.stdErr).trimmed();
        // "No destinations added" is not a tool crash; show empty list cleanly.
        if (!err.contains("No destinations", Qt::CaseInsensitive)) {
            snap.error = err.isEmpty() ? statRes.errorString : err;
            return snap;
        }
    }

    auto hasPrinter = [&](const QString &name) {
        for (const auto &p : snap.printers) {
            if (p.name == name)
                return true;
        }
        return false;
    };

    if (!currentSelection.isEmpty() && hasPrinter(currentSelection)) {
        snap.selectedPrinter = currentSelection;
    } else if (hasPrinter(QString::fromLatin1(kPreferredPrinter))) {
        snap.selectedPrinter = QString::fromLatin1(kPreferredPrinter);
    } else if (!snap.defaultPrinter.isEmpty() && hasPrinter(snap.defaultPrinter)) {
        snap.selectedPrinter = snap.defaultPrinter;
    } else if (!snap.printers.isEmpty()) {
        snap.selectedPrinter = snap.printers.first().name;
    } else {
        snap.selectedPrinter = currentSelection;
    }

    const auto jobsRes = runner->run("lpstat", {"-o"}, {}, 5000);
    if (jobsRes.started) {
        snap.allJobs = parseLpstatJobs(QString::fromUtf8(jobsRes.stdOut));
    }

    if (!snap.selectedPrinter.isEmpty()) {
        const auto optRes = runner->run("lpoptions", {"-p", snap.selectedPrinter, "-l"}, {}, 5000);
        if (optRes.ok()) {
            snap.options = parseLpoptions(QString::fromUtf8(optRes.stdOut));
        }
    }

    const auto avahiRes = runner->run("avahi-browse", {"-t", "-r", "-p", "_http._tcp"}, {}, 4000);
    if (avahiRes.ok()) {
        snap.webUrl = parseAvahiWebUrl(QString::fromUtf8(avahiRes.stdOut), snap.selectedPrinter);
    }
    if (snap.webUrl.isEmpty()) {
        snap.webUrl = QString::fromLatin1(kFallbackWebUrl);
    }

    snap.ok = true;
    return snap;
}

void Backend::applySnapshot(const RefreshSnapshot &snap) {
    if (!snap.ok) {
        setNotice("error", "error", snap.error);
        return;
    }

    m_printers = snap.printers;
    m_defaultPrinter = snap.defaultPrinter;
    m_selectedPrinter = snap.selectedPrinter;
    m_webUrl = snap.webUrl;

    m_printerState = "unknown";
    m_statusText.clear();
    for (const auto &p : m_printers) {
        if (p.name == m_selectedPrinter) {
            m_printerState = p.state;
            m_statusText = p.statusText;
            break;
        }
    }

    m_jobs.clear();
    for (const auto &job : snap.allJobs) {
        if (m_selectedPrinter.isEmpty() || job.printer == m_selectedPrinter)
            m_jobs.append(job);
    }

    m_options = snap.options;

    emit stateChanged();
    emit optionsChanged();
}

bool Backend::refreshSync(const QString &preferredPrinter) {
    const QString target = preferredPrinter.isEmpty() ? m_selectedPrinter : preferredPrinter;
    const auto snap = fetchSnapshot(m_runner, target);
    applySnapshot(snap);
    return snap.ok;
}

void Backend::refresh() {
    if (!m_asyncMode) {
        refreshSync();
        return;
    }
    if (m_busy)
        return;
    setBusy(true);
    const auto runner = m_runner;
    const QString current = m_selectedPrinter;
    const auto alive = m_alive;
    (void)QtConcurrent::run([this, runner, current, alive]() {
        const auto snap = fetchSnapshot(runner, current);
        if (!alive->load())
            return;
        QMetaObject::invokeMethod(this, [this, snap, alive]() {
            if (!alive->load())
                return;
            applySnapshot(snap);
            setBusy(false);
        }, Qt::QueuedConnection);
    });
}

void Backend::selectPrinter(const QString &name) {
    if (name.isEmpty() || name == m_selectedPrinter)
        return;
    m_selectedPrinter = name;
    emit stateChanged();
    refresh();
}

ActionResult Backend::runNozzleCheckSync(const QString &printer) {
    ActionResult res;
    const QString target = resolveTargetPrinter(printer);
    if (target.isEmpty()) {
        res.error = QStringLiteral("No printer selected.");
        return res;
    }
    const auto cmd = m_runner->run("lp", {"-d", target, "-o", "raw"}, Escp2::nozzleCheckPayload(), 10000);
    if (!cmd.ok()) {
        res.error = cmd.errorString.isEmpty() ? QStringLiteral("Failed to send nozzle check command.") : cmd.errorString;
        return res;
    }
    res.ok = true;
    res.jobId = parseLpJobId(QString::fromUtf8(cmd.stdOut));
    return res;
}

ActionResult Backend::runHeadCleanSync(const QString &printer) {
    ActionResult res;
    const QString target = resolveTargetPrinter(printer);
    if (target.isEmpty()) {
        res.error = QStringLiteral("No printer selected.");
        return res;
    }
    const auto cmd = m_runner->run("lp", {"-d", target, "-o", "raw"}, Escp2::headCleanPayload(), 10000);
    if (!cmd.ok()) {
        res.error = cmd.errorString.isEmpty() ? QStringLiteral("Failed to send head cleaning command.") : cmd.errorString;
        return res;
    }
    res.ok = true;
    res.jobId = parseLpJobId(QString::fromUtf8(cmd.stdOut));
    return res;
}

ActionResult Backend::printTestPageSync(const QString &printer) {
    ActionResult res;
    const QString target = resolveTargetPrinter(printer);
    if (target.isEmpty()) {
        res.error = QStringLiteral("No printer selected.");
        return res;
    }
    if (!QFileInfo::exists(m_testPagePath)) {
        res.error = QStringLiteral("Test page file not found: %1").arg(m_testPagePath);
        return res;
    }
    const auto cmd = m_runner->run("lp", {"-d", target, m_testPagePath}, {}, 10000);
    if (!cmd.ok()) {
        res.error = cmd.errorString.isEmpty() ? QStringLiteral("Failed to print test page.") : cmd.errorString;
        return res;
    }
    res.ok = true;
    res.jobId = parseLpJobId(QString::fromUtf8(cmd.stdOut));
    return res;
}

ActionResult Backend::cancelJobSync(const QString &jobId) {
    ActionResult res;
    if (jobId.isEmpty()) {
        res.error = QStringLiteral("No job ID specified.");
        return res;
    }
    const auto cmd = m_runner->run("cancel", {jobId}, {}, 5000);
    if (!cmd.ok()) {
        res.error = cmd.errorString.isEmpty() ? QStringLiteral("Failed to cancel job.") : cmd.errorString;
        return res;
    }
    res.ok = true;
    res.jobId = jobId;
    return res;
}

ActionResult Backend::saveOptionsSync() {
    ActionResult res;
    const QString target = resolveTargetPrinter({});
    if (target.isEmpty()) {
        res.error = QStringLiteral("No printer selected.");
        return res;
    }

    QStringList args{"-p", target};
    int changed = 0;
    for (const auto &opt : m_options) {
        if (opt.pendingValue != opt.currentValue) {
            args << "-o" << QStringLiteral("%1=%2").arg(opt.key, opt.pendingValue);
            ++changed;
        }
    }
    if (changed == 0) {
        res.ok = true;
        return res;
    }

    const auto cmd = m_runner->run("lpoptions", args, {}, 5000);
    if (!cmd.ok()) {
        res.error = cmd.errorString.isEmpty() ? QStringLiteral("Failed to save print defaults.") : cmd.errorString;
        return res;
    }

    for (auto &opt : m_options)
        opt.currentValue = opt.pendingValue;
    emit optionsChanged();

    res.ok = true;
    return res;
}

void Backend::runNozzleCheck() {
    const QString target = resolveTargetPrinter({});
    if (!m_asyncMode) {
        const auto res = runNozzleCheckSync(target);
        if (res.ok) {
            setNotice("nozzle_sent", "success", res.jobId);
            refreshSync();
        } else {
            setNotice("error", "error", res.error);
        }
        return;
    }
    if (m_busy)
        return;
    setBusy(true);
    const auto runner = m_runner;
    const auto alive = m_alive;
    (void)QtConcurrent::run([this, runner, target, alive]() {
        const auto cmd = runner->run("lp", {"-d", target, "-o", "raw"}, Escp2::nozzleCheckPayload(), 10000);
        RefreshSnapshot snap;
        if (cmd.ok())
            snap = fetchSnapshot(runner, target);
        if (!alive->load())
            return;
        QMetaObject::invokeMethod(this, [this, cmd, snap, alive]() {
            if (!alive->load())
                return;
            if (cmd.ok()) {
                applySnapshot(snap);
                setNotice("nozzle_sent", "success", parseLpJobId(QString::fromUtf8(cmd.stdOut)));
            } else {
                setNotice("error", "error", cmd.errorString);
            }
            setBusy(false);
        }, Qt::QueuedConnection);
    });
}

void Backend::runHeadClean() {
    const QString target = resolveTargetPrinter({});
    if (!m_asyncMode) {
        const auto res = runHeadCleanSync(target);
        if (res.ok) {
            setNotice("clean_sent", "warning", res.jobId);
            refreshSync();
        } else {
            setNotice("error", "error", res.error);
        }
        return;
    }
    if (m_busy)
        return;
    setBusy(true);
    const auto runner = m_runner;
    const auto alive = m_alive;
    (void)QtConcurrent::run([this, runner, target, alive]() {
        const auto cmd = runner->run("lp", {"-d", target, "-o", "raw"}, Escp2::headCleanPayload(), 10000);
        RefreshSnapshot snap;
        if (cmd.ok())
            snap = fetchSnapshot(runner, target);
        if (!alive->load())
            return;
        QMetaObject::invokeMethod(this, [this, cmd, snap, alive]() {
            if (!alive->load())
                return;
            if (cmd.ok()) {
                applySnapshot(snap);
                setNotice("clean_sent", "warning", parseLpJobId(QString::fromUtf8(cmd.stdOut)));
            } else {
                setNotice("error", "error", cmd.errorString);
            }
            setBusy(false);
        }, Qt::QueuedConnection);
    });
}

void Backend::printTestPage() {
    const QString target = resolveTargetPrinter({});
    if (!QFileInfo::exists(m_testPagePath)) {
        setNotice("error", "error", QStringLiteral("Test page file not found: %1").arg(m_testPagePath));
        return;
    }
    if (!m_asyncMode) {
        const auto res = printTestPageSync(target);
        if (res.ok) {
            setNotice("testpage_sent", "success", res.jobId);
            refreshSync();
        } else {
            setNotice("error", "error", res.error);
        }
        return;
    }
    if (m_busy)
        return;
    setBusy(true);
    const auto runner = m_runner;
    const QString path = m_testPagePath;
    const auto alive = m_alive;
    (void)QtConcurrent::run([this, runner, target, path, alive]() {
        const auto cmd = runner->run("lp", {"-d", target, path}, {}, 10000);
        RefreshSnapshot snap;
        if (cmd.ok())
            snap = fetchSnapshot(runner, target);
        if (!alive->load())
            return;
        QMetaObject::invokeMethod(this, [this, cmd, snap, alive]() {
            if (!alive->load())
                return;
            if (cmd.ok()) {
                applySnapshot(snap);
                setNotice("testpage_sent", "success", parseLpJobId(QString::fromUtf8(cmd.stdOut)));
            } else {
                setNotice("error", "error", cmd.errorString);
            }
            setBusy(false);
        }, Qt::QueuedConnection);
    });
}

void Backend::cancelJob(const QString &jobId) {
    if (jobId.isEmpty())
        return;
    if (!m_asyncMode) {
        const auto res = cancelJobSync(jobId);
        if (res.ok) {
            setNotice("job_cancelled", "info", jobId);
            refreshSync();
        } else {
            setNotice("error", "error", res.error);
        }
        return;
    }
    if (m_busy)
        return;
    setBusy(true);
    const auto runner = m_runner;
    const QString target = m_selectedPrinter;
    const auto alive = m_alive;
    (void)QtConcurrent::run([this, runner, jobId, target, alive]() {
        const auto cmd = runner->run("cancel", {jobId}, {}, 5000);
        RefreshSnapshot snap;
        if (cmd.ok())
            snap = fetchSnapshot(runner, target);
        if (!alive->load())
            return;
        QMetaObject::invokeMethod(this, [this, cmd, snap, jobId, alive]() {
            if (!alive->load())
                return;
            if (cmd.ok()) {
                applySnapshot(snap);
                setNotice("job_cancelled", "info", jobId);
            } else {
                setNotice("error", "error", cmd.errorString);
            }
            setBusy(false);
        }, Qt::QueuedConnection);
    });
}

void Backend::setOptionValue(const QString &key, const QString &value) {
    bool changed = false;
    for (auto &opt : m_options) {
        if (opt.key == key && opt.pendingValue != value) {
            opt.pendingValue = value;
            changed = true;
            break;
        }
    }
    if (changed)
        emit optionsChanged();
}

void Backend::resetPendingOptions() {
    bool changed = false;
    for (auto &opt : m_options) {
        if (opt.pendingValue != opt.currentValue) {
            opt.pendingValue = opt.currentValue;
            changed = true;
        }
    }
    if (changed)
        emit optionsChanged();
}

void Backend::saveOptions() {
    if (!hasUnsavedOptions())
        return;
    if (!m_asyncMode) {
        const auto res = saveOptionsSync();
        if (res.ok)
            setNotice("options_saved", "success", m_selectedPrinter);
        else
            setNotice("error", "error", res.error);
        return;
    }
    if (m_busy)
        return;

    const QString target = resolveTargetPrinter({});
    QStringList args{"-p", target};
    for (const auto &opt : m_options) {
        if (opt.pendingValue != opt.currentValue)
            args << "-o" << QStringLiteral("%1=%2").arg(opt.key, opt.pendingValue);
    }

    setBusy(true);
    const auto runner = m_runner;
    const auto alive = m_alive;
    (void)QtConcurrent::run([this, runner, target, args, alive]() {
        const auto cmd = runner->run("lpoptions", args, {}, 5000);
        RefreshSnapshot snap;
        if (cmd.ok())
            snap = fetchSnapshot(runner, target);
        if (!alive->load())
            return;
        QMetaObject::invokeMethod(this, [this, cmd, snap, target, alive]() {
            if (!alive->load())
                return;
            if (cmd.ok()) {
                applySnapshot(snap);
                setNotice("options_saved", "success", target);
            } else {
                setNotice("error", "error", cmd.errorString);
            }
            setBusy(false);
        }, Qt::QueuedConnection);
    });
}

void Backend::openWebConfig() {
    QDesktopServices::openUrl(QUrl(m_webUrl));
}

void Backend::openCupsAdmin() {
    QDesktopServices::openUrl(QUrl(cupsUrl()));
}

QJsonObject Backend::statusJson() const {
    QJsonObject root;
    root.insert("printer", m_selectedPrinter);
    root.insert("defaultPrinter", m_defaultPrinter);
    root.insert("state", m_printerState);
    root.insert("statusText", m_statusText);
    root.insert("webUrl", m_webUrl);
    root.insert("cupsUrl", cupsUrl());

    QJsonArray printersArr;
    for (const auto &p : m_printers) {
        QJsonObject po;
        po.insert("name", p.name);
        po.insert("state", p.state);
        po.insert("statusText", p.statusText);
        printersArr.append(po);
    }
    root.insert("printers", printersArr);

    QJsonArray jobsArr;
    for (const auto &j : m_jobs) {
        QJsonObject jo;
        jo.insert("jobId", j.jobId);
        jo.insert("printer", j.printer);
        jo.insert("user", j.user);
        jo.insert("sizeBytes", j.sizeBytes);
        jo.insert("submitted", j.submitted);
        jobsArr.append(jo);
    }
    root.insert("jobs", jobsArr);

    QJsonArray optsArr;
    for (const auto &opt : m_options) {
        if (!isQuickOption(opt))
            continue;
        QJsonObject oo;
        oo.insert("key", opt.key);
        oo.insert("displayName", opt.displayName);
        oo.insert("value", opt.currentValue);
        QJsonArray ch;
        for (const QString &c : opt.choices)
            ch.append(c);
        oo.insert("choices", ch);
        optsArr.append(oo);
    }
    root.insert("options", optsArr);
    return root;
}
