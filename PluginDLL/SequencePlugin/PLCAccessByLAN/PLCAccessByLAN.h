/*
 * PLCAccessByLAN - Cross-platform Qt LAN PLC Communication Sequence DLL Plugin
 *
 * Uses QTcpSocket exclusively (no Windows-specific APIs, no external libraries, no Modbus).
 * Thread-safe: QTcpSocket is created and operated strictly inside a dedicated worker QThread
 * so calls from GUI thread (DLLSeq_Initial / DLLSeq_Close) and Sequence thread (DLLSeq_Cmd*)
 * never trigger Qt cross-thread socket notifier errors on Windows, Linux, or Raspberry Pi.
 */

#ifndef PLCACCESSBYLAN_H
#define PLCACCESSBYLAN_H

#include "plcaccessbylan_global.h"

#include <QByteArray>
#include <QHash>
#include <QMutex>
#include <QString>
#include <QThread>
#include <QVector>
#include <QWaitCondition>
#include <QtGlobal>

#include <atomic>
#include <memory>

class QTcpSocket;

enum class PLCVendor {
    Mitsubishi = 0, // Mitsubishi MELSEC (Q / iQ-R / iQ-F / L) - MC Protocol 3E Binary
    Omron      = 1, // OMRON (CJ / CS / CP / NJ / NX) - FINS/TCP
    Keyence    = 2, // Keyence (KV series) - Upper Link (ASCII over TCP)
    KeyenceMC  = 3, // Keyence (KV series) - MC Protocol 3E Binary Compatible Mode
    Siemens    = 4, // Siemens (S7-300 / 400 / 1200 / 1500) - S7comm (ISO-on-TCP)
    Yaskawa    = 5, // Yaskawa (MP2000 / MP3000 / 218IF) - Extended MEMOBUS (218 Header)
    YaskawaMC  = 6  // Yaskawa (MP series) - MC Protocol 3E Binary Compatible Mode
};

enum class PLCWordOrder {
    Auto      = 0, // Vendor default (Siemens=HighFirst, others=LowFirst)
    LowFirst  = 1, // Word0 = Low16, Word1 = High16 (Mitsubishi/OMRON/Keyence/Yaskawa)
    HighFirst = 2  // Word0 = High16, Word1 = Low16 (Siemens big-endian)
};

struct PLCConfig {
    PLCVendor    vendor           = PLCVendor::Mitsubishi;
    QString      host             = QStringLiteral("192.168.1.39");
    quint16      port             = 0;      // 0 = vendor default port
    int          connectTimeoutMs = 2000;
    int          ioTimeoutMs      = 1000;
    int          retryCount       = 1;
    bool         autoConnect      = true;
    PLCWordOrder wordOrder        = PLCWordOrder::Auto;

    // Mitsubishi / MC Protocol 3E parameters
    quint8       mcNetworkNo      = 0x00;
    quint8       mcPcNo           = 0xFF;
    quint16      mcIoNo           = 0x03FF;
    quint8       mcStationNo      = 0x00;

    // OMRON FINS/TCP parameters (da1=0 / sa1=0 => auto-assigned during FINS/TCP handshake)
    quint8       finsDNA          = 0x00;
    quint8       finsDA1          = 0x00;
    quint8       finsDA2          = 0x00;
    quint8       finsSNA          = 0x00;
    quint8       finsSA1          = 0x00;
    quint8       finsSA2          = 0x00;

    // Siemens S7comm parameters
    quint8       s7Rack           = 0;
    quint8       s7Slot           = 1;      // S7-1200/1500: 1, S7-300: 2
    quint8       s7ConnType       = 0x01;   // 0x01: PG, 0x02: OP, 0x03: S7 Basic

    // Yaskawa Extended MEMOBUS (218 header) parameters
    quint8       yaskawaCpuNo     = 1;      // 1..4 (encoded as cpuNo << 4)
    quint8       yaskawaDstCh     = 0x00;
    quint8       yaskawaSrcCh     = 0x00;

    // Optional numeric TagID -> Device string map (for AFVI_CommPLC compatibility)
    QHash<int, QString> tagMap;

    quint16 effectivePort() const;
    bool isHighWordFirst() const;
};

class PLCACCESSBYLAN_EXPORT PLCAccessByLAN
{
public:
    static QString DefaultCommParam;

    PLCAccessByLAN();
    explicit PLCAccessByLAN(const QString &param);
    ~PLCAccessByLAN();

    PLCAccessByLAN(const PLCAccessByLAN &) = delete;
    PLCAccessByLAN &operator=(const PLCAccessByLAN &) = delete;

    // Configuration
    bool configureFromParamString(const QString &param);
    bool loadConfigFile(const QString &filePath);
    bool setVendorByName(const QString &vendorName);
    PLCConfig config() const;
    void setConfig(const PLCConfig &cfg);

    static bool parseVendorName(const QString &name, PLCVendor &outVendor);
    static QString vendorToString(PLCVendor vendor);
    static quint16 defaultPortForVendor(PLCVendor vendor);

    // Connection management
    bool open();
    void close();
    bool reconnect();
    bool isConnected() const;

    // Word / Bit / Typed Register Access (synchronous, thread-safe)
    bool readWords(const QString &device, quint16 count, QVector<quint16> &outValues);
    bool writeWords(const QString &device, const QVector<quint16> &values);

    bool readBits(const QString &device, quint16 count, QVector<bool> &outValues);
    bool writeBits(const QString &device, const QVector<bool> &values);

    bool readWord(const QString &device, qint16 &outValue);
    bool readUWord(const QString &device, quint16 &outValue);
    bool writeWord(const QString &device, quint16 value);

    bool readDWord(const QString &device, qint32 &outValue);
    bool writeDWord(const QString &device, qint32 value);

    bool readFloat(const QString &device, float &outValue);
    bool writeFloat(const QString &device, float value);

    bool readBit(const QString &device, bool &outValue);
    bool writeBit(const QString &device, bool value);

    bool readAsciiString(const QString &device, quint16 wordCount, QByteArray &outStr);
    bool writeAsciiString(const QString &device, const QByteArray &str);

    // TagID / Device resolution (for AFVI_CommPLC compatibility)
    QString resolveTagOrDevice(const QString &tagOrDevice, bool isBit = false) const;
    QString resolveTagId(int tagId, bool isBit = false) const;

    // Diagnostics
    int lastErrorCode() const;
    QString lastErrorString() const;
    QString summaryString() const;

private:
    class WorkerThread;

    enum class OpType {
        None,
        Connect,
        Disconnect,
        ReadWords,
        WriteWords,
        ReadBits,
        WriteBits
    };

    struct Request {
        OpType           type = OpType::None;
        PLCConfig        cfg;
        QString          device;
        quint16          count = 0;
        QVector<quint16> writeWords;
        QVector<bool>    writeBits;

        // Results
        bool             ok = false;
        int              errorCode = 0;
        QString          errorString;
        QVector<quint16> readWords;
        QVector<bool>    readBits;
    };

    bool executeRequest(Request &req);
    void setLastError(int code, const QString &msg);

    mutable QMutex m_apiMutex;
    mutable QMutex m_cfgMutex;
    PLCConfig      m_config;
    int            m_lastErrorCode = 0;
    QString        m_lastErrorString;

    std::unique_ptr<WorkerThread> m_worker;
};

#endif // PLCACCESSBYLAN_H
