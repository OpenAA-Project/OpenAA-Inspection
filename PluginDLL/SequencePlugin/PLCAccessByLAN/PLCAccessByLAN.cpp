/*
 * PLCAccessByLAN - Cross-platform Qt LAN PLC Communication Sequence DLL Plugin
 *
 * Supported PLCs (all via QTcpSocket over LAN, non-Modbus):
 *   1. Mitsubishi Electric (Q / iQ-R / iQ-F / L) : MC Protocol (QnA-3E Binary)
 *   2. OMRON (CJ / CS / CP / NJ / NX)            : FINS/TCP
 *   3. Keyence (KV series)                       : Upper Link (ASCII) & MC 3E Compatible
 *   4. Siemens (S7-300 / 400 / 1200 / 1500)      : S7comm (ISO-on-TCP / RFC1006)
 *   5. Yaskawa Electric (MP2000 / MP3000 / 218IF): Extended MEMOBUS (218 Header) & MC 3E Compatible
 */

#include "XSeqDLLGlobal.h"
#include "PLCAccessByLAN.h"

#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QSettings>
#include <QStringList>
#include <QTcpSocket>

#include <algorithm>
#include <cstdio>
#include <cstring>

// ============================================================================
// Byte-order / alignment-safe helpers (safe on ARM/Raspberry Pi & x86_64)
// ============================================================================
namespace {

inline void appendU16LE(QByteArray &buf, quint16 v)
{
    buf.append(static_cast<char>(v & 0xFF));
    buf.append(static_cast<char>((v >> 8) & 0xFF));
}

inline void appendU24LE(QByteArray &buf, quint32 v)
{
    buf.append(static_cast<char>(v & 0xFF));
    buf.append(static_cast<char>((v >> 8) & 0xFF));
    buf.append(static_cast<char>((v >> 16) & 0xFF));
}

inline void appendU16BE(QByteArray &buf, quint16 v)
{
    buf.append(static_cast<char>((v >> 8) & 0xFF));
    buf.append(static_cast<char>(v & 0xFF));
}

inline void appendU24BE(QByteArray &buf, quint32 v)
{
    buf.append(static_cast<char>((v >> 16) & 0xFF));
    buf.append(static_cast<char>((v >> 8) & 0xFF));
    buf.append(static_cast<char>(v & 0xFF));
}

inline void appendU32BE(QByteArray &buf, quint32 v)
{
    buf.append(static_cast<char>((v >> 24) & 0xFF));
    buf.append(static_cast<char>((v >> 16) & 0xFF));
    buf.append(static_cast<char>((v >> 8) & 0xFF));
    buf.append(static_cast<char>(v & 0xFF));
}

inline quint16 readU16LE(const QByteArray &buf, int offset)
{
    const quint16 lo = static_cast<quint8>(buf[offset]);
    const quint16 hi = static_cast<quint8>(buf[offset + 1]);
    return static_cast<quint16>(lo | (hi << 8));
}

inline quint16 readU16BE(const QByteArray &buf, int offset)
{
    const quint16 hi = static_cast<quint8>(buf[offset]);
    const quint16 lo = static_cast<quint8>(buf[offset + 1]);
    return static_cast<quint16>((hi << 8) | lo);
}

inline quint32 readU32BE(const QByteArray &buf, int offset)
{
    const quint32 b0 = static_cast<quint8>(buf[offset]);
    const quint32 b1 = static_cast<quint8>(buf[offset + 1]);
    const quint32 b2 = static_cast<quint8>(buf[offset + 2]);
    const quint32 b3 = static_cast<quint8>(buf[offset + 3]);
    return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
}

inline bool isAllDigits(const QString &s, int base)
{
    if (s.isEmpty()) {
        return false;
    }
    for (QChar ch : s) {
        const bool dec = (ch >= QLatin1Char('0') && ch <= QLatin1Char('9'));
        const bool hex = dec || (ch >= QLatin1Char('A') && ch <= QLatin1Char('F'))
                             || (ch >= QLatin1Char('a') && ch <= QLatin1Char('f'));
        if ((base == 10 && !dec) || (base == 16 && !hex)) {
            return false;
        }
    }
    return true;
}

// ============================================================================
// Socket synchronous I/O helpers (called strictly inside WorkerThread::run)
// ============================================================================
bool writeAll(QTcpSocket &sock, const QByteArray &data, int timeoutMs, QString &err)
{
    if (sock.state() != QAbstractSocket::ConnectedState) {
        err = QStringLiteral("Socket is not connected.");
        return false;
    }

    qint64 totalWritten = 0;
    QElapsedTimer timer;
    timer.start();

    while (totalWritten < data.size()) {
        const qint64 n = sock.write(data.constData() + totalWritten, data.size() - totalWritten);
        if (n < 0) {
            err = QStringLiteral("Socket write error: %1").arg(sock.errorString());
            return false;
        }
        totalWritten += n;

        while (sock.bytesToWrite() > 0) {
            const int rem = timeoutMs - static_cast<int>(timer.elapsed());
            if (rem <= 0) {
                err = QStringLiteral("Socket write timeout.");
                return false;
            }
            if (!sock.waitForBytesWritten(rem)) {
                err = QStringLiteral("Socket write failed: %1").arg(sock.errorString());
                return false;
            }
        }
    }
    return true;
}

bool readExact(QTcpSocket &sock, int size, QByteArray &out, int timeoutMs, QString &err)
{
    out.clear();
    out.reserve(size);

    QElapsedTimer timer;
    timer.start();

    while (out.size() < size) {
        if (sock.bytesAvailable() > 0) {
            const int need = size - out.size();
            const QByteArray chunk = sock.read(need);
            if (!chunk.isEmpty()) {
                out.append(chunk);
                continue;
            }
        }

        if (sock.state() != QAbstractSocket::ConnectedState) {
            err = QStringLiteral("Connection closed by PLC while reading.");
            return false;
        }

        const int rem = timeoutMs - static_cast<int>(timer.elapsed());
        if (rem <= 0) {
            err = QStringLiteral("Response timeout (expected %1 bytes, received %2 bytes).")
                      .arg(size)
                      .arg(out.size());
            return false;
        }

        if (!sock.waitForReadyRead(rem)) {
            if (sock.bytesAvailable() > 0) {
                continue;
            }
            err = QStringLiteral("Socket read timeout/error: %1").arg(sock.errorString());
            return false;
        }
    }
    return true;
}

bool readUntilCRLF(QTcpSocket &sock, QByteArray &out, int timeoutMs, QString &err)
{
    out.clear();
    QElapsedTimer timer;
    timer.start();

    while (true) {
        if (sock.bytesAvailable() > 0) {
            out.append(sock.readAll());
            const int idx = out.indexOf("\r\n");
            if (idx >= 0) {
                out = out.left(idx);
                return true;
            }
            // Fallback for CR-only terminator
            const int crIdx = out.indexOf('\r');
            if (crIdx >= 0 && crIdx + 1 < out.size()) {
                out = out.left(crIdx);
                return true;
            }
            if (out.size() > 65536) {
                err = QStringLiteral("ASCII response exceeded buffer limit.");
                return false;
            }
        }

        if (sock.state() != QAbstractSocket::ConnectedState) {
            if (!out.isEmpty()) {
                while (out.endsWith('\n') || out.endsWith('\r')) {
                    out.chop(1);
                }
                return true;
            }
            err = QStringLiteral("Connection closed by PLC while reading ASCII line.");
            return false;
        }

        const int rem = timeoutMs - static_cast<int>(timer.elapsed());
        if (rem <= 0) {
            if (out.endsWith('\r')) {
                out.chop(1);
                return true;
            }
            err = QStringLiteral("ASCII response timeout.");
            return false;
        }

        if (!sock.waitForReadyRead(rem)) {
            if (sock.bytesAvailable() > 0) {
                continue;
            }
            err = QStringLiteral("Socket read timeout/error: %1").arg(sock.errorString());
            return false;
        }
    }
}

void drainSocket(QTcpSocket &sock)
{
    if (sock.bytesAvailable() > 0) {
        sock.readAll();
    }
}

// ============================================================================
// Protocol 1: Mitsubishi MC Protocol (QnA-3E Binary)
// Also used for KeyenceMC and YaskawaMC
// ============================================================================
struct McDevice {
    quint8  code = 0;
    quint32 address = 0;
};

bool parseMcDevice(const QString &deviceStr, McDevice &out, QString &err)
{
    const QString s = deviceStr.trimmed().toUpper();
    int split = 0;
    while (split < s.size() && s[split].isLetter()) {
        ++split;
    }
    if (split == 0 || split >= s.size()) {
        err = QStringLiteral("Invalid MC device format: %1").arg(deviceStr);
        return false;
    }

    const QString prefix = s.left(split);
    const QString numPart = s.mid(split);
    int base = 10;

    if      (prefix == QLatin1String("D"))  { out.code = 0xA8; }
    else if (prefix == QLatin1String("SD")) { out.code = 0xA9; }
    else if (prefix == QLatin1String("M"))  { out.code = 0x90; }
    else if (prefix == QLatin1String("SM")) { out.code = 0x91; }
    else if (prefix == QLatin1String("L"))  { out.code = 0x92; }
    else if (prefix == QLatin1String("F"))  { out.code = 0x93; }
    else if (prefix == QLatin1String("V"))  { out.code = 0x94; }
    else if (prefix == QLatin1String("R"))  { out.code = 0xAF; }
    else if (prefix == QLatin1String("ZR")) { out.code = 0xB0; }
    else if (prefix == QLatin1String("TC")) { out.code = 0xC0; }
    else if (prefix == QLatin1String("TS")) { out.code = 0xC1; }
    else if (prefix == QLatin1String("TN")) { out.code = 0xC2; }
    else if (prefix == QLatin1String("CC")) { out.code = 0xC3; }
    else if (prefix == QLatin1String("CS")) { out.code = 0xC4; }
    else if (prefix == QLatin1String("CN")) { out.code = 0xC5; }
    else if (prefix == QLatin1String("Z"))  { out.code = 0xCC; }
    else if (prefix == QLatin1String("X"))  { out.code = 0x9C; base = 16; }
    else if (prefix == QLatin1String("Y"))  { out.code = 0x9D; base = 16; }
    else if (prefix == QLatin1String("B"))  { out.code = 0xA0; base = 16; }
    else if (prefix == QLatin1String("SB")) { out.code = 0xA1; base = 16; }
    else if (prefix == QLatin1String("W"))  { out.code = 0xB4; base = 16; }
    else if (prefix == QLatin1String("SW")) { out.code = 0xB5; base = 16; }
    else {
        err = QStringLiteral("Unsupported MC device prefix: %1").arg(prefix);
        return false;
    }

    if (!isAllDigits(numPart, base)) {
        err = QStringLiteral("Invalid MC device address: %1").arg(deviceStr);
        return false;
    }

    bool ok = false;
    const quint32 addr = numPart.toUInt(&ok, base);
    if (!ok || addr > 0xFFFFFFu) {
        err = QStringLiteral("MC device address out of 24-bit range: %1").arg(deviceStr);
        return false;
    }

    out.address = addr;
    return true;
}

bool mcTransact(QTcpSocket &sock,
                const PLCConfig &cfg,
                quint16 command,
                quint16 subCommand,
                const McDevice &dev,
                quint16 count,
                const QByteArray &payload,
                QByteArray &respPayload,
                int &errCode,
                QString &err)
{
    const quint16 monTimer = static_cast<quint16>(
        std::clamp(cfg.ioTimeoutMs / 250, 1, 0xFFFF));

    QByteArray body;
    body.reserve(12 + payload.size());
    appendU16LE(body, monTimer);
    appendU16LE(body, command);
    appendU16LE(body, subCommand);
    appendU24LE(body, dev.address);
    body.append(static_cast<char>(dev.code));
    appendU16LE(body, count);
    body.append(payload);

    QByteArray frame;
    frame.reserve(9 + body.size());
    frame.append(static_cast<char>(0x50));
    frame.append(static_cast<char>(0x00));
    frame.append(static_cast<char>(cfg.mcNetworkNo));
    frame.append(static_cast<char>(cfg.mcPcNo));
    appendU16LE(frame, cfg.mcIoNo);
    frame.append(static_cast<char>(cfg.mcStationNo));
    appendU16LE(frame, static_cast<quint16>(body.size()));
    frame.append(body);

    drainSocket(sock);
    if (!writeAll(sock, frame, cfg.ioTimeoutMs, err)) {
        errCode = -10;
        return false;
    }

    QByteArray hdr;
    if (!readExact(sock, 9, hdr, cfg.ioTimeoutMs, err)) {
        errCode = -11;
        return false;
    }

    if (static_cast<quint8>(hdr[0]) != 0xD0 || static_cast<quint8>(hdr[1]) != 0x00) {
        errCode = -12;
        err = QStringLiteral("Invalid MC 3E response subheader: 0x%1%2")
                  .arg(static_cast<quint8>(hdr[0]), 2, 16, QLatin1Char('0'))
                  .arg(static_cast<quint8>(hdr[1]), 2, 16, QLatin1Char('0'));
        return false;
    }

    const quint16 respLen = readU16LE(hdr, 7);
    if (respLen < 2) {
        errCode = -13;
        err = QStringLiteral("Invalid MC 3E response length: %1").arg(respLen);
        return false;
    }

    QByteArray respBody;
    if (!readExact(sock, respLen, respBody, cfg.ioTimeoutMs, err)) {
        errCode = -14;
        return false;
    }

    const quint16 endCode = readU16LE(respBody, 0);
    if (endCode != 0x0000) {
        errCode = static_cast<int>(endCode);
        err = QStringLiteral("MC protocol PLC error: 0x%1")
                  .arg(QString::number(endCode, 16).toUpper().rightJustified(4, QLatin1Char('0')));
        return false;
    }

    respPayload = respBody.mid(2);
    return true;
}

bool mcReadWords(QTcpSocket &sock, const PLCConfig &cfg,
                 const QString &device, quint16 count,
                 QVector<quint16> &out, int &errCode, QString &err)
{
    if (count == 0 || count > 960) {
        errCode = -2;
        err = QStringLiteral("MC word read count out of range (1-960).");
        return false;
    }
    McDevice dev;
    if (!parseMcDevice(device, dev, err)) {
        errCode = -3;
        return false;
    }
    QByteArray payload;
    if (!mcTransact(sock, cfg, 0x0401, 0x0000, dev, count, {}, payload, errCode, err)) {
        return false;
    }
    if (payload.size() < count * 2) {
        errCode = -15;
        err = QStringLiteral("MC word response payload too short.");
        return false;
    }
    out.clear();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        out.append(readU16LE(payload, i * 2));
    }
    return true;
}

bool mcWriteWords(QTcpSocket &sock, const PLCConfig &cfg,
                  const QString &device, const QVector<quint16> &values,
                  int &errCode, QString &err)
{
    if (values.isEmpty() || values.size() > 960) {
        errCode = -2;
        err = QStringLiteral("MC word write count out of range (1-960).");
        return false;
    }
    McDevice dev;
    if (!parseMcDevice(device, dev, err)) {
        errCode = -3;
        return false;
    }
    QByteArray payload;
    payload.reserve(values.size() * 2);
    for (quint16 v : values) {
        appendU16LE(payload, v);
    }
    QByteArray resp;
    return mcTransact(sock, cfg, 0x1401, 0x0000, dev,
                      static_cast<quint16>(values.size()), payload, resp, errCode, err);
}

