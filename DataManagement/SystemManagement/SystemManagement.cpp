#include "SystemManagement.h"

#include <iterator>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QMessageBox>
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileDevice>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#ifndef _WIN32_DCOM
#define _WIN32_DCOM
#endif
#include <windows.h>
#include <comdef.h>
#include <objbase.h>
#include <oleauto.h>
#include <taskschd.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <wrl/client.h>

#ifdef _MSC_VER
#pragma comment(lib, "taskschd.lib")
#pragma comment(lib, "comsuppw.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#endif

using Microsoft::WRL::ComPtr;
#elif defined(Q_OS_LINUX)
#include <unistd.h>
#endif

SystemManagement::SystemManagement(QWidget *parent)
    : QMainWindow(parent)
{
    ui.setupUi(this);
    initializeDefaultsAndConnections();
    loadLanguageResources();
    applyLanguage();
}

SystemManagement::~SystemManagement() = default;

// ============================================================================
// Default platform paths & environment helpers
// ============================================================================
bool SystemManagement::isRaspberryPi() const
{
#ifdef Q_OS_LINUX
    const QStringList modelPaths = {
        QStringLiteral("/proc/device-tree/model"),
        QStringLiteral("/sys/firmware/devicetree/base/model")
    };
    for (const QString &path : modelPaths) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) {
            const QString model = QString::fromUtf8(f.readAll());
            if (model.contains(QStringLiteral("Raspberry Pi"), Qt::CaseInsensitive)) {
                return true;
            }
        }
    }
#endif
    return false;
}

QString SystemManagement::defaultSystemOpenAaPath() const
{
#ifdef Q_OS_WIN
    return QStringLiteral("C:\\OpenAA");
#else
    if (QDir(QStringLiteral("/opt/OpenAA")).exists()) {
        return QStringLiteral("/opt/OpenAA");
    }
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    return QDir(home).filePath(QStringLiteral("OpenAA"));
#endif
}

QString SystemManagement::defaultUserOpenAaPath() const
{
#ifdef Q_OS_WIN
    const QString userName = qEnvironmentVariable("USERNAME");
    if (!userName.isEmpty()) {
        return QDir::toNativeSeparators(QStringLiteral("C:/Users/%1/OpenAA").arg(userName));
    }
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    if (!home.isEmpty()) {
        return QDir::toNativeSeparators(QDir(home).filePath(QStringLiteral("OpenAA")));
    }
    return QStringLiteral("C:\\Users\\Default\\OpenAA");
#else
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    const QString cfgPath = QDir(home).filePath(QStringLiteral(".config/OpenAA"));
    if (QDir(cfgPath).exists()) {
        return cfgPath;
    }
    return QDir(home).filePath(QStringLiteral("OpenAA_Config"));
#endif
}

QString SystemManagement::defaultDataPath() const
{
#ifdef Q_OS_WIN
    return QStringLiteral("C:\\Data");
#else
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    return QDir(home).filePath(QStringLiteral("Data"));
#endif
}

QString SystemManagement::defaultBackupPath() const
{
#ifdef Q_OS_WIN
    return QStringLiteral("C:\\OpenAA_Backup");
#else
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    return QDir(home).filePath(QStringLiteral("OpenAA_Backup"));
#endif
}

QString SystemManagement::defaultLogPath() const
{
#ifdef Q_OS_WIN
    return QStringLiteral("C:\\Log");
#else
    const QString home = QStandardPaths::writableLocation(QStandardPaths::HomeLocation);
    return QDir(home).filePath(QStringLiteral("Log"));
#endif
}

void SystemManagement::initializeDefaultsAndConnections()
{
    const QString sysPath = defaultSystemOpenAaPath();
    const QString cfgPath = defaultUserOpenAaPath();
    const QString dataPath = defaultDataPath();
    const QString backupPath = defaultBackupPath();
    const QString logPath = defaultLogPath();

    ui.editBackupSys->setText(sysPath);
    ui.editBackupCfg->setText(cfgPath);
    ui.editBackupDb->setText(dataPath);
    ui.editBackupMaster->setText(dataPath);
    ui.editBackupDest->setText(backupPath);

    ui.editRestoreSys->setText(sysPath);
    ui.editRestoreCfg->setText(cfgPath);
    ui.editRestoreDb->setText(dataPath);
    ui.editRestoreMaster->setText(dataPath);
    ui.editRestoreLog->setText(logPath);

    // Sections 1 - 3
    connect(ui.btnStopTasks, &QPushButton::clicked, this, &SystemManagement::onStopUnnecessaryTasksClicked);
    connect(ui.btnGroupPolicy, &QPushButton::clicked, this, &SystemManagement::onApplyGroupPolicyClicked);
    connect(ui.btnOtherSettings, &QPushButton::clicked, this, &SystemManagement::onApplyOtherSettingsClicked);

    // Section 4 (Backup)
    connect(ui.btnBrowseBackupSys, &QPushButton::clicked, this, &SystemManagement::onBrowseSystemFolderBackup);
    connect(ui.btnBrowseBackupCfg, &QPushButton::clicked, this, &SystemManagement::onBrowseConfigFolderBackup);
    connect(ui.btnBrowseBackupDb, &QPushButton::clicked, this, &SystemManagement::onBrowseDbFolderBackup);
    connect(ui.btnBrowseBackupMaster, &QPushButton::clicked, this, &SystemManagement::onBrowseMasterFolderBackup);
    connect(ui.btnBrowseBackupDest, &QPushButton::clicked, this, &SystemManagement::onBrowseBackupDestFolder);
    connect(ui.btnStartBackup, &QPushButton::clicked, this, &SystemManagement::onStartBackupClicked);

    // Section 5 (Restore)
    connect(ui.btnSelectBackupFile, &QPushButton::clicked, this, &SystemManagement::onSelectBackupInfoFile);
    connect(ui.btnBrowseRestoreBackupFolder, &QPushButton::clicked, this, &SystemManagement::onBrowseRestoreBackupFolder);
    connect(ui.btnBrowseRestoreSys, &QPushButton::clicked, this, &SystemManagement::onBrowseRestoreSystemFolder);
    connect(ui.btnBrowseRestoreCfg, &QPushButton::clicked, this, &SystemManagement::onBrowseRestoreConfigFolder);
    connect(ui.btnBrowseRestoreDb, &QPushButton::clicked, this, &SystemManagement::onBrowseRestoreDbFolder);
    connect(ui.btnBrowseRestoreMaster, &QPushButton::clicked, this, &SystemManagement::onBrowseRestoreMasterFolder);
    connect(ui.btnBrowseRestoreLog, &QPushButton::clicked, this, &SystemManagement::onBrowseRestoreLogFolder);
    connect(ui.btnStartRestore, &QPushButton::clicked, this, &SystemManagement::onStartRestoreClicked);
}

// ============================================================================
// External Language File & MachineInfo.dat Loading
// ============================================================================
QString SystemManagement::findExistingFileInSearchPaths(const QString &fileName) const
{
    const QStringList searchDirs = {
        QCoreApplication::applicationDirPath(),
        QDir::currentPath(),
        defaultUserOpenAaPath(),
        defaultSystemOpenAaPath()
    };

    for (const QString &dir : searchDirs) {
        if (dir.isEmpty()) continue;
        const QString candidate = QDir(dir).filePath(fileName);
        if (QFile::exists(candidate)) {
            return candidate;
        }
    }
    return QString();
}

