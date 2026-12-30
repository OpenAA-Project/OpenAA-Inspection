#include <QtCore/QCoreApplication>
#include "GuiBuilder.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QTextStream>
#include "XFileRegistry.h"
#include "XShowVersion.h"
#include "XParamGlobal.h"
#include "XDataInLayer.h"
#include "XOpenAA.h"

const	char	*LayersBase::GetLanguageSolutionFileName(void)
{
	return "InspectionGeneral.lng";
}
int	LanguageCode;

int main(int argc, char *argv[])
{
    //QCoreApplication app(argc, argv);
    //
    //return app.exec();
    // QApplication (not QCoreApplication) is required because OpenAA GUIFormBase inherits QFrame/QWidget.
	
    if(CheckExeVersion(argc, argv)==false)
		return 1;
	char	TBuff[256];
	strcpy(TBuff,"-platformpluginpath");
	argv[argc] = TBuff;
	argc++;

	char	CurrentBuff[256];
	strcpy(CurrentBuff,(char *)QDir::currentPath().toStdString().c_str());
	argv[argc] = CurrentBuff;	
	argc++;
	
	QCoreApplication::addLibraryPath(CurrentBuff);
	QString	AddedLibPath = QString(CurrentBuff)+QString("/plugins");
	QCoreApplication::addLibraryPath(AddedLibPath);

    QApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("OpenAAGuiBuilder"));
    QCoreApplication::setApplicationVersion(QStringLiteral("2.0.0"));

	//FileRegistry	FRegistry(::GetUserPath(UserPath)+QDir::separator()+DefaultMachineInfoFileName);
	//LanguageCode=FRegistry.LoadRegInt("Language",0);
    //
	//EntryPointBase	*EntryPointToFuncGlobal	=MakeEntryPointForGlobal();
	//EntryPointToFuncGlobal->GUISetEditMode(true);


    QCommandLineParser parser;
    parser.setApplicationDescription(
        QStringLiteral("Convert OpenAA AI layout JSON into a native OpenAA .gui binary file (Ver 10002)."));
    parser.addHelpOption();
    parser.addVersionOption();

    QCommandLineOption inputJsonOpt(
        {QStringLiteral("i"), QStringLiteral("input-json")},
        QStringLiteral("Path to the input *_openaa_layout.json file (required)."),
        QStringLiteral("json_path"));

    QCommandLineOption outputGuiOpt(
        {QStringLiteral("o"), QStringLiteral("output-gui")},
        QStringLiteral("Path to the output OpenAA .gui file."),
        QStringLiteral("gui_path"));

    QCommandLineOption outputPngOpt(
        {QStringLiteral("p"), QStringLiteral("output-png")},
        QStringLiteral("Optional path to save a real Qt rendered preview PNG."),
        QStringLiteral("png_path"));

    QCommandLineOption reportJsonOpt(
        {QStringLiteral("r"), QStringLiteral("report-json")},
        QStringLiteral("Optional path to save a machine-readable JSON build report."),
        QStringLiteral("report_path"));

    QCommandLineOption guiDllDirOpt(
        {QStringLiteral("d"), QStringLiteral("gui-dll-dir")},
        QStringLiteral("Optional directory containing compiled OpenAA GUI plugin DLLs (defaults to DefGUIPath under --user-path)."),
        QStringLiteral("dll_dir"));

    QCommandLineOption userPathOpt(
        {QStringLiteral("u"), QStringLiteral("user-path")},
        QStringLiteral("OpenAA runtime/user working directory."),
        QStringLiteral("user_dir"),
        QDir::currentPath());

    QCommandLineOption loadAllDllsOpt(
        QStringLiteral("load-all-dlls"),
        QStringLiteral("Load all GUI DLLs instead of filtering by components listed in the JSON."));

    QCommandLineOption validateOnlyOpt(
        QStringLiteral("validate-only"),
        QStringLiteral("Validate the layout JSON and component hierarchy without loading OpenAA DLLs."));

    parser.addOption(inputJsonOpt);
    parser.addOption(outputGuiOpt);
    parser.addOption(outputPngOpt);
    parser.addOption(reportJsonOpt);
    parser.addOption(guiDllDirOpt);
    parser.addOption(userPathOpt);
    parser.addOption(loadAllDllsOpt);
    parser.addOption(validateOnlyOpt);

    parser.process(app);

    QTextStream outStream(stdout);
    QTextStream errStream(stderr);

    GuiBuildOptions options;
    options.inputJsonPath = parser.value(inputJsonOpt).trimmed();
    options.outputGuiPath = parser.value(outputGuiOpt).trimmed();
    options.outputPreviewPngPath = parser.value(outputPngOpt).trimmed();
    options.reportJsonPath = parser.value(reportJsonOpt).trimmed();
    options.guiDllDir = parser.value(guiDllDirOpt).trimmed();
    options.userPath = parser.value(userPathOpt).trimmed();
    options.loadAllDlls = parser.isSet(loadAllDllsOpt);
    options.validateOnly = parser.isSet(validateOnlyOpt);

    if (options.inputJsonPath.isEmpty()) {
        errStream << "[ERROR] --input-json is required.\n";
        parser.showHelp(1);
    }

    GuiBuilder builder;
    const GuiBuildReport report = builder.execute(options);

    if (!options.reportJsonPath.isEmpty()) {
        QString repErr;
        if (!GuiBuilder::writeReportJson(options.reportJsonPath, report, repErr)) {
            errStream << "[WARN] " << repErr << "\n";
        }
    }

    for (const QString &warn : report.warnings) {
        errStream << "[WARN] " << warn << "\n";
    }

    if (!report.success) {
        errStream << "[ERROR] " << report.errorMessage << "\n";
        return 1;
    }

    if (options.validateOnly) {
        outStream << "[OK] Validation succeeded: " << report.totalComponents
                  << " components (" << report.screenWidth << "x" << report.screenHeight << ")\n";
        return 0;
    }

    outStream << "[OK] Generated OpenAA GUI: " << report.outputGuiPath
              << " (" << report.createdComponents << "/" << report.totalComponents << " components)\n";
    if (!report.outputPreviewPngPath.isEmpty()) {
        outStream << "[OK] Saved preview PNG: " << report.outputPreviewPngPath << "\n";
    }
    return 0;
}