bool mcReadBits(QTcpSocket &sock, const PLCConfig &cfg,
                const QString &device, quint16 count,
                QVector<bool> &out, int &errCode, QString &err)
{
    if (count == 0 || count > 3584) {
        errCode = -2;
        err = QStringLiteral("MC bit read count out of range (1-3584).");
        return false;
    }
    // Support word.bit notation (e.g. D100.3) via word read
    const int dotIdx = device.indexOf(QLatin1Char('.'));
    if (dotIdx > 0 && count == 1) {
        const QString wordDev = device.left(dotIdx);
        bool ok = false;
        const int bitPos = device.mid(dotIdx + 1).toInt(&ok);
        if (!ok || bitPos < 0 || bitPos > 15) {
            errCode = -3;
            err = QStringLiteral("Invalid bit offset in device: %1").arg(device);
            return false;
        }
        QVector<quint16> w;
        if (!mcReadWords(sock, cfg, wordDev, 1, w, errCode, err)) {
            return false;
        }
        out = { ((w[0] >> bitPos) & 1) != 0 };
        return true;
    }

    McDevice dev;
    if (!parseMcDevice(device, dev, err)) {
        errCode = -3;
        return false;
    }
    QByteArray payload;
    if (!mcTransact(sock, cfg, 0x0401, 0x0001, dev, count, {}, payload, errCode, err)) {
        return false;
    }
    const int expectedBytes = (count + 1) / 2;
    if (payload.size() < expectedBytes) {
        errCode = -15;
        err = QStringLiteral("MC bit response payload too short.");
        return false;
    }
    out.clear();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        const quint8 b = static_cast<quint8>(payload[i / 2]);
        const bool bit = (i % 2 == 0) ? ((b & 0xF0) != 0) : ((b & 0x0F) != 0);
        out.append(bit);
    }
    return true;
}

bool mcWriteBits(QTcpSocket &sock, const PLCConfig &cfg,
                 const QString &device, const QVector<bool> &values,
                 int &errCode, QString &err)
{
    if (values.isEmpty() || values.size() > 3584) {
        errCode = -2;
        err = QStringLiteral("MC bit write count out of range (1-3584).");
        return false;
    }
    // Support word.bit notation (e.g. D100.3) via read-modify-write
    const int dotIdx = device.indexOf(QLatin1Char('.'));
    if (dotIdx > 0 && values.size() == 1) {
        const QString wordDev = device.left(dotIdx);
        bool ok = false;
        const int bitPos = device.mid(dotIdx + 1).toInt(&ok);
        if (!ok || bitPos < 0 || bitPos > 15) {
            errCode = -3;
            err = QStringLiteral("Invalid bit offset in device: %1").arg(device);
            return false;
        }
        QVector<quint16> w;
        if (!mcReadWords(sock, cfg, wordDev, 1, w, errCode, err)) {
            return false;
        }
        if (values[0]) {
            w[0] |= static_cast<quint16>(1u << bitPos);
        } else {
            w[0] &= static_cast<quint16>(~(1u << bitPos));
        }
        return mcWriteWords(sock, cfg, wordDev, w, errCode, err);
    }

    McDevice dev;
    if (!parseMcDevice(device, dev, err)) {
        errCode = -3;
        return false;
    }
    QByteArray payload;
    payload.reserve((values.size() + 1) / 2);
    for (int i = 0; i < values.size(); i += 2) {
        quint8 b = 0;
        if (values[i]) {
            b |= 0x10;
        }
        if (i + 1 < values.size() && values[i + 1]) {
            b |= 0x01;
        }
        payload.append(static_cast<char>(b));
    }
    QByteArray resp;
    return mcTransact(sock, cfg, 0x1401, 0x0001, dev,
                      static_cast<quint16>(values.size()), payload, resp, errCode, err);
}

// ============================================================================
// Protocol 2: OMRON FINS/TCP
// ============================================================================
struct FinsSession {
    bool   ready = false;
    quint8 clientNode = 0;
    quint8 serverNode = 0;
    quint8 sid = 0;
};

struct FinsAddress {
    quint8  areaCode = 0;
    quint16 wordAddr = 0;
    quint8  bitPos   = 0;
};

bool finsHandshake(QTcpSocket &sock, const PLCConfig &cfg,
                   FinsSession &sess, int &errCode, QString &err)
{
    sess.ready = false;

    QByteArray req;
    req.reserve(20);
    req.append("FINS", 4);
    appendU32BE(req, 12);                       // Length after length field
    appendU32BE(req, 0);                        // Command 0: Client node request
    appendU32BE(req, 0);                        // Error code 0
    appendU32BE(req, static_cast<quint32>(cfg.finsSA1)); // 0 = auto assign

    drainSocket(sock);
    if (!writeAll(sock, req, cfg.ioTimeoutMs, err)) {
        errCode = -20;
        return false;
    }

    QByteArray resp;
    if (!readExact(sock, 24, resp, cfg.ioTimeoutMs, err)) {
        errCode = -21;
        return false;
    }

    if (resp.left(4) != QByteArrayLiteral("FINS")) {
        errCode = -22;
        err = QStringLiteral("Invalid FINS/TCP handshake magic.");
        return false;
    }
    const quint32 cmd = readU32BE(resp, 8);
    const quint32 tcpErr = readU32BE(resp, 12);
    if (cmd != 1 || tcpErr != 0) {
        errCode = static_cast<int>(tcpErr != 0 ? tcpErr : cmd);
        err = QStringLiteral("FINS/TCP handshake rejected (cmd=%1, err=0x%2).")
                  .arg(cmd)
                  .arg(QString::number(tcpErr, 16).toUpper());
        return false;
    }

    const quint32 cNode = readU32BE(resp, 16);
    const quint32 sNode = readU32BE(resp, 20);
    sess.clientNode = (cfg.finsSA1 != 0) ? cfg.finsSA1 : static_cast<quint8>(cNode & 0xFF);
    sess.serverNode = (cfg.finsDA1 != 0) ? cfg.finsDA1 : static_cast<quint8>(sNode & 0xFF);
    sess.sid = 0;
    sess.ready = true;
    return true;
}

bool parseFinsAddress(const QString &deviceStr, bool isBit, FinsAddress &out, QString &err)
{
    QString s = deviceStr.trimmed().toUpper();
    QString bitPart;
    const int dotIdx = s.indexOf(QLatin1Char('.'));
    if (dotIdx >= 0) {
        bitPart = s.mid(dotIdx + 1);
        s = s.left(dotIdx);
    }

    // Handle EM bank syntax like "E0_100" or "EM0_100" or "E0:100"
    QString prefix;
    QString addrPart;
    int emBank = -1;

    if (s.startsWith(QLatin1String("DM"))) {
        prefix = QStringLiteral("DM");
        addrPart = s.mid(2);
    } else if (s.startsWith(QLatin1String("CIO"))) {
        prefix = QStringLiteral("CIO");
        addrPart = s.mid(3);
    } else if (s.startsWith(QLatin1String("WR"))) {
        prefix = QStringLiteral("WR");
        addrPart = s.mid(2);
    } else if (s.startsWith(QLatin1String("HR"))) {
        prefix = QStringLiteral("HR");
        addrPart = s.mid(2);
    } else if (s.startsWith(QLatin1String("AR"))) {
        prefix = QStringLiteral("AR");
        addrPart = s.mid(2);
    } else if (s.startsWith(QLatin1String("EM"))) {
        prefix = QStringLiteral("EM");
        addrPart = s.mid(2);
        const int sep = addrPart.indexOf(QLatin1Char('_')) >= 0
                            ? addrPart.indexOf(QLatin1Char('_'))
                            : addrPart.indexOf(QLatin1Char(':'));
        if (sep > 0) {
            bool okBank = false;
            emBank = addrPart.left(sep).toInt(&okBank, 16);
            if (!okBank || emBank < 0 || emBank > 0x0F) {
                err = QStringLiteral("Invalid FINS EM bank: %1").arg(deviceStr);
                return false;
            }
            addrPart = addrPart.mid(sep + 1);
        }
    } else if (s.startsWith(QLatin1Char('D'))) {
        prefix = QStringLiteral("DM");
        addrPart = s.mid(1);
    } else if (s.startsWith(QLatin1Char('W'))) {
        prefix = QStringLiteral("WR");
        addrPart = s.mid(1);
    } else if (s.startsWith(QLatin1Char('H'))) {
        prefix = QStringLiteral("HR");
        addrPart = s.mid(1);
    } else if (s.startsWith(QLatin1Char('A'))) {
        prefix = QStringLiteral("AR");
        addrPart = s.mid(1);
    } else if (s.startsWith(QLatin1Char('E'))) {
        prefix = QStringLiteral("EM");
        addrPart = s.mid(1);
        const int sep = addrPart.indexOf(QLatin1Char('_')) >= 0
                            ? addrPart.indexOf(QLatin1Char('_'))
                            : addrPart.indexOf(QLatin1Char(':'));
        if (sep > 0) {
            bool okBank = false;
            emBank = addrPart.left(sep).toInt(&okBank, 16);
            if (!okBank || emBank < 0 || emBank > 0x0F) {
                err = QStringLiteral("Invalid FINS EM bank: %1").arg(deviceStr);
                return false;
            }
            addrPart = addrPart.mid(sep + 1);
        }
    } else if (isAllDigits(s, 10)) {
        prefix = QStringLiteral("CIO");
        addrPart = s;
    } else {
        err = QStringLiteral("Unsupported OMRON FINS device: %1").arg(deviceStr);
        return false;
    }

    if (!isAllDigits(addrPart, 10)) {
        err = QStringLiteral("Invalid OMRON FINS word address: %1").arg(deviceStr);
        return false;
    }

    bool okWord = false;
    const uint wordVal = addrPart.toUInt(&okWord, 10);
    if (!okWord || wordVal > 0xFFFFu) {
        err = QStringLiteral("OMRON FINS word address out of range: %1").arg(deviceStr);
        return false;
    }
    out.wordAddr = static_cast<quint16>(wordVal);

    if (!bitPart.isEmpty()) {
        bool okBit = false;
        const uint bitVal = bitPart.toUInt(&okBit, 10);
        if (!okBit || bitVal > 15u) {
            err = QStringLiteral("Invalid OMRON FINS bit offset (0-15): %1").arg(deviceStr);
            return false;
        }
        out.bitPos = static_cast<quint8>(bitVal);
    } else {
        out.bitPos = 0;
    }

    if (prefix == QLatin1String("DM")) {
        out.areaCode = isBit ? 0x02 : 0x82;
    } else if (prefix == QLatin1String("CIO")) {
        out.areaCode = isBit ? 0x30 : 0xB0;
    } else if (prefix == QLatin1String("WR")) {
        out.areaCode = isBit ? 0x31 : 0xB1;
    } else if (prefix == QLatin1String("HR")) {
        out.areaCode = isBit ? 0x32 : 0xB2;
    } else if (prefix == QLatin1String("AR")) {
        out.areaCode = isBit ? 0x33 : 0xB3;
    } else if (prefix == QLatin1String("EM")) {
        if (emBank >= 0) {
            out.areaCode = static_cast<quint8>((isBit ? 0x20 : 0xA0) + emBank);
        } else {
            out.areaCode = isBit ? 0x0A : 0x98; // Current EM bank
        }
    } else {
        err = QStringLiteral("Unsupported OMRON FINS area: %1").arg(prefix);
        return false;
    }

    return true;
}

bool finsTransact(QTcpSocket &sock, const PLCConfig &cfg, FinsSession &sess,
                  quint8 mrc, quint8 src, const QByteArray &cmdParams,
                  QByteArray &respData, int &errCode, QString &err)
{
    if (!sess.ready && !finsHandshake(sock, cfg, sess, errCode, err)) {
        return false;
    }

    const quint8 sid = ++sess.sid;

    QByteArray finsFrame;
    finsFrame.reserve(12 + cmdParams.size());
    finsFrame.append(static_cast<char>(0x80)); // ICF: Command, response required
    finsFrame.append(static_cast<char>(0x00)); // RSV
    finsFrame.append(static_cast<char>(0x02)); // GCT
    finsFrame.append(static_cast<char>(cfg.finsDNA));
    finsFrame.append(static_cast<char>(sess.serverNode));
    finsFrame.append(static_cast<char>(cfg.finsDA2));
    finsFrame.append(static_cast<char>(cfg.finsSNA));
    finsFrame.append(static_cast<char>(sess.clientNode));
    finsFrame.append(static_cast<char>(cfg.finsSA2));
    finsFrame.append(static_cast<char>(sid));
    finsFrame.append(static_cast<char>(mrc));
    finsFrame.append(static_cast<char>(src));
    finsFrame.append(cmdParams);

    QByteArray tcpFrame;
    tcpFrame.reserve(16 + finsFrame.size());
    tcpFrame.append("FINS", 4);
    appendU32BE(tcpFrame, static_cast<quint32>(8 + finsFrame.size()));
    appendU32BE(tcpFrame, 2); // Command 2: FINS frame send
    appendU32BE(tcpFrame, 0); // Error code 0
    tcpFrame.append(finsFrame);

    drainSocket(sock);
    if (!writeAll(sock, tcpFrame, cfg.ioTimeoutMs, err)) {
        errCode = -23;
        return false;
    }

    QByteArray tcpHdr;
    if (!readExact(sock, 16, tcpHdr, cfg.ioTimeoutMs, err)) {
        errCode = -24;
        return false;
    }
    if (tcpHdr.left(4) != QByteArrayLiteral("FINS")) {
        errCode = -25;
        err = QStringLiteral("Invalid FINS/TCP response magic.");
        return false;
    }

    const quint32 frameLen = readU32BE(tcpHdr, 4);
    const quint32 tcpCmd = readU32BE(tcpHdr, 8);
    const quint32 tcpErr = readU32BE(tcpHdr, 12);
    if (frameLen < 8) {
        errCode = -26;
        err = QStringLiteral("Invalid FINS/TCP response length: %1").arg(frameLen);
        return false;
    }

    QByteArray finsResp;
    const int payloadLen = static_cast<int>(frameLen - 8);
    if (payloadLen > 0) {
        if (!readExact(sock, payloadLen, finsResp, cfg.ioTimeoutMs, err)) {
            errCode = -27;
            return false;
        }
    }

    if (tcpCmd != 2 || tcpErr != 0) {
        errCode = static_cast<int>(tcpErr != 0 ? tcpErr : tcpCmd);
        err = QStringLiteral("FINS/TCP transport error (cmd=%1, err=0x%2).")
                  .arg(tcpCmd)
                  .arg(QString::number(tcpErr, 16).toUpper());
        return false;
    }

    if (finsResp.size() < 14) {
        errCode = -28;
        err = QStringLiteral("FINS response frame too short (%1 bytes).").arg(finsResp.size());
        return false;
    }

    const quint8 respSid = static_cast<quint8>(finsResp[9]);
    if (respSid != sid) {
        errCode = -29;
        err = QStringLiteral("FINS SID mismatch (sent %1, received %2).").arg(sid).arg(respSid);
        return false;
    }

    const quint8 mres = static_cast<quint8>(finsResp[12]);
    const quint8 sres = static_cast<quint8>(finsResp[13]);
    // Bit 6 (0x40) of SRES indicates non-fatal PLC warning; mask 0x3F checks actual command error
    if ((mres & 0x7F) != 0x00 || (sres & 0x3F) != 0x00) {
        errCode = (static_cast<int>(mres) << 8) | sres;
        err = QStringLiteral("FINS PLC error code: 0x%1%2")
                  .arg(mres, 2, 16, QLatin1Char('0'))
                  .arg(sres, 2, 16, QLatin1Char('0'))
                  .toUpper();
        return false;
    }

    respData = finsResp.mid(14);
    return true;
}

bool finsReadWords(QTcpSocket &sock, const PLCConfig &cfg, FinsSession &sess,
                   const QString &device, quint16 count,
                   QVector<quint16> &out, int &errCode, QString &err)
{
    if (count == 0 || count > 999) {
        errCode = -2;
        err = QStringLiteral("OMRON FINS word read count out of range (1-999).");
        return false;
    }
    FinsAddress addr;
    if (!parseFinsAddress(device, false, addr, err)) {
        errCode = -3;
        return false;
    }

    QByteArray params;
    params.reserve(6);
    params.append(static_cast<char>(addr.areaCode));
    appendU16BE(params, addr.wordAddr);
    params.append(static_cast<char>(0x00));
    appendU16BE(params, count);

    QByteArray respData;
    if (!finsTransact(sock, cfg, sess, 0x01, 0x01, params, respData, errCode, err)) {
        return false;
    }
    if (respData.size() < count * 2) {
        errCode = -30;
        err = QStringLiteral("FINS word response too short.");
        return false;
    }
    out.clear();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        out.append(readU16BE(respData, i * 2));
    }
    return true;
}