QString SystemManagement::loadLanguageCodeFromMachineInfo() const
{
    const QString machineInfoPath = findExistingFileInSearchPaths(QStringLiteral("MachineInfo.dat"));
    if (machineInfoPath.isEmpty()) {
        return QString();
    }

    QFile file(machineInfoPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QString();
    }

    const QString content = QString::fromUtf8(file.readAll());
    file.close();

    // Check JSON format first
    const QJsonDocument jsonDoc = QJsonDocument::fromJson(content.toUtf8());
    if (jsonDoc.isObject() && jsonDoc.object().contains(QStringLiteral("LanguageCode"))) {
        const QJsonValue val = jsonDoc.object().value(QStringLiteral("LanguageCode"));
        if (val.isDouble()) {
            return QString::number(val.toInt());
        }
        return val.toString().trimmed();
    }

    // Parse key=value / key:value / whitespace-delimited text format
    QRegularExpression re(QStringLiteral(R"re(^\s*LanguageCode\s*[=:\s]\s*"?([^"\r\n#;]+)"?)re"),
                          QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = re.match(content);
    if (match.hasMatch()) {
        return match.captured(1).trimmed();
    }

    return QString();
}

QString SystemManagement::normalizeLanguageKey(const QString &rawCode, const QHash<QString, QString> &codeMap) const
{
    const QString trimmed = rawCode.trimmed();
    if (trimmed.isEmpty()) {
        return QStringLiteral("ja");
    }

    // Check explicit map defined in external language file first
    if (codeMap.contains(trimmed)) {
        return codeMap.value(trimmed);
    }

    const QString lower = trimmed.toLower();
    if (lower == QStringLiteral("0") || lower == QStringLiteral("ja") || lower == QStringLiteral("jp") ||
        lower == QStringLiteral("ja_jp") || lower == QStringLiteral("japanese")) {
        return QStringLiteral("ja");
    }
    if (lower == QStringLiteral("1") || lower == QStringLiteral("en") || lower == QStringLiteral("en_us") ||
        lower == QStringLiteral("english")) {
        return QStringLiteral("en");
    }
    if (lower == QStringLiteral("2") || lower == QStringLiteral("zh_tw") || lower == QStringLiteral("zh-tw") ||
        lower == QStringLiteral("zh_hk") || lower == QStringLiteral("cht") ||
        lower == QStringLiteral("traditional") || lower == QStringLiteral("traditional_chinese")) {
        return QStringLiteral("zh_TW");
    }
    if (lower == QStringLiteral("3") || lower == QStringLiteral("zh_cn") || lower == QStringLiteral("zh-cn") ||
        lower == QStringLiteral("chs") || lower == QStringLiteral("simplified") ||
        lower == QStringLiteral("simplified_chinese")) {
        return QStringLiteral("zh_CN");
    }
    if (lower == QStringLiteral("4") || lower == QStringLiteral("ko") || lower == QStringLiteral("kr") ||
        lower == QStringLiteral("ko_kr") || lower == QStringLiteral("korean") ||
        lower == QStringLiteral("hangul")) {
        return QStringLiteral("ko");
    }

    return QStringLiteral("ja");
}

void SystemManagement::loadLanguageResources()
{
    m_langTable.clear();

    QHash<QString, QString> codeMap;
    QJsonObject languagesObj;

    const QString langFilePath = findExistingFileInSearchPaths(QStringLiteral("SystemManagementLang.json"));
    if (!langFilePath.isEmpty()) {
        QFile file(langFilePath);
        if (file.open(QIODevice::ReadOnly)) {
            const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            if (doc.isObject()) {
                const QJsonObject root = doc.object();
                const QJsonObject mapObj = root.value(QStringLiteral("languageCodeMap")).toObject();
                for (auto it = mapObj.begin(); it != mapObj.end(); ++it) {
                    codeMap.insert(it.key().trimmed(), it.value().toString().trimmed());
                }
                languagesObj = root.value(QStringLiteral("languages")).toObject();
            }
        }
    }

    const QString rawCode = loadLanguageCodeFromMachineInfo();
    m_activeLangKey = normalizeLanguageKey(rawCode, codeMap);

    QJsonObject selectedLangObj = languagesObj.value(m_activeLangKey).toObject();
    if (selectedLangObj.isEmpty()) {
        selectedLangObj = languagesObj.value(QStringLiteral("ja")).toObject();
    }

    for (auto it = selectedLangObj.begin(); it != selectedLangObj.end(); ++it) {
        m_langTable.insert(it.key(), it.value().toString());
    }
}

QString SystemManagement::trText(const QString &key, const QString &fallback) const
{
    if (m_langTable.contains(key)) {
        return m_langTable.value(key);
    }
    return fallback.isEmpty() ? key : fallback;
}

void SystemManagement::applyLanguage()
{
    setWindowTitle(trText(QStringLiteral("window_title"), windowTitle()));

    ui.groupBoxTasks->setTitle(trText(QStringLiteral("group_tasks"), ui.groupBoxTasks->title()));
    ui.groupBoxGroupPolicy->setTitle(trText(QStringLiteral("group_gp"), ui.groupBoxGroupPolicy->title()));
    ui.groupBoxOtherSettings->setTitle(trText(QStringLiteral("group_other"), ui.groupBoxOtherSettings->title()));

#ifdef Q_OS_WIN
    ui.lblTasksDesc->setText(trText(QStringLiteral("desc_tasks_win"), ui.lblTasksDesc->text()));
    ui.lblGroupPolicyDesc->setText(trText(QStringLiteral("desc_gp_win"), ui.lblGroupPolicyDesc->text()));
    ui.lblOtherSettingsDesc->setText(trText(QStringLiteral("desc_other_win"), ui.lblOtherSettingsDesc->text()));
#else
    ui.lblTasksDesc->setText(trText(QStringLiteral("desc_tasks_linux"), ui.lblTasksDesc->text()));
    ui.lblGroupPolicyDesc->setText(trText(QStringLiteral("desc_gp_linux"), ui.lblGroupPolicyDesc->text()));
    ui.lblOtherSettingsDesc->setText(trText(QStringLiteral("desc_other_linux"), ui.lblOtherSettingsDesc->text()));
#endif

    ui.btnStopTasks->setText(trText(QStringLiteral("btn_stop_tasks"), ui.btnStopTasks->text()));
    ui.btnGroupPolicy->setText(trText(QStringLiteral("btn_gp"), ui.btnGroupPolicy->text()));
    ui.btnOtherSettings->setText(trText(QStringLiteral("btn_other"), ui.btnOtherSettings->text()));

    const QString browseText = trText(QStringLiteral("btn_browse_folder"), QStringLiteral("Select Folder"));
    const QString overwriteText = trText(QStringLiteral("chk_overwrite"), QStringLiteral("Overwrite OK"));

    // Section 4
    ui.groupBoxBackup->setTitle(trText(QStringLiteral("group_backup"), ui.groupBoxBackup->title()));
    ui.lblBackupSys->setText(trText(QStringLiteral("lbl_backup_sys"), ui.lblBackupSys->text()));
    ui.lblBackupCfg->setText(trText(QStringLiteral("lbl_backup_cfg"), ui.lblBackupCfg->text()));
    ui.lblBackupDb->setText(trText(QStringLiteral("lbl_backup_db"), ui.lblBackupDb->text()));
    ui.lblBackupMaster->setText(trText(QStringLiteral("lbl_backup_master"), ui.lblBackupMaster->text()));
    ui.lblBackupDest->setText(trText(QStringLiteral("lbl_backup_dest"), ui.lblBackupDest->text()));
    ui.btnBrowseBackupSys->setText(browseText);
    ui.btnBrowseBackupCfg->setText(browseText);
    ui.btnBrowseBackupDb->setText(browseText);
    ui.btnBrowseBackupMaster->setText(browseText);
    ui.btnBrowseBackupDest->setText(browseText);
    ui.btnStartBackup->setText(trText(QStringLiteral("btn_start_backup"), ui.btnStartBackup->text()));
    ui.lblBackupStatus->setText(trText(QStringLiteral("backup_status_idle"), ui.lblBackupStatus->text()));

    // Section 5
    ui.groupBoxRestore->setTitle(trText(QStringLiteral("group_restore"), ui.groupBoxRestore->title()));
    ui.lblRestoreBackupFile->setText(trText(QStringLiteral("lbl_restore_file"), ui.lblRestoreBackupFile->text()));
    ui.btnSelectBackupFile->setText(trText(QStringLiteral("btn_select_backup_file"), ui.btnSelectBackupFile->text()));
    ui.btnBrowseRestoreBackupFolder->setText(browseText);
    ui.lblRestoreBackupDate->setText(trText(QStringLiteral("lbl_backup_date_none"), ui.lblRestoreBackupDate->text()));

    ui.lblRestoreSys->setText(trText(QStringLiteral("lbl_restore_sys"), ui.lblRestoreSys->text()));
    ui.lblRestoreCfg->setText(trText(QStringLiteral("lbl_restore_cfg"), ui.lblRestoreCfg->text()));
    ui.lblRestoreDb->setText(trText(QStringLiteral("lbl_restore_db"), ui.lblRestoreDb->text()));
    ui.lblRestoreMaster->setText(trText(QStringLiteral("lbl_restore_master"), ui.lblRestoreMaster->text()));
    ui.lblRestoreLog->setText(trText(QStringLiteral("lbl_restore_log"), ui.lblRestoreLog->text()));

    ui.chkRestoreSysOverwrite->setText(overwriteText);
    ui.chkRestoreCfgOverwrite->setText(overwriteText);
    ui.chkRestoreDbOverwrite->setText(overwriteText);
    ui.chkRestoreMasterOverwrite->setText(overwriteText);

    ui.btnBrowseRestoreSys->setText(browseText);
    ui.btnBrowseRestoreCfg->setText(browseText);
    ui.btnBrowseRestoreDb->setText(browseText);
    ui.btnBrowseRestoreMaster->setText(browseText);
    ui.btnBrowseRestoreLog->setText(browseText);

    ui.btnStartRestore->setText(trText(QStringLiteral("btn_start_restore"), ui.btnStartRestore->text()));
    ui.lblSkippedFiles->setText(trText(QStringLiteral("lbl_skipped_files"), ui.lblSkippedFiles->text()));

    ui.groupBoxLog->setTitle(trText(QStringLiteral("group_log"), ui.groupBoxLog->title()));
}

// ============================================================================
// Common File & UI Utilities
// ============================================================================
QString SystemManagement::selectOrCreateFolder(QLineEdit *targetEdit, const QString &dialogTitle, bool createIfMissing)
{
    QString initialDir = targetEdit ? targetEdit->text().trimmed() : QString();
    if (initialDir.isEmpty()) {
        initialDir = QDir::homePath();
    }

    const QString selected = QFileDialog::getExistingDirectory(
        this, dialogTitle, initialDir,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);

    if (selected.isEmpty()) {
        return QString();
    }

    const QString nativePath = QDir::toNativeSeparators(selected);
    if (createIfMissing) {
        QDir dir(nativePath);
        if (!dir.exists()) {
            if (dir.mkpath(QStringLiteral("."))) {
                appendLog(trText(QStringLiteral("log_folder_created"), QStringLiteral("Created folder: %1")).arg(nativePath));
            } else {
                appendLog(trText(QStringLiteral("log_folder_create_failed"), QStringLiteral("[Warning] Failed to create folder: %1")).arg(nativePath));
            }
        }
    }

    if (targetEdit) {
        targetEdit->setText(nativePath);
    }
    return nativePath;
}

void SystemManagement::appendLog(const QString &message)
{
    const QString line = QStringLiteral("[%1] %2")
                             .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")),
                                  message);
    ui.txtLogView->appendPlainText(line);
}

bool SystemManagement::copyFilePreserveTimestamp(const QString &srcPath, const QString &dstPath) const
{
    const QFileInfo srcInfo(srcPath);
    if (QFile::exists(dstPath)) {
        QFile::remove(dstPath);
    }
    if (!QFile::copy(srcPath, dstPath)) {
        return false;
    }

    // Preserve modification timestamp so cross-platform restore timestamp rules remain accurate
    QFile dstFile(dstPath);
    if (dstFile.open(QIODevice::ReadWrite)) {
        dstFile.setFileTime(srcInfo.lastModified(), QFileDevice::FileModificationTime);
        dstFile.close();
    }
    return true;
}

#ifdef Q_OS_LINUX
bool SystemManagement::checkLinuxRootPrivilege()
{
    if (geteuid() != 0) {
        appendLog(trText(QStringLiteral("log_need_root"),
                         QStringLiteral("[Warning] Not running as root (sudo); some system settings may fail.")));
        return false;
    }
    return true;
}

bool SystemManagement::runCommand(const QString &program, const QStringList &args, QString *stdOut)
{
    if (QStandardPaths::findExecutable(program).isEmpty()) {
        return false;
    }
    QProcess proc;
    proc.start(program, args);
    if (!proc.waitForFinished(15000)) {
        proc.kill();
        return false;
    }
    if (stdOut) {
        *stdOut = QString::fromUtf8(proc.readAllStandardOutput());
    }
    return (proc.exitStatus() == QProcess::NormalExit && proc.exitCode() == 0);
}

bool SystemManagement::writeTextFile(const QString &filePath, const QString &content)
{
    QDir().mkpath(QFileInfo(filePath).absolutePath());
    QSaveFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        appendLog(QStringLiteral("[Warning] Failed to write %1").arg(filePath));
        return false;
    }
    file.write(content.toUtf8());
    return file.commit();
}
#endif

// ============================================================================
// 1. Permanently Stop Unnecessary Scheduled Tasks (Windows) / Timers (Linux/RPi)
// ============================================================================
void SystemManagement::onStopUnnecessaryTasksClicked()
{
    appendLog(trText(QStringLiteral("log_section1_start")));
    disableAndDeleteUnnecessaryTasks();
    appendLog(trText(QStringLiteral("log_section1_done")));
}

bool SystemManagement::shouldDisableTask(const QString &taskPath, const QString &taskName, const QString &xmlText) const
{
    const QString combinedLower = (taskPath + QLatin1Char('/') + taskName + QLatin1Char(' ') + xmlText).toLower();

    // Always preserve OpenAA continuous execution tasks
    if (combinedLower.contains(QStringLiteral("openaa"))) {
        return false;
    }

    const QStringList targetKeywords = {
        QStringLiteral("backup"), QStringLiteral("check"), QStringLiteral("scan"),
        QStringLiteral("verify"), QStringLiteral("cleanup"), QStringLiteral("cleanmgr"),
        QStringLiteral("defrag"), QStringLiteral("defender"), QStringLiteral("maintenance"),
        QStringLiteral("telemetry"), QStringLiteral("diagtrack"), QStringLiteral("diskcleanup"),
        QStringLiteral("optimization"), QStringLiteral("scheduled defrag"),
        QStringLiteral("apt-daily"), QStringLiteral("unattended"), QStringLiteral("fstrim"),
        QStringLiteral("e2scrub"), QStringLiteral("man-db"), QStringLiteral("plocate"),
        QStringLiteral("mlocate"), QStringLiteral("fwupd"), QStringLiteral("clamav"),
        QStringLiteral("dpkg-db-backup"), QStringLiteral("tmpfiles-clean"), QStringLiteral("tracker")
    };

    for (const QString &kw : targetKeywords) {
        if (combinedLower.contains(kw)) {
            return true;
        }
    }

    if (taskPath.contains(QStringLiteral("\\Maintenance"), Qt::CaseInsensitive) ||
        taskPath.contains(QStringLiteral("\\Defrag"), Qt::CaseInsensitive) ||
        taskPath.contains(QStringLiteral("\\Windows Defender"), Qt::CaseInsensitive)) {
        return true;
    }

    return false;
}

void SystemManagement::disableAndDeleteUnnecessaryTasks()
{
#ifdef Q_OS_WIN
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool comInitialized = SUCCEEDED(hr);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        appendLog(QStringLiteral("[Error] COM initialization failed (HRESULT=0x%1)")
                      .arg(QString::number(static_cast<ulong>(hr), 16)));
        return;
    }

    CoInitializeSecurity(
        nullptr, -1, nullptr, nullptr,
        RPC_C_AUTHN_LEVEL_PKT_PRIVACY,
        RPC_C_IMP_LEVEL_IMPERSONATE,
        nullptr, EOAC_NONE, nullptr);

    ComPtr<ITaskService> service;
    hr = CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&service));
    if (FAILED(hr) || !service) {
        appendLog(QStringLiteral("[Error] Failed to create TaskScheduler service (run as Administrator)"));
        if (comInitialized) CoUninitialize();
        return;
    }

    hr = service->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t());
    if (FAILED(hr)) {
        appendLog(QStringLiteral("[Error] Failed to connect to TaskScheduler"));
        if (comInitialized) CoUninitialize();
        return;
    }

    ComPtr<ITaskFolder> rootFolder;
    hr = service->GetFolder(_bstr_t(L"\\"), &rootFolder);
    if (FAILED(hr) || !rootFolder) {
        appendLog(QStringLiteral("[Error] Failed to open root task folder"));
        if (comInitialized) CoUninitialize();
        return;
    }

    int processedCount = 0;
    auto traverseFolder = [&](auto &self, ITaskFolder *folder) -> void {
        if (!folder) return;

        ComPtr<IRegisteredTaskCollection> tasks;
        if (SUCCEEDED(folder->GetTasks(TASK_ENUM_HIDDEN, &tasks)) && tasks) {
            LONG count = 0;
            tasks->get_Count(&count);
            for (LONG i = 1; i <= count; ++i) {
                ComPtr<IRegisteredTask> task;
                if (FAILED(tasks->get_Item(_variant_t(i), &task)) || !task) continue;

                BSTR bstrName = nullptr;
                BSTR bstrPath = nullptr;
                BSTR bstrXml = nullptr;
                task->get_Name(&bstrName);
                task->get_Path(&bstrPath);
                task->get_Xml(&bstrXml);

                const QString name = bstrName ? QString::fromWCharArray(bstrName) : QString();
                const QString path = bstrPath ? QString::fromWCharArray(bstrPath) : QString();
                const QString xml = bstrXml ? QString::fromWCharArray(bstrXml) : QString();

                if (bstrName) SysFreeString(bstrName);
                if (bstrPath) SysFreeString(bstrPath);
                if (bstrXml) SysFreeString(bstrXml);

                if (shouldDisableTask(path, name, xml)) {
                    task->put_Enabled(VARIANT_FALSE);
                    task->Stop(0);

                    const HRESULT delHr = folder->DeleteTask(_bstr_t(name.toStdWString().c_str()), 0);
                    if (SUCCEEDED(delHr)) {
                        appendLog(QStringLiteral("Stopped & deleted task: %1").arg(path));
                    } else {
                        appendLog(QStringLiteral("Disabled & stopped protected task: %1").arg(path));
                    }
                    ++processedCount;
                }
            }
        }

        ComPtr<ITaskFolderCollection> subFolders;
        if (SUCCEEDED(folder->GetFolders(0, &subFolders)) && subFolders) {
            LONG subCount = 0;
            subFolders->get_Count(&subCount);
            for (LONG j = 1; j <= subCount; ++j) {
                ComPtr<ITaskFolder> subFolder;
                if (SUCCEEDED(subFolders->get_Item(_variant_t(j), &subFolder)) && subFolder) {
                    self(self, subFolder.Get());
                }
            }
        }
    };

    traverseFolder(traverseFolder, rootFolder.Get());
    appendLog(QStringLiteral("Processed Windows scheduled tasks: %1").arg(processedCount));

    if (comInitialized) {
        CoUninitialize();
    }
