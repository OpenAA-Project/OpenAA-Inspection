#include "OpenAABackend.h"

#include <QApplication>
#include <QByteArray>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QLibrary>
#include <QPixmap>
#include <QSet>
#include <QStackedWidget>
#include <QTabWidget>
#include <QWidget>

#include <cstdio>

#include "XDataInLayer.h"
#include "XEntryPoint.h"
#include "XErrorCode.h"
#include "XGUI.h"
#include "XGUIFormBase.h"
#include "XGUIInterfaceDLL.h"
#include "XGeneralFunc.h"
#include "XIntClass.h"

OpenAABackend::OpenAABackend() = default;

OpenAABackend::~OpenAABackend()
{
    shutdown();
}

bool OpenAABackend::initialize(
    const BackendConfig &config,
    const LayoutDocument &doc,
    QString &errorOut,
    QStringList &warnings)
{
    if (m_initialized) {
        return true;
    }

    const QString userPath = config.userPath.isEmpty() ? QDir::currentPath() : config.userPath;
    if (!QDir(userPath).exists()) {
        errorOut = QStringLiteral("User path does not exist: %1").arg(userPath);
        return false;
    }
    QDir::setCurrent(userPath);

    // 1. Create OpenAA EntryPoint and LayersBase using MakeEntryPointForGlobal() from XGUI.h.
    m_entryPoint = MakeEntryPointForGlobal();
    if (m_entryPoint == nullptr) {
        errorOut = QStringLiteral("MakeEntryPointForGlobal() returned null.");
        shutdown();
        return false;
    }

    // Construct LayersBase matching XDataInLayer.h (StartThreadWriteMode = false for CLI builder).
    m_layersBase = new LayersBase(m_entryPoint, userPath, userPath, false);
    m_entryPoint->SetLayersBase(m_layersBase);

    // 2. Initialize LayersBase without requiring a Firebird database connection (NoDatabase = true).
    QString layerInitMsg;
    if (!m_layersBase->Initial(layerInitMsg, true)) {
        warnings.append(QStringLiteral("LayersBase::Initial(NoDatabase=true) note: %1").arg(layerInitMsg));
    }

    // 3. Create and attach GUIInitializer.
    m_guiInitializer = new GUIInitializer(m_layersBase);
    m_layersBase->SetGUIInitializer(m_guiInitializer);

    // 4. Build ShouldLoadList from the layout JSON so only needed DLLs are fully initialized
    //    (unless --load-all-dlls is explicitly requested).
    RootNameListContainer shouldLoadList;
    QSet<QString> seenPairs;
    for (const ComponentSpec &comp : doc.components) {
        const QString key = comp.dllRoot + QLatin1Char('/') + comp.dllName;
        if (!seenPairs.contains(key)) {
            seenPairs.insert(key);
            shouldLoadList.AppendList(new RootNameList(comp.dllRoot, comp.dllName));
        }
    }
    RootNameListContainer *filterListPtr = config.loadAllDlls ? nullptr : &shouldLoadList;

    // 5. Load GUI plugin DLLs.
    if (!config.guiDllDir.isEmpty()) {
        if (!loadDllsFromDirectory(config.guiDllDir, filterListPtr, errorOut, warnings)) {
            shutdown();
            return false;
        }
        registerLoadedDllsIntoRootList();

        // Apply Replace.def remapping if present in the working directory (matching GUIInitializer::Initial).
        const QString replaceDefPath = QDir(userPath).filePath(QStringLiteral("Replace.def"));
        if (QFile::exists(replaceDefPath)) {
            const QByteArray localPath = QFile::encodeName(replaceDefPath);
            std::FILE *fp = std::fopen(localPath.constData(), "rt");
            if (fp != nullptr) {
                m_guiInitializer->LoadReplaceNameList(fp);
                std::fclose(fp);
            }
        }
    } else {
        // Use OpenAA's default GUIInitializer::Initial() paths (DefGUIPath, etc.) relative to userPath.
        DWORD errCode = 0;
        QString initErr;
        if (!m_guiInitializer->Initial(m_layersBase, errCode, initErr, true, filterListPtr)) {
            errorOut = QStringLiteral("GUIInitializer::Initial() failed (code %1): %2")
                           .arg(static_cast<qulonglong>(errCode))
                           .arg(initErr);
            shutdown();
            return false;
        }
    }

    m_initialized = true;
    return true;
}

