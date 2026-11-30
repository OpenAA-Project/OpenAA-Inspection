#include "TutorialExecuter.h"
#include <QtWidgets/QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    TutorialExecuter window;
    window.show();
    return app.exec();
}