#elif defined(Q_OS_LINUX)
    checkLinuxRootPrivilege();

    // Stop, disable, and mask unnecessary systemd timers and maintenance services
    int processedCount = 0;
    QString timerListOut;
    if (runCommand(QStringLiteral("systemctl"),
                   {QStringLiteral("list-unit-files"), QStringLiteral("--type=timer"), QStringLiteral("--no-legend")},
                   &timerListOut)) {
        const QStringList lines = timerListOut.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString &line : lines) {
            const QString unitName = line.simplified().section(QLatin1Char(' '), 0, 0);
            if (unitName.isEmpty()) continue;

            if (shouldDisableTask(QStringLiteral("systemd"), unitName, QString())) {
                runCommand(QStringLiteral("systemctl"), {QStringLiteral("disable"), QStringLiteral("--now"), unitName});
                if (runCommand(QStringLiteral("systemctl"), {QStringLiteral("mask"), unitName})) {
                    appendLog(QStringLiteral("Stopped & masked timer: %1").arg(unitName));
                    ++processedCount;
                }
            }
        }
    }

    // Explicitly mask common Linux / Raspberry Pi background maintenance services unrelated to OpenAA
    const QStringList extraServices = {
        QStringLiteral("apt-daily.service"),
        QStringLiteral("apt-daily-upgrade.service"),
        QStringLiteral("unattended-upgrades.service"),
        QStringLiteral("packagekit.service"),
        QStringLiteral("ModemManager.service"),
        QStringLiteral("cups.service"),
        QStringLiteral("cups-browsed.service"),
        QStringLiteral("clamav-daemon.service"),
        QStringLiteral("clamav-freshclam.service")
    };
    for (const QString &svc : extraServices) {
        QString statusOut;
        if (runCommand(QStringLiteral("systemctl"), {QStringLiteral("list-unit-files"), svc, QStringLiteral("--no-legend")}, &statusOut) &&
            !statusOut.trimmed().isEmpty()) {
            runCommand(QStringLiteral("systemctl"), {QStringLiteral("disable"), QStringLiteral("--now"), svc});
            if (runCommand(QStringLiteral("systemctl"), {QStringLiteral("mask"), svc})) {
                appendLog(QStringLiteral("Stopped & masked service: %1").arg(svc));
                ++processedCount;
            }
        }
    }

    // Disable non-OpenAA backup/cleanup/check scripts in periodic cron directories
    const QStringList cronDirs = {
        QStringLiteral("/etc/cron.daily"),
        QStringLiteral("/etc/cron.weekly"),
        QStringLiteral("/etc/cron.monthly")
    };
    for (const QString &cronDir : cronDirs) {
        QDir dir(cronDir);
        if (!dir.exists()) continue;
        const QFileInfoList entries = dir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
        for (const QFileInfo &fi : entries) {
            if (shouldDisableTask(cronDir, fi.fileName(), QString())) {
                QFile f(fi.absoluteFilePath());
                const QFileDevice::Permissions perms = f.permissions();
                const QFileDevice::Permissions noExec = perms & ~(QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
                if (f.setPermissions(noExec)) {
                    appendLog(QStringLiteral("Disabled cron script execution: %1").arg(fi.absoluteFilePath()));
                    ++processedCount;
                }
            }
        }
    }

    appendLog(QStringLiteral("Processed Linux/RPi scheduled timers/services/cron items: %1").arg(processedCount));
#endif
}

