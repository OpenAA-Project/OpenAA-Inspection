#pragma once

#include <QtWidgets/QMainWindow>
#include <QHash>
#include <QString>
#include "ui_TutorialExecuter.h"

class TutorialExecuter : public QMainWindow
{
    Q_OBJECT

public:
    TutorialExecuter(const QString &configDir = QString(), QWidget *parent = nullptr);
    ~TutorialExecuter();

private slots:
    void onBrowseConfigDir();
    void onStart();

private:
    Ui::TutorialExecuterClass ui;

    QString ConfigDir;
    int CurrentLanguageIndex;
    QHash<QString, QHash<QString, QString>> LanguageTable;

    void populateGuiFiles();
    QString getDefaultConfigDir() const;

    void loadLanguageFile();
    int loadLanguageIndexFromMachineInfo() const;
    QString getCurrentLangCode() const;
    QString trText(const QString &key, const QString &fallbackJa) const;
    void applyLanguage(int langIndex);
};