#include "TutorialExecuter.h"
#include "XFileRegistry.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCoreApplication>
#include <QFileDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QProcess>
#include <QCollator>
#include <algorithm>

TutorialExecuter::TutorialExecuter(const QString &configDir, QWidget *parent)
    : QMainWindow(parent)
    , CurrentLanguageIndex(0)
{
    ui.setupUi(this);

#ifndef Q_OS_WIN
    QDir appDir(QCoreApplication::applicationDirPath());
    if (QFileInfo::exists(appDir.filePath("InspectionFastPlayerApp"))) {
        ui.lineEditProgram->setText("InspectionFastPlayerApp");
    } else {
        ui.lineEditProgram->setText("InspectionFastPlayer");
    }
#endif

    populateGuiFiles();

    ConfigDir = configDir.trimmed().isEmpty() ? getDefaultConfigDir() : configDir.trimmed();
    ui.lineEditConfigDir->setText(QDir::toNativeSeparators(ConfigDir));

    loadLanguageFile();
    applyLanguage(loadLanguageIndexFromMachineInfo());

    connect(ui.btnBrowseConfigDir, &QPushButton::clicked, this, &TutorialExecuter::onBrowseConfigDir);
    connect(ui.btnStart, &QPushButton::clicked, this, &TutorialExecuter::onStart);
}

TutorialExecuter::~TutorialExecuter()
{}

void TutorialExecuter::loadLanguageFile()
{
    LanguageTable.clear();

    const QString fileName = QStringLiteral("TutorialExecuterLanguage.json");
    const QStringList candidates = {
        QDir(QCoreApplication::applicationDirPath()).filePath(fileName),
        QDir(QDir::currentPath()).filePath(fileName),
        QDir(ConfigDir).filePath(fileName)
    };

    QString foundPath;
    for (const QString &path : candidates) {
        if (QFile::exists(path)) {
            foundPath = path;
            break;
        }
    }
    if (foundPath.isEmpty()) {
        return;
    }

    QFile file(foundPath);
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    file.close();
    if (!doc.isObject()) {
        return;
    }

    const QJsonObject rootObj = doc.object();
    const QJsonObject stringsObj = rootObj.value(QStringLiteral("strings")).toObject();
    for (auto it = stringsObj.constBegin(); it != stringsObj.constEnd(); ++it) {
        if (!it.value().isObject()) {
            continue;
        }
        QHash<QString, QString> langMap;
        const QJsonObject entryObj = it.value().toObject();
        for (auto langIt = entryObj.constBegin(); langIt != entryObj.constEnd(); ++langIt) {
            langMap.insert(langIt.key(), langIt.value().toString());
        }
        LanguageTable.insert(it.key(), langMap);
    }
}

int TutorialExecuter::loadLanguageIndexFromMachineInfo() const
{
    const QString machineInfoPath = QDir(ConfigDir).filePath(QStringLiteral("MachineInfo.dat"));
    if (!QFile::exists(machineInfoPath)) {
        return 0;
    }

    FileRegistry registry(machineInfoPath);
    const int lang = registry.LoadRegInt(QStringLiteral("Language"), 0);
    return qBound(0, lang, 4);
}

QString TutorialExecuter::getCurrentLangCode() const
{
    switch (CurrentLanguageIndex) {
    case 1:  return QStringLiteral("en");
    case 2:  return QStringLiteral("zh_TW");
    case 3:  return QStringLiteral("zh_CN");
    case 4:  return QStringLiteral("ko");
    default: return QStringLiteral("ja");
    }
}

QString TutorialExecuter::trText(const QString &key, const QString &fallbackJa) const
{
    const auto it = LanguageTable.constFind(key);
    if (it != LanguageTable.constEnd()) {
        const QString langCode = getCurrentLangCode();
        const auto langIt = it.value().constFind(langCode);
        if (langIt != it.value().constEnd() && !langIt.value().isEmpty()) {
            return langIt.value();
        }
        const auto jaIt = it.value().constFind(QStringLiteral("ja"));
        if (jaIt != it.value().constEnd() && !jaIt.value().isEmpty()) {
            return jaIt.value();
        }
    }
    return fallbackJa;
}

void TutorialExecuter::applyLanguage(int langIndex)
{
    CurrentLanguageIndex = qBound(0, langIndex, 4);

    setWindowTitle(trText(QStringLiteral("windowTitle"), QStringLiteral("TutorialExecuter")));
    ui.labelProgram->setText(trText(QStringLiteral("labelProgram"), QStringLiteral("プログラム:")));
    ui.labelGuiFile->setText(trText(QStringLiteral("labelGuiFile"), QStringLiteral("GUIファイル (.gui):")));
    ui.labelConfigDir->setText(trText(QStringLiteral("labelConfigDir"), QStringLiteral("設定フォルダー:")));
    ui.btnBrowseConfigDir->setText(trText(QStringLiteral("btnBrowseConfigDir"), QStringLiteral("参照...")));
    ui.checkBoxUseCamera->setText(trText(QStringLiteral("checkBoxUseCamera"), QStringLiteral("カメラを使用する")));
    ui.btnStart->setText(trText(QStringLiteral("btnStart"), QStringLiteral("開始")));
}

