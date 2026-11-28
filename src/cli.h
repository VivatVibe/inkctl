#pragma once

#include <QStringList>
#include <memory>

class CommandRunner;

namespace Cli {

// Returns true if argv represents a headless CLI subcommand rather than GUI mode.
bool isCliCommand(const QStringList &args);

// Runs the CLI command and returns process exit code (0 on success, 1 on failure).
int run(const QStringList &args, std::shared_ptr<CommandRunner> runner = nullptr,
        const QString &testPagePath = {});

} // namespace Cli