// ============================================================================
// 2. Local Group Policy (Windows) / Persistent Operation & Security (Linux/RPi)
// ============================================================================
void SystemManagement::onApplyGroupPolicyClicked()
{
    appendLog(trText(QStringLiteral("log_section2_start")));
    configureLocalGroupPolicy();
    appendLog(trText(QStringLiteral("log_section2_done")));
}

bool SystemManagement::setRegistryDword(void *rootKey, const QString &subKeyPath, const QString &valueName, quint32 value)
{
#ifdef Q_OS_WIN
    HKEY hKey = nullptr;
    const std::wstring wSubKey = subKeyPath.toStdWString();
    const std::wstring wValName = valueName.toStdWString();
    LONG res = RegCreateKeyExW(static_cast<HKEY>(rootKey), wSubKey.c_str(), 0, nullptr,
                               REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr);
    if (res != ERROR_SUCCESS) {
        appendLog(QStringLiteral("[Warning] Cannot open registry key: %1 (err=%2)").arg(subKeyPath).arg(res));
        return false;
    }
    res = RegSetValueExW(hKey, wValName.c_str(), 0, REG_DWORD,
                         reinterpret_cast<const BYTE *>(&value), sizeof(value));
    RegCloseKey(hKey);
    if (res != ERROR_SUCCESS) {
        appendLog(QStringLiteral("[Warning] Failed to write registry value: %1\\%2 (err=%3)").arg(subKeyPath, valueName).arg(res));
        return false;
    }
    return true;
#else
    Q_UNUSED(rootKey);
    Q_UNUSED(subKeyPath);
    Q_UNUSED(valueName);
    Q_UNUSED(value);
    return false;
#endif
}

bool SystemManagement::setRegistryString(void *rootKey, const QString &subKeyPath, const QString &valueName, const QString &value)
{
#ifdef Q_OS_WIN
    HKEY hKey = nullptr;
    const std::wstring wSubKey = subKeyPath.toStdWString();
    const std::wstring wValName = valueName.toStdWString();
    const std::wstring wVal = value.toStdWString();
    LONG res = RegCreateKeyExW(static_cast<HKEY>(rootKey), wSubKey.c_str(), 0, nullptr,
                               REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr);
    if (res != ERROR_SUCCESS) {
        return false;
    }
    const DWORD byteSize = static_cast<DWORD>((wVal.size() + 1) * sizeof(wchar_t));
    res = RegSetValueExW(hKey, wValName.c_str(), 0, REG_SZ,
                         reinterpret_cast<const BYTE *>(wVal.c_str()), byteSize);
    RegCloseKey(hKey);
    return (res == ERROR_SUCCESS);
#else
    Q_UNUSED(rootKey);
    Q_UNUSED(subKeyPath);
    Q_UNUSED(valueName);
    Q_UNUSED(value);
    return false;
#endif
}

void SystemManagement::configureLocalGroupPolicy()
{
#ifdef Q_OS_WIN
    const QString defenderPolicyPath = QStringLiteral("SOFTWARE\\Policies\\Microsoft\\Windows Defender");
    const QString realTimePolicyPath = QStringLiteral("SOFTWARE\\Policies\\Microsoft\\Windows Defender\\Real-Time Protection");

    // Disable real-time virus monitoring
    setRegistryDword(HKEY_LOCAL_MACHINE, defenderPolicyPath, QStringLiteral("DisableAntiSpyware"), 1);
    setRegistryDword(HKEY_LOCAL_MACHINE, realTimePolicyPath, QStringLiteral("DisableRealtimeMonitoring"), 1);
    appendLog(QStringLiteral("Applied policy: Disabled real-time virus monitoring"));

    // Disable malware behavior / on-access checks
    setRegistryDword(HKEY_LOCAL_MACHINE, realTimePolicyPath, QStringLiteral("DisableBehaviorMonitoring"), 1);
    setRegistryDword(HKEY_LOCAL_MACHINE, realTimePolicyPath, QStringLiteral("DisableOnAccessProtection"), 1);
    setRegistryDword(HKEY_LOCAL_MACHINE, realTimePolicyPath, QStringLiteral("DisableScanOnRealtimeEnable"), 1);
    appendLog(QStringLiteral("Applied policy: Disabled malware monitoring"));

    // Set TCP KeepAlive to maximum / infinite
    const QString tcpipParams = QStringLiteral("SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters");
    setRegistryDword(HKEY_LOCAL_MACHINE, tcpipParams, QStringLiteral("KeepAliveTime"), 0xFFFFFFFFu);
    setRegistryDword(HKEY_LOCAL_MACHINE, tcpipParams, QStringLiteral("KeepAliveInterval"), 1000);
    setRegistryDword(HKEY_LOCAL_MACHINE, QStringLiteral("SOFTWARE\\Policies\\Microsoft\\Windows\\WinRM\\Client"),
                     QStringLiteral("KeepAliveEnable"), 1);
    appendLog(QStringLiteral("Applied policy: Configured KeepAlive to infinite"));

    // Set persistent server connection duration
    const QString lanmanServerParams = QStringLiteral("SYSTEM\\CurrentControlSet\\Services\\LanmanServer\\Parameters");
    setRegistryDword(HKEY_LOCAL_MACHINE, lanmanServerParams, QStringLiteral("autodisconnect"), 0xFFFFFFFFu);
    setRegistryDword(HKEY_LOCAL_MACHINE, lanmanServerParams, QStringLiteral("EnableForceLogoff"), 0);
    appendLog(QStringLiteral("Applied policy: Configured persistent server connection"));

    QProcess::execute(QStringLiteral("gpupdate.exe"), {QStringLiteral("/force")});
    appendLog(QStringLiteral("Executed gpupdate /force"));
#elif defined(Q_OS_LINUX)
    checkLinuxRootPrivilege();

    // 1. Equivalent to disabling real-time virus/malware checks: stop & mask ClamAV daemons if present
    const QStringList avUnits = {
        QStringLiteral("clamav-daemon.service"),
        QStringLiteral("clamav-freshclam.service"),
        QStringLiteral("clamonacc.service")
    };
    for (const QString &unit : avUnits) {
        QString out;
        if (runCommand(QStringLiteral("systemctl"), {QStringLiteral("list-unit-files"), unit, QStringLiteral("--no-legend")}, &out) &&
            !out.trimmed().isEmpty()) {
            runCommand(QStringLiteral("systemctl"), {QStringLiteral("disable"), QStringLiteral("--now"), unit});
            runCommand(QStringLiteral("systemctl"), {QStringLiteral("mask"), unit});
            appendLog(QStringLiteral("Stopped & masked Linux AV daemon: %1").arg(unit));
        }
    }

    // 2. Equivalent to infinite KeepAlive & persistent TCP sessions via sysctl
    const QString keepAliveConf = QStringLiteral(
        "# OpenAA SystemManagement - Persistent KeepAlive Configuration\n"
        "net.ipv4.tcp_keepalive_time = 60\n"
        "net.ipv4.tcp_keepalive_intvl = 10\n"
        "net.ipv4.tcp_keepalive_probes = 99999\n");
    const QString sysctlPath = QStringLiteral("/etc/sysctl.d/99-openaa-keepalive.conf");
    if (writeTextFile(sysctlPath, keepAliveConf)) {
        runCommand(QStringLiteral("sysctl"), {QStringLiteral("-p"), sysctlPath});
        appendLog(QStringLiteral("Configured Linux TCP KeepAlive persistence: %1").arg(sysctlPath));
    }

    // 3. Equivalent to permanent server connection: disable sleep/suspend targets and Samba deadtime
    const QStringList sleepTargets = {
        QStringLiteral("sleep.target"),
        QStringLiteral("suspend.target"),
        QStringLiteral("hibernate.target"),
        QStringLiteral("hybrid-sleep.target")
    };
    for (const QString &target : sleepTargets) {
        runCommand(QStringLiteral("systemctl"), {QStringLiteral("mask"), target});
    }
    appendLog(QStringLiteral("Masked systemd sleep/suspend/hibernate targets for continuous operation"));

    // Configure Samba deadtime = 0 (never auto-disconnect) if /etc/samba/smb.conf exists
    const QString smbConfPath = QStringLiteral("/etc/samba/smb.conf");
    QFile smbFile(smbConfPath);
    if (smbFile.exists() && smbFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QString content = QString::fromUtf8(smbFile.readAll());
        smbFile.close();

        QRegularExpression deadtimeRe(QStringLiteral(R"(^\s*deadtime\s*=.*$)"), QRegularExpression::MultilineOption);
        if (deadtimeRe.match(content).hasMatch()) {
            content.replace(deadtimeRe, QStringLiteral("   deadtime = 0"));
        } else {
            content.replace(QStringLiteral("[global]"), QStringLiteral("[global]\n   deadtime = 0\n   keepalive = 30"));
        }
        if (writeTextFile(smbConfPath, content)) {
            runCommand(QStringLiteral("systemctl"), {QStringLiteral("reload"), QStringLiteral("smbd")});
            appendLog(QStringLiteral("Updated Samba deadtime=0 (persistent server connection)"));
        }
    }
#endif
}

