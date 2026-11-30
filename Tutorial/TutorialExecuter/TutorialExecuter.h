#pragma once

#include <QtWidgets/QMainWindow>
#include "ui_TutorialExecuter.h"

class TutorialExecuter : public QMainWindow
{
    Q_OBJECT

public:
    TutorialExecuter(QWidget *parent = nullptr);
    ~TutorialExecuter();

private slots:
    void onBrowseConfigDir();
    void onStart();

private:
    Ui::TutorialExecuterClass ui;

    void populateGuiFiles();
    void initDefaultConfigDir();
};