bool finsWriteWords(QTcpSocket &sock, const PLCConfig &cfg, FinsSession &sess,
                    const QString &device, const QVector<quint16> &values,
                    int &errCode, QString &err)
{
    if (values.isEmpty() || values.size() > 999) {
        errCode = -2;
        err = QStringLiteral("OMRON FINS word write count out of range (1-999).");
        return false;
    }
    FinsAddress addr;
    if (!parseFinsAddress(device, false, addr, err)) {
        errCode = -3;
        return false;
    }

    QByteArray params;
    params.reserve(6 + values.size() * 2);
    params.append(static_cast<char>(addr.areaCode));
    appendU16BE(params, addr.wordAddr);
    params.append(static_cast<char>(0x00));
    appendU16BE(params, static_cast<quint16>(values.size()));
    for (quint16 v : values) {
        appendU16BE(params, v);
    }

    QByteArray respData;
    return finsTransact(sock, cfg, sess, 0x01, 0x02, params, respData, errCode, err);
}

bool finsReadBits(QTcpSocket &sock, const PLCConfig &cfg, FinsSession &sess,
                  const QString &device, quint16 count,
                  QVector<bool> &out, int &errCode, QString &err)
{
    if (count == 0 || count > 999) {
        errCode = -2;
        err = QStringLiteral("OMRON FINS bit read count out of range (1-999).");
        return false;
    }
    FinsAddress addr;
    if (!parseFinsAddress(device, true, addr, err)) {
        errCode = -3;
        return false;
    }

    QByteArray params;
    params.reserve(6);
    params.append(static_cast<char>(addr.areaCode));
    appendU16BE(params, addr.wordAddr);
    params.append(static_cast<char>(addr.bitPos));
    appendU16BE(params, count);

    QByteArray respData;
    if (!finsTransact(sock, cfg, sess, 0x01, 0x01, params, respData, errCode, err)) {
        return false;
    }
    if (respData.size() < count) {
        errCode = -30;
        err = QStringLiteral("FINS bit response too short.");
        return false;
    }
    out.clear();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        out.append(static_cast<quint8>(respData[i]) != 0);
    }
    return true;
}

bool finsWriteBits(QTcpSocket &sock, const PLCConfig &cfg, FinsSession &sess,
                   const QString &device, const QVector<bool> &values,
                   int &errCode, QString &err)
{
    if (values.isEmpty() || values.size() > 999) {
        errCode = -2;
        err = QStringLiteral("OMRON FINS bit write count out of range (1-999).");
        return false;
    }
    FinsAddress addr;
    if (!parseFinsAddress(device, true, addr, err)) {
        errCode = -3;
        return false;
    }

    QByteArray params;
    params.reserve(6 + values.size());
    params.append(static_cast<char>(addr.areaCode));
    appendU16BE(params, addr.wordAddr);
    params.append(static_cast<char>(addr.bitPos));
    appendU16BE(params, static_cast<quint16>(values.size()));
    for (bool b : values) {
        params.append(static_cast<char>(b ? 0x01 : 0x00));
    }

    QByteArray respData;
    return finsTransact(sock, cfg, sess, 0x01, 0x02, params, respData, errCode, err);
}

// ============================================================================
// Protocol 3: Keyence KV Upper Link (ASCII over TCP, default port 8501)
// ============================================================================
QString keyenceErrorDetail(const QString &code)
{
    if (code == QLatin1String("E0")) return QStringLiteral("E0 (Device number out of range)");
    if (code == QLatin1String("E1")) return QStringLiteral("E1 (Command error)");
    if (code == QLatin1String("E2")) return QStringLiteral("E2 (Program not registered)");
    if (code == QLatin1String("E4")) return QStringLiteral("E4 (Write prohibited)");
    if (code == QLatin1String("E5")) return QStringLiteral("E5 (Unit error)");
    if (code == QLatin1String("E6")) return QStringLiteral("E6 (No comment)");
    return code;
}

bool keyenceTransact(QTcpSocket &sock, const PLCConfig &cfg,
                     const QByteArray &cmdLine, QByteArray &respLine,
                     int &errCode, QString &err)
{
    QByteArray wire = cmdLine;
    if (!wire.endsWith('\r')) {
        wire.append('\r');
    }

    drainSocket(sock);
    if (!writeAll(sock, wire, cfg.ioTimeoutMs, err)) {
        errCode = -40;
        return false;
    }
    if (!readUntilCRLF(sock, respLine, cfg.ioTimeoutMs, err)) {
        errCode = -41;
        return false;
    }

    const QString respStr = QString::fromLatin1(respLine).trimmed();
    if (respStr.startsWith(QLatin1Char('E')) && respStr.size() <= 4) {
        errCode = -42;
        err = QStringLiteral("Keyence Upper Link error: %1").arg(keyenceErrorDetail(respStr));
        return false;
    }
    return true;
}

QString normalizeKeyenceWordDevice(const QString &device)
{
    QString s = device.trimmed().toUpper();
    if (s.contains(QLatin1Char('.'))) {
        return s;
    }
    return s + QStringLiteral(".U");
}

bool keyenceReadWords(QTcpSocket &sock, const PLCConfig &cfg,
                      const QString &device, quint16 count,
                      QVector<quint16> &out, int &errCode, QString &err)
{
    if (count == 0 || count > 1000) {
        errCode = -2;
        err = QStringLiteral("Keyence word read count out of range (1-1000).");
        return false;
    }
    const QString dev = normalizeKeyenceWordDevice(device);
    const QByteArray cmd = QStringLiteral("RDS %1 %2").arg(dev).arg(count).toLatin1();

    QByteArray resp;
    if (!keyenceTransact(sock, cfg, cmd, resp, errCode, err)) {
        return false;
    }

    const QStringList tokens = QString::fromLatin1(resp).trimmed().split(
        QLatin1Char(' '), Qt::SkipEmptyParts);
    if (tokens.size() < count) {
        errCode = -43;
        err = QStringLiteral("Keyence RDS returned %1 items, expected %2.")
                  .arg(tokens.size())
                  .arg(count);
        return false;
    }

    out.clear();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        bool ok = false;
        const int val = tokens[i].toInt(&ok, 10);
        if (!ok) {
            errCode = -44;
            err = QStringLiteral("Keyence RDS parse error on token: %1").arg(tokens[i]);
            return false;
        }
        out.append(static_cast<quint16>(val & 0xFFFF));
    }
    return true;
}

bool keyenceWriteWords(QTcpSocket &sock, const PLCConfig &cfg,
                       const QString &device, const QVector<quint16> &values,
                       int &errCode, QString &err)
{
    if (values.isEmpty() || values.size() > 1000) {
        errCode = -2;
        err = QStringLiteral("Keyence word write count out of range (1-1000).");
        return false;
    }
    const QString dev = normalizeKeyenceWordDevice(device);
    QString cmd = QStringLiteral("WRS %1 %2").arg(dev).arg(values.size());
    for (quint16 v : values) {
        cmd += QLatin1Char(' ') + QString::number(v);
    }

    QByteArray resp;
    if (!keyenceTransact(sock, cfg, cmd.toLatin1(), resp, errCode, err)) {
        return false;
    }
    if (QString::fromLatin1(resp).trimmed() != QLatin1String("OK")) {
        errCode = -45;
        err = QStringLiteral("Keyence WRS unexpected response: %1").arg(QString::fromLatin1(resp));
        return false;
    }
    return true;
}

bool keyenceReadBits(QTcpSocket &sock, const PLCConfig &cfg,
                     const QString &device, quint16 count,
                     QVector<bool> &out, int &errCode, QString &err)
{
    if (count == 0 || count > 1000) {
        errCode = -2;
        err = QStringLiteral("Keyence bit read count out of range (1-1000).");
        return false;
    }
    const QString s = device.trimmed().toUpper();
    // Support word.bit notation (e.g. DM100.3) via word read
    const int dotIdx = s.indexOf(QLatin1Char('.'));
    if (dotIdx > 0 && count == 1) {
        const QString suffix = s.mid(dotIdx + 1);
        bool okBit = false;
        const int bitPos = suffix.toInt(&okBit, 10);
        if (okBit && bitPos >= 0 && bitPos <= 15) {
            QVector<quint16> w;
            if (!keyenceReadWords(sock, cfg, s.left(dotIdx), 1, w, errCode, err)) {
                return false;
            }
            out = { ((w[0] >> bitPos) & 1) != 0 };
            return true;
        }
    }

    const QByteArray cmd = QStringLiteral("RDS %1 %2").arg(s).arg(count).toLatin1();
    QByteArray resp;
    if (!keyenceTransact(sock, cfg, cmd, resp, errCode, err)) {
        return false;
    }
    const QStringList tokens = QString::fromLatin1(resp).trimmed().split(
        QLatin1Char(' '), Qt::SkipEmptyParts);
    if (tokens.size() < count) {
        errCode = -43;
        err = QStringLiteral("Keyence bit RDS returned %1 items, expected %2.")
                  .arg(tokens.size())
                  .arg(count);
        return false;
    }
    out.clear();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        out.append(tokens[i].toInt() != 0);
    }
    return true;
}

bool keyenceWriteBits(QTcpSocket &sock, const PLCConfig &cfg,
                      const QString &device, const QVector<bool> &values,
                      int &errCode, QString &err)
{
    if (values.isEmpty() || values.size() > 1000) {
        errCode = -2;
        err = QStringLiteral("Keyence bit write count out of range (1-1000).");
        return false;
    }
    const QString s = device.trimmed().toUpper();
    // Support word.bit notation (e.g. DM100.3) via read-modify-write
    const int dotIdx = s.indexOf(QLatin1Char('.'));
    if (dotIdx > 0 && values.size() == 1) {
        const QString suffix = s.mid(dotIdx + 1);
        bool okBit = false;
        const int bitPos = suffix.toInt(&okBit, 10);
        if (okBit && bitPos >= 0 && bitPos <= 15) {
            QVector<quint16> w;
            if (!keyenceReadWords(sock, cfg, s.left(dotIdx), 1, w, errCode, err)) {
                return false;
            }
            if (values[0]) {
                w[0] |= static_cast<quint16>(1u << bitPos);
            } else {
                w[0] &= static_cast<quint16>(~(1u << bitPos));
            }
            return keyenceWriteWords(sock, cfg, s.left(dotIdx), w, errCode, err);
        }
    }

    QString cmd = QStringLiteral("WRS %1 %2").arg(s).arg(values.size());
    for (bool b : values) {
        cmd += b ? QStringLiteral(" 1") : QStringLiteral(" 0");
    }

    QByteArray resp;
    if (!keyenceTransact(sock, cfg, cmd.toLatin1(), resp, errCode, err)) {
        return false;
    }
    if (QString::fromLatin1(resp).trimmed() != QLatin1String("OK")) {
        errCode = -45;
        err = QStringLiteral("Keyence bit WRS unexpected response: %1").arg(QString::fromLatin1(resp));
        return false;
    }
    return true;
}

// ============================================================================
// Protocol 4: Siemens S7comm (ISO-on-TCP / RFC1006, default port 102)
// ============================================================================
struct S7Session {
    bool    ready = false;
    quint16 pduSize = 240;
    quint16 pduRef = 0;
};

struct S7Address {
    quint8  area       = 0x84; // 0x84=DB, 0x83=M, 0x81=I, 0x82=Q
    quint16 dbNumber   = 0;
    quint32 byteOffset = 0;
    quint8  bitOffset  = 0;
};

bool s7ReadTpkt(QTcpSocket &sock, int timeoutMs, QByteArray &tpdu, int &errCode, QString &err)
{
    QByteArray hdr;
    if (!readExact(sock, 4, hdr, timeoutMs, err)) {
        errCode = -60;
        return false;
    }
    if (static_cast<quint8>(hdr[0]) != 0x03 || static_cast<quint8>(hdr[1]) != 0x00) {
        errCode = -61;
        err = QStringLiteral("Invalid TPKT header.");
        return false;
    }
    const quint16 totalLen = readU16BE(hdr, 2);
    if (totalLen < 7) {
        errCode = -62;
        err = QStringLiteral("Invalid TPKT length: %1").arg(totalLen);
        return false;
    }
    if (!readExact(sock, totalLen - 4, tpdu, timeoutMs, err)) {
        errCode = -63;
        return false;
    }
    return true;
}

bool s7Handshake(QTcpSocket &sock, const PLCConfig &cfg,
                 S7Session &sess, int &errCode, QString &err)
{
    sess.ready = false;

    // 1. COTP Connection Request (CR)
    const quint8 dstTsapHi = cfg.s7ConnType; // 0x01=PG, 0x02=OP, 0x03=S7Basic
    const quint8 dstTsapLo = static_cast<quint8>(((cfg.s7Rack & 0x07) << 5) | (cfg.s7Slot & 0x1F));

    QByteArray cotpCr;
    cotpCr.reserve(22);
    // TPKT
    cotpCr.append(static_cast<char>(0x03));
    cotpCr.append(static_cast<char>(0x00));
    appendU16BE(cotpCr, 22);
    // COTP CR
    cotpCr.append(static_cast<char>(0x11)); // Header len = 17
    cotpCr.append(static_cast<char>(0xE0)); // PDU Type = CR
    appendU16BE(cotpCr, 0x0000);            // Dest ref
    appendU16BE(cotpCr, 0x0001);            // Src ref
    cotpCr.append(static_cast<char>(0x00)); // Class 0
    // Param: Src TSAP (0xC1)
    cotpCr.append(static_cast<char>(0xC1));
    cotpCr.append(static_cast<char>(0x02));
    cotpCr.append(static_cast<char>(0x01));
    cotpCr.append(static_cast<char>(0x00));
    // Param: Dst TSAP (0xC2)
    cotpCr.append(static_cast<char>(0xC2));
    cotpCr.append(static_cast<char>(0x02));
    cotpCr.append(static_cast<char>(dstTsapHi));
    cotpCr.append(static_cast<char>(dstTsapLo));
    // Param: TPDU size (0xC0) = 1024 (0x0A)
    cotpCr.append(static_cast<char>(0xC0));
    cotpCr.append(static_cast<char>(0x01));
    cotpCr.append(static_cast<char>(0x0A));

    drainSocket(sock);
    if (!writeAll(sock, cotpCr, cfg.ioTimeoutMs, err)) {
        errCode = -64;
        return false;
    }

    QByteArray cc;
    if (!s7ReadTpkt(sock, cfg.ioTimeoutMs, cc, errCode, err)) {
        return false;
    }
    if (cc.size() < 2 || (static_cast<quint8>(cc[1]) & 0xF0) != 0xD0) {
        errCode = -65;
        err = QStringLiteral("Siemens COTP connection rejected (Rack=%1, Slot=%2).")
                  .arg(cfg.s7Rack)
                  .arg(cfg.s7Slot);
        return false;
    }

    // 2. S7 Setup Communication
    QByteArray setup;
    setup.reserve(25);
    // TPKT
    setup.append(static_cast<char>(0x03));
    setup.append(static_cast<char>(0x00));
    appendU16BE(setup, 25);
    // COTP DT
    setup.append(static_cast<char>(0x02));
    setup.append(static_cast<char>(0xF0));
    setup.append(static_cast<char>(0x80));
    // S7 Header (10 bytes)
    setup.append(static_cast<char>(0x32)); // Protocol ID
    setup.append(static_cast<char>(0x01)); // ROSCTR = Job
    appendU16BE(setup, 0x0000);            // Reserved
    appendU16BE(setup, 0x0001);            // PDU Ref
    appendU16BE(setup, 0x0008);            // Param Length
    appendU16BE(setup, 0x0000);            // Data Length
    // S7 Param (8 bytes)
    setup.append(static_cast<char>(0xF0)); // Function = Setup Communication
    setup.append(static_cast<char>(0x00)); // Reserved
    appendU16BE(setup, 0x0001);            // Max AmQ calling
    appendU16BE(setup, 0x0001);            // Max AmQ called
    appendU16BE(setup, 0x01E0);            // PDU length = 480

    if (!writeAll(sock, setup, cfg.ioTimeoutMs, err)) {
        errCode = -66;
        return false;
    }

    QByteArray setupResp;
    if (!s7ReadTpkt(sock, cfg.ioTimeoutMs, setupResp, errCode, err)) {
        return false;
    }
    // COTP DT (3B) + S7 Ack_Data header (12B) + Setup Param (8B) = 23 bytes
    if (setupResp.size() < 23 || static_cast<quint8>(setupResp[3]) != 0x32
        || static_cast<quint8>(setupResp[4]) != 0x03) {
        errCode = -67;
        err = QStringLiteral("Siemens S7 Setup Communication failed.");
        return false;
    }
    const quint8 errClass = static_cast<quint8>(setupResp[13]);
    const quint8 errSub = static_cast<quint8>(setupResp[14]);
    if (errClass != 0 || errSub != 0) {
        errCode = (static_cast<int>(errClass) << 8) | errSub;
        err = QStringLiteral("Siemens S7 Setup error: class=0x%1 code=0x%2")
                  .arg(errClass, 2, 16, QLatin1Char('0'))
                  .arg(errSub, 2, 16, QLatin1Char('0'));
        return false;
    }

    const quint16 negotiated = readU16BE(setupResp, 21);
    sess.pduSize = (negotiated >= 64) ? negotiated : 240;
    sess.pduRef = 1;
    sess.ready = true;
    return true;
}

