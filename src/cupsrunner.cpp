#include "cupsrunner.h"

#include <QProcess>
#include <QProcessEnvironment>

CommandResult ProcessCommandRunner::run(const QString &program, const QStringList &args,
                                        const QByteArray &stdIn, int timeoutMs) {
    CommandResult result;
    QProcess process;

    // Force C locale so lpstat and lpoptions output stays parseable regardless
    // of the desktop's active language setting.
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", "C");
    env.insert("LANG", "C");
    process.setProcessEnvironment(env);

    process.start(program, args);
    if (!process.waitForStarted(3000)) {
        result.errorString = process.errorString();
        return result;
    }

    result.started = true;
    if (!stdIn.isEmpty()) {
        process.write(stdIn);
    }
    process.closeWriteChannel();

    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        process.waitForFinished(1000);
        result.errorString = QStringLiteral("Timed out waiting for %1").arg(program);
        return result;
    }

    result.exitCode = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
    result.stdOut = process.readAllStandardOutput();
    result.stdErr = process.readAllStandardError();
    if (!result.ok()) {
        const QString err = QString::fromUtf8(result.stdErr).trimmed();
        result.errorString = err.isEmpty() ? process.errorString() : err;
    }
    return result;
}