bool OpenAABackend::loadDllsFromDirectory(
    const QString &dllDirPath,
    RootNameListContainer *shouldLoadList,
    QString &errorOut,
    QStringList &warnings)
{
    QDir dir(dllDirPath);
    if (!dir.exists()) {
        errorOut = QStringLiteral("GUI DLL directory does not exist: %1").arg(dllDirPath);
        return false;
    }

    const QString savedCwd = QDir::currentPath();
    const QString pattern = QStringLiteral("*.") + GetDynamicFileExt();
    const QStringList files = dir.entryList(QStringList{pattern}, QDir::Files, QDir::Name);

    int loadedCount = 0;
    for (const QString &fileName : files) {
        const QString fullPath = dir.absoluteFilePath(fileName);
        if (!QLibrary::isLibrary(fullPath)) {
            continue;
        }

        auto *dllItem = new GuiDLLItem(m_layersBase);
        QDir::setCurrent(savedCwd);

        DWORD errCode = 0;
        if (!dllItem->LoadDLL(m_layersBase, fullPath, errCode, shouldLoadList)) {
            if (errCode != Error_NotInShouldLoadList) {
                warnings.append(
                    QStringLiteral("Skipped GUI DLL '%1' (code %2): %3")
                        .arg(fileName)
                        .arg(static_cast<qulonglong>(errCode))
                        .arg(dllItem->Error));
            }
            delete dllItem;
            continue;
        }

        m_guiInitializer->GuiDLLPack->AppendList(dllItem);
        ++loadedCount;
    }

    QDir::setCurrent(savedCwd);

    if (loadedCount == 0) {
        errorOut = QStringLiteral("No matching OpenAA GUI plugin DLLs were loaded from: %1").arg(dllDirPath);
        return false;
    }
    return true;
}

void OpenAABackend::registerLoadedDllsIntoRootList()
{
    m_guiInitializer->RootList.RemoveAll();
    for (GuiDLLItem *dll = m_guiInitializer->GuiDLLPack->GetFirst(); dll != nullptr; dll = dll->GetNext()) {
        bool foundRoot = false;
        for (GUIRootClassified *rootEntry = m_guiInitializer->RootList.GetFirst();
             rootEntry != nullptr;
             rootEntry = rootEntry->GetNext()) {
            if (rootEntry->Root == dll->RootName) {
                rootEntry->NameList.AppendList(new GUINameClassified(dll));
                foundRoot = true;
                break;
            }
        }
        if (!foundRoot) {
            auto *newRoot = new GUIRootClassified(dll->RootName);
            newRoot->NameList.AppendList(new GUINameClassified(dll));
            m_guiInitializer->RootList.AppendList(newRoot);
        }
    }
}

