#include "escp2.h"

namespace Escp2 {

QByteArray exitPacketMode() {
    // 00 00 00 1b 01 @EJL 1284.4\n@EJL     \n 1b 40
    QByteArray out;
    out.reserve(29);
    out.append('\x00');
    out.append('\x00');
    out.append('\x00');
    out.append('\x1b');
    out.append('\x01');
    out.append("@EJL 1284.4\n@EJL     \n");
    out.append('\x1b');
    out.append('\x40');
    return out;
}

QByteArray startRemote() {
    // 1b 40 1b 28 52 08 00 00 REMOTE1
    static const char data[] = {
        '\x1b', '\x40',
        '\x1b', '\x28', '\x52', '\x08', '\x00', '\x00',
        'R', 'E', 'M', 'O', 'T', 'E', '1'
    };
    return QByteArray(data, sizeof(data));
}

QByteArray endRemoteTrailer() {
    // 1b 00 00 00 1b 00 0c 1b 00 1b 00
    static const char data[] = {
        '\x1b', '\x00', '\x00', '\x00',
        '\x1b', '\x00', '\x0c',
        '\x1b', '\x00', '\x1b', '\x00'
    };
    return QByteArray(data, sizeof(data));
}

QByteArray buildRemotePayload(const QByteArray &commands) {
    QByteArray out;
    out.reserve(29 + 15 + commands.size() + 11);
    out.append(exitPacketMode());
    out.append(startRemote());
    out.append(commands);
    out.append(endRemoteTrailer());
    return out;
}

QByteArray nozzleCheckPayload() {
    // VI 02 00 00 00 + NC 02 00 00 10 + NC 02 00 00 00
    static const char commands[] = {
        'V', 'I', '\x02', '\x00', '\x00', '\x00',
        'N', 'C', '\x02', '\x00', '\x00', '\x10',
        'N', 'C', '\x02', '\x00', '\x00', '\x00'
    };
    return buildRemotePayload(QByteArray(commands, sizeof(commands)));
}

QByteArray headCleanPayload() {
    // CH 02 00 00 00
    static const char command[] = {
        'C', 'H', '\x02', '\x00', '\x00', '\x00'
    };
    return buildRemotePayload(QByteArray(command, sizeof(command)));
}

} // namespace Escp2