void TutorialExecuter::populateGuiFiles()
{
    ui.comboBoxGuiFile->clear();

    QDir appDir(QCoreApplication::applicationDirPath());
    QStringList filters;
    filters << "*.gui";

    // Retrieve files and sort naturally (e.g., Scenario1, ..., Scenario9, Scenario10)
    QStringList guiFiles = appDir.entryList(filters, QDir::Files);

    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(guiFiles.begin(), guiFiles.end(), collator);

    ui.comboBoxGuiFile->addItems(guiFiles);
}

QString TutorialExecuter::getDefaultConfigDir() const
{
#ifdef Q_OS_WIN
    // Retrieve current username (fallback to home dir name if USERNAME env is empty)
    QString userName = qEnvironmentVariable("USERNAME");
    if (userName.isEmpty()) {
        userName = QDir::home().dirName();
    }

    // Default path: \Users\<CurrentUserName>\OpenAA
    return QString("\\Users\\%1\\OpenAA").arg(userName);
#else
    // Linux default path: $HOME/OpenAA
    return QDir::cleanPath(QDir::homePath() + "/OpenAA");
#endif
}

void TutorialExecuter::onBrowseConfigDir()
{
#ifdef Q_OS_WIN
    QString userName = qEnvironmentVariable("USERNAME");
    if (userName.isEmpty()) {
        userName = QDir::home().dirName();
    }

    QString initialDir = QString("\\Users\\%1").arg(userName);
    if (!QDir(initialDir).exists()) {
        initialDir = "\\Users";
        if (!QDir(initialDir).exists()) {
            initialDir = QDir::rootPath();
        }
    }
#else
    QString initialDir = ui.lineEditConfigDir->text().trimmed();
    if (initialDir.isEmpty() || !QDir(initialDir).exists()) {
        initialDir = QDir::homePath();
    }
#endif

    QString dir = QFileDialog::getExistingDirectory(
        this,
        trText(QStringLiteral("dlg_select_config_dir"), QStringLiteral("設定フォルダーの選択")),
        initialDir,
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks
    );

    if (!dir.isEmpty()) {
        ui.lineEditConfigDir->setText(QDir::toNativeSeparators(dir));
    }
}

void TutorialExecuter::onStart()
{
    const QString warnTitle = trText(QStringLiteral("dlg_warning"), QStringLiteral("警告"));

    QString program = ui.lineEditProgram->text().trimmed();
    if (program.isEmpty()) {
        QMessageBox::warning(this, warnTitle,
            trText(QStringLiteral("msg_no_program"), QStringLiteral("実行プログラムを指定してください。")));
        return;
    }

    QString guiFile = ui.comboBoxGuiFile->currentText().trimmed();
    if (guiFile.isEmpty()) {
        QMessageBox::warning(this, warnTitle,
            trText(QStringLiteral("msg_no_gui_file"), QStringLiteral(".gui ファイルを選択してください。")));
        return;
    }

    QString configDir = ui.lineEditConfigDir->text().trimmed();
    if (configDir.isEmpty()) {
        QMessageBox::warning(this, warnTitle,
            trText(QStringLiteral("msg_no_config_dir"), QStringLiteral("設定フォルダーを指定してください。")));
        return;
    }

    QString appDirPath = QCoreApplication::applicationDirPath();
    QDir appDir(appDirPath);
    QString execPath = program;

    // Resolve executable path inside applicationDirPath() when a bare filename is specified
    if (!QFileInfo(program).isAbsolute()) {
        QString candidate = appDir.filePath(program);
        if (QFileInfo::exists(candidate)) {
            execPath = candidate;
        }
#ifndef Q_OS_WIN
        else if (QFileInfo::exists(appDir.filePath(program + "App"))) {
            execPath = appDir.filePath(program + "App");
        }
#endif
    }

    // Build arguments list:
    // 1. G + gui file name
    // 2. Q + config folder name
    // 3. NoCamDevice (optional, if camera is NOT used)
    // 4. NDM
    // 5. W1
    // 6. -R
    QStringList arguments;
    arguments << QString("G%1").arg(guiFile);
    arguments << QString("Q%1").arg(configDir);

    if (!ui.checkBoxUseCamera->isChecked()) {
        arguments << "NoCamDevice";
    }

    arguments << "NDM";
    arguments << "W1";
    arguments << "-R";

    // Launch the external process detached
    bool started = QProcess::startDetached(execPath, arguments, appDirPath);
    if (!started) {
        QMessageBox::critical(this,
            trText(QStringLiteral("dlg_error"), QStringLiteral("エラー")),
            trText(QStringLiteral("msg_start_failed"), QStringLiteral("プロセスの起動に失敗しました:\n%1")).arg(execPath));
    }
}