bool OpenAABackend::resetWorkspace(int screenWidth, int screenHeight, QString &errorOut)
{
    if (!m_initialized || m_layersBase == nullptr || m_guiInitializer == nullptr) {
        errorOut = QStringLiteral("OpenAABackend is not initialized.");
        return false;
    }

    m_createdNodes.clear();
    m_mainForm = nullptr;
    m_rootItem = nullptr;
    m_instancePack = nullptr;
    m_guiInitializer->GUIInstanceRoot.RemoveAll();

    // 1. Create GUIInstancePack(LayersBase*, GUIInitializer*) and register it in GUIInitializer.
    m_instancePack = new GUIInstancePack(m_layersBase, m_guiInitializer);
    m_guiInitializer->GUIInstanceRoot.AppendList(m_instancePack);

    // 2. Append the root MainForm GUIItemInstance as the FIRST entry (Nk == 0) in GUIInstancePack.
    //    Critical invariants from XGUI.cpp:
    //    - Root item has DLLAccess == nullptr (SaveInstance writes DLLAccessExist = false).
    //    - Root InstanceID = 1, ParentInstanceID = 0 (prevents self-recursion in SetupInstance).
    //    - Root FormBaseID MUST remain 0 because CreateMainForm() leaves MainGUIFormBase::FormBaseID at 0,
    //      so top-level children get ChildNumber == 0 and GetChildNumberWidget(MainForm, 0) resolves MainForm.
    m_rootItem = new GUIItemInstance(m_instancePack, nullptr);
    m_rootItem->InstanceID = 1;
    m_rootItem->ParentInstanceID = 0;
    m_rootItem->FormBaseID = 0;
    m_rootItem->ChildNumber = -1;
    m_rootItem->GUIPositionX1 = 0;
    m_rootItem->GUIPositionY1 = 0;
    m_rootItem->GUIPositionX2 = screenWidth - 1;
    m_rootItem->GUIPositionY2 = screenHeight - 1;
    m_rootItem->tmpName = QStringLiteral("MainForm");
    m_rootItem->tmpAlignment = QStringLiteral("None");
    m_instancePack->NPListPack<GUIItemInstance>::AppendList(m_rootItem);

    m_nextInstanceId = 2;
    m_nextFormBaseId = 1;

    // 3. Create the actual MainGUIFormBase via GUIInstancePack::CreateMainForm().
    //    Use _None so exact (0, 0, screenWidth, screenHeight) geometry is preserved.
    m_mainForm = m_instancePack->CreateMainForm(m_layersBase, GUIInstancePack::_None, true);
    if (m_mainForm == nullptr) {
        errorOut = QStringLiteral("GUIInstancePack::CreateMainForm() returned null.");
        return false;
    }

    m_mainForm->Set(m_guiInitializer, m_instancePack);
    m_mainForm->SetName(QStringLiteral("MainForm"));
    m_mainForm->SetAlignment(QStringLiteral("None"));
    m_mainForm->SetFormBaseID(0);
    m_mainForm->setGeometry(0, 0, screenWidth, screenHeight);
    m_layersBase->SetGUIInstancePack(m_instancePack);
    m_layersBase->SetMainForm(m_mainForm);
    return true;
}