bool parseS7Address(const QString &deviceStr, S7Address &out, QString &err)
{
    const QString s = deviceStr.trimmed().toUpper();
    out = S7Address{};

    // Case 1: DB area: "DB1.DBW10", "DB1.DBD20", "DB1.DBB10", "DB1.DBX10.2", "DB1.W10", "DB1.10"
    if (s.startsWith(QLatin1String("DB"))) {
        out.area = 0x84;
        const int sep = s.indexOf(QLatin1Char('.')) >= 0
                            ? s.indexOf(QLatin1Char('.'))
                            : s.indexOf(QLatin1Char(','));
        if (sep <= 2 || sep >= s.size() - 1) {
            err = QStringLiteral("Invalid Siemens DB address: %1").arg(deviceStr);
            return false;
        }
        bool okDb = false;
        const uint dbNo = s.mid(2, sep - 2).toUInt(&okDb, 10);
        if (!okDb || dbNo == 0 || dbNo > 0xFFFFu) {
            err = QStringLiteral("Invalid Siemens DB number: %1").arg(deviceStr);
            return false;
        }
        out.dbNumber = static_cast<quint16>(dbNo);

        QString rest = s.mid(sep + 1);
        if (rest.startsWith(QLatin1String("DBX")) || rest.startsWith(QLatin1String("DBW"))
            || rest.startsWith(QLatin1String("DBD")) || rest.startsWith(QLatin1String("DBB"))) {
            rest = rest.mid(3);
        } else if (rest.startsWith(QLatin1Char('X')) || rest.startsWith(QLatin1Char('W'))
                   || rest.startsWith(QLatin1Char('D')) || rest.startsWith(QLatin1Char('B'))) {
            rest = rest.mid(1);
        }

        const int bitDot = rest.indexOf(QLatin1Char('.'));
        if (bitDot >= 0) {
            bool okByte = false, okBit = false;
            out.byteOffset = rest.left(bitDot).toUInt(&okByte, 10);
            const uint bitVal = rest.mid(bitDot + 1).toUInt(&okBit, 10);
            if (!okByte || !okBit || bitVal > 7u) {
                err = QStringLiteral("Invalid Siemens DB bit address: %1").arg(deviceStr);
                return false;
            }
            out.bitOffset = static_cast<quint8>(bitVal);
        } else {
            bool okByte = false;
            out.byteOffset = rest.toUInt(&okByte, 10);
            if (!okByte) {
                err = QStringLiteral("Invalid Siemens DB byte offset: %1").arg(deviceStr);
                return false;
            }
            out.bitOffset = 0;
        }
        return true;
    }

    // Case 2: M (Merker 0x83), I/E (Input 0x81), Q/A (Output 0x82)
    if (s.size() < 2) {
        err = QStringLiteral("Invalid Siemens address: %1").arg(deviceStr);
        return false;
    }

    const QChar areaCh = s[0];
    if      (areaCh == QLatin1Char('M')) { out.area = 0x83; }
    else if (areaCh == QLatin1Char('I') || areaCh == QLatin1Char('E')) { out.area = 0x81; }
    else if (areaCh == QLatin1Char('Q') || areaCh == QLatin1Char('A')) { out.area = 0x82; }
    else {
        err = QStringLiteral("Unsupported Siemens area (use DB/M/I/Q): %1").arg(deviceStr);
        return false;
    }
    out.dbNumber = 0;

    QString rest = s.mid(1);
    if (rest.startsWith(QLatin1Char('W')) || rest.startsWith(QLatin1Char('D'))
        || rest.startsWith(QLatin1Char('B')) || rest.startsWith(QLatin1Char('X'))) {
        rest = rest.mid(1);
    }

    const int bitDot = rest.indexOf(QLatin1Char('.'));
    if (bitDot >= 0) {
        bool okByte = false, okBit = false;
        out.byteOffset = rest.left(bitDot).toUInt(&okByte, 10);
        const uint bitVal = rest.mid(bitDot + 1).toUInt(&okBit, 10);
        if (!okByte || !okBit || bitVal > 7u) {
            err = QStringLiteral("Invalid Siemens bit offset (0-7): %1").arg(deviceStr);
            return false;
        }
        out.bitOffset = static_cast<quint8>(bitVal);
    } else {
        bool okByte = false;
        out.byteOffset = rest.toUInt(&okByte, 10);
        if (!okByte) {
            err = QStringLiteral("Invalid Siemens byte offset: %1").arg(deviceStr);
            return false;
        }
        out.bitOffset = 0;
    }
    return true;
}

bool s7ReadRaw(QTcpSocket &sock, const PLCConfig &cfg, S7Session &sess,
               const S7Address &addr, bool isBit, quint16 itemLen,
               QByteArray &outBytes, int &errCode, QString &err)
{
    if (!sess.ready && !s7Handshake(sock, cfg, sess, errCode, err)) {
        return false;
    }

    const quint16 pduRef = ++sess.pduRef;
    const quint32 bitAddr = (addr.byteOffset * 8u) + (isBit ? addr.bitOffset : 0u);

    QByteArray req;
    req.reserve(31);
    // TPKT
    req.append(static_cast<char>(0x03));
    req.append(static_cast<char>(0x00));
    appendU16BE(req, 31);
    // COTP DT
    req.append(static_cast<char>(0x02));
    req.append(static_cast<char>(0xF0));
    req.append(static_cast<char>(0x80));
    // S7 Header (10B)
    req.append(static_cast<char>(0x32));
    req.append(static_cast<char>(0x01)); // Job
    appendU16BE(req, 0x0000);
    appendU16BE(req, pduRef);
    appendU16BE(req, 14);                // Param len
    appendU16BE(req, 0);                 // Data len
    // S7 Param (14B)
    req.append(static_cast<char>(0x04)); // Read Var
    req.append(static_cast<char>(0x01)); // Item count = 1
    // Item spec (12B)
    req.append(static_cast<char>(0x12)); // Variable spec
    req.append(static_cast<char>(0x0A)); // Length of remaining spec
    req.append(static_cast<char>(0x10)); // Syntax ID: S7ANY
    req.append(static_cast<char>(isBit ? 0x01 : 0x02)); // 0x01=BIT, 0x02=BYTE
    appendU16BE(req, itemLen);
    appendU16BE(req, addr.dbNumber);
    req.append(static_cast<char>(addr.area));
    appendU24BE(req, bitAddr);

    drainSocket(sock);
    if (!writeAll(sock, req, cfg.ioTimeoutMs, err)) {
        errCode = -68;
        return false;
    }

    QByteArray tpdu;
    if (!s7ReadTpkt(sock, cfg.ioTimeoutMs, tpdu, errCode, err)) {
        return false;
    }
    // Minimum: COTP(3) + S7 Ack_Data hdr(12) + Param(2) + DataItemHdr(4) = 21 bytes
    if (tpdu.size() < 21 || static_cast<quint8>(tpdu[3]) != 0x32
        || static_cast<quint8>(tpdu[4]) != 0x03) {
        errCode = -69;
        err = QStringLiteral("Invalid S7 Read response.");
        return false;
    }

    const quint8 errClass = static_cast<quint8>(tpdu[13]);
    const quint8 errSub = static_cast<quint8>(tpdu[14]);
    if (errClass != 0 || errSub != 0) {
        errCode = (static_cast<int>(errClass) << 8) | errSub;
        err = QStringLiteral("S7 Read header error: class=0x%1 code=0x%2")
                  .arg(errClass, 2, 16, QLatin1Char('0'))
                  .arg(errSub, 2, 16, QLatin1Char('0'));
        return false;
    }

    const quint16 paramLen = readU16BE(tpdu, 9);
    const int dataOffset = 15 + static_cast<int>(paramLen);
    if (tpdu.size() < dataOffset + 4) {
        errCode = -70;
        err = QStringLiteral("S7 Read response data section truncated.");
        return false;
    }

    const quint8 retCode = static_cast<quint8>(tpdu[dataOffset]);
    const quint8 transportSize = static_cast<quint8>(tpdu[dataOffset + 1]);
    const quint16 rawLen = readU16BE(tpdu, dataOffset + 2);
    if (retCode != 0xFF) {
        errCode = static_cast<int>(retCode);
        err = QStringLiteral("S7 Read item error: returnCode=0x%1 (check PUT/GET permission & non-optimized DB)")
                  .arg(retCode, 2, 16, QLatin1Char('0'))
                  .toUpper();
        return false;
    }

    int byteLen = rawLen;
    if (transportSize == 0x03 || transportSize == 0x04 || transportSize == 0x05) {
        byteLen = (rawLen + 7) / 8;
    }
    if (tpdu.size() < dataOffset + 4 + byteLen) {
        errCode = -71;
        err = QStringLiteral("S7 Read payload truncated.");
        return false;
    }

    outBytes = tpdu.mid(dataOffset + 4, byteLen);
    return true;
}

bool s7WriteRaw(QTcpSocket &sock, const PLCConfig &cfg, S7Session &sess,
                const S7Address &addr, bool isBit, const QByteArray &payload,
                int &errCode, QString &err)
{
    if (!sess.ready && !s7Handshake(sock, cfg, sess, errCode, err)) {
        return false;
    }

    const quint16 pduRef = ++sess.pduRef;
    const quint32 bitAddr = (addr.byteOffset * 8u) + (isBit ? addr.bitOffset : 0u);
    const quint16 itemCount = isBit ? 1 : static_cast<quint16>(payload.size());

    QByteArray dataSection;
    dataSection.reserve(4 + payload.size());
    dataSection.append(static_cast<char>(0x00)); // Return code placeholder
    dataSection.append(static_cast<char>(isBit ? 0x03 : 0x04)); // 0x03=BIT, 0x04=BYTE/WORD/DWORD
    appendU16BE(dataSection, isBit ? 1 : static_cast<quint16>(payload.size() * 8));
    dataSection.append(payload);

    const quint16 totalLen = static_cast<quint16>(31 + dataSection.size());
    QByteArray req;
    req.reserve(totalLen);
    // TPKT
    req.append(static_cast<char>(0x03));
    req.append(static_cast<char>(0x00));
    appendU16BE(req, totalLen);
    // COTP DT
    req.append(static_cast<char>(0x02));
    req.append(static_cast<char>(0xF0));
    req.append(static_cast<char>(0x80));
    // S7 Header (10B)
    req.append(static_cast<char>(0x32));
    req.append(static_cast<char>(0x01)); // Job
    appendU16BE(req, 0x0000);
    appendU16BE(req, pduRef);
    appendU16BE(req, 14); // Param len
    appendU16BE(req, static_cast<quint16>(dataSection.size()));
    // S7 Param (14B)
    req.append(static_cast<char>(0x05)); // Write Var
    req.append(static_cast<char>(0x01)); // Item count = 1
    req.append(static_cast<char>(0x12));
    req.append(static_cast<char>(0x0A));
    req.append(static_cast<char>(0x10));
    req.append(static_cast<char>(isBit ? 0x01 : 0x02));
    appendU16BE(req, itemCount);
    appendU16BE(req, addr.dbNumber);
    req.append(static_cast<char>(addr.area));
    appendU24BE(req, bitAddr);
    req.append(dataSection);

    drainSocket(sock);
    if (!writeAll(sock, req, cfg.ioTimeoutMs, err)) {
        errCode = -72;
        return false;
    }

    QByteArray tpdu;
    if (!s7ReadTpkt(sock, cfg.ioTimeoutMs, tpdu, errCode, err)) {
        return false;
    }
    if (tpdu.size() < 18 || static_cast<quint8>(tpdu[3]) != 0x32
        || static_cast<quint8>(tpdu[4]) != 0x03) {
        errCode = -73;
        err = QStringLiteral("Invalid S7 Write response.");
        return false;
    }

    const quint8 errClass = static_cast<quint8>(tpdu[13]);
    const quint8 errSub = static_cast<quint8>(tpdu[14]);
    if (errClass != 0 || errSub != 0) {
        errCode = (static_cast<int>(errClass) << 8) | errSub;
        err = QStringLiteral("S7 Write header error: class=0x%1 code=0x%2")
                  .arg(errClass, 2, 16, QLatin1Char('0'))
                  .arg(errSub, 2, 16, QLatin1Char('0'));
        return false;
    }

    const quint16 paramLen = readU16BE(tpdu, 9);
    const int dataOffset = 15 + static_cast<int>(paramLen);
    if (tpdu.size() <= dataOffset) {
        errCode = -74;
        err = QStringLiteral("S7 Write response missing return code.");
        return false;
    }

    const quint8 retCode = static_cast<quint8>(tpdu[dataOffset]);
    if (retCode != 0xFF) {
        errCode = static_cast<int>(retCode);
        err = QStringLiteral("S7 Write item error: returnCode=0x%1")
                  .arg(retCode, 2, 16, QLatin1Char('0'))
                  .toUpper();
        return false;
    }
    return true;
}

bool s7ReadWords(QTcpSocket &sock, const PLCConfig &cfg, S7Session &sess,
                 const QString &device, quint16 count,
                 QVector<quint16> &out, int &errCode, QString &err)
{
    if (count == 0) {
        errCode = -2;
        err = QStringLiteral("Siemens word read count must be >= 1.");
        return false;
    }
    S7Address baseAddr;
    if (!parseS7Address(device, baseAddr, err)) {
        errCode = -3;
        return false;
    }
    if (!sess.ready && !s7Handshake(sock, cfg, sess, errCode, err)) {
        return false;
    }

    out.clear();
    out.reserve(count);
    const int maxChunkWords = std::max(1, (static_cast<int>(sess.pduSize) - 32) / 2);
    int done = 0;
    while (done < count) {
        const quint16 chunkWords = static_cast<quint16>(
            std::min(static_cast<int>(count) - done, maxChunkWords));
        S7Address chunkAddr = baseAddr;
        chunkAddr.byteOffset += static_cast<quint32>(done * 2);

        QByteArray raw;
        if (!s7ReadRaw(sock, cfg, sess, chunkAddr, false,
                       static_cast<quint16>(chunkWords * 2), raw, errCode, err)) {
            return false;
        }
        if (raw.size() < chunkWords * 2) {
            errCode = -75;
            err = QStringLiteral("S7 Read returned fewer bytes than requested.");
            return false;
        }
        for (int i = 0; i < chunkWords; ++i) {
            out.append(readU16BE(raw, i * 2));
        }
        done += chunkWords;
    }
    return true;
}

