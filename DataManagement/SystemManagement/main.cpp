#include "SystemManagement.h"
#include <QtWidgets/QApplication>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    SystemManagement window;
    window.show();
    return app.exec();
}