bool OpenAABackend::createComponent(
    const ComponentSpec &spec,
    QStringList &warnings,
    QString &errorOut)
{
    if (m_instancePack == nullptr || m_mainForm == nullptr || m_rootItem == nullptr) {
        errorOut = QStringLiteral("Workspace has not been reset before creating components.");
        return false;
    }

    // GUIInitializer::Search takes non-const QString& (may rewrite via Replace.def).
    QString lookupRoot = spec.dllRoot;
    QString lookupName = spec.dllName;
    GuiDLLItem *dllItem = m_guiInitializer->Search(lookupRoot, lookupName);
    if (dllItem == nullptr) {
        warnings.append(
            QStringLiteral("GUI DLL not found: %1/%2 (instance '%3') - skipped.")
                .arg(spec.dllRoot, spec.dllName, spec.instanceName));
        return true;
    }
    dllItem->UsedInGUI = true;

    QWidget *parentWidget = nullptr;
    int parentInstanceId = m_rootItem->InstanceID;
    resolveParentBinding(spec, parentWidget, parentInstanceId, warnings);

    // 1. Create GUIItemInstance and initialize it (creates GUIFormBase* and populates StructInstance).
    auto *itemInst = new GUIItemInstance(m_instancePack, dllItem);
    itemInst->DLLRoot = dllItem->RootName;
    itemInst->DLLName = dllItem->Name;
    itemInst->InstanceID = m_nextInstanceId++;
    itemInst->ParentInstanceID = parentInstanceId;

    DWORD initErrCode = 0;
    if (!itemInst->Initial(m_layersBase, parentWidget, initErrCode, dllItem) || itemInst->GetForm() == nullptr) {
        delete itemInst;
        warnings.append(
            QStringLiteral("GUIItemInstance::Initial() failed for %1/%2 (code %3) - skipped.")
                .arg(spec.dllRoot, spec.dllName)
                .arg(static_cast<qulonglong>(initErrCode)));
        return true;
    }

    m_instancePack->NPListPack<GUIItemInstance>::AppendList(itemInst);

    GUIFormBase *form = itemInst->GetForm();
    form->SetParent(m_guiInitializer, m_instancePack);

    // 2. Apply geometry (inclusive right/bottom in GUIPositionX2/Y2 matching XGUI.cpp).
    itemInst->GUIPositionX1 = spec.x;
    itemInst->GUIPositionY1 = spec.y;
    itemInst->GUIPositionX2 = spec.x + spec.width - 1;
    itemInst->GUIPositionY2 = spec.y + spec.height - 1;
    form->setGeometry(spec.x, spec.y, spec.width, spec.height);

    // 3. Set identity fields (also reflected via StructInstance pointers to Handle->Name/Comment/Alignment).
    form->SetName(spec.instanceName);
    form->SetComment(spec.roleJa);
    form->SetAlignment(spec.alignment);
    if (form->objectName().isEmpty()) {
        form->setObjectName(spec.instanceName);
    }
    itemInst->tmpName = spec.instanceName;
    itemInst->tmpComment = spec.roleJa;
    itemInst->tmpAlignment = spec.alignment;

    // 4. Inject all JSON properties (Msg, Msgs for tabs, link_fields, etc.) via StructInstance.
    applyPropertiesViaStructList(itemInst, spec, warnings);

    // 5. Run OpenAA widget initialization lifecycle so containers (e.g., General/TabSheet)
    //    construct their internal sub-page GUIFormBase children before we allocate FormBaseIDs.
    form->ReflectAlignment();
    form->InitialPrepare();
    form->Prepare();

    // 6. Allocate unique FormBaseID range for this form and all of its internal container pages.
    //    SetFormBaseID(id) assigns `id` to `form` and `id + 1 .. id + GetChildCount()` to GetChild(0..N-1).
    const int assignedId = m_nextFormBaseId;
    form->SetFormBaseID(assignedId);
    itemInst->FormBaseID = assignedId;
    m_nextFormBaseId += 1 + qMax(0, form->GetChildCount());

    // Record ChildNumber matching SaveInstance / GetChildNumberWidget semantics.
    GUIFormBase *parentFormBase = form->GetParentFormBase();
    itemInst->ChildNumber = (parentFormBase != nullptr) ? parentFormBase->GetFormBaseID() : -1;

    form->show();

    CreatedNode node;
    node.item = itemInst;
    node.spec = spec;
    m_createdNodes.insert(spec.instanceName, node);
    return true;
}

bool OpenAABackend::finalizeWorkspace(QString &errorOut)
{
    if (m_instancePack == nullptr || m_mainForm == nullptr) {
        errorOut = QStringLiteral("No active GUIInstancePack to finalize.");
        return false;
    }

    // Complete OpenAA lifecycle after all widgets and parent-child relationships exist.
    m_instancePack->AfterPrepare();
    m_mainForm->SetEnableBroadcastForAll(true);
    QCoreApplication::processEvents();
    return true;
}