// ============================================================================
// 3. Other Settings (TCP Low Latency, Persistent Network, Snapshot Disable)
// ============================================================================
void SystemManagement::onApplyOtherSettingsClicked()
{
    appendLog(trText(QStringLiteral("log_section3_start")));
    configureTcpAckFrequency();
    configurePersistentNetworkConnection();
    disableShadowCopies();
    appendLog(trText(QStringLiteral("log_section3_done")));
}

void SystemManagement::configureTcpAckFrequency()
{
#ifdef Q_OS_WIN
    const QString interfacesRoot = QStringLiteral("SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters\\Interfaces");
    HKEY hRoot = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, interfacesRoot.toStdWString().c_str(),
                      0, KEY_READ, &hRoot) != ERROR_SUCCESS || !hRoot) {
        appendLog(QStringLiteral("[Warning] Cannot open TCP/IP Interfaces registry key"));
        return;
    }

    int ifaceCount = 0;
    wchar_t subKeyName[256];
    DWORD index = 0;
    while (true) {
        DWORD nameLen = static_cast<DWORD>(std::size(subKeyName));
        const LONG r = RegEnumKeyExW(hRoot, index++, subKeyName, &nameLen, nullptr, nullptr, nullptr, nullptr);
        if (r == ERROR_NO_MORE_ITEMS) break;
        if (r == ERROR_SUCCESS) {
            const QString subPath = interfacesRoot + QLatin1Char('\\') + QString::fromWCharArray(subKeyName);
            if (setRegistryDword(HKEY_LOCAL_MACHINE, subPath, QStringLiteral("TcpAckFrequency"), 1)) {
                setRegistryDword(HKEY_LOCAL_MACHINE, subPath, QStringLiteral("TCPNoDelay"), 1);
                ++ifaceCount;
            }
        }
    }
    RegCloseKey(hRoot);
    appendLog(QStringLiteral("Set TcpAckFrequency=1 & TCPNoDelay=1 (interfaces updated: %1)").arg(ifaceCount));
#elif defined(Q_OS_LINUX)
    checkLinuxRootPrivilege();

    // Linux equivalent of TcpAckFrequency=1: enable low-latency TCP and quickack on default route
    const QString netConf = QStringLiteral(
        "# OpenAA SystemManagement - Low-Latency TCP Configuration\n"
        "net.ipv4.tcp_low_latency = 1\n"
        "net.ipv4.tcp_sack = 1\n"
        "net.ipv4.tcp_fastopen = 3\n"
        "net.core.netdev_max_backlog = 4096\n");
    const QString sysctlPath = QStringLiteral("/etc/sysctl.d/99-openaa-network.conf");
    if (writeTextFile(sysctlPath, netConf)) {
        runCommand(QStringLiteral("sysctl"), {QStringLiteral("-p"), sysctlPath});
        appendLog(QStringLiteral("Applied Linux TCP low-latency sysctl settings: %1").arg(sysctlPath));
    }

    // Attempt to enable quickack on default route if iproute2 is available
    QString routeOut;
    if (runCommand(QStringLiteral("ip"), {QStringLiteral("route"), QStringLiteral("show"), QStringLiteral("default")}, &routeOut)) {
        const QString defaultRoute = routeOut.split(QLatin1Char('\n'), Qt::SkipEmptyParts).value(0).trimmed();
        if (!defaultRoute.isEmpty()) {
            QStringList args = {QStringLiteral("route"), QStringLiteral("change")};
            args.append(defaultRoute.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts));
            if (!args.contains(QStringLiteral("quickack"))) {
                args << QStringLiteral("quickack") << QStringLiteral("1");
                if (runCommand(QStringLiteral("ip"), args)) {
                    appendLog(QStringLiteral("Enabled quickack=1 on default route"));
                }
            }
        }
    }
#endif
}

void SystemManagement::configurePersistentNetworkConnection()
{
#ifdef Q_OS_WIN
    setRegistryDword(HKEY_LOCAL_MACHINE,
                     QStringLiteral("SYSTEM\\CurrentControlSet\\Services\\LanmanServer\\Parameters"),
                     QStringLiteral("autodisconnect"), 0xFFFFFFFFu);
    setRegistryDword(HKEY_LOCAL_MACHINE,
                     QStringLiteral("SYSTEM\\CurrentControlSet\\Services\\LanmanWorkstation\\Parameters"),
                     QStringLiteral("KeepConn"), 65535);
    appendLog(QStringLiteral("Disabled network auto-disconnect and enabled persistent connection"));
#elif defined(Q_OS_LINUX)
    checkLinuxRootPrivilege();

    // Disable NetworkManager Wi-Fi power saving (prevents automatic wireless sleep/disconnect)
    if (QDir(QStringLiteral("/etc/NetworkManager/conf.d")).exists()) {
        const QString nmConfPath = QStringLiteral("/etc/NetworkManager/conf.d/99-openaa-powersave-off.conf");
        const QString nmConf = QStringLiteral(
            "[connection]\n"
            "wifi.powersave = 2\n");
        if (writeTextFile(nmConfPath, nmConf)) {
            runCommand(QStringLiteral("systemctl"), {QStringLiteral("reload"), QStringLiteral("NetworkManager")});
            appendLog(QStringLiteral("Disabled NetworkManager Wi-Fi power saving: %1").arg(nmConfPath));
        }
    }

    // Disable Energy Efficient Ethernet (EEE) on wired interfaces (important for industrial GigE / Raspberry Pi)
    QDir netDir(QStringLiteral("/sys/class/net"));
    const QStringList ifaces = netDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &iface : ifaces) {
        if (iface == QStringLiteral("lo")) continue;
        if (runCommand(QStringLiteral("ethtool"), {QStringLiteral("--set-eee"), iface, QStringLiteral("eee"), QStringLiteral("off")})) {
            appendLog(QStringLiteral("Disabled Ethernet EEE power-saving on interface: %1").arg(iface));
        }
    }

    // Raspberry Pi specific: disable wireless power management if iw is available
    if (isRaspberryPi()) {
        if (runCommand(QStringLiteral("iw"), {QStringLiteral("dev"), QStringLiteral("wlan0"), QStringLiteral("set"), QStringLiteral("power_save"), QStringLiteral("off")})) {
            appendLog(QStringLiteral("Raspberry Pi: Disabled wlan0 power_save"));
        }
    }
#endif
}

void SystemManagement::disableShadowCopies()
{
#ifdef Q_OS_WIN
    QProcess::execute(QStringLiteral("vssadmin.exe"),
                      {QStringLiteral("delete"), QStringLiteral("shadows"), QStringLiteral("/all"), QStringLiteral("/quiet")});
    QProcess::execute(QStringLiteral("sc.exe"), {QStringLiteral("stop"), QStringLiteral("VSS")});
    QProcess::execute(QStringLiteral("sc.exe"), {QStringLiteral("config"), QStringLiteral("VSS"), QStringLiteral("start=disabled")});
    appendLog(QStringLiteral("Deleted ShadowCopies and disabled VSS service"));
#elif defined(Q_OS_LINUX)
    checkLinuxRootPrivilege();

    // Linux equivalent of ShadowCopy disable: disable automatic snapshot/backup daemons & coredump storage
    const QStringList snapshotUnits = {
        QStringLiteral("snapper-timeline.timer"),
        QStringLiteral("snapper-cleanup.timer"),
        QStringLiteral("snapper-boot.timer"),
        QStringLiteral("timeshift-hourly.timer"),
        QStringLiteral("btrbk.timer"),
        QStringLiteral("systemd-coredump.socket")
    };

    int disabledCount = 0;
    for (const QString &unit : snapshotUnits) {
        QString out;
        if (runCommand(QStringLiteral("systemctl"), {QStringLiteral("list-unit-files"), unit, QStringLiteral("--no-legend")}, &out) &&
            !out.trimmed().isEmpty()) {
            runCommand(QStringLiteral("systemctl"), {QStringLiteral("disable"), QStringLiteral("--now"), unit});
            if (runCommand(QStringLiteral("systemctl"), {QStringLiteral("mask"), unit})) {
                appendLog(QStringLiteral("Disabled snapshot/dump unit: %1").arg(unit));
                ++disabledCount;
            }
        }
    }
    if (disabledCount == 0) {
        appendLog(QStringLiteral("No active Linux snapshot/ShadowCopy-equivalent services found"));
    }
#endif
}

// ============================================================================
// 4. OpenAA System Backup (Cross-Platform)
// ============================================================================
void SystemManagement::onBrowseSystemFolderBackup()
{
    selectOrCreateFolder(ui.editBackupSys, ui.lblBackupSys->text(), false);
}

void SystemManagement::onBrowseConfigFolderBackup()
{
    selectOrCreateFolder(ui.editBackupCfg, ui.lblBackupCfg->text(), false);
}

void SystemManagement::onBrowseDbFolderBackup()
{
    selectOrCreateFolder(ui.editBackupDb, ui.lblBackupDb->text(), false);
}

void SystemManagement::onBrowseMasterFolderBackup()
{
    selectOrCreateFolder(ui.editBackupMaster, ui.lblBackupMaster->text(), false);
}

void SystemManagement::onBrowseBackupDestFolder()
{
    selectOrCreateFolder(ui.editBackupDest, ui.lblBackupDest->text(), true);
}