bool s7WriteWords(QTcpSocket &sock, const PLCConfig &cfg, S7Session &sess,
                  const QString &device, const QVector<quint16> &values,
                  int &errCode, QString &err)
{
    if (values.isEmpty()) {
        errCode = -2;
        err = QStringLiteral("Siemens word write count must be >= 1.");
        return false;
    }
    S7Address baseAddr;
    if (!parseS7Address(device, baseAddr, err)) {
        errCode = -3;
        return false;
    }
    if (!sess.ready && !s7Handshake(sock, cfg, sess, errCode, err)) {
        return false;
    }

    const int maxChunkWords = std::max(1, (static_cast<int>(sess.pduSize) - 40) / 2);
    const int totalWords = static_cast<int>(values.size());
    int done = 0;
    while (done < totalWords) {
        const int chunkWords = std::min(totalWords - done, maxChunkWords);
        S7Address chunkAddr = baseAddr;
        chunkAddr.byteOffset += static_cast<quint32>(done * 2);

        QByteArray payload;
        payload.reserve(chunkWords * 2);
        for (int i = 0; i < chunkWords; ++i) {
            appendU16BE(payload, values[done + i]);
        }
        if (!s7WriteRaw(sock, cfg, sess, chunkAddr, false, payload, errCode, err)) {
            return false;
        }
        done += chunkWords;
    }
    return true;
}

bool s7ReadBits(QTcpSocket &sock, const PLCConfig &cfg, S7Session &sess,
                const QString &device, quint16 count,
                QVector<bool> &out, int &errCode, QString &err)
{
    if (count == 0 || count > 256) {
        errCode = -2;
        err = QStringLiteral("Siemens bit read count out of range (1-256).");
        return false;
    }
    S7Address baseAddr;
    if (!parseS7Address(device, baseAddr, err)) {
        errCode = -3;
        return false;
    }

    out.clear();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        const quint32 totalBit = baseAddr.byteOffset * 8u + baseAddr.bitOffset + static_cast<quint32>(i);
        S7Address cur = baseAddr;
        cur.byteOffset = totalBit / 8u;
        cur.bitOffset = static_cast<quint8>(totalBit % 8u);

        QByteArray raw;
        if (!s7ReadRaw(sock, cfg, sess, cur, true, 1, raw, errCode, err)) {
            return false;
        }
        out.append(!raw.isEmpty() && static_cast<quint8>(raw[0]) != 0);
    }
    return true;
}

bool s7WriteBits(QTcpSocket &sock, const PLCConfig &cfg, S7Session &sess,
                 const QString &device, const QVector<bool> &values,
                 int &errCode, QString &err)
{
    if (values.isEmpty() || values.size() > 256) {
        errCode = -2;
        err = QStringLiteral("Siemens bit write count out of range (1-256).");
        return false;
    }
    S7Address baseAddr;
    if (!parseS7Address(device, baseAddr, err)) {
        errCode = -3;
        return false;
    }

    for (int i = 0; i < values.size(); ++i) {
        const quint32 totalBit = baseAddr.byteOffset * 8u + baseAddr.bitOffset + static_cast<quint32>(i);
        S7Address cur = baseAddr;
        cur.byteOffset = totalBit / 8u;
        cur.bitOffset = static_cast<quint8>(totalBit % 8u);

        QByteArray payload(1, static_cast<char>(values[i] ? 0x01 : 0x00));
        if (!s7WriteRaw(sock, cfg, sess, cur, true, payload, errCode, err)) {
            return false;
        }
    }
    return true;
}

// ============================================================================
// Protocol 5: Yaskawa Extended MEMOBUS (218 Header over TCP, default port 10001)
// ============================================================================
struct YaskawaSession {
    quint8 serialNo = 0;
};

struct YaskawaAddress {
    bool    isInputReg = false; // true: IW/IB (SFC 0x0D), false: MW/OW/ML/MF/MB (SFC 0x09/0x0B)
    quint16 regAddr    = 0;
    bool    hasBit     = false;
    quint8  bitOffset  = 0;
};

bool parseYaskawaAddress(const QString &deviceStr, bool expectBit,
                         YaskawaAddress &out, QString &err)
{
    QString s = deviceStr.trimmed().toUpper();
    out = YaskawaAddress{};

    // Handle explicit dot bit notation (e.g. MW00100.3 or MB00100.3 or IW00010.5)
    const int dotIdx = s.indexOf(QLatin1Char('.'));
    if (dotIdx >= 0) {
        bool okBit = false;
        const uint b = s.mid(dotIdx + 1).toUInt(&okBit, 10);
        if (!okBit || b > 15u) {
            err = QStringLiteral("Invalid Yaskawa bit offset (0-15): %1").arg(deviceStr);
            return false;
        }
        out.hasBit = true;
        out.bitOffset = static_cast<quint8>(b);
        s = s.left(dotIdx);
    }

    QString prefix;
    QString numPart;
    int split = 0;
    while (split < s.size() && s[split].isLetter()) {
        ++split;
    }
    prefix = s.left(split);
    numPart = s.mid(split);

    if (prefix == QLatin1String("MW") || prefix == QLatin1String("ML")
        || prefix == QLatin1String("MF") || prefix == QLatin1String("OW")
        || prefix == QLatin1String("SW") || prefix == QLatin1String("M")
        || prefix.isEmpty()) {
        out.isInputReg = false;
    } else if (prefix == QLatin1String("IW")) {
        out.isInputReg = true;
    } else if (prefix == QLatin1String("MB") || prefix == QLatin1String("OB")
               || prefix == QLatin1String("SB")) {
        out.isInputReg = false;
        if (!out.hasBit && numPart.size() >= 2) {
            // Standard Yaskawa MP bit syntax: MB00010A -> word 10, bit 0xA (0..F)
            bool okBit = false;
            const uint b = numPart.right(1).toUInt(&okBit, 16);
            if (!okBit || b > 15u) {
                err = QStringLiteral("Invalid Yaskawa MB bit suffix: %1").arg(deviceStr);
                return false;
            }
            out.hasBit = true;
            out.bitOffset = static_cast<quint8>(b);
            numPart.chop(1);
        }
    } else if (prefix == QLatin1String("IB")) {
        out.isInputReg = true;
        if (!out.hasBit && numPart.size() >= 2) {
            bool okBit = false;
            const uint b = numPart.right(1).toUInt(&okBit, 16);
            if (!okBit || b > 15u) {
                err = QStringLiteral("Invalid Yaskawa IB bit suffix: %1").arg(deviceStr);
                return false;
            }
            out.hasBit = true;
            out.bitOffset = static_cast<quint8>(b);
            numPart.chop(1);
        }
    } else {
        err = QStringLiteral("Unsupported Yaskawa register prefix (use MW/ML/MF/MB/IW/IB): %1")
                  .arg(deviceStr);
        return false;
    }

    if (!isAllDigits(numPart, 10)) {
        err = QStringLiteral("Invalid Yaskawa register number: %1").arg(deviceStr);
        return false;
    }

    bool okAddr = false;
    const uint addrVal = numPart.toUInt(&okAddr, 10);
    if (!okAddr || addrVal > 0xFFFFu) {
        err = QStringLiteral("Yaskawa register address out of 16-bit range: %1").arg(deviceStr);
        return false;
    }

    out.regAddr = static_cast<quint16>(addrVal);
    if (expectBit && !out.hasBit) {
        out.hasBit = true;
        out.bitOffset = 0;
    }
    return true;
}

bool yaskawaTransact(QTcpSocket &sock, const PLCConfig &cfg, YaskawaSession &sess,
                     quint8 sfc, const QByteArray &memobusBodyAfterSfc,
                     QByteArray &respBodyAfterCpuSpare, int &errCode, QString &err)
{
    const quint8 serial = ++sess.serialNo;
    const quint8 cpuByte = static_cast<quint8>((cfg.yaskawaCpuNo & 0x0F) << 4);

    QByteArray mData;
    mData.reserve(4 + memobusBodyAfterSfc.size());
    mData.append(static_cast<char>(0x20)); // MFC fixed 0x20
    mData.append(static_cast<char>(sfc));  // SFC
    mData.append(static_cast<char>(cpuByte));
    mData.append(static_cast<char>(0x00)); // Spare
    mData.append(memobusBodyAfterSfc);

    const quint16 mLen = static_cast<quint16>(mData.size());
    const quint16 totalLen = static_cast<quint16>(12 + 2 + mLen);

    QByteArray frame;
    frame.reserve(totalLen);
    // 218 Header (12 bytes)
    frame.append(static_cast<char>(0x11)); // Extended MEMOBUS command
    frame.append(static_cast<char>(serial));
    frame.append(static_cast<char>(cfg.yaskawaDstCh));
    frame.append(static_cast<char>(cfg.yaskawaSrcCh));
    frame.append(static_cast<char>(0x00));
    frame.append(static_cast<char>(0x00));
    appendU16LE(frame, totalLen);
    frame.append(static_cast<char>(0x00));
    frame.append(static_cast<char>(0x00));
    frame.append(static_cast<char>(0x00));
    frame.append(static_cast<char>(0x00));
    // MEMOBUS Data Length (2 bytes LE)
    appendU16LE(frame, mLen);
    // MEMOBUS Data
    frame.append(mData);

    drainSocket(sock);
    if (!writeAll(sock, frame, cfg.ioTimeoutMs, err)) {
        errCode = -80;
        return false;
    }

    QByteArray hdr218;
    if (!readExact(sock, 12, hdr218, cfg.ioTimeoutMs, err)) {
        errCode = -81;
        return false;
    }
    if (static_cast<quint8>(hdr218[0]) != 0x19) {
        errCode = -82;
        err = QStringLiteral("Invalid Yaskawa 218 response type: 0x%1")
                  .arg(static_cast<quint8>(hdr218[0]), 2, 16, QLatin1Char('0'));
        return false;
    }
    if (static_cast<quint8>(hdr218[1]) != serial) {
        errCode = -83;
        err = QStringLiteral("Yaskawa serial mismatch (sent %1, received %2).")
                  .arg(serial)
                  .arg(static_cast<quint8>(hdr218[1]));
        return false;
    }

    const quint16 respTotalLen = readU16LE(hdr218, 6);
    if (respTotalLen < 18) {
        errCode = -84;
        err = QStringLiteral("Invalid Yaskawa response length: %1").arg(respTotalLen);
        return false;
    }

    QByteArray rest;
    if (!readExact(sock, respTotalLen - 12, rest, cfg.ioTimeoutMs, err)) {
        errCode = -85;
        return false;
    }
    // rest[0..1] = mLen LE, rest[2] = MFC(0x20), rest[3] = SFC, rest[4] = CPU, rest[5] = spare
    if (rest.size() < 6 || static_cast<quint8>(rest[2]) != 0x20) {
        errCode = -86;
        err = QStringLiteral("Invalid Yaskawa Extended MEMOBUS MFC.");
        return false;
    }

    const quint8 respSfc = static_cast<quint8>(rest[3]);
    if ((respSfc & 0x80) != 0) {
        const quint8 exCode = (rest.size() > 6) ? static_cast<quint8>(rest[6]) : static_cast<quint8>(rest[4]);
        errCode = static_cast<int>(exCode);
        err = QStringLiteral("Yaskawa Extended MEMOBUS error: SFC=0x%1, code=0x%2")
                  .arg(respSfc, 2, 16, QLatin1Char('0'))
                  .arg(exCode, 2, 16, QLatin1Char('0'))
                  .toUpper();
        return false;
    }
    if (respSfc != sfc) {
        errCode = -87;
        err = QStringLiteral("Yaskawa SFC mismatch (sent 0x%1, received 0x%2).")
                  .arg(sfc, 2, 16, QLatin1Char('0'))
                  .arg(respSfc, 2, 16, QLatin1Char('0'));
        return false;
    }

    respBodyAfterCpuSpare = rest.mid(6);
    return true;
}

bool yaskawaReadWords(QTcpSocket &sock, const PLCConfig &cfg, YaskawaSession &sess,
                      const QString &device, quint16 count,
                      QVector<quint16> &out, int &errCode, QString &err)
{
    if (count == 0 || count > 1000) {
        errCode = -2;
        err = QStringLiteral("Yaskawa word read count out of range (1-1000).");
        return false;
    }
    YaskawaAddress addr;
    if (!parseYaskawaAddress(device, false, addr, err)) {
        errCode = -3;
        return false;
    }

    QByteArray body;
    body.reserve(4);
    appendU16LE(body, addr.regAddr);
    appendU16LE(body, count);

    const quint8 sfc = addr.isInputReg ? 0x0D : 0x09;
    QByteArray resp;
    if (!yaskawaTransact(sock, cfg, sess, sfc, body, resp, errCode, err)) {
        return false;
    }
    if (resp.size() < 2 + count * 2) {
        errCode = -88;
        err = QStringLiteral("Yaskawa read response payload too short.");
        return false;
    }

    out.clear();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        out.append(readU16LE(resp, 2 + i * 2));
    }
    return true;
}

bool yaskawaWriteWords(QTcpSocket &sock, const PLCConfig &cfg, YaskawaSession &sess,
                       const QString &device, const QVector<quint16> &values,
                       int &errCode, QString &err)
{
    if (values.isEmpty() || values.size() > 1000) {
        errCode = -2;
        err = QStringLiteral("Yaskawa word write count out of range (1-1000).");
        return false;
    }
    YaskawaAddress addr;
    if (!parseYaskawaAddress(device, false, addr, err)) {
        errCode = -3;
        return false;
    }
    if (addr.isInputReg) {
        errCode = -4;
        err = QStringLiteral("Cannot write to Yaskawa input register: %1").arg(device);
        return false;
    }

    QByteArray body;
    body.reserve(4 + values.size() * 2);
    appendU16LE(body, addr.regAddr);
    appendU16LE(body, static_cast<quint16>(values.size()));
    for (quint16 v : values) {
        appendU16LE(body, v);
    }

    QByteArray resp;
    return yaskawaTransact(sock, cfg, sess, 0x0B, body, resp, errCode, err);
}

bool yaskawaReadBits(QTcpSocket &sock, const PLCConfig &cfg, YaskawaSession &sess,
                     const QString &device, quint16 count,
                     QVector<bool> &out, int &errCode, QString &err)
{
    if (count == 0 || count > 256) {
        errCode = -2;
        err = QStringLiteral("Yaskawa bit read count out of range (1-256).");
        return false;
    }
    YaskawaAddress addr;
    if (!parseYaskawaAddress(device, true, addr, err)) {
        errCode = -3;
        return false;
    }

    const quint32 totalBits = static_cast<quint32>(addr.bitOffset) + count;
    const quint16 wordCount = static_cast<quint16>((totalBits + 15u) / 16u);
    const QString wordDev = QStringLiteral("%1%2")
                                .arg(addr.isInputReg ? QStringLiteral("IW") : QStringLiteral("MW"))
                                .arg(addr.regAddr);

    QVector<quint16> words;
    if (!yaskawaReadWords(sock, cfg, sess, wordDev, wordCount, words, errCode, err)) {
        return false;
    }

    out.clear();
    out.reserve(count);
    for (int i = 0; i < count; ++i) {
        const int bitIdx = addr.bitOffset + i;
        const int wIdx = bitIdx / 16;
        const int bPos = bitIdx % 16;
        out.append(((words[wIdx] >> bPos) & 1) != 0);
    }
    return true;
}

bool yaskawaWriteBits(QTcpSocket &sock, const PLCConfig &cfg, YaskawaSession &sess,
                      const QString &device, const QVector<bool> &values,
                      int &errCode, QString &err)
{
    if (values.isEmpty() || values.size() > 256) {
        errCode = -2;
        err = QStringLiteral("Yaskawa bit write count out of range (1-256).");
        return false;
    }
    YaskawaAddress addr;
    if (!parseYaskawaAddress(device, true, addr, err)) {
        errCode = -3;
        return false;
    }
    if (addr.isInputReg) {
        errCode = -4;
        err = QStringLiteral("Cannot write to Yaskawa input bit: %1").arg(device);
        return false;
    }

    const quint32 totalBits = static_cast<quint32>(addr.bitOffset) + static_cast<quint32>(values.size());
    const quint16 wordCount = static_cast<quint16>((totalBits + 15u) / 16u);
    const QString wordDev = QStringLiteral("MW%1").arg(addr.regAddr);

    QVector<quint16> words;
    if (!yaskawaReadWords(sock, cfg, sess, wordDev, wordCount, words, errCode, err)) {
        return false;
    }
    for (int i = 0; i < values.size(); ++i) {
        const int bitIdx = addr.bitOffset + i;
        const int wIdx = bitIdx / 16;
        const int bPos = bitIdx % 16;
        if (values[i]) {
            words[wIdx] |= static_cast<quint16>(1u << bPos);
        } else {
            words[wIdx] &= static_cast<quint16>(~(1u << bPos));
        }
    }
    return yaskawaWriteWords(sock, cfg, sess, wordDev, words, errCode, err);
}

} // anonymous namespace