bool OpenAABackend::saveGuiFile(const QString &outputGuiPath, QString &errorOut)
{
    if (m_instancePack == nullptr) {
        errorOut = QStringLiteral("No active GUIInstancePack to save.");
        return false;
    }

    const QFileInfo outInfo(outputGuiPath);
    QDir outDir = outInfo.dir();
    if (!outDir.exists() && !outDir.mkpath(QStringLiteral("."))) {
        errorOut = QStringLiteral("Failed to create output directory: %1").arg(outDir.absolutePath());
        return false;
    }

    QFile outFile(outputGuiPath);
    if (!outFile.open(QIODevice::WriteOnly)) {
        errorOut = QStringLiteral("Failed to open output .gui file for writing: %1 (%2)")
                       .arg(outputGuiPath, outFile.errorString());
        return false;
    }

    // Native OpenAA6 binary writer (Ver 10002: AlgorithmList + GUIItemInstances + TextMessageContainerData).
    const bool savedOk = m_instancePack->SaveInstances(&outFile);
    outFile.close();

    if (!savedOk) {
        errorOut = QStringLiteral("GUIInstancePack::SaveInstances() failed for: %1").arg(outputGuiPath);
        return false;
    }
    return true;
}

bool OpenAABackend::capturePreviewPng(const QString &outputPngPath, QString &errorOut)
{
    if (m_mainForm == nullptr) {
        errorOut = QStringLiteral("MainForm is null; cannot capture preview.");
        return false;
    }

    const QFileInfo pngInfo(outputPngPath);
    QDir pngDir = pngInfo.dir();
    if (!pngDir.exists() && !pngDir.mkpath(QStringLiteral("."))) {
        errorOut = QStringLiteral("Failed to create preview directory: %1").arg(pngDir.absolutePath());
        return false;
    }

    m_mainForm->ensurePolished();
    QCoreApplication::processEvents();

    const QPixmap snapshot = m_mainForm->grab();
    if (snapshot.isNull() || !snapshot.save(outputPngPath, "PNG")) {
        errorOut = QStringLiteral("Failed to capture or save preview PNG: %1").arg(outputPngPath);
        return false;
    }
    return true;
}

void OpenAABackend::shutdown()
{
    m_createdNodes.clear();

    // Delete GUIInstancePack (which deletes child GUIFormBase instances in reverse order via DLL_DeleteInstance)
    // BEFORE deleting MainGUIFormBase so Qt parent destruction does not create dangling Handle pointers.
    GUIFormBase *mainFormToDelete = m_mainForm;
    if (m_rootItem != nullptr) {
        m_rootItem->Handle = nullptr;
        m_rootItem = nullptr;
    }
    m_mainForm = nullptr;
    m_instancePack = nullptr;

    if (m_layersBase != nullptr) {
        m_layersBase->SetGUIInstancePack(nullptr);
        m_layersBase->SetMainForm(nullptr);
    }

    if (m_guiInitializer != nullptr) {
        m_guiInitializer->GUIInstanceRoot.RemoveAll();
    }

    if (mainFormToDelete != nullptr) {
        delete mainFormToDelete;
    }

    if (m_guiInitializer != nullptr) {
        if (m_guiInitializer->GuiDLLPack != nullptr) {
            m_guiInitializer->GuiDLLPack->Close();
        }
        m_guiInitializer->Release();
        if (m_layersBase != nullptr) {
            m_layersBase->SetGUIInitializer(nullptr);
        }
        delete m_guiInitializer;
        m_guiInitializer = nullptr;
    }

    if (m_layersBase != nullptr) {
        delete m_layersBase;
        m_layersBase = nullptr;
    }

    if (m_entryPoint != nullptr) {
        delete m_entryPoint;
        m_entryPoint = nullptr;
    }

    m_nextInstanceId = 1;
    m_nextFormBaseId = 1;
    m_initialized = false;
}

