#pragma once

#include <QByteArray>

// ESC/P2 REMOTE1 raw maintenance payloads compatible with Epson inkjet printers
// (matching Gutenprint escputil sequences over CUPS raw queues).
namespace Escp2 {

QByteArray exitPacketMode();
QByteArray startRemote();
QByteArray endRemoteTrailer();

QByteArray buildRemotePayload(const QByteArray &commands);
QByteArray nozzleCheckPayload();
QByteArray headCleanPayload();

} // namespace Escp2