// ============================================================================
// PLCConfig methods
// ============================================================================
quint16 PLCConfig::effectivePort() const
{
    return (port != 0) ? port : PLCAccessByLAN::defaultPortForVendor(vendor);
}

bool PLCConfig::isHighWordFirst() const
{
    if (wordOrder == PLCWordOrder::HighFirst) {
        return true;
    }
    if (wordOrder == PLCWordOrder::LowFirst) {
        return false;
    }
    return (vendor == PLCVendor::Siemens);
}

// ============================================================================
// Dedicated Socket Worker Thread (100% thread-affinity safe for QTcpSocket)
// ============================================================================
class PLCAccessByLAN::WorkerThread : public QThread
{
public:
    WorkerThread() = default;
    ~WorkerThread() override
    {
        shutdown();
    }

    void shutdown()
    {
        {
            QMutexLocker lock(&m_mutex);
            m_quit = true;
            m_hasWork = true;
            m_condWork.wakeAll();
        }
        if (isRunning()) {
            wait();
        }
    }

    bool isConnectedFlag() const
    {
        return m_connected.load(std::memory_order_acquire);
    }

    bool submit(Request &req)
    {
        if (!isRunning()) {
            start();
        }

        QMutexLocker lock(&m_mutex);
        if (m_quit) {
            req.ok = false;
            req.errorCode = -1;
            req.errorString = QStringLiteral("Worker thread has stopped.");
            return false;
        }

        m_activeReq = &req;
        m_done = false;
        m_hasWork = true;
        m_condWork.wakeOne();

        while (!m_done && !m_quit) {
            m_condDone.wait(&m_mutex);
        }
        m_activeReq = nullptr;
        return req.ok;
    }

protected:
    void run() override
    {
        // QTcpSocket lives strictly on this thread's stack
        QTcpSocket sock;
        sock.setSocketOption(QAbstractSocket::LowDelayOption, 1);
        sock.setSocketOption(QAbstractSocket::KeepAliveOption, 1);

        FinsSession    finsSess;
        S7Session      s7Sess;
        YaskawaSession yaskawaSess;
        QString        connectedHost;
        quint16        connectedPort = 0;
        PLCVendor      connectedVendor = PLCVendor::Mitsubishi;

        auto resetSessions = [&]() {
            finsSess = FinsSession{};
            s7Sess = S7Session{};
            yaskawaSess = YaskawaSession{};
        };

        auto doDisconnect = [&]() {
            if (sock.state() != QAbstractSocket::UnconnectedState) {
                sock.disconnectFromHost();
                if (sock.state() != QAbstractSocket::UnconnectedState) {
                    sock.waitForDisconnected(500);
                }
                if (sock.state() != QAbstractSocket::UnconnectedState) {
                    sock.abort();
                }
            }
            resetSessions();
            m_connected.store(false, std::memory_order_release);
        };

        auto doConnect = [&](const PLCConfig &cfg, int &errCode, QString &err) -> bool {
            const quint16 targetPort = cfg.effectivePort();
            if (sock.state() == QAbstractSocket::ConnectedState
                && connectedHost == cfg.host
                && connectedPort == targetPort
                && connectedVendor == cfg.vendor) {
                m_connected.store(true, std::memory_order_release);
                return true;
            }

            doDisconnect();
            sock.connectToHost(cfg.host, targetPort);
            if (!sock.waitForConnected(cfg.connectTimeoutMs)) {
                errCode = -100;
                err = QStringLiteral("TCP connect failed (%1:%2): %3")
                          .arg(cfg.host)
                          .arg(targetPort)
                          .arg(sock.errorString());
                doDisconnect();
                return false;
            }

            sock.setSocketOption(QAbstractSocket::LowDelayOption, 1);
            sock.setSocketOption(QAbstractSocket::KeepAliveOption, 1);

            // Protocol-level handshake for stateful protocols
            if (cfg.vendor == PLCVendor::Omron) {
                if (!finsHandshake(sock, cfg, finsSess, errCode, err)) {
                    doDisconnect();
                    return false;
                }
            } else if (cfg.vendor == PLCVendor::Siemens) {
                if (!s7Handshake(sock, cfg, s7Sess, errCode, err)) {
                    doDisconnect();
                    return false;
                }
            }

            connectedHost = cfg.host;
            connectedPort = targetPort;
            connectedVendor = cfg.vendor;
            m_connected.store(true, std::memory_order_release);
            return true;
        };

        auto executeSingle = [&](Request &req) -> bool {
            switch (req.type) {
            case OpType::Connect:
                return doConnect(req.cfg, req.errorCode, req.errorString);

            case OpType::Disconnect:
                doDisconnect();
                return true;

            case OpType::ReadWords:
            case OpType::WriteWords:
            case OpType::ReadBits:
            case OpType::WriteBits: {
                if (sock.state() != QAbstractSocket::ConnectedState
                    || connectedHost != req.cfg.host
                    || connectedPort != req.cfg.effectivePort()
                    || connectedVendor != req.cfg.vendor) {
                    if (!req.cfg.autoConnect) {
                        req.errorCode = -101;
                        req.errorString = QStringLiteral("Not connected to PLC.");
                        return false;
                    }
                    if (!doConnect(req.cfg, req.errorCode, req.errorString)) {
                        return false;
                    }
                }

                bool ok = false;
                switch (req.cfg.vendor) {
                case PLCVendor::Mitsubishi:
                case PLCVendor::KeyenceMC:
                case PLCVendor::YaskawaMC:
                    if (req.type == OpType::ReadWords)
                        ok = mcReadWords(sock, req.cfg, req.device, req.count, req.readWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteWords)
                        ok = mcWriteWords(sock, req.cfg, req.device, req.writeWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::ReadBits)
                        ok = mcReadBits(sock, req.cfg, req.device, req.count, req.readBits, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteBits)
                        ok = mcWriteBits(sock, req.cfg, req.device, req.writeBits, req.errorCode, req.errorString);
                    break;

                case PLCVendor::Omron:
                    if (req.type == OpType::ReadWords)
                        ok = finsReadWords(sock, req.cfg, finsSess, req.device, req.count, req.readWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteWords)
                        ok = finsWriteWords(sock, req.cfg, finsSess, req.device, req.writeWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::ReadBits)
                        ok = finsReadBits(sock, req.cfg, finsSess, req.device, req.count, req.readBits, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteBits)
                        ok = finsWriteBits(sock, req.cfg, finsSess, req.device, req.writeBits, req.errorCode, req.errorString);
                    break;

                case PLCVendor::Keyence:
                    if (req.type == OpType::ReadWords)
                        ok = keyenceReadWords(sock, req.cfg, req.device, req.count, req.readWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteWords)
                        ok = keyenceWriteWords(sock, req.cfg, req.device, req.writeWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::ReadBits)
                        ok = keyenceReadBits(sock, req.cfg, req.device, req.count, req.readBits, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteBits)
                        ok = keyenceWriteBits(sock, req.cfg, req.device, req.writeBits, req.errorCode, req.errorString);
                    break;

                case PLCVendor::Siemens:
                    if (req.type == OpType::ReadWords)
                        ok = s7ReadWords(sock, req.cfg, s7Sess, req.device, req.count, req.readWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteWords)
                        ok = s7WriteWords(sock, req.cfg, s7Sess, req.device, req.writeWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::ReadBits)
                        ok = s7ReadBits(sock, req.cfg, s7Sess, req.device, req.count, req.readBits, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteBits)
                        ok = s7WriteBits(sock, req.cfg, s7Sess, req.device, req.writeBits, req.errorCode, req.errorString);
                    break;

                case PLCVendor::Yaskawa:
                    if (req.type == OpType::ReadWords)
                        ok = yaskawaReadWords(sock, req.cfg, yaskawaSess, req.device, req.count, req.readWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteWords)
                        ok = yaskawaWriteWords(sock, req.cfg, yaskawaSess, req.device, req.writeWords, req.errorCode, req.errorString);
                    else if (req.type == OpType::ReadBits)
                        ok = yaskawaReadBits(sock, req.cfg, yaskawaSess, req.device, req.count, req.readBits, req.errorCode, req.errorString);
                    else if (req.type == OpType::WriteBits)
                        ok = yaskawaWriteBits(sock, req.cfg, yaskawaSess, req.device, req.writeBits, req.errorCode, req.errorString);
                    break;
                }

                if (!ok && sock.state() != QAbstractSocket::ConnectedState) {
                    doDisconnect();
                }
                return ok;
            }

            case OpType::None:
                return true;
            }
            return false;
        };

        while (true) {
            Request *req = nullptr;
            {
                QMutexLocker lock(&m_mutex);
                while (!m_hasWork && !m_quit) {
                    m_condWork.wait(&m_mutex);
                }
                if (m_quit) {
                    break;
                }
                req = m_activeReq;
                m_hasWork = false;
            }

            if (req != nullptr) {
                const int maxAttempts =
                    (req->type == OpType::Disconnect) ? 1 : (1 + std::max(0, req->cfg.retryCount));

                bool ok = false;
                for (int attempt = 0; attempt < maxAttempts; ++attempt) {
                    req->errorCode = 0;
                    req->errorString.clear();
                    ok = executeSingle(*req);
                    if (ok) {
                        break;
                    }
                    // On transport/timeout failure (negative errorCode <= -10), reset socket before retry
                    if (attempt + 1 < maxAttempts && req->errorCode <= -10) {
                        doDisconnect();
                    } else if (req->errorCode > -10 && req->errorCode < 0) {
                        // Invalid parameter/device format: no point retrying
                        break;
                    }
                }
                req->ok = ok;
                m_connected.store(sock.state() == QAbstractSocket::ConnectedState,
                                  std::memory_order_release);

                QMutexLocker lock(&m_mutex);
                m_done = true;
                m_condDone.wakeAll();
            }
        }

        doDisconnect();
    }

private:
    QMutex            m_mutex;
    QWaitCondition    m_condWork;
    QWaitCondition    m_condDone;
    Request          *m_activeReq = nullptr;
    bool              m_hasWork = false;
    bool              m_done = false;
    bool              m_quit = false;
    std::atomic<bool> m_connected{false};
};

// ============================================================================
// PLCAccessByLAN class implementation
// ============================================================================
QString PLCAccessByLAN::DefaultCommParam = QStringLiteral(
    "PLCType=Mitsubishi;Address=192.168.1.39;Port=5000;ConnectionTimeout=2000;Timeout=1000;Retry=1;");

PLCAccessByLAN::PLCAccessByLAN()
    : m_worker(std::make_unique<WorkerThread>())
{
    configureFromParamString(DefaultCommParam);
}

PLCAccessByLAN::PLCAccessByLAN(const QString &param)
    : m_worker(std::make_unique<WorkerThread>())
{
    configureFromParamString(DefaultCommParam);
    if (!param.trimmed().isEmpty()) {
        configureFromParamString(param);
    }
}

PLCAccessByLAN::~PLCAccessByLAN()
{
    close();
    if (m_worker) {
        m_worker->shutdown();
    }
}

bool PLCAccessByLAN::parseVendorName(const QString &name, PLCVendor &outVendor)
{
    const QString k = name.trimmed().toUpper();
    if (k == QLatin1String("MITSUBISHI") || k == QLatin1String("MITSUBISHIQ")
        || k == QLatin1String("MELSEC") || k == QLatin1String("MELSECQ")
        || k == QLatin1String("Q") || k == QLatin1String("MC") || k == QLatin1String("MC3E")) {
        outVendor = PLCVendor::Mitsubishi;
        return true;
    }
    if (k == QLatin1String("OMRON") || k == QLatin1String("OMRONFINS")
        || k == QLatin1String("FINS") || k == QLatin1String("FINSTCP")) {
        outVendor = PLCVendor::Omron;
        return true;
    }
    if (k == QLatin1String("KEYENCE") || k == QLatin1String("KEYENCEKV")
        || k == QLatin1String("KV") || k == QLatin1String("UPPERLINK")) {
        outVendor = PLCVendor::Keyence;
        return true;
    }
    if (k == QLatin1String("KEYENCEMC") || k == QLatin1String("KVMC")) {
        outVendor = PLCVendor::KeyenceMC;
        return true;
    }
    if (k == QLatin1String("SIEMENS") || k == QLatin1String("SIEMENSS7")
        || k == QLatin1String("S7") || k == QLatin1String("S7COMM")) {
        outVendor = PLCVendor::Siemens;
        return true;
    }
    if (k == QLatin1String("YASKAWA") || k == QLatin1String("YASKAWAMP")
        || k == QLatin1String("MP") || k == QLatin1String("MEMOBUS")
        || k == QLatin1String("EXTMEMOBUS")) {
        outVendor = PLCVendor::Yaskawa;
        return true;
    }
    if (k == QLatin1String("YASKAWAMC") || k == QLatin1String("MPMC")) {
        outVendor = PLCVendor::YaskawaMC;
        return true;
    }
    return false;
}

QString PLCAccessByLAN::vendorToString(PLCVendor vendor)
{
    switch (vendor) {
    case PLCVendor::Mitsubishi: return QStringLiteral("Mitsubishi");
    case PLCVendor::Omron:      return QStringLiteral("Omron");
    case PLCVendor::Keyence:    return QStringLiteral("Keyence");
    case PLCVendor::KeyenceMC:  return QStringLiteral("KeyenceMC");
    case PLCVendor::Siemens:    return QStringLiteral("Siemens");
    case PLCVendor::Yaskawa:    return QStringLiteral("Yaskawa");
    case PLCVendor::YaskawaMC:  return QStringLiteral("YaskawaMC");
    }
    return QStringLiteral("Unknown");
}

quint16 PLCAccessByLAN::defaultPortForVendor(PLCVendor vendor)
{
    switch (vendor) {
    case PLCVendor::Mitsubishi:
    case PLCVendor::KeyenceMC:
    case PLCVendor::YaskawaMC:
        return 5000;
    case PLCVendor::Omron:
        return 9600;
    case PLCVendor::Keyence:
        return 8501;
    case PLCVendor::Siemens:
        return 102;
    case PLCVendor::Yaskawa:
        return 10001;
    }
    return 5000;
}