bool OpenAABackend::resolveParentBinding(
    const ComponentSpec &spec,
    QWidget *&parentWidgetOut,
    int &parentInstanceIdOut,
    QStringList &warnings)
{
    parentWidgetOut = m_mainForm;
    parentInstanceIdOut = m_rootItem->InstanceID;

    if (spec.parentInstance.isEmpty()) {
        return true;
    }

    if (!m_createdNodes.contains(spec.parentInstance)) {
        warnings.append(
            QStringLiteral("Parent instance '%1' not found for '%2'; attaching to MainForm.")
                .arg(spec.parentInstance, spec.instanceName));
        return true;
    }

    const CreatedNode &parentNode = m_createdNodes[spec.parentInstance];
    if (parentNode.item == nullptr || parentNode.item->GetForm() == nullptr) {
        warnings.append(
            QStringLiteral("Parent form '%1' is null for '%2'; attaching to MainForm.")
                .arg(spec.parentInstance, spec.instanceName));
        return true;
    }

    GUIFormBase *parentForm = parentNode.item->GetForm();
    parentInstanceIdOut = parentNode.item->InstanceID;
    parentWidgetOut = parentForm;

    // Resolve tab / stacked page sub-container (must return the inner GUIFormBase* page
    // whose FormBaseID was assigned by parentForm->SetFormBaseID() so GetChildNumberWidget finds it on load).
    if (!spec.tabName.isEmpty()) {
        int matchedIndex = -1;

        // 1. Match by QTabWidget tab text first.
        QTabWidget *tabWidget = parentForm->findChild<QTabWidget *>();
        if (tabWidget != nullptr) {
            for (int i = 0; i < tabWidget->count(); ++i) {
                if (tabWidget->tabText(i) == spec.tabName) {
                    matchedIndex = i;
                    break;
                }
            }
        }

        // 2. Fallback: match by tab index declared in parent's JSON `tabs` array.
        if (matchedIndex < 0 && !parentNode.spec.tabs.isEmpty()) {
            matchedIndex = parentNode.spec.tabs.indexOf(spec.tabName);
        }

        const int childPageCount = parentForm->GetChildCount();
        if (childPageCount > 0) {
            const int targetIdx = (matchedIndex >= 0 && matchedIndex < childPageCount) ? matchedIndex : 0;
            GUIFormBase *pageForm = parentForm->GetChild(targetIdx);
            if (pageForm != nullptr) {
                parentWidgetOut = pageForm;
                return true;
            }
        }

        // 3. Fallback for custom QTabWidget containers that do not override GetChild().
        if (tabWidget != nullptr) {
            const int targetIdx = (matchedIndex >= 0 && matchedIndex < tabWidget->count()) ? matchedIndex : 0;
            if (targetIdx < tabWidget->count() && tabWidget->widget(targetIdx) != nullptr) {
                parentWidgetOut = tabWidget->widget(targetIdx);
                return true;
            }
        }

        // 4. Fallback for QStackedWidget containers.
        QStackedWidget *stacked = parentForm->findChild<QStackedWidget *>();
        if (stacked != nullptr && stacked->count() > 0) {
            const int targetIdx = (matchedIndex >= 0 && matchedIndex < stacked->count()) ? matchedIndex : 0;
            if (stacked->widget(targetIdx) != nullptr) {
                parentWidgetOut = stacked->widget(targetIdx);
                return true;
            }
        }

        warnings.append(
            QStringLiteral("Could not locate tab page '%1' inside '%2'; attaching directly to parent form.")
                .arg(spec.tabName, spec.parentInstance));
    }

    return true;
}

