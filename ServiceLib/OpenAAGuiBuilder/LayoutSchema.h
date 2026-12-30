#pragma once

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>

struct ComponentSpec
{
    QString dllRoot;
    QString dllName;
    QString instanceName;
    QString parentInstance;
    QString tabName;
    QString zone;
    QString containerType;
    QString childDirection;
    QString labelText;
    QString roleJa;
    QString alignment;
    QStringList tabs;
    QJsonObject properties;

    int x = 0;
    int y = 0;
    int width = 100;
    int height = 40;
    int absX = 0;
    int absY = 0;
};

struct LayoutDocument
{
    int screenWidth = 1920;
    int screenHeight = 1080;
    QString resolution;
    QString mode;
    QString detectedDefect;
    QString recommendedAlgorithm;
    QString analysisSummary;
    QList<ComponentSpec> components;
};

struct LayoutParseResult
{
    bool success = false;
    LayoutDocument document;
    QString errorMessage;
    QStringList warnings;
};

class LayoutSchema
{
public:
    // Load, validate, and topologically sort an *_openaa_layout.json file.
    static LayoutParseResult loadFromFile(const QString &jsonFilePath);

    // Parse, validate, and topologically sort raw UTF-8 JSON bytes.
    static LayoutParseResult parseJsonBytes(const QByteArray &jsonBytes);
};
