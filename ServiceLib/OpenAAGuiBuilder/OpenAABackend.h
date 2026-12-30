#pragma once

#include "LayoutSchema.h"

#include <QColor>
#include <QFont>
#include <QHash>
#include <QString>
#include <QStringList>

class QWidget;
class EntryPointBase;
class LayersBase;
class GUIInitializer;
class GUIInstancePack;
class GUIItemInstance;
class GUIFormBase;
class StructList;
class StructListPack;
class RootNameListContainer;

struct BackendConfig
{
    QString guiDllDir;
    QString userPath;
    bool loadAllDlls = false;
};

class OpenAABackend
{
public:
    OpenAABackend();
    ~OpenAABackend();

    OpenAABackend(const OpenAABackend &) = delete;
    OpenAABackend &operator=(const OpenAABackend &) = delete;

    // Initialize EntryPoint, LayersBase, GUIInitializer, and load required GUI plugin DLLs.
    bool initialize(
        const BackendConfig &config,
        const LayoutDocument &doc,
        QString &errorOut,
        QStringList &warnings);

    // Create a fresh GUIInstancePack with root MainGUIFormBase sized to (screenWidth, screenHeight).
    bool resetWorkspace(int screenWidth, int screenHeight, QString &errorOut);

    // Instantiate one component from its loaded GUI DLL, bind parent/tab page, and apply properties.
    bool createComponent(
        const ComponentSpec &spec,
        QStringList &warnings,
        QString &errorOut);

    // Finalize all created widgets (AfterPrepare, geometry sync, and event processing).
    bool finalizeWorkspace(QString &errorOut);

    // Serialize GUIInstancePack using OpenAA6's native GUIInstancePack::SaveInstances() (Ver 10002).
    bool saveGuiFile(const QString &outputGuiPath, QString &errorOut);

    // Capture an offscreen Qt rendering of the assembled MainGUIFormBase to PNG.
    bool capturePreviewPng(const QString &outputPngPath, QString &errorOut);

    void shutdown();

private:
    struct CreatedNode
    {
        GUIItemInstance *item = nullptr;
        ComponentSpec spec;
    };

    bool loadDllsFromDirectory(
        const QString &dllDirPath,
        RootNameListContainer *shouldLoadList,
        QString &errorOut,
        QStringList &warnings);

    void registerLoadedDllsIntoRootList();

    bool resolveParentBinding(
        const ComponentSpec &spec,
        QWidget *&parentWidgetOut,
        int &parentInstanceIdOut,
        QStringList &warnings);

    bool applyPropertiesViaStructList(
        GUIItemInstance *itemInst,
        const ComponentSpec &spec,
        QStringList &warnings);

    static StructList *findStructItemByRoute(StructListPack &pack, const QString &route);
    static bool assignStructValue(StructList *item, const QJsonValue &jsonVal, QString &errorOut);
    static QStringList jsonValueToStringList(const QJsonValue &val);
    static QColor jsonValueToColor(const QJsonValue &val);
    static QFont jsonValueToFont(const QJsonValue &val, const QFont &fallbackFont);

    EntryPointBase *m_entryPoint = nullptr;
    LayersBase *m_layersBase = nullptr;
    GUIInitializer *m_guiInitializer = nullptr;
    GUIInstancePack *m_instancePack = nullptr;
    GUIItemInstance *m_rootItem = nullptr;
    GUIFormBase *m_mainForm = nullptr;

    QHash<QString, CreatedNode> m_createdNodes;
    int m_nextInstanceId = 1;
    int m_nextFormBaseId = 1;
    bool m_initialized = false;
};
