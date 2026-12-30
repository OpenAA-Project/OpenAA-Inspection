#pragma once

#include <QString>
#include <QStringList>

struct GuiBuildOptions
{
    QString inputJsonPath;
    QString outputGuiPath;
    QString outputPreviewPngPath;
    QString reportJsonPath;
    QString guiDllDir;
    QString userPath;
    bool loadAllDlls = false;
    bool validateOnly = false;
};

struct GuiBuildReport
{
    bool success = false;
    QString errorMessage;
    int totalComponents = 0;
    int createdComponents = 0;
    int screenWidth = 0;
    int screenHeight = 0;
    QString outputGuiPath;
    QString outputPreviewPngPath;
    QStringList warnings;
};

class GuiBuilder
{
public:
    GuiBuilder() = default;

    // Run the full JSON -> OpenAA .gui (+ optional preview PNG) conversion pipeline.
    GuiBuildReport execute(const GuiBuildOptions &options);

    // Write machine-readable JSON report for Python/Gradio callers.
    static bool writeReportJson(const QString &reportPath, const GuiBuildReport &report, QString &errorOut);
};