bool PLCAccessByLAN::configureFromParamString(const QString &param)
{
    const QString trimmed = param.trimmed();
    if (trimmed.isEmpty()) {
        return true;
    }

    // If the entire parameter is an existing file path (no '='), load as INI config
    if (!trimmed.contains(QLatin1Char('=')) && QFileInfo::exists(trimmed)) {
        return loadConfigFile(trimmed);
    }

    QString configFileToLoad;
    {
        QMutexLocker lock(&m_cfgMutex);
        const QStringList items = trimmed.split(QLatin1Char(';'), Qt::SkipEmptyParts);
        for (const QString &item : items) {
            const int eq = item.indexOf(QLatin1Char('='));
            if (eq <= 0) {
                continue;
            }
            const QString key = item.left(eq).trimmed().toUpper();
            const QString val = item.mid(eq + 1).trimmed();

            if (key == QLatin1String("PLCTYPE") || key == QLatin1String("VENDOR")
                || key == QLatin1String("PLC") || key == QLatin1String("MAKER")) {
                PLCVendor v;
                if (!parseVendorName(val, v)) {
                    setLastError(-1, QStringLiteral("Unknown PLCType: %1").arg(val));
                    return false;
                }
                if (m_config.vendor != v && m_config.port == defaultPortForVendor(m_config.vendor)) {
                    m_config.port = 0; // Reset to new vendor's default unless explicitly specified
                }
                m_config.vendor = v;
            } else if (key == QLatin1String("ADDRESS") || key == QLatin1String("IP")
                       || key == QLatin1String("HOST")) {
                m_config.host = val;
            } else if (key == QLatin1String("PORT")) {
                m_config.port = static_cast<quint16>(val.toUInt());
            } else if (key == QLatin1String("CONNECTIONTIMEOUT") || key == QLatin1String("CONNECTTIMEOUT")) {
                m_config.connectTimeoutMs = std::max(100, val.toInt());
            } else if (key == QLatin1String("TIMEOUT") || key == QLatin1String("IOTIMEOUT")) {
                m_config.ioTimeoutMs = std::max(100, val.toInt());
            } else if (key == QLatin1String("RETRY") || key == QLatin1String("RETRYCOUNT")) {
                m_config.retryCount = std::max(0, val.toInt());
            } else if (key == QLatin1String("AUTOCONNECT")) {
                m_config.autoConnect = (val != QLatin1String("0") && val.compare(QLatin1String("false"), Qt::CaseInsensitive) != 0);
            } else if (key == QLatin1String("WORDORDER")) {
                const QString u = val.toUpper();
                if (u == QLatin1String("HIGHFIRST") || u == QLatin1String("BE") || u == QLatin1String("BIG"))
                    m_config.wordOrder = PLCWordOrder::HighFirst;
                else if (u == QLatin1String("LOWFIRST") || u == QLatin1String("LE") || u == QLatin1String("LITTLE"))
                    m_config.wordOrder = PLCWordOrder::LowFirst;
                else
                    m_config.wordOrder = PLCWordOrder::Auto;
            } else if (key == QLatin1String("NETWORKNO") || key == QLatin1String("MCNETWORKNO")) {
                m_config.mcNetworkNo = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("PCNO") || key == QLatin1String("MCPCNO")) {
                m_config.mcPcNo = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("IONO") || key == QLatin1String("MCIONO")) {
                m_config.mcIoNo = static_cast<quint16>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("STATIONNO") || key == QLatin1String("MCSTATIONNO")) {
                m_config.mcStationNo = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("DNA") || key == QLatin1String("FINSDNA")) {
                m_config.finsDNA = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("DA1") || key == QLatin1String("FINSDA1")) {
                m_config.finsDA1 = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("DA2") || key == QLatin1String("FINSDA2")) {
                m_config.finsDA2 = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("SNA") || key == QLatin1String("FINSSNA")) {
                m_config.finsSNA = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("SA1") || key == QLatin1String("FINSSA1")) {
                m_config.finsSA1 = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("SA2") || key == QLatin1String("FINSSA2")) {
                m_config.finsSA2 = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("RACK") || key == QLatin1String("S7RACK")) {
                m_config.s7Rack = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("SLOT") || key == QLatin1String("S7SLOT")) {
                m_config.s7Slot = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("CONNTYPE") || key == QLatin1String("S7CONNTYPE")) {
                m_config.s7ConnType = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("CPUNO") || key == QLatin1String("YASKAWACPUNO")) {
                m_config.yaskawaCpuNo = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("DSTCHANNEL")) {
                m_config.yaskawaDstCh = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("SRCCHANNEL")) {
                m_config.yaskawaSrcCh = static_cast<quint8>(val.toUInt(nullptr, 0));
            } else if (key == QLatin1String("CONFIGFILE") || key == QLatin1String("INIFILE")) {
                configFileToLoad = val;
            }
        }
    }

    if (!configFileToLoad.isEmpty()) {
        return loadConfigFile(configFileToLoad);
    }
    return true;
}

bool PLCAccessByLAN::loadConfigFile(const QString &filePath)
{
    if (!QFile::exists(filePath)) {
        setLastError(-5, QStringLiteral("Config file not found: %1").arg(filePath));
        return false;
    }

    QSettings ini(filePath, QSettings::IniFormat);
    QMutexLocker lock(&m_cfgMutex);

    // Support both [Connection] section and root-level keys
    auto readKey = [&](const QString &key, const QVariant &def) -> QVariant {
        const QString secKey = QStringLiteral("Connection/%1").arg(key);
        if (ini.contains(secKey)) {
            return ini.value(secKey);
        }
        if (ini.contains(key)) {
            return ini.value(key);
        }
        return def;
    };

    const QString vendorStr = readKey(QStringLiteral("PLCType"), QString()).toString();
    if (!vendorStr.isEmpty()) {
        PLCVendor v;
        if (!parseVendorName(vendorStr, v)) {
            setLastError(-1, QStringLiteral("Unknown PLCType in config file: %1").arg(vendorStr));
            return false;
        }
        m_config.vendor = v;
    }

    const QString addr = readKey(QStringLiteral("Address"), QString()).toString();
    if (!addr.isEmpty()) {
        m_config.host = addr;
    }
    const QVariant portVar = readKey(QStringLiteral("Port"), QVariant());
    if (portVar.isValid()) {
        m_config.port = static_cast<quint16>(portVar.toUInt());
    }
    m_config.connectTimeoutMs = std::max(100, readKey(QStringLiteral("ConnectionTimeout"), m_config.connectTimeoutMs).toInt());
    m_config.ioTimeoutMs      = std::max(100, readKey(QStringLiteral("Timeout"), m_config.ioTimeoutMs).toInt());
    m_config.retryCount       = std::max(0, readKey(QStringLiteral("Retry"), m_config.retryCount).toInt());
    m_config.autoConnect      = readKey(QStringLiteral("AutoConnect"), m_config.autoConnect).toBool();

    const QString wo = readKey(QStringLiteral("WordOrder"), QString()).toString().toUpper();
    if (wo == QLatin1String("HIGHFIRST"))      m_config.wordOrder = PLCWordOrder::HighFirst;
    else if (wo == QLatin1String("LOWFIRST"))  m_config.wordOrder = PLCWordOrder::LowFirst;
    else if (!wo.isEmpty())                    m_config.wordOrder = PLCWordOrder::Auto;

    // Vendor-specific sections
    ini.beginGroup(QStringLiteral("Mitsubishi"));
    m_config.mcNetworkNo = static_cast<quint8>(ini.value(QStringLiteral("NetworkNo"), m_config.mcNetworkNo).toUInt());
    m_config.mcPcNo      = static_cast<quint8>(ini.value(QStringLiteral("PCNo"), m_config.mcPcNo).toUInt());
    m_config.mcIoNo      = static_cast<quint16>(ini.value(QStringLiteral("IONo"), m_config.mcIoNo).toUInt());
    m_config.mcStationNo = static_cast<quint8>(ini.value(QStringLiteral("StationNo"), m_config.mcStationNo).toUInt());
    ini.endGroup();

    ini.beginGroup(QStringLiteral("Omron"));
    m_config.finsDNA = static_cast<quint8>(ini.value(QStringLiteral("DNA"), m_config.finsDNA).toUInt());
    m_config.finsDA1 = static_cast<quint8>(ini.value(QStringLiteral("DA1"), m_config.finsDA1).toUInt());
    m_config.finsDA2 = static_cast<quint8>(ini.value(QStringLiteral("DA2"), m_config.finsDA2).toUInt());
    m_config.finsSNA = static_cast<quint8>(ini.value(QStringLiteral("SNA"), m_config.finsSNA).toUInt());
    m_config.finsSA1 = static_cast<quint8>(ini.value(QStringLiteral("SA1"), m_config.finsSA1).toUInt());
    m_config.finsSA2 = static_cast<quint8>(ini.value(QStringLiteral("SA2"), m_config.finsSA2).toUInt());
    ini.endGroup();

    ini.beginGroup(QStringLiteral("Siemens"));
    m_config.s7Rack     = static_cast<quint8>(ini.value(QStringLiteral("Rack"), m_config.s7Rack).toUInt());
    m_config.s7Slot     = static_cast<quint8>(ini.value(QStringLiteral("Slot"), m_config.s7Slot).toUInt());
    m_config.s7ConnType = static_cast<quint8>(ini.value(QStringLiteral("ConnType"), m_config.s7ConnType).toUInt());
    ini.endGroup();

    ini.beginGroup(QStringLiteral("Yaskawa"));
    m_config.yaskawaCpuNo = static_cast<quint8>(ini.value(QStringLiteral("CpuNo"), m_config.yaskawaCpuNo).toUInt());
    m_config.yaskawaDstCh = static_cast<quint8>(ini.value(QStringLiteral("DstChannel"), m_config.yaskawaDstCh).toUInt());
    m_config.yaskawaSrcCh = static_cast<quint8>(ini.value(QStringLiteral("SrcChannel"), m_config.yaskawaSrcCh).toUInt());
    ini.endGroup();

    // Optional TagID -> Device string mapping for AFVI_CommPLC compatibility
    ini.beginGroup(QStringLiteral("Tags"));
    const QStringList tagKeys = ini.childKeys();
    for (const QString &tk : tagKeys) {
        bool okId = false;
        const int id = tk.toInt(&okId);
        if (okId) {
            m_config.tagMap.insert(id, ini.value(tk).toString().trimmed());
        }
    }
    ini.endGroup();

    return true;
}

bool PLCAccessByLAN::setVendorByName(const QString &vendorName)
{
    PLCVendor v;
    if (!parseVendorName(vendorName, v)) {
        setLastError(-1, QStringLiteral("Unknown PLCType: %1").arg(vendorName));
        return false;
    }
    QMutexLocker lock(&m_cfgMutex);
    m_config.vendor = v;
    return true;
}

PLCConfig PLCAccessByLAN::config() const
{
    QMutexLocker lock(&m_cfgMutex);
    return m_config;
}

void PLCAccessByLAN::setConfig(const PLCConfig &cfg)
{
    QMutexLocker lock(&m_cfgMutex);
    m_config = cfg;
}

bool PLCAccessByLAN::executeRequest(Request &req)
{
    QMutexLocker apiLock(&m_apiMutex);
    req.cfg = config();
    const bool ok = m_worker->submit(req);
    if (!ok) {
        setLastError(req.errorCode, req.errorString);
    } else {
        setLastError(0, QString());
    }
    return ok;
}

void PLCAccessByLAN::setLastError(int code, const QString &msg)
{
    m_lastErrorCode = code;
    m_lastErrorString = msg;
}

bool PLCAccessByLAN::open()
{
    Request req;
    req.type = OpType::Connect;
    return executeRequest(req);
}

void PLCAccessByLAN::close()
{
    if (!m_worker) {
        return;
    }
    Request req;
    req.type = OpType::Disconnect;
    executeRequest(req);
}

bool PLCAccessByLAN::reconnect()
{
    close();
    return open();
}

bool PLCAccessByLAN::isConnected() const
{
    return m_worker && m_worker->isConnectedFlag();
}

bool PLCAccessByLAN::readWords(const QString &device, quint16 count, QVector<quint16> &outValues)
{
    Request req;
    req.type = OpType::ReadWords;
    req.device = resolveTagOrDevice(device, false);
    req.count = count;
    if (!executeRequest(req)) {
        return false;
    }
    outValues = req.readWords;
    return true;
}

bool PLCAccessByLAN::writeWords(const QString &device, const QVector<quint16> &values)
{
    Request req;
    req.type = OpType::WriteWords;
    req.device = resolveTagOrDevice(device, false);
    req.writeWords = values;
    return executeRequest(req);
}

bool PLCAccessByLAN::readBits(const QString &device, quint16 count, QVector<bool> &outValues)
{
    Request req;
    req.type = OpType::ReadBits;
    req.device = resolveTagOrDevice(device, true);
    req.count = count;
    if (!executeRequest(req)) {
        return false;
    }
    outValues = req.readBits;
    return true;
}

bool PLCAccessByLAN::writeBits(const QString &device, const QVector<bool> &values)
{
    Request req;
    req.type = OpType::WriteBits;
    req.device = resolveTagOrDevice(device, true);
    req.writeBits = values;
    return executeRequest(req);
}

bool PLCAccessByLAN::readWord(const QString &device, qint16 &outValue)
{
    QVector<quint16> vals;
    if (!readWords(device, 1, vals) || vals.isEmpty()) {
        return false;
    }
    outValue = static_cast<qint16>(vals[0]);
    return true;
}

bool PLCAccessByLAN::readUWord(const QString &device, quint16 &outValue)
{
    QVector<quint16> vals;
    if (!readWords(device, 1, vals) || vals.isEmpty()) {
        return false;
    }
    outValue = vals[0];
    return true;
}

bool PLCAccessByLAN::writeWord(const QString &device, quint16 value)
{
    return writeWords(device, QVector<quint16>{ value });
}

bool PLCAccessByLAN::readDWord(const QString &device, qint32 &outValue)
{
    QVector<quint16> vals;
    if (!readWords(device, 2, vals) || vals.size() < 2) {
        return false;
    }
    const bool highFirst = config().isHighWordFirst();
    const quint32 raw = highFirst
        ? ((static_cast<quint32>(vals[0]) << 16) | static_cast<quint32>(vals[1]))
        : (static_cast<quint32>(vals[0]) | (static_cast<quint32>(vals[1]) << 16));
    outValue = static_cast<qint32>(raw);
    return true;
}

bool PLCAccessByLAN::writeDWord(const QString &device, qint32 value)
{
    const quint32 raw = static_cast<quint32>(value);
    const quint16 lo = static_cast<quint16>(raw & 0xFFFFu);
    const quint16 hi = static_cast<quint16>((raw >> 16) & 0xFFFFu);
    const bool highFirst = config().isHighWordFirst();
    const QVector<quint16> vals = highFirst ? QVector<quint16>{ hi, lo }
                                            : QVector<quint16>{ lo, hi };
    return writeWords(device, vals);
}

bool PLCAccessByLAN::readFloat(const QString &device, float &outValue)
{
    qint32 raw = 0;
    if (!readDWord(device, raw)) {
        return false;
    }
    static_assert(sizeof(float) == sizeof(qint32), "float must be 32-bit IEEE754");
    std::memcpy(&outValue, &raw, sizeof(outValue));
    return true;
}

bool PLCAccessByLAN::writeFloat(const QString &device, float value)
{
    qint32 raw = 0;
    static_assert(sizeof(float) == sizeof(qint32), "float must be 32-bit IEEE754");
    std::memcpy(&raw, &value, sizeof(raw));
    return writeDWord(device, raw);
}

bool PLCAccessByLAN::readBit(const QString &device, bool &outValue)
{
    QVector<bool> vals;
    if (!readBits(device, 1, vals) || vals.isEmpty()) {
        return false;
    }
    outValue = vals[0];
    return true;
}

bool PLCAccessByLAN::writeBit(const QString &device, bool value)
{
    return writeBits(device, QVector<bool>{ value });
}

bool PLCAccessByLAN::readAsciiString(const QString &device, quint16 wordCount, QByteArray &outStr)
{
    QVector<quint16> words;
    if (!readWords(device, wordCount, words)) {
        return false;
    }
    outStr.clear();
    outStr.reserve(words.size() * 2);
    const bool highFirst = config().isHighWordFirst();
    for (quint16 w : words) {
        const char c0 = static_cast<char>(highFirst ? ((w >> 8) & 0xFF) : (w & 0xFF));
        const char c1 = static_cast<char>(highFirst ? (w & 0xFF) : ((w >> 8) & 0xFF));
        if (c0 == '\0') break;
        outStr.append(c0);
        if (c1 == '\0') break;
        outStr.append(c1);
    }
    return true;
}

bool PLCAccessByLAN::writeAsciiString(const QString &device, const QByteArray &str)
{
    if (str.isEmpty()) {
        return writeWord(device, 0);
    }
    const int wordCount = (str.size() + 1) / 2;
    QVector<quint16> words;
    words.reserve(wordCount);
    const bool highFirst = config().isHighWordFirst();

    for (int i = 0; i < str.size(); i += 2) {
        const quint8 b0 = static_cast<quint8>(str[i]);
        const quint8 b1 = (i + 1 < str.size()) ? static_cast<quint8>(str[i + 1]) : 0;
        const quint16 w = highFirst
            ? static_cast<quint16>((b0 << 8) | b1)
            : static_cast<quint16>(b0 | (b1 << 8));
        words.append(w);
    }
    return writeWords(device, words);
}

QString PLCAccessByLAN::resolveTagOrDevice(const QString &tagOrDevice, bool isBit) const
{
    const QString s = tagOrDevice.trimmed();
    bool okInt = false;
    const int id = s.toInt(&okInt);
    if (okInt) {
        return resolveTagId(id, isBit);
    }
    return s;
}