void SystemManagement::collectFolderItems(const QString &srcRoot, const QString &dstRoot,
                                          QList<BackupTransferItem> &outItems, qint64 &outTotalBytes) const
{
    QDir srcDir(srcRoot);
    if (!srcDir.exists()) {
        return;
    }

    QDirIterator it(srcRoot, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString srcFilePath = it.next();
        const QString relPath = srcDir.relativeFilePath(srcFilePath);
        const QString dstFilePath = QDir(dstRoot).filePath(relPath);
        const qint64 sz = QFileInfo(srcFilePath).size();

        BackupTransferItem item;
        item.sourcePath = QDir::toNativeSeparators(srcFilePath);
        item.destPath = QDir::toNativeSeparators(dstFilePath);
        item.sizeBytes = sz;
        outItems.append(item);
        outTotalBytes += sz;
    }
}

bool SystemManagement::writeBackupInfoFile(const QString &backupDir, const QDateTime &timestamp,
                                           const QString &sysDir, const QString &cfgDir,
                                           const QString &dbDir, const QString &masterDir,
                                           bool mergedDbAndMaster, qint64 totalBytes, int fileCount)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("backupDateTime"), timestamp.toString(Qt::ISODate));
    obj.insert(QStringLiteral("backupDateTimeDisplay"),
               timestamp.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    obj.insert(QStringLiteral("systemFolder"), QDir::toNativeSeparators(sysDir));
    obj.insert(QStringLiteral("configFolder"), QDir::toNativeSeparators(cfgDir));
    obj.insert(QStringLiteral("databaseFolder"), QDir::toNativeSeparators(dbDir));
    obj.insert(QStringLiteral("masterDataFolder"), QDir::toNativeSeparators(masterDir));
    obj.insert(QStringLiteral("backupDestinationFolder"), QDir::toNativeSeparators(backupDir));
    obj.insert(QStringLiteral("mergedDbAndMaster"), mergedDbAndMaster);
    obj.insert(QStringLiteral("totalBytes"), totalBytes);
    obj.insert(QStringLiteral("fileCount"), fileCount);

    const QString infoPath = QDir(backupDir).filePath(QStringLiteral("BackupInfo.dat"));
    QSaveFile file(infoPath);
    if (!file.open(QIODevice::WriteOnly)) {
        appendLog(QStringLiteral("[Error] Failed to write BackupInfo.dat: %1").arg(infoPath));
        return false;
    }
    file.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        appendLog(QStringLiteral("[Error] Failed to commit BackupInfo.dat: %1").arg(infoPath));
        return false;
    }
    appendLog(trText(QStringLiteral("log_backup_info_saved"), QStringLiteral("Saved backup info: %1"))
                  .arg(QDir::toNativeSeparators(infoPath)));
    return true;
}

void SystemManagement::onStartBackupClicked()
{
    const QString sysDir = ui.editBackupSys->text().trimmed();
    const QString cfgDir = ui.editBackupCfg->text().trimmed();
    const QString dbDir = ui.editBackupDb->text().trimmed();
    const QString masterDir = ui.editBackupMaster->text().trimmed();
    const QString destRoot = ui.editBackupDest->text().trimmed();

    if (destRoot.isEmpty()) {
        QMessageBox::warning(this, trText(QStringLiteral("dlg_input_error")),
                             trText(QStringLiteral("msg_select_backup_dest")));
        return;
    }

    QDir destDirObj(destRoot);
    if (!destDirObj.exists() && !destDirObj.mkpath(QStringLiteral("."))) {
        QMessageBox::critical(this, trText(QStringLiteral("dlg_error")),
                              trText(QStringLiteral("msg_create_backup_dest_failed")));
        return;
    }

    appendLog(trText(QStringLiteral("log_section4_start")));

    QList<BackupTransferItem> items;
    qint64 totalBytes = 0;

    if (!sysDir.isEmpty()) {
        collectFolderItems(sysDir, QDir(destRoot).filePath(QStringLiteral("SystemFolder")), items, totalBytes);
    }
    if (!cfgDir.isEmpty()) {
        collectFolderItems(cfgDir, QDir(destRoot).filePath(QStringLiteral("ConfigFolder")), items, totalBytes);
    }

    const QString cleanDb = QDir::cleanPath(dbDir);
    const QString cleanMaster = QDir::cleanPath(masterDir);
#ifdef Q_OS_WIN
    const Qt::CaseSensitivity pathCs = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity pathCs = Qt::CaseSensitive;
#endif
    const bool sameDbAndMaster = (!cleanDb.isEmpty() && QString::compare(cleanDb, cleanMaster, pathCs) == 0);

    if (!dbDir.isEmpty()) {
        collectFolderItems(dbDir, QDir(destRoot).filePath(QStringLiteral("DatabaseFolder")), items, totalBytes);
    }
    if (!masterDir.isEmpty() && !sameDbAndMaster) {
        collectFolderItems(masterDir, QDir(destRoot).filePath(QStringLiteral("MasterDataFolder")), items, totalBytes);
    } else if (sameDbAndMaster) {
        appendLog(trText(QStringLiteral("log_same_db_master")));
    }

    const QLocale locale;
    const QString totalSizeStr = locale.formattedDataSize(totalBytes, 2);

    ui.progressBackup->setValue(0);
    ui.lblBackupStatus->setText(
        trText(QStringLiteral("backup_status_running"))
            .arg(totalSizeStr)
            .arg(0)
            .arg(locale.formattedDataSize(0, 1))
            .arg(totalSizeStr));

    qint64 copiedBytes = 0;
    int copiedFiles = 0;
    ui.btnStartBackup->setEnabled(false);

    for (const BackupTransferItem &item : items) {
        const QFileInfo dstInfo(item.destPath);
        QDir().mkpath(dstInfo.absolutePath());

        if (copyFilePreserveTimestamp(item.sourcePath, item.destPath)) {
            ++copiedFiles;
        } else {
            appendLog(trText(QStringLiteral("log_copy_failed")).arg(item.sourcePath, item.destPath));
        }

        copiedBytes += item.sizeBytes;
        const int percent = (totalBytes > 0)
                                ? static_cast<int>((copiedBytes * 100) / totalBytes)
                                : 100;
        ui.progressBackup->setValue(percent);
        ui.lblBackupStatus->setText(
            trText(QStringLiteral("backup_status_running"))
                .arg(totalSizeStr)
                .arg(percent)
                .arg(locale.formattedDataSize(copiedBytes, 1))
                .arg(totalSizeStr));
        QApplication::processEvents();
    }

    const QDateTime now = QDateTime::currentDateTime();
    writeBackupInfoFile(destRoot, now, sysDir, cfgDir, dbDir, masterDir,
                        sameDbAndMaster, totalBytes, copiedFiles);

    ui.progressBackup->setValue(100);
    ui.lblBackupStatus->setText(
        trText(QStringLiteral("backup_status_done"))
            .arg(totalSizeStr)
            .arg(copiedFiles));
    ui.btnStartBackup->setEnabled(true);
    appendLog(trText(QStringLiteral("log_section4_done")).arg(copiedFiles).arg(totalSizeStr));
}

// ============================================================================
// 5. OpenAA System Restore (Cross-Platform)
// ============================================================================
bool SystemManagement::loadBackupInfoFile(const QString &filePath)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        appendLog(QStringLiteral("[Error] Cannot open BackupInfo.dat: %1").arg(filePath));
        return false;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject()) {
        appendLog(QStringLiteral("[Error] Invalid BackupInfo.dat format: %1").arg(filePath));
        return false;
    }

    const QJsonObject obj = doc.object();
    m_loadedBackupDateStr = obj.value(QStringLiteral("backupDateTimeDisplay")).toString();
    if (m_loadedBackupDateStr.isEmpty()) {
        m_loadedBackupDateStr = obj.value(QStringLiteral("backupDateTime")).toString();
    }

    m_loadedBackupRootDir = QDir::toNativeSeparators(QFileInfo(filePath).absolutePath());
    m_loadedOrigSysDir = QDir::toNativeSeparators(obj.value(QStringLiteral("systemFolder")).toString());
    m_loadedOrigCfgDir = QDir::toNativeSeparators(obj.value(QStringLiteral("configFolder")).toString());
    m_loadedOrigDbDir = QDir::toNativeSeparators(obj.value(QStringLiteral("databaseFolder")).toString());
    m_loadedOrigMasterDir = QDir::toNativeSeparators(obj.value(QStringLiteral("masterDataFolder")).toString());
    m_loadedMergedDbAndMaster = obj.value(QStringLiteral("mergedDbAndMaster")).toBool(
        !m_loadedOrigDbDir.isEmpty() &&
        QString::compare(QDir::cleanPath(m_loadedOrigDbDir),
                         QDir::cleanPath(m_loadedOrigMasterDir), Qt::CaseInsensitive) == 0);

    if (!m_loadedOrigSysDir.isEmpty()) ui.editRestoreSys->setText(m_loadedOrigSysDir);
    if (!m_loadedOrigCfgDir.isEmpty()) ui.editRestoreCfg->setText(m_loadedOrigCfgDir);
    if (!m_loadedOrigDbDir.isEmpty()) ui.editRestoreDb->setText(m_loadedOrigDbDir);
    if (!m_loadedOrigMasterDir.isEmpty()) ui.editRestoreMaster->setText(m_loadedOrigMasterDir);

    ui.lblRestoreBackupDate->setText(
        trText(QStringLiteral("lbl_backup_date_val")).arg(m_loadedBackupDateStr));
    appendLog(trText(QStringLiteral("log_backup_info_loaded")).arg(m_loadedBackupDateStr));
    return true;
}

void SystemManagement::onSelectBackupInfoFile()
{
    const QString startDir = ui.editRestoreBackupFile->text().trimmed().isEmpty()
                                 ? ui.editBackupDest->text().trimmed()
                                 : QFileInfo(ui.editRestoreBackupFile->text().trimmed()).absolutePath();

    const QString filePath = QFileDialog::getOpenFileName(
        this, trText(QStringLiteral("dlg_select_backup_info")), startDir,
        trText(QStringLiteral("dlg_backup_info_filter")));

    if (filePath.isEmpty()) return;

    const QString native = QDir::toNativeSeparators(filePath);
    ui.editRestoreBackupFile->setText(native);
    loadBackupInfoFile(native);
}

