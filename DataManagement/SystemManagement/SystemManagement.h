#pragma once

#include <QtWidgets/QMainWindow>
#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include "ui_SystemManagement.h"

class QLineEdit;

struct BackupTransferItem {
    QString sourcePath;
    QString destPath;
    qint64 sizeBytes = 0;
};

class SystemManagement : public QMainWindow
{
    Q_OBJECT

public:
    explicit SystemManagement(QWidget *parent = nullptr);
    ~SystemManagement() override;

private slots:
    // 1. Permanently stop unnecessary scheduled tasks / timers
    void onStopUnnecessaryTasksClicked();

    // 2. Local group policy / Linux persistent operation settings
    void onApplyGroupPolicyClicked();

    // 3. Other system and network settings
    void onApplyOtherSettingsClicked();

    // 4. OpenAA system backup
    void onBrowseSystemFolderBackup();
    void onBrowseConfigFolderBackup();
    void onBrowseDbFolderBackup();
    void onBrowseMasterFolderBackup();
    void onBrowseBackupDestFolder();
    void onStartBackupClicked();

    // 5. OpenAA system restore
    void onSelectBackupInfoFile();
    void onBrowseRestoreBackupFolder();
    void onBrowseRestoreSystemFolder();
    void onBrowseRestoreConfigFolder();
    void onBrowseRestoreDbFolder();
    void onBrowseRestoreMasterFolder();
    void onBrowseRestoreLogFolder();
    void onStartRestoreClicked();

private:
    Ui::SystemManagementClass ui;

    // Initialization & UI helpers
    void initializeDefaultsAndConnections();
    QString defaultSystemOpenAaPath() const;
    QString defaultUserOpenAaPath() const;
    QString defaultDataPath() const;
    QString defaultBackupPath() const;
    QString defaultLogPath() const;
    bool isRaspberryPi() const;
    QString selectOrCreateFolder(QLineEdit *targetEdit, const QString &dialogTitle, bool createIfMissing);
    void appendLog(const QString &message);
    bool copyFilePreserveTimestamp(const QString &srcPath, const QString &dstPath) const;

    // External language & MachineInfo.dat loader
    QString findExistingFileInSearchPaths(const QString &fileName) const;
    QString loadLanguageCodeFromMachineInfo() const;
    QString normalizeLanguageKey(const QString &rawCode, const QHash<QString, QString> &codeMap) const;
    void loadLanguageResources();
    void applyLanguage();
    QString trText(const QString &key, const QString &fallback = QString()) const;

    // 1. Scheduled task / timer control
    bool shouldDisableTask(const QString &taskPath, const QString &taskName, const QString &xmlText) const;
    void disableAndDeleteUnnecessaryTasks();

    // 2. Local group policy / Linux security & persistence control
    bool setRegistryDword(void *rootKey, const QString &subKeyPath, const QString &valueName, quint32 value);
    bool setRegistryString(void *rootKey, const QString &subKeyPath, const QString &valueName, const QString &value);
    void configureLocalGroupPolicy();

    // 3. Other system settings
    void configureTcpAckFrequency();
    void configurePersistentNetworkConnection();
    void disableShadowCopies();

#ifdef Q_OS_LINUX
    // Linux & Raspberry Pi helper utilities
    bool checkLinuxRootPrivilege();
    bool runCommand(const QString &program, const QStringList &args, QString *stdOut = nullptr);
    bool writeTextFile(const QString &filePath, const QString &content);
#endif

    // 4. Backup processing
    void collectFolderItems(const QString &srcRoot, const QString &dstRoot,
                            QList<BackupTransferItem> &outItems, qint64 &outTotalBytes) const;
    bool writeBackupInfoFile(const QString &backupDir, const QDateTime &timestamp,
                             const QString &sysDir, const QString &cfgDir,
                             const QString &dbDir, const QString &masterDir,
                             bool mergedDbAndMaster, qint64 totalBytes, int fileCount);

    // 5. Restore processing
    bool loadBackupInfoFile(const QString &filePath);
    QString makeUniqueFilePath(const QString &targetDir, const QString &fileName) const;
    bool restoreDatabaseFile(const QString &srcFile, const QString &dstDir, bool allowOverwrite,
                             QString &outRestoredFileName, QStringList &outSkippedFiles);
    bool restoreMasterDataFile(const QString &srcFile, const QString &dstFile, bool allowOverwrite,
                               QStringList &outSkippedFiles);
    bool restoreByTimestampRule(const QString &srcFile, const QString &dstFile, bool allowOverwrite,
                                const QString &categoryLabel, QStringList &outSkippedFiles);
    void updateDesktopShortcutsQParam(const QString &newConfigFolder);
    void updateGlobalDatFile(const QString &configFolder, const QString &restoredDbFileName,
                             const QString &masterDataFolder);

    // Language state
    QString m_activeLangKey = QStringLiteral("ja");
    QHash<QString, QString> m_langTable;

    // Loaded BackupInfo.dat metadata
    QString m_loadedBackupDateStr;
    QString m_loadedBackupRootDir;
    QString m_loadedOrigSysDir;
    QString m_loadedOrigCfgDir;
    QString m_loadedOrigDbDir;
    QString m_loadedOrigMasterDir;
    bool m_loadedMergedDbAndMaster = false;
};