bool OpenAABackend::applyPropertiesViaStructList(
    GUIItemInstance *itemInst,
    const ComponentSpec &spec,
    QStringList &warnings)
{
    if (itemInst == nullptr) {
        return false;
    }

    // Merge explicit JSON properties with automatic defaults for Msg (label) and Msgs (tab names).
    QJsonObject merged = spec.properties;

    if (!spec.labelText.isEmpty() && !merged.contains(QStringLiteral("Msg"))) {
        if (findStructItemByRoute(itemInst->StructInstance, QStringLiteral("Msg")) != nullptr) {
            merged.insert(QStringLiteral("Msg"), spec.labelText);
        }
    }

    if ((spec.containerType == QStringLiteral("tab") || spec.containerType == QStringLiteral("stack"))
        && !spec.tabs.isEmpty()
        && !merged.contains(QStringLiteral("Msgs"))) {
        if (findStructItemByRoute(itemInst->StructInstance, QStringLiteral("Msgs")) != nullptr) {
            QJsonArray tabArr;
            for (const QString &t : spec.tabs) {
                tabArr.append(t);
            }
            merged.insert(QStringLiteral("Msgs"), tabArr);
        }
    }

    for (auto it = merged.constBegin(); it != merged.constEnd(); ++it) {
        const QString propRoute = it.key();
        StructList *structItem = findStructItemByRoute(itemInst->StructInstance, propRoute);
        if (structItem == nullptr) {
            warnings.append(
                QStringLiteral("Property '%1.%2' not exposed by DLL_GetPropertyString - skipped.")
                    .arg(spec.instanceName, propRoute));
            continue;
        }

        QString propErr;
        if (!assignStructValue(structItem, it.value(), propErr)) {
            warnings.append(
                QStringLiteral("Property '%1.%2' assignment failed: %3")
                    .arg(spec.instanceName, propRoute, propErr));
        }
    }

    return true;
}

StructList *OpenAABackend::findStructItemByRoute(StructListPack &pack, const QString &route)
{
    const QStringList segments = route.split(QLatin1Char('.'), Qt::SkipEmptyParts);
    if (segments.isEmpty()) {
        return nullptr;
    }

    StructListPack *currentPack = &pack;
    StructList *matched = nullptr;

    for (int i = 0; i < segments.size(); ++i) {
        const QString &seg = segments.at(i);
        matched = nullptr;
        for (StructList *node = currentPack->GetFirst(); node != nullptr; node = node->GetNext()) {
            if (node->VName == seg) {
                matched = node;
                break;
            }
        }
        if (matched == nullptr) {
            return nullptr;
        }
        if (i + 1 < segments.size()) {
            currentPack = &matched->StructInstance;
        }
    }

    return matched;
}