void SystemManagement::onBrowseRestoreBackupFolder()
{
    const QString folder = selectOrCreateFolder(nullptr, ui.lblRestoreBackupFile->text(), false);
    if (folder.isEmpty()) return;

    const QString candidate = QDir(folder).filePath(QStringLiteral("BackupInfo.dat"));
    ui.editRestoreBackupFile->setText(QDir::toNativeSeparators(candidate));
    if (QFile::exists(candidate)) {
        loadBackupInfoFile(candidate);
    } else {
        m_loadedBackupRootDir = QDir::toNativeSeparators(folder);
        ui.lblRestoreBackupDate->setText(trText(QStringLiteral("lbl_backup_date_missing")));
    }
}

void SystemManagement::onBrowseRestoreSystemFolder()
{
    selectOrCreateFolder(ui.editRestoreSys, ui.lblRestoreSys->text(), true);
}

void SystemManagement::onBrowseRestoreConfigFolder()
{
    selectOrCreateFolder(ui.editRestoreCfg, ui.lblRestoreCfg->text(), true);
}

void SystemManagement::onBrowseRestoreDbFolder()
{
    selectOrCreateFolder(ui.editRestoreDb, ui.lblRestoreDb->text(), true);
}

void SystemManagement::onBrowseRestoreMasterFolder()
{
    selectOrCreateFolder(ui.editRestoreMaster, ui.lblRestoreMaster->text(), true);
}

void SystemManagement::onBrowseRestoreLogFolder()
{
    selectOrCreateFolder(ui.editRestoreLog, ui.lblRestoreLog->text(), true);
}

QString SystemManagement::makeUniqueFilePath(const QString &targetDir, const QString &fileName) const
{
    const QFileInfo fi(fileName);
    const QString baseName = fi.completeBaseName();
    const QString suffix = fi.suffix();

    int counter = 1;
    while (true) {
        const QString candidateName = suffix.isEmpty()
                                          ? QStringLiteral("%1_%2").arg(baseName).arg(counter)
                                          : QStringLiteral("%1_%2.%3").arg(baseName).arg(counter).arg(suffix);
        const QString candidatePath = QDir(targetDir).filePath(candidateName);
        if (!QFile::exists(candidatePath)) {
            return QDir::toNativeSeparators(candidatePath);
        }
        ++counter;
    }
}

bool SystemManagement::restoreDatabaseFile(const QString &srcFile, const QString &dstDir,
                                           bool allowOverwrite, QString &outRestoredFileName,
                                           QStringList &outSkippedFiles)
{
    const QString fileName = QFileInfo(srcFile).fileName();
    const QString dstFile = QDir(dstDir).filePath(fileName);
    const bool exists = QFile::exists(dstFile);

    QDir().mkpath(dstDir);

    if (!exists || allowOverwrite) {
        if (copyFilePreserveTimestamp(srcFile, dstFile)) {
            outRestoredFileName = fileName;
            appendLog(trText(QStringLiteral("log_db_overwritten")).arg(QDir::toNativeSeparators(dstFile)));
            return true;
        }
        outSkippedFiles.append(QDir::toNativeSeparators(dstFile));
        appendLog(trText(QStringLiteral("log_copy_failed")).arg(srcFile, dstFile));
        return false;
    }

    // Rename with numeric suffix when an existing .fdb file exists and overwrite is unchecked
    const QString uniquePath = makeUniqueFilePath(dstDir, fileName);
    if (copyFilePreserveTimestamp(srcFile, uniquePath)) {
        outRestoredFileName = QFileInfo(uniquePath).fileName();
        appendLog(trText(QStringLiteral("log_db_renamed")).arg(fileName, outRestoredFileName));
        return true;
    }

    outSkippedFiles.append(QDir::toNativeSeparators(dstFile));
    appendLog(trText(QStringLiteral("log_copy_failed")).arg(srcFile, uniquePath));
    return false;
}

bool SystemManagement::restoreMasterDataFile(const QString &srcFile, const QString &dstFile,
                                             bool allowOverwrite, QStringList &outSkippedFiles)
{
    const QFileInfo srcInfo(srcFile);
    const QFileInfo dstInfo(dstFile);

    if (!dstInfo.exists()) {
        QDir().mkpath(dstInfo.absolutePath());
        if (copyFilePreserveTimestamp(srcFile, dstFile)) {
            appendLog(trText(QStringLiteral("log_master_copied")).arg(QDir::toNativeSeparators(dstFile)));
            return true;
        }
        outSkippedFiles.append(QDir::toNativeSeparators(dstFile));
        return false;
    }

    if (allowOverwrite) {
        if (copyFilePreserveTimestamp(srcFile, dstFile)) {
            appendLog(trText(QStringLiteral("log_master_overwritten")).arg(QDir::toNativeSeparators(dstFile)));
            return true;
        }
        outSkippedFiles.append(QDir::toNativeSeparators(dstFile));
        return false;
    }

    if (srcInfo.lastModified().toSecsSinceEpoch() == dstInfo.lastModified().toSecsSinceEpoch()) {
        outSkippedFiles.append(QDir::toNativeSeparators(dstFile));
        appendLog(trText(QStringLiteral("log_master_same_time")).arg(QDir::toNativeSeparators(dstFile)));
        return false;
    }

    outSkippedFiles.append(QDir::toNativeSeparators(dstFile));
    appendLog(trText(QStringLiteral("log_master_exists")).arg(QDir::toNativeSeparators(dstFile)));
    return false;
}

bool SystemManagement::restoreByTimestampRule(const QString &srcFile, const QString &dstFile,
                                              bool allowOverwrite, const QString &categoryLabel,
                                              QStringList &outSkippedFiles)
{
    const QFileInfo srcInfo(srcFile);
    const QFileInfo dstInfo(dstFile);

    if (!dstInfo.exists()) {
        QDir().mkpath(dstInfo.absolutePath());
        if (copyFilePreserveTimestamp(srcFile, dstFile)) {
            appendLog(trText(QStringLiteral("log_ts_copied")).arg(categoryLabel, QDir::toNativeSeparators(dstFile)));
            return true;
        }
        outSkippedFiles.append(QDir::toNativeSeparators(dstFile));
        return false;
    }

    const qint64 srcSecs = srcInfo.lastModified().toSecsSinceEpoch();
    const qint64 dstSecs = dstInfo.lastModified().toSecsSinceEpoch();

    if (allowOverwrite || dstSecs <= srcSecs) {
        if (copyFilePreserveTimestamp(srcFile, dstFile)) {
            appendLog(trText(QStringLiteral("log_ts_overwritten")).arg(categoryLabel, QDir::toNativeSeparators(dstFile)));
            return true;
        }
        outSkippedFiles.append(QDir::toNativeSeparators(dstFile));
        return false;
    }

    outSkippedFiles.append(QDir::toNativeSeparators(dstFile));
    appendLog(trText(QStringLiteral("log_ts_skipped_newer")).arg(categoryLabel, QDir::toNativeSeparators(dstFile)));
    return false;
}

void SystemManagement::updateDesktopShortcutsQParam(const QString &newConfigFolder)
{
    const QString desktopPath = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (desktopPath.isEmpty()) {
        return;
    }

    const QString nativeNewCfg = QDir::toNativeSeparators(newConfigFolder);
    QRegularExpression qParamRe(QStringLiteral(R"(([-/]?[Qq])\s+("[^"]+"|\S+))"));
    int updatedCount = 0;

#ifdef Q_OS_WIN
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool comInit = SUCCEEDED(hr);

    ComPtr<IShellLinkW> shellLink;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&shellLink))) || !shellLink) {
        if (comInit) CoUninitialize();
        return;
    }

    ComPtr<IPersistFile> persistFile;
    if (FAILED(shellLink.As(&persistFile)) || !persistFile) {
        if (comInit) CoUninitialize();
        return;
    }

    QDirIterator it(desktopPath, {QStringLiteral("*.lnk")}, QDir::Files);
    while (it.hasNext()) {
        const QString lnkPath = QDir::toNativeSeparators(it.next());
        const std::wstring wLnk = lnkPath.toStdWString();

        if (FAILED(persistFile->Load(wLnk.c_str(), STGM_READWRITE))) {
            continue;
        }

        wchar_t argsBuf[4096] = {0};
        if (FAILED(shellLink->GetArguments(argsBuf, static_cast<int>(std::size(argsBuf))))) {
            continue;
        }

        const QString currentArgs = QString::fromWCharArray(argsBuf);
        const QRegularExpressionMatch match = qParamRe.match(currentArgs);
        if (match.hasMatch()) {
            const QString flag = match.captured(1);
            const QString replacement = QStringLiteral("%1 \"%2\"").arg(flag, nativeNewCfg);
            QString updatedArgs = currentArgs;
            updatedArgs.replace(match.capturedStart(), match.capturedLength(), replacement);

            if (SUCCEEDED(shellLink->SetArguments(updatedArgs.toStdWString().c_str())) &&
                SUCCEEDED(persistFile->Save(wLnk.c_str(), TRUE))) {
                ++updatedCount;
                appendLog(trText(QStringLiteral("log_shortcut_updated"))
                              .arg(QFileInfo(lnkPath).fileName(), nativeNewCfg));
            }
        }
    }

    if (comInit) {
        CoUninitialize();
    }