QString PLCAccessByLAN::resolveTagId(int tagId, bool isBit) const
{
    const PLCConfig cfg = config();
    auto it = cfg.tagMap.constFind(tagId);
    if (it != cfg.tagMap.constEnd() && !it.value().isEmpty()) {
        return it.value();
    }

    // Fallback default register mapping when TagID is not explicitly listed in [Tags]
    switch (cfg.vendor) {
    case PLCVendor::Mitsubishi:
    case PLCVendor::KeyenceMC:
    case PLCVendor::YaskawaMC:
        return isBit ? QStringLiteral("M%1").arg(tagId)
                     : QStringLiteral("D%1").arg(tagId);
    case PLCVendor::Omron:
        return isBit ? QStringLiteral("CIO%1.%2").arg(tagId / 16).arg(tagId % 16)
                     : QStringLiteral("DM%1").arg(tagId);
    case PLCVendor::Keyence:
        return isBit ? QStringLiteral("MR%1").arg(tagId)
                     : QStringLiteral("DM%1").arg(tagId);
    case PLCVendor::Siemens:
        return isBit ? QStringLiteral("DB1.DBX%1.%2").arg(tagId / 8).arg(tagId % 8)
                     : QStringLiteral("DB1.DBW%1").arg(tagId * 2);
    case PLCVendor::Yaskawa:
        return isBit ? QStringLiteral("MW%1.%2").arg(tagId / 16).arg(tagId % 16)
                     : QStringLiteral("MW%1").arg(tagId);
    }
    return QStringLiteral("D%1").arg(tagId);
}

int PLCAccessByLAN::lastErrorCode() const
{
    QMutexLocker lock(&m_apiMutex);
    return m_lastErrorCode;
}

QString PLCAccessByLAN::lastErrorString() const
{
    QMutexLocker lock(&m_apiMutex);
    return m_lastErrorString;
}

QString PLCAccessByLAN::summaryString() const
{
    const PLCConfig cfg = config();
    return QStringLiteral("PLCAccessByLAN [Vendor=%1, Host=%2:%3, Connected=%4, LastErr=%5 (%6)]")
        .arg(vendorToString(cfg.vendor))
        .arg(cfg.host)
        .arg(cfg.effectivePort())
        .arg(isConnected() ? QStringLiteral("Yes") : QStringLiteral("No"))
        .arg(m_lastErrorCode)
        .arg(m_lastErrorString);
}

// ============================================================================
// Sequence DLL Plugin Exported C Interface (XSeqDLLGlobal.h)
// ============================================================================
DEFFUNCEX WORD DLL_GetDLLType(void)
{
    return DLLSeqDLLVarMode;
}

DEFFUNCEX bool _cdecl DLL_GetName(QString &str)
{
    str = QStringLiteral("PLCAccessByLAN");
    return true;
}

DEFFUNCEX WORD _cdecl DLL_GetVersion(void)
{
    return 1;
}

DEFFUNCEX bool DLL_CheckCopyright(QString &CopyrightString)
{
    CopyrightString = QStringLiteral("Copyright(c) PLCAccessByLAN");
    return true;
}

DEFFUNCEX const char *DLL_GetExplain(void)
{
    return "LAN communication between PLC (Mitsubishi/OMRON/Keyence/Siemens/Yaskawa) and PC using QTcpSocket";
}

DEFFUNCEX void DLLSeq_GetDLLVersion(char *buff)
{
    if (buff != nullptr) {
        std::snprintf(buff, 256, "PLCAccessByLAN 1.0");
    }
}

DEFFUNCEX void *DLLSeq_Initial(LayersBase *Base, const QString &Param)
{
    Q_UNUSED(Base)
    auto *plc = new PLCAccessByLAN(Param);
    return static_cast<void *>(plc);
}

DEFFUNCEX bool DLLSeq_Cmd(void *handle, QApplication &App, const QString &cmdstr)
{
    Q_UNUSED(App)
    if (handle == nullptr) {
        return false;
    }
    auto *plc = static_cast<PLCAccessByLAN *>(handle);

    if (cmdstr == QLatin1String("GetStatus") || cmdstr == QLatin1String("IsConnected")) {
        return plc->isConnected();
    }
    if (cmdstr == QLatin1String("Open") || cmdstr == QLatin1String("Connect")) {
        return plc->open();
    }
    if (cmdstr == QLatin1String("Close") || cmdstr == QLatin1String("Disconnect")) {
        plc->close();
        return true;
    }
    if (cmdstr == QLatin1String("Reconnect")) {
        return plc->reconnect();
    }
    return false;
}

DEFFUNCEX bool DLLSeq_CmdStr(void *handle, QApplication &App,
                             const QString &cmdstr, const QByteArray &datastr)
{
    Q_UNUSED(App)
    if (handle == nullptr) {
        return false;
    }
    auto *plc = static_cast<PLCAccessByLAN *>(handle);
    const QString arg = QString::fromUtf8(datastr).trimmed();

    if (cmdstr == QLatin1String("InitPort")) {
        // Supports either INI file path (AFVI_CommPLC compatible) or "Key=Value;" string
        if (!plc->configureFromParamString(arg)) {
            return false;
        }
        return plc->open();
    }
    if (cmdstr == QLatin1String("SetParam")) {
        return plc->configureFromParamString(arg);
    }
    if (cmdstr == QLatin1String("LoadConfig")) {
        return plc->loadConfigFile(arg);
    }
    if (cmdstr == QLatin1String("SetPLCType")) {
        return plc->setVendorByName(arg);
    }
    if (cmdstr == QLatin1String("WriteWord") || cmdstr == QLatin1String("SetRegInt")) {
        // Format: "D100=123" or "D100,123"
        const int sep = arg.indexOf(QLatin1Char('=')) >= 0
                            ? arg.indexOf(QLatin1Char('='))
                            : arg.indexOf(QLatin1Char(','));
        if (sep <= 0) return false;
        bool ok = false;
        const int val = arg.mid(sep + 1).trimmed().toInt(&ok, 0);
        if (!ok) return false;
        return plc->writeWord(arg.left(sep).trimmed(), static_cast<quint16>(val & 0xFFFF));
    }
    if (cmdstr == QLatin1String("WriteBit") || cmdstr == QLatin1String("SetBit")) {
        const int sep = arg.indexOf(QLatin1Char('=')) >= 0
                            ? arg.indexOf(QLatin1Char('='))
                            : arg.indexOf(QLatin1Char(','));
        if (sep <= 0) return false;
        const int val = arg.mid(sep + 1).trimmed().toInt();
        return plc->writeBit(arg.left(sep).trimmed(), val != 0);
    }
    if (cmdstr == QLatin1String("WriteDWord")) {
        const int sep = arg.indexOf(QLatin1Char('=')) >= 0
                            ? arg.indexOf(QLatin1Char('='))
                            : arg.indexOf(QLatin1Char(','));
        if (sep <= 0) return false;
        bool ok = false;
        const qint32 val = arg.mid(sep + 1).trimmed().toInt(&ok, 0);
        if (!ok) return false;
        return plc->writeDWord(arg.left(sep).trimmed(), val);
    }
    if (cmdstr == QLatin1String("WriteFloat")) {
        const int sep = arg.indexOf(QLatin1Char('=')) >= 0
                            ? arg.indexOf(QLatin1Char('='))
                            : arg.indexOf(QLatin1Char(','));
        if (sep <= 0) return false;
        bool ok = false;
        const float val = arg.mid(sep + 1).trimmed().toFloat(&ok);
        if (!ok) return false;
        return plc->writeFloat(arg.left(sep).trimmed(), val);
    }
    if (cmdstr == QLatin1String("WriteString")) {
        const int sep = arg.indexOf(QLatin1Char('=')) >= 0
                            ? arg.indexOf(QLatin1Char('='))
                            : arg.indexOf(QLatin1Char(','));
        if (sep <= 0) return false;
        return plc->writeAsciiString(arg.left(sep).trimmed(), arg.mid(sep + 1).toLatin1());
    }
    return false;
}

DEFFUNCEX bool DLLSeq_CmdStrInt(void *handle, QApplication &App,
                                const QString &cmdstr, const QByteArray &datastr, int *data)
{
    Q_UNUSED(App)
    if (handle == nullptr || data == nullptr) {
        return false;
    }
    auto *plc = static_cast<PLCAccessByLAN *>(handle);
    const QString dev = QString::fromUtf8(datastr).trimmed();

    if (cmdstr == QLatin1String("GetRegInt") || cmdstr == QLatin1String("ReadWord")
        || cmdstr == QLatin1String("ReadInt16")) {
        qint16 val = 0;
        if (!plc->readWord(dev, val)) return false;
        *data = static_cast<int>(val);
        return true;
    }
    if (cmdstr == QLatin1String("ReadUWord") || cmdstr == QLatin1String("ReadUInt16")) {
        quint16 val = 0;
        if (!plc->readUWord(dev, val)) return false;
        *data = static_cast<int>(val);
        return true;
    }
    if (cmdstr == QLatin1String("SetRegInt") || cmdstr == QLatin1String("WriteWord")
        || cmdstr == QLatin1String("WriteInt16")) {
        return plc->writeWord(dev, static_cast<quint16>(*data & 0xFFFF));
    }
    if (cmdstr == QLatin1String("ReadDWord") || cmdstr == QLatin1String("ReadInt32")) {
        qint32 val = 0;
        if (!plc->readDWord(dev, val)) return false;
        *data = static_cast<int>(val);
        return true;
    }
    if (cmdstr == QLatin1String("WriteDWord") || cmdstr == QLatin1String("WriteInt32")) {
        return plc->writeDWord(dev, static_cast<qint32>(*data));
    }
    if (cmdstr == QLatin1String("ReadBit") || cmdstr == QLatin1String("GetBit")) {
        bool bit = false;
        if (!plc->readBit(dev, bit)) return false;
        *data = bit ? 1 : 0;
        return true;
    }
    if (cmdstr == QLatin1String("WriteBit") || cmdstr == QLatin1String("SetBit")) {
        return plc->writeBit(dev, (*data != 0));
    }
    return false;
}

DEFFUNCEX bool DLLSeq_CmdStrRet(void *handle, QApplication &App,
                                const QString &cmdstr, const QByteArray &datastr, QByteArray &Buff)
{
    Q_UNUSED(App)
    if (handle == nullptr) {
        return false;
    }
    auto *plc = static_cast<PLCAccessByLAN *>(handle);
    const QString arg = QString::fromUtf8(datastr).trimmed();

    if (cmdstr == QLatin1String("GetLastError")) {
        Buff = plc->lastErrorString().toUtf8();
        return true;
    }
    if (cmdstr == QLatin1String("GetConfig")) {
        Buff = plc->summaryString().toUtf8();
        return true;
    }
    if (cmdstr == QLatin1String("ReadFloat")) {
        float val = 0.0f;
        if (!plc->readFloat(arg, val)) return false;
        Buff = QByteArray::number(static_cast<double>(val), 'g', 7);
        return true;
    }
    if (cmdstr == QLatin1String("WriteFloat")) {
        const int sep = arg.indexOf(QLatin1Char('=')) >= 0
                            ? arg.indexOf(QLatin1Char('='))
                            : arg.indexOf(QLatin1Char(','));
        if (sep <= 0) return false;
        bool ok = false;
        const float val = arg.mid(sep + 1).trimmed().toFloat(&ok);
        if (!ok || !plc->writeFloat(arg.left(sep).trimmed(), val)) return false;
        Buff = QByteArrayLiteral("OK");
        return true;
    }
    if (cmdstr == QLatin1String("ReadWords")) {
        // arg format: "D100,4"
        const QStringList parts = arg.split(QLatin1Char(','), Qt::SkipEmptyParts);
        if (parts.isEmpty()) return false;
        const quint16 count = (parts.size() >= 2) ? static_cast<quint16>(parts[1].trimmed().toUInt()) : 1;
        QVector<quint16> words;
        if (!plc->readWords(parts[0].trimmed(), count, words)) return false;
        QStringList strVals;
        strVals.reserve(words.size());
        for (quint16 w : words) {
            strVals.append(QString::number(w));
        }
        Buff = strVals.join(QLatin1Char(',')).toLatin1();
        return true;
    }
    if (cmdstr == QLatin1String("ReadString")) {
        // arg format: "D100,8" (head device, word count)
        const QStringList parts = arg.split(QLatin1Char(','), Qt::SkipEmptyParts);
        if (parts.size() < 2) return false;
        const quint16 wordCount = static_cast<quint16>(parts[1].trimmed().toUInt());
        return plc->readAsciiString(parts[0].trimmed(), wordCount, Buff);
    }
    return false;
}

DEFFUNCEX bool DLLSeq_CmdStrRetInt(void *handle, QApplication &App,
                                   const QString &cmdstr, const QByteArray &datastr,
                                   QByteArray &Buff, int *data)
{
    Q_UNUSED(App)
    if (handle == nullptr || data == nullptr) {
        return false;
    }
    auto *plc = static_cast<PLCAccessByLAN *>(handle);
    const QString dev = QString::fromUtf8(datastr).trimmed();

    if (cmdstr == QLatin1String("ReadWords")) {
        if (*data <= 0) return false;
        QVector<quint16> words;
        if (!plc->readWords(dev, static_cast<quint16>(*data), words)) return false;
        QStringList strVals;
        strVals.reserve(words.size());
        for (quint16 w : words) {
            strVals.append(QString::number(w));
        }
        Buff = strVals.join(QLatin1Char(',')).toLatin1();
        return true;
    }
    if (cmdstr == QLatin1String("ReadString")) {
        if (*data <= 0) return false;
        return plc->readAsciiString(dev, static_cast<quint16>(*data), Buff);
    }
    return false;
}

DEFFUNCEX bool DLLSeq_CmdInt(void *handle, QApplication &App,
                             const QString &cmdstr, int *data)
{
    Q_UNUSED(App)
    if (handle == nullptr || data == nullptr) {
        return false;
    }
    auto *plc = static_cast<PLCAccessByLAN *>(handle);

    if (cmdstr == QLatin1String("GetStatus")) {
        *data = plc->isConnected() ? 1 : 0;
        return true;
    }
    if (cmdstr == QLatin1String("GetLastErrorCode")) {
        *data = plc->lastErrorCode();
        return true;
    }
    return false;
}

DEFFUNCEX bool DLLSeq_CmdInt2(void *handle, QApplication &App,
                              const QString &cmdstr, int *data1, int *data2)
{
    Q_UNUSED(App)
    if (handle == nullptr || data1 == nullptr || data2 == nullptr) {
        return false;
    }
    auto *plc = static_cast<PLCAccessByLAN *>(handle);
    const int tagId = *data1;

    if (cmdstr == QLatin1String("GetRegInt") || cmdstr == QLatin1String("ReadWord")) {
        qint16 val = 0;
        if (!plc->readWord(plc->resolveTagId(tagId, false), val)) return false;
        *data2 = static_cast<int>(val);
        return true;
    }
    if (cmdstr == QLatin1String("SetRegInt") || cmdstr == QLatin1String("WriteWord")) {
        return plc->writeWord(plc->resolveTagId(tagId, false), static_cast<quint16>(*data2 & 0xFFFF));
    }
    if (cmdstr == QLatin1String("ReadBit") || cmdstr == QLatin1String("GetBit")) {
        bool bit = false;
        if (!plc->readBit(plc->resolveTagId(tagId, true), bit)) return false;
        *data2 = bit ? 1 : 0;
        return true;
    }
    if (cmdstr == QLatin1String("WriteBit") || cmdstr == QLatin1String("SetBit")) {
        return plc->writeBit(plc->resolveTagId(tagId, true), (*data2 != 0));
    }
    return false;
}

DEFFUNCEX void DLL_TransmitDirectly(void *handle, GUIDirectMessage *packet)
{
    Q_UNUSED(handle)
    Q_UNUSED(packet)
}

DEFFUNCEX void DLLSeq_Close(void *handle)
{
    if (handle != nullptr) {
        auto *plc = static_cast<PLCAccessByLAN *>(handle);
        plc->close();
        delete plc;
    }
}

DEFFUNCEX void DLLSeq_DebugShow(void *handle, QApplication &App)
{
    Q_UNUSED(App)
    if (handle != nullptr) {
        auto *plc = static_cast<PLCAccessByLAN *>(handle);
        qDebug().noquote() << plc->summaryString();
    }
}