bool OpenAABackend::assignStructValue(StructList *item, const QJsonValue &jsonVal, QString &errorOut)
{
    if (item == nullptr || item->Variable == nullptr) {
        errorOut = QStringLiteral("StructList item or target variable pointer is null.");
        return false;
    }

    switch (item->VType) {
        case _DT_bool:
            item->SetValue(jsonVal.toBool());
            return true;

        case _DT_byte:
            item->SetValue(static_cast<BYTE>(qBound(0, jsonVal.toInt(), 255)));
            return true;

        case _DT_short:
            item->SetValue(static_cast<short>(jsonVal.toInt()));
            return true;

        case _DT_int:
        case _DT_int32:
            item->SetValue(static_cast<int32>(jsonVal.toInt()));
            return true;

        case _DT_int64:
            item->SetValue(static_cast<int64>(jsonVal.toInteger()));
            return true;

        case _DT_QString:
            item->SetValue(jsonVal.toString());
            return true;

        case _DT_double:
            item->SetValue(jsonVal.toDouble());
            return true;

        case _DT_float:
            item->SetValue(static_cast<float>(jsonVal.toDouble()));
            return true;

        case _DT_enum: {
            const QString enumVal = jsonVal.toString().trimmed();
            if (!item->Enum.isEmpty() && !item->Enum.contains(enumVal)) {
                errorOut = QStringLiteral("Enum value '%1' is not in allowed list [%2].")
                               .arg(enumVal, item->Enum.join(QStringLiteral(", ")));
                return false;
            }
            item->SetEnumValue(enumVal);
            return true;
        }

        case _DT_QColor: {
            const QColor col = jsonValueToColor(jsonVal);
            if (!col.isValid()) {
                errorOut = QStringLiteral("Invalid QColor value.");
                return false;
            }
            item->SetValue(col);
            return true;
        }

        case _DT_QFont: {
            const QFont currentFont = item->GetFont();
            item->SetValue(jsonValueToFont(jsonVal, currentFont));
            return true;
        }

        case _DT_QStringList:
            item->SetValue(jsonValueToStringList(jsonVal));
            return true;

        case _DT_TunableList:
            item->SetTunableValue(jsonValueToStringList(jsonVal));
            return true;

        case _DT_FileName:
            item->SetFileNameValue(jsonVal.toString());
            return true;

        case _DT_PathName:
            item->SetPathNameValue(jsonVal.toString());
            return true;

        case _DT_FileNames:
            item->SetFileNamesValue(jsonValueToStringList(jsonVal));
            return true;

        case _DT_QByteArray:
            item->SetValue(QByteArray::fromBase64(jsonVal.toString().toLatin1()));
            return true;

        case _DT_IntList: {
            IntList list;
            if (jsonVal.isArray()) {
                const QJsonArray arr = jsonVal.toArray();
                for (const QJsonValue &elem : arr) {
                    list.Add(elem.toInt());
                }
            }
            item->SetIntListValue(list);
            return true;
        }

        case _DT_QImage: {
            const QString imgPath = jsonVal.toString().trimmed();
            QImage img;
            if (!imgPath.isEmpty() && !img.load(imgPath)) {
                errorOut = QStringLiteral("Failed to load QImage from '%1'.").arg(imgPath);
                return false;
            }
            item->SetValue(img);
            return true;
        }

        default:
            errorOut = QStringLiteral("Unsupported DirectValueType (%1).").arg(static_cast<int>(item->VType));
            return false;
    }
}

QStringList OpenAABackend::jsonValueToStringList(const QJsonValue &val)
{
    QStringList out;
    if (val.isArray()) {
        const QJsonArray arr = val.toArray();
        out.reserve(arr.size());
        for (const QJsonValue &elem : arr) {
            out.append(elem.toString());
        }
    } else if (val.isString()) {
        const QString text = val.toString().trimmed();
        if (!text.isEmpty()) {
            out.append(text);
        }
    }
    return out;
}

QColor OpenAABackend::jsonValueToColor(const QJsonValue &val)
{
    if (val.isString()) {
        return QColor(val.toString().trimmed());
    }
    if (val.isArray()) {
        const QJsonArray arr = val.toArray();
        if (arr.size() == 3) {
            return QColor(arr.at(0).toInt(), arr.at(1).toInt(), arr.at(2).toInt());
        }
        if (arr.size() == 4) {
            return QColor(arr.at(0).toInt(), arr.at(1).toInt(), arr.at(2).toInt(), arr.at(3).toInt());
        }
    }
    return QColor();
}

QFont OpenAABackend::jsonValueToFont(const QJsonValue &val, const QFont &fallbackFont)
{
    QFont font = fallbackFont;
    if (val.isString()) {
        const QString desc = val.toString().trimmed();
        if (!desc.isEmpty()) {
            font.fromString(desc);
        }
        return font;
    }
    if (val.isObject()) {
        const QJsonObject obj = val.toObject();
        if (obj.contains(QStringLiteral("family"))) {
            font.setFamily(obj.value(QStringLiteral("family")).toString());
        }
        if (obj.contains(QStringLiteral("pointSize"))) {
            font.setPointSize(qMax(6, obj.value(QStringLiteral("pointSize")).toInt(10)));
        }
        if (obj.contains(QStringLiteral("bold"))) {
            font.setBold(obj.value(QStringLiteral("bold")).toBool());
        }
        if (obj.contains(QStringLiteral("italic"))) {
            font.setItalic(obj.value(QStringLiteral("italic")).toBool());
        }
    }
    return font;
}