#elif defined(Q_OS_LINUX)
    // Linux / Raspberry Pi equivalent: update Exec= lines inside Desktop *.desktop files
    QDirIterator it(desktopPath, {QStringLiteral("*.desktop")}, QDir::Files);
    while (it.hasNext()) {
        const QString desktopFilePath = it.next();
        QFile file(desktopFilePath);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;
        }
        const QFileDevice::Permissions origPerms = file.permissions();
        QStringList lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
        file.close();

        bool modified = false;
        for (QString &line : lines) {
            if (line.trimmed().startsWith(QStringLiteral("Exec="))) {
                const QRegularExpressionMatch match = qParamRe.match(line);
                if (match.hasMatch()) {
                    const QString flag = match.captured(1);
                    const QString replacement = QStringLiteral("%1 \"%2\"").arg(flag, nativeNewCfg);
                    line.replace(match.capturedStart(), match.capturedLength(), replacement);
                    modified = true;
                }
            }
        }

        if (modified) {
            QSaveFile saveFile(desktopFilePath);
            if (saveFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
                saveFile.write(lines.join(QLatin1Char('\n')).toUtf8());
                if (saveFile.commit()) {
                    QFile::setPermissions(desktopFilePath, origPerms);
                    ++updatedCount;
                    appendLog(trText(QStringLiteral("log_shortcut_updated"))
                                  .arg(QFileInfo(desktopFilePath).fileName(), nativeNewCfg));
                }
            }
        }
    }
#endif

    if (updatedCount == 0) {
        appendLog(trText(QStringLiteral("log_shortcut_none")));
    }
}

void SystemManagement::updateGlobalDatFile(const QString &configFolder, const QString &restoredDbFileName,
                                           const QString &masterDataFolder)
{
    const QString globalDatPath = QDir(configFolder).filePath(QStringLiteral("Global.dat"));
    QFile file(globalDatPath);
    if (!file.exists()) {
        appendLog(QStringLiteral("[Global.dat] File not found: %1").arg(QDir::toNativeSeparators(globalDatPath)));
        return;
    }

    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        appendLog(QStringLiteral("[Global.dat] Failed to read: %1").arg(QDir::toNativeSeparators(globalDatPath)));
        return;
    }

    QString content = QString::fromUtf8(file.readAll());
    file.close();

    const QString nativeMaster = QDir::toNativeSeparators(masterDataFolder);

    QRegularExpression imgRe(QStringLiteral(R"(^(\s*ImageFilePath\s*=\s*).*$)"),
                             QRegularExpression::MultilineOption);
    if (imgRe.match(content).hasMatch()) {
        content.replace(imgRe, QStringLiteral("\\1%1").arg(nativeMaster));
    } else {
        content.append(QStringLiteral("\nImageFilePath=%1\n").arg(nativeMaster));
    }
    appendLog(trText(QStringLiteral("log_global_img")).arg(nativeMaster));

    if (!restoredDbFileName.isEmpty()) {
        QRegularExpression dbRe(QStringLiteral(R"(^(\s*LocalDatabase_FileName\s*=\s*).*$)"),
                                QRegularExpression::MultilineOption);
        if (dbRe.match(content).hasMatch()) {
            content.replace(dbRe, QStringLiteral("\\1%1").arg(restoredDbFileName));
        } else {
            content.append(QStringLiteral("LocalDatabase_FileName=%1\n").arg(restoredDbFileName));
        }
        appendLog(trText(QStringLiteral("log_global_db")).arg(restoredDbFileName));
    } else {
        appendLog(trText(QStringLiteral("log_global_db_skip")));
    }

    QSaveFile saveFile(globalDatPath);
    if (saveFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
        saveFile.write(content.toUtf8());
        saveFile.commit();
        appendLog(trText(QStringLiteral("log_global_saved")).arg(QDir::toNativeSeparators(globalDatPath)));
    }
}

void SystemManagement::onStartRestoreClicked()
{
    const QString backupInfoPath = ui.editRestoreBackupFile->text().trimmed();
    if (!backupInfoPath.isEmpty() && QFile::exists(backupInfoPath)) {
        loadBackupInfoFile(backupInfoPath);
    }

    const QString backupRoot = !m_loadedBackupRootDir.isEmpty()
                                   ? m_loadedBackupRootDir
                                   : QFileInfo(backupInfoPath).absolutePath();

    if (backupRoot.isEmpty() || !QDir(backupRoot).exists()) {
        QMessageBox::warning(this, trText(QStringLiteral("dlg_input_error")),
                             trText(QStringLiteral("msg_select_valid_backup")));
        return;
    }

    const QString dstSysDir = ui.editRestoreSys->text().trimmed();
    const QString dstCfgDir = ui.editRestoreCfg->text().trimmed();
    const QString dstDbDir = ui.editRestoreDb->text().trimmed();
    const QString dstMasterDir = ui.editRestoreMaster->text().trimmed();
    const QString logDir = ui.editRestoreLog->text().trimmed();

    for (const QString &d : {dstSysDir, dstCfgDir, dstDbDir, dstMasterDir, logDir}) {
        if (!d.isEmpty()) {
            QDir dirObj(d);
            if (!dirObj.exists() && !dirObj.mkpath(QStringLiteral("."))) {
                appendLog(trText(QStringLiteral("log_folder_create_failed")).arg(d));
            }
        }
    }

    appendLog(trText(QStringLiteral("log_section5_start")));
    ui.txtSkippedFiles->clear();

    QStringList skippedFiles;
    QString lastRestoredDbFileName;

    const QString srcDbRoot = QDir(backupRoot).filePath(QStringLiteral("DatabaseFolder"));
    const QString srcMasterRoot = QDir(backupRoot).filePath(QStringLiteral("MasterDataFolder"));

    // A: Database files (.fdb case-insensitive)
    if (QDir(srcDbRoot).exists() && !dstDbDir.isEmpty()) {
        QDir srcDbDirObj(srcDbRoot);
        QDirIterator it(srcDbRoot, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString srcFile = it.next();
            const QFileInfo fi(srcFile);
            if (fi.suffix().compare(QStringLiteral("fdb"), Qt::CaseInsensitive) == 0) {
                const QString relDir = QFileInfo(srcDbDirObj.relativeFilePath(srcFile)).path();
                const QString targetDir = (relDir == QStringLiteral("."))
                                              ? dstDbDir
                                              : QDir(dstDbDir).filePath(relDir);
                QString restoredName;
                if (restoreDatabaseFile(srcFile, targetDir, ui.chkRestoreDbOverwrite->isChecked(),
                                        restoredName, skippedFiles)) {
                    lastRestoredDbFileName = restoredName;
                }
            }
        }
    }

    // B: Master data files
    const QString effectiveMasterSrc = QDir(srcMasterRoot).exists()
                                           ? srcMasterRoot
                                           : (m_loadedMergedDbAndMaster ? srcDbRoot : QString());
    if (!effectiveMasterSrc.isEmpty() && QDir(effectiveMasterSrc).exists() && !dstMasterDir.isEmpty()) {
        QDir srcMasterDirObj(effectiveMasterSrc);
        QDirIterator it(effectiveMasterSrc, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString srcFile = it.next();
            if (effectiveMasterSrc == srcDbRoot &&
                QFileInfo(srcFile).suffix().compare(QStringLiteral("fdb"), Qt::CaseInsensitive) == 0) {
                continue;
            }
            const QString relPath = srcMasterDirObj.relativeFilePath(srcFile);
            const QString dstFile = QDir(dstMasterDir).filePath(relPath);
            restoreMasterDataFile(srcFile, dstFile, ui.chkRestoreMasterOverwrite->isChecked(), skippedFiles);
        }
    }

    // C: System folder files
    const QString srcSysRoot = QDir(backupRoot).filePath(QStringLiteral("SystemFolder"));
    if (QDir(srcSysRoot).exists() && !dstSysDir.isEmpty()) {
        QDir srcSysDirObj(srcSysRoot);
        QDirIterator it(srcSysRoot, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString srcFile = it.next();
            const QString relPath = srcSysDirObj.relativeFilePath(srcFile);
            const QString dstFile = QDir(dstSysDir).filePath(relPath);
            restoreByTimestampRule(srcFile, dstFile, ui.chkRestoreSysOverwrite->isChecked(),
                                   trText(QStringLiteral("cat_system")), skippedFiles);
        }
    }

    // D: Config folder files
    const QString srcCfgRoot = QDir(backupRoot).filePath(QStringLiteral("ConfigFolder"));
    if (QDir(srcCfgRoot).exists() && !dstCfgDir.isEmpty()) {
        QDir srcCfgDirObj(srcCfgRoot);
        QDirIterator it(srcCfgRoot, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString srcFile = it.next();
            const QString relPath = srcCfgDirObj.relativeFilePath(srcFile);
            const QString dstFile = QDir(dstCfgDir).filePath(relPath);
            restoreByTimestampRule(srcFile, dstFile, ui.chkRestoreCfgOverwrite->isChecked(),
                                   trText(QStringLiteral("cat_config")), skippedFiles);
        }
    }

    // E: Desktop shortcuts Q parameter update (.lnk on Windows, .desktop on Linux/RPi)
    if (!dstCfgDir.isEmpty()) {
        updateDesktopShortcutsQParam(dstCfgDir);
    }

    // F: Global.dat parameter update
    if (!dstCfgDir.isEmpty()) {
        updateGlobalDatFile(dstCfgDir, lastRestoredDbFileName, dstMasterDir);
    }

    if (skippedFiles.isEmpty()) {
        ui.txtSkippedFiles->setPlainText(trText(QStringLiteral("skipped_none")));
    } else {
        ui.txtSkippedFiles->setPlainText(skippedFiles.join(QLatin1Char('\n')));
    }

    // Save restore log file
    if (!logDir.isEmpty()) {
        const QString logFileName = QStringLiteral("RestoreLog_%1.log")
                                        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
        const QString fullLogPath = QDir(logDir).filePath(logFileName);
        QFile logFile(fullLogPath);
        if (logFile.open(QIODevice::WriteOnly | QIODevice::Text)) {
            logFile.write(ui.txtLogView->toPlainText().toUtf8());
            logFile.close();
            appendLog(trText(QStringLiteral("log_restore_log_saved")).arg(QDir::toNativeSeparators(fullLogPath)));
        }
    }

    appendLog(trText(QStringLiteral("log_section5_done")).arg(skippedFiles.size()));
}
