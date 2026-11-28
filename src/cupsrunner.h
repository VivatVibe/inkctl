#pragma once

#include <QByteArray>
#include <QString>
#include <QStringList>

struct CommandResult {
    bool started = false;
    int exitCode = -1;
    QByteArray stdOut;
    QByteArray stdErr;
    QString errorString;

    bool ok() const { return started && exitCode == 0; }
};

// Abstraction over external CUPS and Avahi commands so unit tests can inject
// fake outputs and inspect raw payloads without ever talking to a real printer.
class CommandRunner {
public:
    virtual ~CommandRunner() = default;
    virtual CommandResult run(const QString &program, const QStringList &args,
                              const QByteArray &stdIn = {}, int timeoutMs = 10000) = 0;
};

class ProcessCommandRunner : public CommandRunner {
public:
    CommandResult run(const QString &program, const QStringList &args,
                      const QByteArray &stdIn = {}, int timeoutMs = 10000) override;
};
