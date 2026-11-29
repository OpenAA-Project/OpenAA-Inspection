/*
 * Copyright (C) 2026
 * Author : Masatoshi Sasai ,MEGATRADE corporation
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "EditWizardParameter.h"
#include "XDataInLayer.h"
#include "XGeneralFunc.h"
#include "XDLLType.h"
#include "XOpenAA.h"
#include "XDatabase.h"
#include "XDatabaseLoader.h"
#include "XOutlineOffset.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLibrary>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QtEndian>
#include <cstring>

EditWizardParameter::EditWizardParameter(LayersBase *base
					,const QString &targetDir
					,QWidget *parent
					,Qt::WindowFlags flags)
	: QMainWindow(parent, flags)
	, ServiceForLayers(base)
	, CurrentParam(base)
	, MachineInfoRegistry(nullptr)
	, KDatabase(nullptr)
	, CurrentCameraIndex(0)
	, CurrentAllocPageIndex(0)
	, CurrentStrategyPageIndex(0)
	, CurrentLanguageIndex(0)
	, DBTestState(0)
{
	ui.setupUi(this);

	TargetDir = targetDir.isEmpty() ? QDir::currentPath() : targetDir;
	AppBaseDir = QDir::currentPath();

	QDir dir(TargetDir);
	GlobalDatFilePath	= dir.filePath(QStringLiteral("Global.dat"));
	MachineInfoFilePath	= dir.filePath(QStringLiteral("MachineInfo.dat"));

	MachineInfoRegistry = new FileRegistry(MachineInfoFilePath);

	setWindowTitle(QStringLiteral("EditWizardParameter : ") + QDir::toNativeSeparators(TargetDir));

	// 全ページの「前」「次」ボタンを一括接続
	const QList<QPushButton *> buttons = ui.stackedWidget->findChildren<QPushButton *>();
	for(QPushButton *btn : buttons){
		if(btn->objectName().startsWith(QStringLiteral("pushButtonPrev_"))){
			connect(btn, &QPushButton::clicked, this, &EditWizardParameter::SlotPrevPage);
		}
		else if(btn->objectName().startsWith(QStringLiteral("pushButtonNext_"))){
			connect(btn, &QPushButton::clicked, this, &EditWizardParameter::SlotNextPage);
		}
	}

	ui.pushButtonPrev_0->setEnabled(false);
	ui.pushButtonNext_31->setEnabled(false);

	LoadLanguageFile();
	InitPluginComboBoxes();
	LoadInitialValues();

	ApplyLanguage(ui.comboBoxLanguage->currentIndex());

	ui.stackedWidget->setCurrentIndex(Page_Language);
	UpdateStepProgress();
}

EditWizardParameter::~EditWizardParameter()
{
	delete KDatabase;
	KDatabase = nullptr;

	delete MachineInfoRegistry;
	MachineInfoRegistry = nullptr;
}

void EditWizardParameter::LoadLanguageFile()
{
	LanguageTable.clear();

	const QString fileName = QStringLiteral("EditWizardParameterLanguage.json");
	const QStringList candidates = {
		QDir(QCoreApplication::applicationDirPath()).filePath(fileName),
		QDir(AppBaseDir).filePath(fileName),
		QDir(TargetDir).filePath(fileName)
	};

	QString foundPath;
	for(const QString &path : candidates){
		if(QFile::exists(path)){
			foundPath = path;
			break;
		}
	}
	if(foundPath.isEmpty()){
		return;
	}

	QFile file(foundPath);
	if(!file.open(QIODevice::ReadOnly)){
		return;
	}
	const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
	file.close();
	if(!doc.isObject()){
		return;
	}

	const QJsonObject rootObj = doc.object();
	const QJsonObject stringsObj = rootObj.value(QStringLiteral("strings")).toObject();
	for(auto it = stringsObj.constBegin(); it != stringsObj.constEnd(); ++it){
		if(!it.value().isObject()){
			continue;
		}
		QHash<QString, QString> langMap;
		const QJsonObject entryObj = it.value().toObject();
		for(auto langIt = entryObj.constBegin(); langIt != entryObj.constEnd(); ++langIt){
			langMap.insert(langIt.key(), langIt.value().toString());
		}
		LanguageTable.insert(it.key(), langMap);
	}
}

QString EditWizardParameter::GetCurrentLangCode() const
{
	switch(CurrentLanguageIndex){
	case 1:  return QStringLiteral("en");
	case 2:  return QStringLiteral("zh_TW");
	case 3:  return QStringLiteral("zh_CN");
	case 4:  return QStringLiteral("ko");
	default: return QStringLiteral("ja");
	}
}

QString EditWizardParameter::TrText(const QString &key, const QString &fallbackJa) const
{
	const auto it = LanguageTable.constFind(key);
	if(it != LanguageTable.constEnd()){
		const QString langCode = GetCurrentLangCode();
		const auto langIt = it.value().constFind(langCode);
		if(langIt != it.value().constEnd() && !langIt.value().isEmpty()){
			return langIt.value();
		}
		const auto jaIt = it.value().constFind(QStringLiteral("ja"));
		if(jaIt != it.value().constEnd() && !jaIt.value().isEmpty()){
			return jaIt.value();
		}
	}
	return fallbackJa;
}

void EditWizardParameter::ApplyLanguage(int langIndex)
{
	CurrentLanguageIndex = qBound(0, langIndex, 4);
	if(GetLayersBase() != nullptr){
		GetLayersBase()->SetLanguageCode(CurrentLanguageIndex);
	}

	// 言語コンボボックスの表示名切替（シグナル再発火を抑止）
	{
		QSignalBlocker blocker(ui.comboBoxLanguage);
		const int savedIdx = CurrentLanguageIndex;
		ui.comboBoxLanguage->setItemText(0, TrText(QStringLiteral("lang_ja"),    QStringLiteral("日本語")));
		ui.comboBoxLanguage->setItemText(1, TrText(QStringLiteral("lang_en"),    QStringLiteral("英語")));
		ui.comboBoxLanguage->setItemText(2, TrText(QStringLiteral("lang_zh_TW"), QStringLiteral("繁体中国語")));
		ui.comboBoxLanguage->setItemText(3, TrText(QStringLiteral("lang_zh_CN"), QStringLiteral("簡体中国語")));
		ui.comboBoxLanguage->setItemText(4, TrText(QStringLiteral("lang_ko"),    QStringLiteral("ハングル")));
		ui.comboBoxLanguage->setCurrentIndex(savedIdx);
	}

	// 画像の並べ方コンボボックスの表示名切替
	{
		QSignalBlocker blocker(ui.comboBoxImageArrange);
		const int savedArrange = ui.comboBoxImageArrange->currentIndex();
		ui.comboBoxImageArrange->setItemText(0, TrText(QStringLiteral("arrange_tile_x"),  QStringLiteral("横にタイル")));
		ui.comboBoxImageArrange->setItemText(1, TrText(QStringLiteral("arrange_tile_y"),  QStringLiteral("縦にタイル")));
		ui.comboBoxImageArrange->setItemText(2, TrText(QStringLiteral("arrange_overlap"), QStringLiteral("全画像ページを重ねる")));
		ui.comboBoxImageArrange->setCurrentIndex(savedArrange);
	}

	// 全ページの「前」「次」ボタン
	const QString prevText = TrText(QStringLiteral("btn_prev"), QStringLiteral("前"));
	const QString nextText = TrText(QStringLiteral("btn_next"), QStringLiteral("次"));
	const QList<QPushButton *> buttons = ui.stackedWidget->findChildren<QPushButton *>();
	for(QPushButton *btn : buttons){
		if(btn->objectName().startsWith(QStringLiteral("pushButtonPrev_"))){
			btn->setText(prevText);
		}
		else if(btn->objectName().startsWith(QStringLiteral("pushButtonNext_"))){
			btn->setText(nextText);
		}
	}

	// 各ページの見出し・固定コントロール・説明文
	ui.labelTitle_0->setText(TrText(QStringLiteral("labelTitle_0"), QStringLiteral("言語選択")));
	ui.labelDesc_0->setText(TrText(QStringLiteral("labelDesc_0"), QStringLiteral("表示される言語を選択してください")));

	ui.labelTitle_1->setText(TrText(QStringLiteral("labelTitle_1"), QStringLiteral("カメラ使用台数")));
	ui.labelDesc_1->setText(TrText(QStringLiteral("labelDesc_1"),
		QStringLiteral("接続してソフトウエアでコントロールするカメラの台数を設定してください。\nこれはページ数とは異なります。")));

	ui.labelDesc_2->setText(TrText(QStringLiteral("labelDesc_2"),
		QStringLiteral("カメラのプラグインファイル名をコンボボックスから選択してください")));
	ui.labelDesc_3->setText(TrText(QStringLiteral("labelDesc_3"),
		QStringLiteral("これはカメラプラグインファイルによって異なります。相対パスで設定します。\nGigEカメラの場合、2台以上接続している場合、IPアドレスを記載します。")));
	ui.labelDesc_4->setText(TrText(QStringLiteral("labelDesc_4"),
		QStringLiteral("カメラ番号を設定します。0からの通し番号を設定します。")));

	ui.labelTitle_5->setText(TrText(QStringLiteral("labelTitle_5"), QStringLiteral("画像の横のピクセル数")));
	ui.labelDesc_5->setText(TrText(QStringLiteral("labelDesc_5"),
		QStringLiteral("画像の横のピクセル数を設定します。カメラプラグインによっては自動的に\nカメラの画素数に合わせます。")));

	ui.labelTitle_6->setText(TrText(QStringLiteral("labelTitle_6"), QStringLiteral("画像の縦のピクセル数")));
	ui.labelDesc_6->setText(TrText(QStringLiteral("labelDesc_6"),
		QStringLiteral("画像の縦のピクセル数を設定します。カメラプラグインによっては自動的に\nカメラの画素数に合わせます。")));

	ui.labelTitle_7->setText(TrText(QStringLiteral("labelTitle_7"), QStringLiteral("縦の分解能（ナノメートル／ピクセル）")));
	ui.labelDesc_7->setText(TrText(QStringLiteral("labelDesc_7"),
		QStringLiteral("1ピクセルの実際の縦の長さを設定します。収差がある場合、中央付近の\n分解能を設定してください")));

	ui.labelTitle_8->setText(TrText(QStringLiteral("labelTitle_8"), QStringLiteral("横の分解能（ナノメートル／ピクセル）")));
	ui.labelDesc_8->setText(TrText(QStringLiteral("labelDesc_8"),
		QStringLiteral("1ピクセルの実際の横の長さを設定します。収差がある場合、中央付近の\n分解能を設定してください")));

	ui.labelTitle_9->setText(TrText(QStringLiteral("labelTitle_9"), QStringLiteral("レイヤー数")));
	ui.labelDesc_9->setText(TrText(QStringLiteral("labelDesc_9"),
		QStringLiteral("モノクロカメラの場合1、カラーカメラの場合は3を設定します。")));

	ui.labelTitle_10->setText(TrText(QStringLiteral("labelTitle_10"), QStringLiteral("画像ページ数")));
	ui.labelDesc_10->setText(TrText(QStringLiteral("labelDesc_10"),
		QStringLiteral("撮影して処理するページ数を設定します。これはカメラ台数に一致する必要はありません")));

	ui.labelDesc_11->setText(TrText(QStringLiteral("labelDesc_11"),
		QStringLiteral("設定されたカメラ数-1以下を設定します。")));

	ui.labelTitle_12->setText(TrText(QStringLiteral("labelTitle_12"), QStringLiteral("画像の並べ方")));
	ui.labelDesc_12->setText(TrText(QStringLiteral("labelDesc_12"),
		QStringLiteral("複数ページの画像を並べる方法を選択します。")));

	ui.labelTitle_13->setText(TrText(QStringLiteral("labelTitle_13"), QStringLiteral("シーケンス戦略数")));
	ui.labelDesc_13->setText(TrText(QStringLiteral("labelDesc_13"),
		QStringLiteral("複数の画像ページを設定するとき、同時に全画像を撮影する場合1、2回の撮影トリガーを必要とする場合2を設定します。")));

	ui.labelDesc_14->setText(TrText(QStringLiteral("labelDesc_14"),
		QStringLiteral("設定されたシーケンス戦略数-1以下を設定します。")));

	ui.labelTitle_15->setText(TrText(QStringLiteral("labelTitle_15"), QStringLiteral("照明プラグインファイル")));
	ui.labelDesc_15->setText(TrText(QStringLiteral("labelDesc_15"),
		QStringLiteral("ソフトウエアからコントロールする照明プラグインファイルを選択します。照明をコントロールしないとき、空白を設定してください。相対パスで設定します。")));

	ui.labelTitle_16->setText(TrText(QStringLiteral("labelTitle_16"), QStringLiteral("照明設定（無設定あるいはIPアドレスなど）")));
	ui.labelDesc_16->setText(TrText(QStringLiteral("labelDesc_16"),
		QStringLiteral("これは照明プラグインファイルによって異なります。\nEthernetで制御する照明の場合、IP=XX.XX.XX.XX （IPアドレス）を設定します。")));

	ui.labelTitle_17->setText(TrText(QStringLiteral("labelTitle_17"), QStringLiteral("照明の起動時ON設定")));
	ui.checkBoxInitialLightON->setText(TrText(QStringLiteral("checkBoxInitialLightON"), QStringLiteral("起動時に照明をONにする")));
	ui.labelDesc_17->setText(TrText(QStringLiteral("labelDesc_17"),
		QStringLiteral("ソフトウエア起動時に照明を点灯させるときにチェックを入れます。")));

	ui.labelTitle_18->setText(TrText(QStringLiteral("labelTitle_18"), QStringLiteral("PIOプラグインファイル")));
	ui.labelDesc_18->setText(TrText(QStringLiteral("labelDesc_18"),
		QStringLiteral("PIO（パラレルI/O）プラグインファイルを選択します。PIOを使用しないとき、空白を設定してください。相対パスで設定します。")));

	ui.labelTitle_19->setText(TrText(QStringLiteral("labelTitle_19"), QStringLiteral("PIO設定（無設定あるいはIPアドレスなど）")));
	ui.labelDesc_19->setText(TrText(QStringLiteral("labelDesc_19"),
		QStringLiteral("これはPIOプラグインファイルによって異なります。")));

	ui.labelTitle_20->setText(TrText(QStringLiteral("labelTitle_20"), QStringLiteral("データベースホスト")));
	ui.labelDesc_20->setText(TrText(QStringLiteral("labelDesc_20"),
		QStringLiteral("FirebirdデータベースサーバーのIPアドレスを設定します。外部に接続せず自身のデータに読み書きする場合、127.1.1.1を設定します。（LocalHost は名前解決が失敗するとき接続できなくなるのでお勧めしません）")));

	ui.labelTitle_21->setText(TrText(QStringLiteral("labelTitle_21"), QStringLiteral("データベースポート番号")));
	ui.labelDesc_21->setText(TrText(QStringLiteral("labelDesc_21"),
		QStringLiteral("Firebirdデータベースポート番号を設定します。通常は3050。3050以外を設定する場合、\nFirebirdサーバー側のポート番号に合わせてください")));

	ui.labelTitle_22->setText(TrText(QStringLiteral("labelTitle_22"), QStringLiteral("データベースファイル名（絶対パス）")));
	ui.pushButtonTestDBConnection->setText(TrText(QStringLiteral("pushButtonTestDBConnection"), QStringLiteral("接続テスト")));
	ui.labelDesc_22->setText(TrText(QStringLiteral("labelDesc_22"),
		QStringLiteral("データベースファイル名のサーバー側の絶対パスで設定します。ネットワークドライブの指定は通常はできません。（Firebirdの仕様） 接続テストボタンを押して、確実にサーバーに接続できることを確認してください。")));

	ui.labelTitle_23->setText(TrText(QStringLiteral("labelTitle_23"), QStringLiteral("マスターデータ保存先フォルダー（絶対パス）")));
	ui.labelDesc_23->setText(TrText(QStringLiteral("labelDesc_23"),
		QStringLiteral("マスターデータを保存するフォルダーを設定します。Z:\\などのネットワークドライブ名を設定することもできます。")));

	ui.labelTitle_24->setText(TrText(QStringLiteral("labelTitle_24"), QStringLiteral("結果プラグインファイル")));
	ui.labelDesc_24->setText(TrText(QStringLiteral("labelDesc_24"),
		QStringLiteral("ソフトウエアから出力する結果プラグインファイルを選択します。;で区切ることで、複数のファイルを設定できます。相対パスで設定します。")));

	ui.labelTitle_25->setText(TrText(QStringLiteral("labelTitle_25"), QStringLiteral("GeneralStockerプラグインファイル")));
	ui.labelDesc_25->setText(TrText(QStringLiteral("labelDesc_25"),
		QStringLiteral("ソフトウエアでアクセスするGeneralStockerプラグインファイルを選択します。;で区切ることで、複数のファイルを設定できます。相対パスで設定します。")));

	ui.labelTitle_26->setText(TrText(QStringLiteral("labelTitle_26"), QStringLiteral("GeneralStocker設定（無設定あるいはIPアドレスなど）")));
	ui.labelDesc_26->setText(TrText(QStringLiteral("labelDesc_26"),
		QStringLiteral("これはGeneralStockerプラグインファイルによって異なります。")));

	ui.labelTitle_27->setText(TrText(QStringLiteral("labelTitle_27"), QStringLiteral("マルチコアの使用")));
	ui.checkBoxMultiCore->setText(TrText(QStringLiteral("checkBoxMultiCore"), QStringLiteral("マルチコアを使用する")));
	ui.labelDesc_27->setText(TrText(QStringLiteral("labelDesc_27"),
		QStringLiteral("検査処理においてマルチコア（OpenMP）を使用する場合、チェックを入れます。ただし、アルゴリズムプラグインソフトウエアによっては、常にマルチコアを使用する場合があります。")));

	ui.labelTitle_28->setText(TrText(QStringLiteral("labelTitle_28"), QStringLiteral("シーケンスファイル名（相対パス）")));
	ui.labelDesc_28->setText(TrText(QStringLiteral("labelDesc_28"),
		QStringLiteral("シーケンスファイル（機械とのインターフェースや制御を記載しているスクリプトファイル）を相対パスで設定します")));

	ui.labelTitle_29->setText(TrText(QStringLiteral("labelTitle_29"), QStringLiteral("最大検査時間（ミリセカンド）")));
	ui.labelDesc_29->setText(TrText(QStringLiteral("labelDesc_29"),
		QStringLiteral("この時間を超えた処理時間がかかる場合、処理を打ち切ってTimeOverとしてNG出力します。")));

	ui.labelTitle_30->setText(TrText(QStringLiteral("labelTitle_30"), QStringLiteral("最大NG個数")));
	ui.labelDesc_30->setText(TrText(QStringLiteral("labelDesc_30"),
		QStringLiteral("NG数がこの個数を超えるとき、処理を打ち切ってMaxErrorとしてNG出力します。")));

	ui.labelTitle_31->setText(TrText(QStringLiteral("labelTitle_31"), QStringLiteral("設定の保存")));
	ui.pushButtonSave->setText(TrText(QStringLiteral("pushButtonSave"), QStringLiteral("保存")));

	UpdateDynamicLabels();
}

void EditWizardParameter::UpdateDynamicLabels()
{
	ui.labelTargetDir->setText(
		TrText(QStringLiteral("labelTargetDir"), QStringLiteral("設定ディレクトリ: %1"))
			.arg(QDir::toNativeSeparators(TargetDir)));

	const int dispCamNo = CurrentCameraIndex + 1;
	ui.labelCameraPluginTitle->setText(
		TrText(QStringLiteral("labelCameraPluginTitle"), QStringLiteral("カメラ %1 台目のプラグインファイル名"))
			.arg(dispCamNo));
	ui.labelCameraParamTitle->setText(
		TrText(QStringLiteral("labelCameraParamTitle"), QStringLiteral("カメラ %1 台目の設定（無設定あるいはIPアドレスなど）"))
			.arg(dispCamNo));
	ui.labelCameraNoTitle->setText(
		TrText(QStringLiteral("labelCameraNoTitle"), QStringLiteral("カメラ %1 台目のカメラ番号（0から）"))
			.arg(dispCamNo));

	const int maxCamNo = qMax(0, ui.spinBoxTotalCameraNumb->value() - 1);
	ui.labelPageCameraAllocTitle->setText(
		TrText(QStringLiteral("labelPageCameraAllocTitle"), QStringLiteral("画像ページ %1 に割り当てるカメラ番号（0 ～ %2）"))
			.arg(CurrentAllocPageIndex + 1)
			.arg(maxCamNo));

	const int maxStratNo = qMax(0, ui.spinBoxMaxStrategyCount->value() - 1);
	ui.labelPageStrategyTitle->setText(
		TrText(QStringLiteral("labelPageStrategyTitle"), QStringLiteral("ページ番号 %1 に設定するシーケンス戦略番号（0 ～ %2）"))
			.arg(CurrentStrategyPageIndex + 1)
			.arg(maxStratNo));

	UpdateSaveInfoText();
	UpdateDBTestResultLabel();
	UpdateStepProgress();
}

void EditWizardParameter::UpdateSaveInfoText()
{
	ui.labelSaveInfo->setText(
		TrText(QStringLiteral("labelSaveInfo"),
			QStringLiteral("以下のファイルに上書き保存します:\n%1\n%2\nデータベースにOutlineOffsetを設定保存"))
			.arg(QDir::toNativeSeparators(GlobalDatFilePath))
			.arg(QDir::toNativeSeparators(MachineInfoFilePath)));
}

void EditWizardParameter::UpdateDBTestResultLabel()
{
	if(DBTestState > 0){
		ui.labelDBTestResult->setText(
			TrText(QStringLiteral("db_test_ok_label"), QStringLiteral("接続成功: データベースを正常に開けました。")));
	}
	else if(DBTestState < 0){
		ui.labelDBTestResult->setText(
			TrText(QStringLiteral("db_test_ng_label"), QStringLiteral("接続失敗")));
	}
	else{
		ui.labelDBTestResult->clear();
	}
}

void EditWizardParameter::on_comboBoxLanguage_currentIndexChanged(int index)
{
	ApplyLanguage(index);
}

QString EditWizardParameter::GetPluginDLLFolder() const
{
	QString dirPath = QDir(AppBaseDir).filePath(QStringLiteral("PluginDLL"));
	if(QDir(dirPath).exists()){
		return dirPath;
	}
	return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("PluginDLL"));
}

QString EditWizardParameter::GetPluginFileFilter() const
{
#ifdef Q_OS_WIN
	return QStringLiteral("Plugin DLL (*.dll);;All Files (*.*)");
#else
	return QStringLiteral("Plugin Shared Object (*.so);;All Files (*)");
#endif
}

void EditWizardParameter::PopulateComboBox(QComboBox *combo, const QStringList &items, const QString &currentValue)
{
	combo->clear();
	combo->addItem(QString());
	combo->addItems(items);
	combo->setCurrentText(currentValue);
}
bool EditWizardParameter::HasExportedSymbolPE(const QString &filePath, const char *symbolName)
{
	QFile file(filePath);
	if(!file.open(QIODevice::ReadOnly)){
		return false;
	}
	const qint64 fileSize = file.size();
	if(fileSize < 64){
		return false;
	}

	auto readBytes = [&](qint64 offset, char *dst, qint64 len) -> bool {
		if(offset < 0 || len < 0 || offset + len > fileSize){
			return false;
		}
		if(!file.seek(offset)){
			return false;
		}
		return (file.read(dst, len) == len);
	};

	// 1. DOS Header ("MZ")
	char dosHeader[64];
	if(!readBytes(0, dosHeader, sizeof(dosHeader))){
		return false;
	}
	if(qFromLittleEndian<quint16>(dosHeader) != 0x5A4D){
		return false;
	}
	const quint32 peOffset = qFromLittleEndian<quint32>(dosHeader + 60);

	// 2. PE Signature ("PE\0\0") + COFF File Header (20 bytes)
	char peAndCoff[24];
	if(!readBytes(peOffset, peAndCoff, sizeof(peAndCoff))){
		return false;
	}
	if(qFromLittleEndian<quint32>(peAndCoff) != 0x00004550){
		return false;
	}

	const quint16 machine            = qFromLittleEndian<quint16>(peAndCoff + 4);
	const quint16 numSections        = qFromLittleEndian<quint16>(peAndCoff + 6);
	const quint16 sizeOfOptHeader    = qFromLittleEndian<quint16>(peAndCoff + 20);
	const quint16 characteristics    = qFromLittleEndian<quint16>(peAndCoff + 22);

	// 実行アーキテクチャ一致と IMAGE_FILE_DLL (0x2000) の確認
#if defined(_M_X64) || defined(__x86_64__)
	if(machine != 0x8664){
		return false;
	}
#elif defined(_M_IX86) || defined(__i386__)
	if(machine != 0x014C){
		return false;
	}
#elif defined(_M_ARM64) || defined(__aarch64__)
	if(machine != 0xAA64){
		return false;
	}
#endif
	if((characteristics & 0x2000) == 0 || numSections == 0 || sizeOfOptHeader < 2){
		return false;
	}

	// 3. Optional Header から Export Directory の RVA を取得
	const qint64 optOffset = static_cast<qint64>(peOffset) + 24;
	QByteArray optBuf(sizeOfOptHeader, '\0');
	if(!readBytes(optOffset, optBuf.data(), sizeOfOptHeader)){
		return false;
	}
	const quint16 optMagic = qFromLittleEndian<quint16>(optBuf.constData());
	int numRvaOff = 0;
	int expDirOff = 0;
	if(optMagic == 0x010B){       // PE32
		numRvaOff = 92;
		expDirOff = 96;
	}
	else if(optMagic == 0x020B){  // PE32+
		numRvaOff = 108;
		expDirOff = 112;
	}
	else{
		return false;
	}
	if(sizeOfOptHeader < expDirOff + 8){
		return false;
	}
	const quint32 numRvaAndSizes = qFromLittleEndian<quint32>(optBuf.constData() + numRvaOff);
	const quint32 exportRva      = qFromLittleEndian<quint32>(optBuf.constData() + expDirOff);
	if(numRvaAndSizes == 0 || exportRva == 0){
		return false;
	}

	// 4. Section Header Table の読み込み
	struct SectionInfo {
		quint32 virtualSize;
		quint32 virtualAddress;
		quint32 sizeOfRawData;
		quint32 pointerToRawData;
	};
	QVector<SectionInfo> sections;
	sections.reserve(numSections);

	const qint64 secTableOffset = optOffset + sizeOfOptHeader;
	QByteArray secTableBuf(static_cast<int>(numSections) * 40, '\0');
	if(!readBytes(secTableOffset, secTableBuf.data(), secTableBuf.size())){
		return false;
	}
	for(quint16 i = 0; i < numSections; ++i){
		const char *p = secTableBuf.constData() + i * 40;
		SectionInfo s;
		s.virtualSize      = qFromLittleEndian<quint32>(p + 8);
		s.virtualAddress   = qFromLittleEndian<quint32>(p + 12);
		s.sizeOfRawData    = qFromLittleEndian<quint32>(p + 16);
		s.pointerToRawData = qFromLittleEndian<quint32>(p + 20);
		sections.append(s);
	}

	auto rvaToFileOffset = [&](quint32 rva, qint64 &outOffset) -> bool {
		for(const SectionInfo &s : sections){
			const quint32 span = qMax(s.virtualSize, s.sizeOfRawData);
			if(rva >= s.virtualAddress && rva < s.virtualAddress + span){
				const quint32 delta = rva - s.virtualAddress;
				if(delta < s.sizeOfRawData){
					outOffset = static_cast<qint64>(s.pointerToRawData) + delta;
					return (outOffset >= 0 && outOffset < fileSize);
				}
			}
		}
		return false;
	};

	// 5. Export Directory (40 bytes)
	qint64 exportFileOff = 0;
	if(!rvaToFileOffset(exportRva, exportFileOff)){
		return false;
	}
	char exportDir[40];
	if(!readBytes(exportFileOff, exportDir, sizeof(exportDir))){
		return false;
	}
	const quint32 numberOfNames  = qFromLittleEndian<quint32>(exportDir + 24);
	const quint32 addressOfNames = qFromLittleEndian<quint32>(exportDir + 32);
	if(numberOfNames == 0 || numberOfNames > 1000000 || addressOfNames == 0){
		return false;
	}

	// 6. Export Name Pointer Table を走査して symbolName を検索
	qint64 namesTableOff = 0;
	if(!rvaToFileOffset(addressOfNames, namesTableOff)){
		return false;
	}
	const qint64 namesTableBytes = static_cast<qint64>(numberOfNames) * 4;
	if(namesTableOff + namesTableBytes > fileSize){
		return false;
	}
	QByteArray namesTableBuf(static_cast<int>(namesTableBytes), '\0');
	if(!readBytes(namesTableOff, namesTableBuf.data(), namesTableBytes)){
		return false;
	}

	const int targetLen = static_cast<int>(std::strlen(symbolName));
	QByteArray nameBuf(targetLen + 1, '\0');

	for(quint32 i = 0; i < numberOfNames; ++i){
		const quint32 nameRva = qFromLittleEndian<quint32>(namesTableBuf.constData() + i * 4);
		qint64 nameFileOff = 0;
		if(!rvaToFileOffset(nameRva, nameFileOff)){
			continue;
		}
		if(readBytes(nameFileOff, nameBuf.data(), targetLen + 1)){
			if(std::memcmp(nameBuf.constData(), symbolName, static_cast<size_t>(targetLen + 1)) == 0){
				return true;
			}
		}
	}
	return false;
}

bool EditWizardParameter::HasExportedSymbolELF(const QString &filePath, const char *symbolName)
{
	QFile file(filePath);
	if(!file.open(QIODevice::ReadOnly)){
		return false;
	}
	const qint64 fileSize = file.size();
	if(fileSize < 64){
		return false;
	}

	auto readBytes = [&](qint64 offset, char *dst, qint64 len) -> bool {
		if(offset < 0 || len < 0 || offset + len > fileSize){
			return false;
		}
		if(!file.seek(offset)){
			return false;
		}
		return (file.read(dst, len) == len);
	};

	char ehdr[64];
	if(!readBytes(0, ehdr, sizeof(ehdr))){
		return false;
	}
	// ELF Magic (0x7F 'E' 'L' 'F') + 64-bit (2) + Little Endian (1)
	if(static_cast<unsigned char>(ehdr[0]) != 0x7F || ehdr[1] != 'E' || ehdr[2] != 'L' || ehdr[3] != 'F'){
		return false;
	}
	if(ehdr[4] != 2 || ehdr[5] != 1){
		return false;
	}
	const quint16 eType = qFromLittleEndian<quint16>(ehdr + 16);
	if(eType != 3){ // ET_DYN (Shared Object)
		return false;
	}

	const quint64 eShoff     = qFromLittleEndian<quint64>(ehdr + 40);
	const quint16 eShentsize = qFromLittleEndian<quint16>(ehdr + 58);
	const quint16 eShnum     = qFromLittleEndian<quint16>(ehdr + 60);
	if(eShoff == 0 || eShentsize < 64 || eShnum == 0){
		return false;
	}

	const qint64 shTableSize = static_cast<qint64>(eShentsize) * eShnum;
	if(static_cast<qint64>(eShoff) + shTableSize > fileSize){
		return false;
	}
	QByteArray shTable(static_cast<int>(shTableSize), '\0');
	if(!readBytes(static_cast<qint64>(eShoff), shTable.data(), shTableSize)){
		return false;
	}

	const int targetLen = static_cast<int>(std::strlen(symbolName));

	for(quint16 i = 0; i < eShnum; ++i){
		const char *sh = shTable.constData() + static_cast<int>(i) * eShentsize;
		const quint32 shType = qFromLittleEndian<quint32>(sh + 4);
		if(shType != 11){ // SHT_DYNSYM
			continue;
		}

		const quint64 symOff     = qFromLittleEndian<quint64>(sh + 24);
		const quint64 symSize    = qFromLittleEndian<quint64>(sh + 32);
		const quint32 strSecIdx  = qFromLittleEndian<quint32>(sh + 40);
		const quint64 symEntSize = qFromLittleEndian<quint64>(sh + 56);
		if(strSecIdx >= eShnum || symEntSize < 24 || symSize == 0){
			continue;
		}

		const char *strSh = shTable.constData() + static_cast<int>(strSecIdx) * eShentsize;
		const quint64 strOff  = qFromLittleEndian<quint64>(strSh + 24);
		const quint64 strSize = qFromLittleEndian<quint64>(strSh + 32);
		if(strSize == 0 || static_cast<qint64>(strOff + strSize) > fileSize){
			continue;
		}
		if(static_cast<qint64>(symOff + symSize) > fileSize){
			continue;
		}

		QByteArray strData(static_cast<int>(strSize), '\0');
		QByteArray symData(static_cast<int>(symSize), '\0');
		if(!readBytes(static_cast<qint64>(strOff), strData.data(), static_cast<qint64>(strSize))
		|| !readBytes(static_cast<qint64>(symOff), symData.data(), static_cast<qint64>(symSize))){
			continue;
		}

		const quint64 symCount = symSize / symEntSize;
		for(quint64 s = 0; s < symCount; ++s){
			const char *sym = symData.constData() + static_cast<int>(s * symEntSize);
			const quint32 stName  = qFromLittleEndian<quint32>(sym + 0);
			const quint8  stInfo  = static_cast<quint8>(sym[4]);
			const quint16 stShndx = qFromLittleEndian<quint16>(sym + 6);
			const quint8  stBind  = stInfo >> 4;

			// 外部定義済みのグローバル/ウィークシンボルのみ判定 (SHN_UNDEF == 0 を除外)
			if(stShndx == 0 || (stBind != 1 && stBind != 2)){
				continue;
			}
			if(static_cast<quint64>(stName) + static_cast<quint64>(targetLen) + 1 <= strSize){
				if(std::memcmp(strData.constData() + stName, symbolName, static_cast<size_t>(targetLen + 1)) == 0){
					return true;
				}
			}
		}
	}
	return false;
}

bool EditWizardParameter::HasExportedSymbol(const QString &filePath, const char *symbolName)
{
#ifdef Q_OS_WIN
	return HasExportedSymbolPE(filePath, symbolName);
#else
	return HasExportedSymbolELF(filePath, symbolName);
#endif
}

QStringList EditWizardParameter::ScanPluginDLLs(const QString &searchDir, WORD targetDLLType, bool relativeToBase) const
{
	QStringList result;
	QStringList unused;
	ScanPluginDLLsPair(searchDir, targetDLLType, result, 0xFFFF, unused, relativeToBase);
	return result;
}

void EditWizardParameter::ScanPluginDLLsPair(const QString &searchDir,
											 WORD targetType1, QStringList &outList1,
											 WORD targetType2, QStringList &outList2,
											 bool relativeToBase) const
{
	outList1.clear();
	outList2.clear();

	QDir dir(searchDir);
	if(!dir.exists()){
		return;
	}

	QStringList nameFilters;
#ifdef Q_OS_WIN
	nameFilters << QStringLiteral("*.dll");
#else
	nameFilters << QStringLiteral("*.so");
#endif

	const QFileInfoList entries = dir.entryInfoList(nameFilters, QDir::Files | QDir::Readable, QDir::Name);
	const QDir baseDir(AppBaseDir);

	for(const QFileInfo &fi : entries){
		const QString absPath = fi.absoluteFilePath();

		// ロード前にバイナリを静的解析し、DLL_GetDLLType をエクスポートしていない DLL/SO を除外
		if(!HasExportedSymbol(absPath, "DLL_GetDLLType")){
			continue;
		}

		QLibrary lib(absPath);
		if(!lib.load()){
			continue;
		}
		using DLLGetDLLTypeFunc = WORD (*)(void);
		DLLGetDLLTypeFunc getDLLType = reinterpret_cast<DLLGetDLLTypeFunc>(lib.resolve("DLL_GetDLLType"));
		if(getDLLType != nullptr){
			const WORD dllType = getDLLType();
			const QString entryName = relativeToBase ? baseDir.relativeFilePath(absPath) : fi.fileName();
			if(dllType == targetType1){
				outList1.append(entryName);
			}
			else if(targetType2 != 0xFFFF && dllType == targetType2){
				outList2.append(entryName);
			}
		}
		lib.unload();
	}
}

void EditWizardParameter::InitPluginComboBoxes()
{
	const QString pluginDir = GetPluginDLLFolder();
	const QString appDir    = QCoreApplication::applicationDirPath();

	PopulateComboBox(ui.comboBoxCameraPlugin,
					 ScanPluginDLLs(pluginDir, DLLCameraMode, true),
					 QString());
	PopulateComboBox(ui.comboBoxLightPlugin,
					 ScanPluginDLLs(pluginDir, DLLLightMode, true),
					 QString());
	PopulateComboBox(ui.comboBoxPIOPlugin,
					 ScanPluginDLLs(pluginDir, DLLPIOMode, true),
					 QString());

	// 結果・GeneralStocker はプログラム起動フォルダー内を1回の走査でまとめて検索
	QStringList resultPlugins;
	QStringList stockerPlugins;
	ScanPluginDLLsPair(appDir, DLLResultMode, resultPlugins, DLLGeneralStockerMode, stockerPlugins, false);

	if(QDir(appDir) != QDir(AppBaseDir) && (resultPlugins.isEmpty() || stockerPlugins.isEmpty())){
		QStringList baseResultPlugins;
		QStringList baseStockerPlugins;
		ScanPluginDLLsPair(AppBaseDir, DLLResultMode, baseResultPlugins, DLLGeneralStockerMode, baseStockerPlugins, false);
		if(resultPlugins.isEmpty()){
			resultPlugins = baseResultPlugins;
		}
		if(stockerPlugins.isEmpty()){
			stockerPlugins = baseStockerPlugins;
		}
	}

	PopulateComboBox(ui.comboBoxResultPlugin, resultPlugins, QString());
	PopulateComboBox(ui.comboBoxGeneralStockerPlugin, stockerPlugins, QString());
}
void EditWizardParameter::LoadInitialValues()
{
	// 1. MachineInfo.dat の読み込み
	int language = MachineInfoRegistry->LoadRegInt(QStringLiteral("Language"), 0);
	if(language < 0 || language >= ui.comboBoxLanguage->count()){
		language = 0;
	}
	{
		QSignalBlocker blocker(ui.comboBoxLanguage);
		ui.comboBoxLanguage->setCurrentIndex(language);
	}

	// 2. Global.dat の読み込み
	QFile globalFile(GlobalDatFilePath);
	if(globalFile.open(QIODevice::ReadOnly)){
		CurrentParam.LoadParam(&globalFile);
		globalFile.close();
	}

	// カメラ台数・各カメラ設定の初期化
	int totalCam = CurrentParam.TotalCameraNumb;
	if(totalCam < 0){
		totalCam = 0;
	}
	ui.spinBoxTotalCameraNumb->setValue(totalCam);

	CameraEntries.clear();
	EnsureCameraEntriesSize(qMax(totalCam, 4));

	auto parseCamNo = [](const QString &allocStr, int defaultNo) -> int {
		bool ok = false;
		int val = allocStr.section(QLatin1Char(','), 0, 0).trimmed().toInt(&ok);
		return (ok && val >= 0) ? val : defaultNo;
	};

	CameraEntries[0].PluginFileName = CurrentParam.CameraDLL_FileName;
	CameraEntries[0].ParamStr       = CurrentParam.CameraParameter;
	CameraEntries[0].CameraNo       = parseCamNo(CurrentParam.CameraAllocation, 0);

	CameraEntries[1].PluginFileName = CurrentParam.CameraDLL_FileName2;
	CameraEntries[1].ParamStr       = CurrentParam.CameraParameter2;
	CameraEntries[1].CameraNo       = parseCamNo(CurrentParam.CameraAllocation2, 1);

	CameraEntries[2].PluginFileName = CurrentParam.CameraDLL_FileName3;
	CameraEntries[2].ParamStr       = CurrentParam.CameraParameter3;
	CameraEntries[2].CameraNo       = parseCamNo(CurrentParam.CameraAllocation3, 2);

	CameraEntries[3].PluginFileName = CurrentParam.CameraDLL_FileName4;
	CameraEntries[3].ParamStr       = CurrentParam.CameraParameter4;
	CameraEntries[3].CameraNo       = parseCamNo(CurrentParam.CameraAllocation4, 3);

	// 画像サイズ・分解能・レイヤー・ページ
	ui.spinBoxDotPerLine->setValue(CurrentParam.DotPerLine);
	ui.spinBoxMaxLines->setValue(CurrentParam.MaxLines);
	ui.spinBoxResolutionYNano->setValue(CurrentParam.ResolutionYNano);
	ui.spinBoxResolutionXNano->setValue(CurrentParam.ResolutionXNano);
	ui.spinBoxLayerNumb->setValue(qMax(1, static_cast<int>(CurrentParam.LayerNumb)));

	int pageNumb = qMax(1, static_cast<int>(CurrentParam.PageNumb));
	ui.spinBoxPageNumb->setValue(pageNumb);

	// ページごとのカメラ割り当て
	PageCameraAllocList.clear();
	PageCameraAllocList.resize(pageNumb);
	for(int p = 0; p < pageNumb; ++p){
		int camNo = CurrentParam.GetCameraNo(p);
		if(camNo < 0){
			camNo = (totalCam > 0) ? qMin(p, totalCam - 1) : 0;
		}
		PageCameraAllocList[p] = camNo;
	}

	// 画像の並べ方
	int arrange = CurrentParam.DefaultImageArrange;
	if(arrange < 0 || arrange >= ui.comboBoxImageArrange->count()){
		arrange = 0;
	}
	ui.comboBoxImageArrange->setCurrentIndex(arrange);

	// シーケンス戦略数・ページごとの戦略番号
	int maxStrategy = qMax(1, CurrentParam.GetMaxStrategyCount());
	ui.spinBoxMaxStrategyCount->setValue(maxStrategy);

	PageStrategyList.clear();
	PageStrategyList.resize(pageNumb);
	for(int p = 0; p < pageNumb; ++p){
		int s = CurrentParam.GetStrategyCode(p, 0);
		if(s < 0 || s >= maxStrategy){
			s = 0;
		}
		PageStrategyList[p] = s;
	}

	// 照明
	ui.comboBoxLightPlugin->setCurrentText(CurrentParam.LightDLLFileName);
	ui.lineEditLightParam->setText(CurrentParam.LightParamStr);
	ui.checkBoxInitialLightON->setChecked(CurrentParam.InitialLightON);

	// PIO
	ui.comboBoxPIOPlugin->setCurrentText(CurrentParam.IODLL_FileName);
	ui.lineEditPIOParam->setText(CurrentParam.IOSomething);

	// データベース
	ui.lineEditDBHost->setText(
		CurrentParam.LocalDatabase_HostName.isEmpty()
			? QStringLiteral("127.1.1.1")
			: CurrentParam.LocalDatabase_HostName);
	ui.spinBoxDBPort->setValue(
		CurrentParam.LocalDatabase_Port > 0
			? CurrentParam.LocalDatabase_Port
			: 3050);
	ui.lineEditDBFile->setText(CurrentParam.LocalDatabase_FileName);
	DBTestState = 0;
	ui.labelDBTestResult->clear();

	// マスターデータ保存先
	ui.lineEditMasterFolder->setText(CurrentParam.ImageFilePath);

	// 結果プラグイン / GeneralStocker
	ui.comboBoxResultPlugin->setCurrentText(CurrentParam.ResultDLLFileName);
	ui.comboBoxGeneralStockerPlugin->setCurrentText(CurrentParam.GeneralStockerFileName1);
	ui.lineEditGeneralStockerParam->setText(CurrentParam.GeneralStockerFileName);

	// マルチコア使用 (CalcSingleThread の反転)
	ui.checkBoxMultiCore->setChecked(!CurrentParam.CalcSingleThread);

	// シーケンスファイル名
	ui.lineEditSequenceFile->setText(
		CurrentParam.Sequence_FileName.isEmpty()
			? QStringLiteral("Sequence.dat")
			: CurrentParam.Sequence_FileName);

	// 最大検査時間・最大NG個数
	ui.spinBoxMaxInspectMilisec->setValue(CurrentParam.MaxInspectMilisec);
	ui.spinBoxMaxNGCountsPerCam->setValue(CurrentParam.MaxNGCountsPerCam);
}

void EditWizardParameter::EnsureCameraEntriesSize(int count)
{
	int oldSize = CameraEntries.size();
	if(count > oldSize){
		CameraEntries.resize(count);
		for(int i = oldSize; i < count; ++i){
			CameraEntries[i].CameraNo = i;
		}
	}
}

void EditWizardParameter::EnsurePageArraysSize(int pageCount)
{
	int maxCam = qMax(0, ui.spinBoxTotalCameraNumb->value() - 1);
	int oldAllocSize = PageCameraAllocList.size();
	if(pageCount > oldAllocSize){
		PageCameraAllocList.resize(pageCount);
		for(int p = oldAllocSize; p < pageCount; ++p){
			PageCameraAllocList[p] = qMin(p, maxCam);
		}
	}

	int oldStratSize = PageStrategyList.size();
	if(pageCount > oldStratSize){
		PageStrategyList.resize(pageCount);
		for(int p = oldStratSize; p < pageCount; ++p){
			PageStrategyList[p] = 0;
		}
	}
}

void EditWizardParameter::LoadCameraUI(int camIdx)
{
	EnsureCameraEntriesSize(camIdx + 1);
	const int dispNo = camIdx + 1;

	ui.labelCameraPluginTitle->setText(
		TrText(QStringLiteral("labelCameraPluginTitle"), QStringLiteral("カメラ %1 台目のプラグインファイル名"))
			.arg(dispNo));
	ui.labelCameraParamTitle->setText(
		TrText(QStringLiteral("labelCameraParamTitle"), QStringLiteral("カメラ %1 台目の設定（無設定あるいはIPアドレスなど）"))
			.arg(dispNo));
	ui.labelCameraNoTitle->setText(
		TrText(QStringLiteral("labelCameraNoTitle"), QStringLiteral("カメラ %1 台目のカメラ番号（0から）"))
			.arg(dispNo));

	ui.comboBoxCameraPlugin->setCurrentText(CameraEntries[camIdx].PluginFileName);
	ui.lineEditCameraParam->setText(CameraEntries[camIdx].ParamStr);
	ui.spinBoxCameraNo->setValue(CameraEntries[camIdx].CameraNo);
}

void EditWizardParameter::SaveCameraUI(int camIdx)
{
	EnsureCameraEntriesSize(camIdx + 1);
	CameraEntries[camIdx].PluginFileName = ui.comboBoxCameraPlugin->currentText().trimmed();
	CameraEntries[camIdx].ParamStr       = ui.lineEditCameraParam->text().trimmed();
	CameraEntries[camIdx].CameraNo       = ui.spinBoxCameraNo->value();
}

void EditWizardParameter::LoadPageCameraAllocUI(int pageIdx)
{
	int pageCount = ui.spinBoxPageNumb->value();
	EnsurePageArraysSize(pageCount);

	int maxCamNo = qMax(0, ui.spinBoxTotalCameraNumb->value() - 1);
	ui.spinBoxPageCameraNo->setMinimum(0);
	ui.spinBoxPageCameraNo->setMaximum(maxCamNo);

	ui.labelPageCameraAllocTitle->setText(
		TrText(QStringLiteral("labelPageCameraAllocTitle"), QStringLiteral("画像ページ %1 に割り当てるカメラ番号（0 ～ %2）"))
			.arg(pageIdx + 1)
			.arg(maxCamNo));

	int val = qBound(0, PageCameraAllocList[pageIdx], maxCamNo);
	PageCameraAllocList[pageIdx] = val;
	ui.spinBoxPageCameraNo->setValue(val);
}

void EditWizardParameter::SavePageCameraAllocUI(int pageIdx)
{
	EnsurePageArraysSize(pageIdx + 1);
	PageCameraAllocList[pageIdx] = ui.spinBoxPageCameraNo->value();
}

void EditWizardParameter::LoadPageStrategyUI(int pageIdx)
{
	int pageCount = ui.spinBoxPageNumb->value();
	EnsurePageArraysSize(pageCount);

	int maxStratNo = qMax(0, ui.spinBoxMaxStrategyCount->value() - 1);
	ui.spinBoxPageStrategyNo->setMinimum(0);
	ui.spinBoxPageStrategyNo->setMaximum(maxStratNo);

	ui.labelPageStrategyTitle->setText(
		TrText(QStringLiteral("labelPageStrategyTitle"), QStringLiteral("ページ番号 %1 に設定するシーケンス戦略番号（0 ～ %2）"))
			.arg(pageIdx + 1)
			.arg(maxStratNo));

	int val = qBound(0, PageStrategyList[pageIdx], maxStratNo);
	PageStrategyList[pageIdx] = val;
	ui.spinBoxPageStrategyNo->setValue(val);
}

void EditWizardParameter::SavePageStrategyUI(int pageIdx)
{
	EnsurePageArraysSize(pageIdx + 1);
	PageStrategyList[pageIdx] = ui.spinBoxPageStrategyNo->value();
}

void EditWizardParameter::SlotNextPage()
{
	const int cur = ui.stackedWidget->currentIndex();
	const int totalCam = ui.spinBoxTotalCameraNumb->value();
	const int pageNumb = ui.spinBoxPageNumb->value();
	const int maxStrat = ui.spinBoxMaxStrategyCount->value();

	switch(cur){
	case Page_CameraCount:
		EnsureCameraEntriesSize(totalCam);
		if(totalCam >= 1){
			CurrentCameraIndex = 0;
			LoadCameraUI(CurrentCameraIndex);
			ui.stackedWidget->setCurrentIndex(Page_CameraPlugin);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_DotPerLine);
		}
		break;

	case Page_CameraPlugin:
		SaveCameraUI(CurrentCameraIndex);
		ui.stackedWidget->setCurrentIndex(Page_CameraParam);
		break;

	case Page_CameraParam:
		SaveCameraUI(CurrentCameraIndex);
		ui.stackedWidget->setCurrentIndex(Page_CameraNo);
		break;

	case Page_CameraNo:
		SaveCameraUI(CurrentCameraIndex);
		if(CurrentCameraIndex + 1 < totalCam){
			CurrentCameraIndex++;
			LoadCameraUI(CurrentCameraIndex);
			ui.stackedWidget->setCurrentIndex(Page_CameraPlugin);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_DotPerLine);
		}
		break;

	case Page_PageNumb:
		EnsurePageArraysSize(pageNumb);
		CurrentAllocPageIndex = 0;
		LoadPageCameraAllocUI(CurrentAllocPageIndex);
		ui.stackedWidget->setCurrentIndex(Page_PageCameraAlloc);
		break;

	case Page_PageCameraAlloc:
		SavePageCameraAllocUI(CurrentAllocPageIndex);
		if(CurrentAllocPageIndex + 1 < pageNumb){
			CurrentAllocPageIndex++;
			LoadPageCameraAllocUI(CurrentAllocPageIndex);
		}
		else if(pageNumb >= 2){
			ui.stackedWidget->setCurrentIndex(Page_ImageArrange);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_StrategyCount);
		}
		break;

	case Page_StrategyCount:
		if(maxStrat >= 2 && pageNumb >= 2){
			EnsurePageArraysSize(pageNumb);
			CurrentStrategyPageIndex = 0;
			LoadPageStrategyUI(CurrentStrategyPageIndex);
			ui.stackedWidget->setCurrentIndex(Page_PageStrategy);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_LightPlugin);
		}
		break;

	case Page_PageStrategy:
		SavePageStrategyUI(CurrentStrategyPageIndex);
		if(CurrentStrategyPageIndex + 1 < pageNumb){
			CurrentStrategyPageIndex++;
			LoadPageStrategyUI(CurrentStrategyPageIndex);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_LightPlugin);
		}
		break;

	case Page_DBPort:
		DBTestState = 0;
		UpdateDBTestResultLabel();
		ui.stackedWidget->setCurrentIndex(Page_DBFile);
		break;

	case Page_MaxNGCount:
		UpdateSaveInfoText();
		ui.stackedWidget->setCurrentIndex(Page_Save);
		break;

	default:
		if(cur + 1 < ui.stackedWidget->count()){
			ui.stackedWidget->setCurrentIndex(cur + 1);
		}
		break;
	}

	UpdateStepProgress();
}

void EditWizardParameter::SlotPrevPage()
{
	const int cur = ui.stackedWidget->currentIndex();
	const int totalCam = ui.spinBoxTotalCameraNumb->value();
	const int pageNumb = ui.spinBoxPageNumb->value();
	const int maxStrat = ui.spinBoxMaxStrategyCount->value();

	switch(cur){
	case Page_Language:
		break;

	case Page_CameraPlugin:
		SaveCameraUI(CurrentCameraIndex);
		if(CurrentCameraIndex > 0){
			CurrentCameraIndex--;
			LoadCameraUI(CurrentCameraIndex);
			ui.stackedWidget->setCurrentIndex(Page_CameraNo);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_CameraCount);
		}
		break;

	case Page_CameraParam:
		SaveCameraUI(CurrentCameraIndex);
		ui.stackedWidget->setCurrentIndex(Page_CameraPlugin);
		break;

	case Page_CameraNo:
		SaveCameraUI(CurrentCameraIndex);
		ui.stackedWidget->setCurrentIndex(Page_CameraParam);
		break;

	case Page_DotPerLine:
		if(totalCam >= 1){
			CurrentCameraIndex = totalCam - 1;
			LoadCameraUI(CurrentCameraIndex);
			ui.stackedWidget->setCurrentIndex(Page_CameraNo);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_CameraCount);
		}
		break;

	case Page_PageCameraAlloc:
		SavePageCameraAllocUI(CurrentAllocPageIndex);
		if(CurrentAllocPageIndex > 0){
			CurrentAllocPageIndex--;
			LoadPageCameraAllocUI(CurrentAllocPageIndex);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_PageNumb);
		}
		break;

	case Page_ImageArrange:
		CurrentAllocPageIndex = pageNumb - 1;
		LoadPageCameraAllocUI(CurrentAllocPageIndex);
		ui.stackedWidget->setCurrentIndex(Page_PageCameraAlloc);
		break;

	case Page_StrategyCount:
		if(pageNumb >= 2){
			ui.stackedWidget->setCurrentIndex(Page_ImageArrange);
		}
		else{
			CurrentAllocPageIndex = pageNumb - 1;
			LoadPageCameraAllocUI(CurrentAllocPageIndex);
			ui.stackedWidget->setCurrentIndex(Page_PageCameraAlloc);
		}
		break;

	case Page_PageStrategy:
		SavePageStrategyUI(CurrentStrategyPageIndex);
		if(CurrentStrategyPageIndex > 0){
			CurrentStrategyPageIndex--;
			LoadPageStrategyUI(CurrentStrategyPageIndex);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_StrategyCount);
		}
		break;

	case Page_LightPlugin:
		if(maxStrat >= 2 && pageNumb >= 2){
			CurrentStrategyPageIndex = pageNumb - 1;
			LoadPageStrategyUI(CurrentStrategyPageIndex);
			ui.stackedWidget->setCurrentIndex(Page_PageStrategy);
		}
		else{
			ui.stackedWidget->setCurrentIndex(Page_StrategyCount);
		}
		break;

	case Page_MasterFolder:
		DBTestState = 0;
		UpdateDBTestResultLabel();
		ui.stackedWidget->setCurrentIndex(Page_DBFile);
		break;

	default:
		if(cur > 0){
			ui.stackedWidget->setCurrentIndex(cur - 1);
		}
		break;
	}

	UpdateStepProgress();
}

int EditWizardParameter::CalcTotalDynamicSteps() const
{
	const int totalCam = ui.spinBoxTotalCameraNumb->value();
	const int pageNumb = ui.spinBoxPageNumb->value();
	const int maxStrat = ui.spinBoxMaxStrategyCount->value();

	int steps = 2;                          // Language, CameraCount
	steps += totalCam * 3;                  // Camera (Plugin, Param, No) x N
	steps += 6;                             // DotPerLine, MaxLines, ResY, ResX, LayerNumb, PageNumb
	steps += pageNumb;                      // PageCameraAlloc x PageNumb
	if(pageNumb >= 2){
		steps += 1;                         // ImageArrange
	}
	steps += 1;                             // StrategyCount
	if(maxStrat >= 2 && pageNumb >= 2){
		steps += pageNumb;                  // PageStrategy x PageNumb
	}
	steps += 17;                            // Light(3) + PIO(2) + DB(3) + Master(1) + Result(1) + Stocker(2) + MultiCore(1) + Seq(1) + MaxTime(1) + MaxNG(1) + Save(1)
	return steps;
}

int EditWizardParameter::CalcCurrentDynamicStep() const
{
	const int cur      = ui.stackedWidget->currentIndex();
	const int totalCam = ui.spinBoxTotalCameraNumb->value();
	const int pageNumb = ui.spinBoxPageNumb->value();
	const int maxStrat = ui.spinBoxMaxStrategyCount->value();

	if(cur <= Page_CameraCount){
		return cur + 1;
	}
	int base = 2;
	if(cur >= Page_CameraPlugin && cur <= Page_CameraNo){
		return base + CurrentCameraIndex * 3 + (cur - Page_CameraPlugin) + 1;
	}
	base += totalCam * 3;
	if(cur >= Page_DotPerLine && cur <= Page_PageNumb){
		return base + (cur - Page_DotPerLine) + 1;
	}
	base += 6;
	if(cur == Page_PageCameraAlloc){
		return base + CurrentAllocPageIndex + 1;
	}
	base += pageNumb;
	if(cur == Page_ImageArrange){
		return base + 1;
	}
	if(pageNumb >= 2){
		base += 1;
	}
	if(cur == Page_StrategyCount){
		return base + 1;
	}
	base += 1;
	if(cur == Page_PageStrategy){
		return base + CurrentStrategyPageIndex + 1;
	}
	if(maxStrat >= 2 && pageNumb >= 2){
		base += pageNumb;
	}
	return base + (cur - Page_LightPlugin) + 1;
}

void EditWizardParameter::UpdateStepProgress()
{
	const int totalSteps = CalcTotalDynamicSteps();
	const int curStep    = qBound(1, CalcCurrentDynamicStep(), totalSteps);

	ui.progressBar->setMinimum(1);
	ui.progressBar->setMaximum(totalSteps);
	ui.progressBar->setValue(curStep);
	ui.labelStep->setText(
		TrText(QStringLiteral("labelStep"), QStringLiteral("ステップ %1 / %2"))
			.arg(curStep)
			.arg(totalSteps));
}

bool EditWizardParameter::BackupFileToBak(const QString &filePath, QString &retErrorMsg) const
{
	if(!QFile::exists(filePath)){
		return true;
	}

	const QFileInfo fi(filePath);
	const QString bakPath = fi.dir().filePath(fi.completeBaseName() + QStringLiteral(".bak"));

	if(QFile::exists(bakPath)){
		if(!QFile::remove(bakPath)){
			retErrorMsg = TrText(QStringLiteral("msg_bak_remove_err"),
				QStringLiteral("既存のバックアップファイルを削除できませんでした:\n%1"))
				.arg(QDir::toNativeSeparators(bakPath));
			return false;
		}
	}

	if(!QFile::rename(filePath, bakPath)){
		retErrorMsg = TrText(QStringLiteral("msg_bak_rename_err"),
			QStringLiteral("元のファイルをバックアップファイルに変更できませんでした:\n%1 -> %2"))
			.arg(QDir::toNativeSeparators(filePath))
			.arg(QDir::toNativeSeparators(bakPath));
		return false;
	}

	return true;
}

bool EditWizardParameter::OpenConfiguredDatabase(QString &retErrorMsg)
{
	const QString hostName = ui.lineEditDBHost->text().trimmed();
	const int     portNo   = ui.spinBoxDBPort->value();
	const QString dbFile   = ui.lineEditDBFile->text().trimmed();

	if(dbFile.isEmpty()){
		retErrorMsg = TrText(QStringLiteral("msg_db_file_empty"),
			QStringLiteral("データベースファイル名が入力されていません。"));
		return false;
	}

	bool tModeToShowLoadingDLLWindow = GetLayersBase()->GetParamGlobal()->ModeToShowLoadingDLLWindow;
	GetLayersBase()->GetParamGlobal()->ModeToShowLoadingDLLWindow = false;
	if(GetLayersBase()->GetDatabaseLoader(false) == nullptr){
		QString loaderMsg;
		GetLayersBase()->InitialDatabaseLoader(loaderMsg);
		if(GetLayersBase()->GetDatabaseLoader(false) == nullptr){
			retErrorMsg = TrText(QStringLiteral("msg_db_loader_err"),
				QStringLiteral("DatabaseLoader の初期化に失敗しました"));
			if(!loaderMsg.isEmpty()){
				retErrorMsg += QStringLiteral(": ") + loaderMsg;
			}
			GetLayersBase()->GetParamGlobal()->ModeToShowLoadingDLLWindow = tModeToShowLoadingDLLWindow;
			return false;
		}
	}

	if(GetLayersBase()->GetDataBase() != nullptr && GetLayersBase()->GetDataBase()->isOpen()){
		GetLayersBase()->GetDataBase()->close();
	}

	QString Msg;
	GetLayersBase()->InitialDatabaseLoader(Msg);
	delete KDatabase;
	KDatabase = new LocalDatabaseBasicClass(
		GetLayersBase()->GetDatabaseLoader(false),
		dbFile,
		hostName,
		portNo,
		CurrentParam.TransDatabaseIP,
		CurrentParam.TransDatabasePort);
	GetLayersBase()->GetParamGlobal()->ModeToShowLoadingDLLWindow = tModeToShowLoadingDLLWindow;

	if(KDatabase->IsExistDatabase() == false){
		retErrorMsg = TrText(QStringLiteral("msg_db_not_found"),
			QStringLiteral("データベースファイルが見つかりません:\n%1")).arg(dbFile);
		return false;
	}

	bool        isOpened = false;
	QString     retErr;
	QStringList retDrvList;
	if(GetLayersBase()->OpenDatabase(*KDatabase, isOpened, retErr, retDrvList) == false){
		retErrorMsg = TrText(QStringLiteral("msg_db_open_err"),
			QStringLiteral("データベースを開けませんでした:\n%1")).arg(retErr);
		if(!retDrvList.isEmpty()){
			retErrorMsg += QStringLiteral("\n")
				+ TrText(QStringLiteral("msg_db_drivers"), QStringLiteral("利用可能ドライバ: %1"))
					.arg(retDrvList.join(QStringLiteral(", ")));
		}
		return false;
	}

	return true;
}

bool EditWizardParameter::SaveOutlineOffsetToDatabase(QString &retErrorMsg)
{
	// LayersBase 側の ParamGlobal とページ構成を保存直後の Global.dat に同期
	QFile reloadFile(GlobalDatFilePath);
	if(reloadFile.open(QIODevice::ReadOnly)){
		GetLayersBase()->GetParamGlobal()->LoadParam(&reloadFile);
		reloadFile.close();
	}
	GetLayersBase()->InitialCreatePages(false);

	if(!OpenConfiguredDatabase(retErrorMsg)){
		return false;
	}

	// MachineInfo.dat の MachineID を優先し、DB 上に存在しない場合は先頭の MACHINEID を使用
	int machineID = MachineInfoRegistry->LoadRegInt(QStringLiteral("MachineID"), 0);
	bool foundMachine = false;
	{
		QSqlQuery checkQuery(
			QStringLiteral("SELECT MACHINEID FROM MACHINE WHERE MACHINEID=%1").arg(machineID),
			*GetLayersBase()->GetDataBase());
		if(checkQuery.next()){
			foundMachine = true;
		}
	}
	if(!foundMachine){
		QSqlQuery firstQuery(
			QStringLiteral("SELECT MACHINEID FROM MACHINE ORDER BY MACHINEID"),
			*GetLayersBase()->GetDataBase());
		if(firstQuery.next()){
			machineID = firstQuery.value(firstQuery.record().indexOf(QStringLiteral("MACHINEID"))).toInt();
			foundMachine = true;
		}
	}
	if(!foundMachine){
		retErrorMsg = TrText(QStringLiteral("msg_db_no_machine"),
			QStringLiteral("MACHINE テーブルに更新対象のマシンレコードがありません。"));
		return false;
	}

	OutlineOffsetInBlob *outlineOffset = new OutlineOffsetInBlob(GetLayersBase());
	outlineOffset->Initial();

	const int pageNumb   = CurrentParam.PageNumb;
	const int arrange    = (pageNumb >= 2) ? ui.comboBoxImageArrange->currentIndex() : 2;
	const int phaseCount = outlineOffset->GetPhaseCount();

	for(int phase = 0; phase < phaseCount; ++phase){
		int pageCount = outlineOffset->GetPageCount(phase);
		if(pageCount <= 0){
			outlineOffset->Reallocate();
			pageCount = outlineOffset->GetPageCount(phase);
		}
		for(int r = 0; r < pageCount; ++r){
			OutlineOffsetInPage p = outlineOffset->GetData(phase, r);
			if(arrange == 0){
				// 横にタイル (Tile X)
				p.Dx = r * GetDotPerLine(r);
				p.Dy = 0;
			}
			else if(arrange == 1){
				// 縦にタイル (Tile Y)
				p.Dx = 0;
				p.Dy = r * GetMaxLines(r);
			}
			else{
				// 全画像ページを重ねる
				p.Dx = 0;
				p.Dy = 0;
			}
			outlineOffset->SetData(phase, r, p);
		}
	}

	bool saved = GetLayersBase()->GetDatabaseLoader()->G_SQLSaveOutlineOfset(
		*GetLayersBase()->GetDataBase(),
		machineID,
		outlineOffset);

	delete outlineOffset;

	if(!saved){
		retErrorMsg = TrText(QStringLiteral("msg_db_outline_save_err"),
			QStringLiteral("データベースの OutlineOffset の更新に失敗しました (MachineID=%1)。")).arg(machineID);
		return false;
	}

	return true;
}

void EditWizardParameter::on_pushButtonBrowseCameraPlugin_clicked()
{
	QString filePath = QFileDialog::getOpenFileName(
		this,
		TrText(QStringLiteral("dlg_select_camera_plugin"), QStringLiteral("カメラプラグインファイルの選択")),
		GetPluginDLLFolder(),
		GetPluginFileFilter());
	if(!filePath.isEmpty()){
		ui.comboBoxCameraPlugin->setCurrentText(QDir(AppBaseDir).relativeFilePath(filePath));
	}
}

void EditWizardParameter::on_pushButtonBrowseLightPlugin_clicked()
{
	QString filePath = QFileDialog::getOpenFileName(
		this,
		TrText(QStringLiteral("dlg_select_light_plugin"), QStringLiteral("照明プラグインファイルの選択")),
		GetPluginDLLFolder(),
		GetPluginFileFilter());
	if(!filePath.isEmpty()){
		ui.comboBoxLightPlugin->setCurrentText(QDir(AppBaseDir).relativeFilePath(filePath));
	}
}

void EditWizardParameter::on_pushButtonBrowsePIOPlugin_clicked()
{
	QString filePath = QFileDialog::getOpenFileName(
		this,
		TrText(QStringLiteral("dlg_select_pio_plugin"), QStringLiteral("PIOプラグインファイルの選択")),
		GetPluginDLLFolder(),
		GetPluginFileFilter());
	if(!filePath.isEmpty()){
		ui.comboBoxPIOPlugin->setCurrentText(QDir(AppBaseDir).relativeFilePath(filePath));
	}
}

void EditWizardParameter::on_pushButtonBrowseDBFile_clicked()
{
	QString startDir = QFileInfo(ui.lineEditDBFile->text()).absolutePath();
	if(startDir.isEmpty()){
		startDir = TargetDir;
	}
	QString filePath = QFileDialog::getOpenFileName(
		this,
		TrText(QStringLiteral("dlg_select_db_file"), QStringLiteral("データベースファイルの選択")),
		startDir,
		QStringLiteral("Firebird Database (*.fdb *.gdb);;All Files (*.*)"));
	if(!filePath.isEmpty()){
		ui.lineEditDBFile->setText(QDir::toNativeSeparators(QFileInfo(filePath).absoluteFilePath()));
		DBTestState = 0;
		UpdateDBTestResultLabel();
	}
}

void EditWizardParameter::on_pushButtonTestDBConnection_clicked()
{
	QString errMsg;
	if(OpenConfiguredDatabase(errMsg)){
		DBTestState = 1;
		UpdateDBTestResultLabel();
		QMessageBox::information(this,
			TrText(QStringLiteral("dlg_db_test_title"), QStringLiteral("接続テスト")),
			TrText(QStringLiteral("msg_db_test_ok"), QStringLiteral("データベースに正常に接続できました。")));
	}
	else{
		DBTestState = -1;
		UpdateDBTestResultLabel();
		QMessageBox::critical(this,
			TrText(QStringLiteral("dlg_db_test_err_title"), QStringLiteral("接続テストエラー")),
			errMsg);
	}
}

void EditWizardParameter::on_pushButtonBrowseMasterFolder_clicked()
{
	QString startDir = ui.lineEditMasterFolder->text();
	if(startDir.isEmpty()){
		startDir = TargetDir;
	}
	QString dirPath = QFileDialog::getExistingDirectory(
		this,
		TrText(QStringLiteral("dlg_select_master_folder"), QStringLiteral("マスターデータ保存先フォルダーの選択")),
		startDir);
	if(!dirPath.isEmpty()){
		ui.lineEditMasterFolder->setText(QDir::toNativeSeparators(QDir(dirPath).absolutePath()));
	}
}

void EditWizardParameter::on_pushButtonBrowseSequenceFile_clicked()
{
	QString filePath = QFileDialog::getOpenFileName(
		this,
		TrText(QStringLiteral("dlg_select_sequence_file"), QStringLiteral("シーケンスファイルの選択")),
		TargetDir,
		QStringLiteral("Sequence File (*.dat);;All Files (*.*)"));
	if(!filePath.isEmpty()){
		ui.lineEditSequenceFile->setText(QDir(TargetDir).relativeFilePath(filePath));
	}
}

void EditWizardParameter::on_pushButtonSave_clicked()
{
	// 保存先ディレクトリを保証
	QDir().mkpath(TargetDir);

	const int totalCam  = ui.spinBoxTotalCameraNumb->value();
	const int pageNumb  = ui.spinBoxPageNumb->value();
	const int layerNumb = ui.spinBoxLayerNumb->value();
	const int maxStrat  = ui.spinBoxMaxStrategyCount->value();

	EnsureCameraEntriesSize(qMax(totalCam, 4));
	EnsurePageArraysSize(pageNumb);

	// 基本画像・構成パラメーター
	CurrentParam.TotalCameraNumb = totalCam;
	CurrentParam.DotPerLine      = ui.spinBoxDotPerLine->value();
	CurrentParam.MaxLines        = ui.spinBoxMaxLines->value();
	CurrentParam.ResolutionYNano = ui.spinBoxResolutionYNano->value();
	CurrentParam.ResolutionXNano = ui.spinBoxResolutionXNano->value();
	CurrentParam.LayerNumb       = layerNumb;
	CurrentParam.PageNumb        = pageNumb;

	// カメラ設定 (ParamGlobal の 4 スロットへ反映)
	auto applyCameraSlot = [&](int idx, QString &dllName, QString &paramStr, QString &allocStr) {
		if(idx < totalCam){
			dllName  = CameraEntries[idx].PluginFileName;
			paramStr = CameraEntries[idx].ParamStr;
			allocStr = QString::number(CameraEntries[idx].CameraNo);
		}
		else{
			dllName.clear();
			paramStr.clear();
			allocStr.clear();
		}
	};
	applyCameraSlot(0, CurrentParam.CameraDLL_FileName,  CurrentParam.CameraParameter,  CurrentParam.CameraAllocation);
	applyCameraSlot(1, CurrentParam.CameraDLL_FileName2, CurrentParam.CameraParameter2, CurrentParam.CameraAllocation2);
	applyCameraSlot(2, CurrentParam.CameraDLL_FileName3, CurrentParam.CameraParameter3, CurrentParam.CameraAllocation3);
	applyCameraSlot(3, CurrentParam.CameraDLL_FileName4, CurrentParam.CameraParameter4, CurrentParam.CameraAllocation4);

	// 画像ページへのカメラ割り当て
	CurrentParam.ReallocCamAllocInPages();
	const int maxCamNo = qMax(0, totalCam - 1);
	for(int p = 0; p < pageNumb; ++p){
		int camNo = (totalCam > 0) ? qBound(0, PageCameraAllocList[p], maxCamNo) : -1;
		CurrentParam.SetCameraNo(p, camNo);
	}

	// 画像の並べ方
	if(pageNumb >= 2){
		CurrentParam.DefaultImageArrange = ui.comboBoxImageArrange->currentIndex();
	}

	// シーケンス戦略
	CurrentParam.SetMaxStrategyCount(maxStrat);
	CurrentParam.ReallocStrategy();
	for(int p = 0; p < pageNumb; ++p){
		int stratCode = (maxStrat >= 2 && pageNumb >= 2)
			? qBound(0, PageStrategyList[p], maxStrat - 1)
			: 0;
		for(int layer = 0; layer < layerNumb; ++layer){
			CurrentParam.SetStrategyCode(p, layer, stratCode);
		}
	}

	// 照明
	CurrentParam.LightDLLFileName = ui.comboBoxLightPlugin->currentText().trimmed();
	CurrentParam.LightParamStr    = ui.lineEditLightParam->text().trimmed();
	CurrentParam.InitialLightON   = ui.checkBoxInitialLightON->isChecked();

	// PIO
	CurrentParam.IODLL_FileName = ui.comboBoxPIOPlugin->currentText().trimmed();
	CurrentParam.IOSomething    = ui.lineEditPIOParam->text().trimmed();

	// データベース
	CurrentParam.LocalDatabase_HostName = ui.lineEditDBHost->text().trimmed();
	CurrentParam.LocalDatabase_Port     = ui.spinBoxDBPort->value();
	CurrentParam.LocalDatabase_FileName = ui.lineEditDBFile->text().trimmed();

	// マスターデータ保存先
	CurrentParam.ImageFilePath = ui.lineEditMasterFolder->text().trimmed();

	// 結果プラグイン / GeneralStocker
	CurrentParam.ResultDLLFileName       = ui.comboBoxResultPlugin->currentText().trimmed();
	CurrentParam.GeneralStockerFileName1 = ui.comboBoxGeneralStockerPlugin->currentText().trimmed();
	CurrentParam.GeneralStockerFileName  = ui.lineEditGeneralStockerParam->text().trimmed();

	// マルチコア使用 (チェックON = マルチコア使用 -> CalcSingleThread = false)
	CurrentParam.CalcSingleThread = !ui.checkBoxMultiCore->isChecked();

	// シーケンスファイル・検査制限
	CurrentParam.Sequence_FileName = ui.lineEditSequenceFile->text().trimmed();
	CurrentParam.MaxInspectMilisec = ui.spinBoxMaxInspectMilisec->value();
	CurrentParam.MaxNGCountsPerCam = ui.spinBoxMaxNGCountsPerCam->value();

	const QString errTitle = TrText(QStringLiteral("dlg_save_error"), QStringLiteral("保存エラー"));

	// Global.dat の直前バックアップ (.bak へ変更。既存 .bak があれば削除してから変更)
	QString bakErrMsg;
	if(!BackupFileToBak(GlobalDatFilePath, bakErrMsg)){
		QMessageBox::critical(this, errTitle, bakErrMsg);
		return;
	}

	// Global.dat への上書き保存
	QFile globalFile(GlobalDatFilePath);
	if(!globalFile.open(QIODevice::WriteOnly)){
		QMessageBox::critical(this, errTitle,
			TrText(QStringLiteral("msg_global_open_err"), QStringLiteral("Global.dat を開けませんでした:\n%1"))
				.arg(GlobalDatFilePath));
		return;
	}
	bool savedGlobal = CurrentParam.SaveParam(&globalFile);
	globalFile.close();
	if(!savedGlobal){
		QMessageBox::critical(this, errTitle,
			TrText(QStringLiteral("msg_global_write_err"), QStringLiteral("Global.dat の書き込みに失敗しました。")));
		return;
	}

	// MachineInfo.dat の直前バックアップ（既存の他キー保持のため内容を一時退避）
	QByteArray origMachineInfoData;
	const bool hadMachineInfo = QFile::exists(MachineInfoFilePath);
	if(hadMachineInfo){
		QFile origFile(MachineInfoFilePath);
		if(origFile.open(QIODevice::ReadOnly)){
			origMachineInfoData = origFile.readAll();
			origFile.close();
		}
	}

	if(!BackupFileToBak(MachineInfoFilePath, bakErrMsg)){
		QMessageBox::critical(this, errTitle, bakErrMsg);
		return;
	}

	if(hadMachineInfo && !origMachineInfoData.isEmpty()){
		QFile restoreFile(MachineInfoFilePath);
		if(restoreFile.open(QIODevice::WriteOnly)){
			restoreFile.write(origMachineInfoData);
			restoreFile.close();
		}
	}

	// MachineInfo.dat への上書き保存
	const int language = ui.comboBoxLanguage->currentIndex();
	if(!MachineInfoRegistry->Save(QStringLiteral("Language"), language)){
		QMessageBox::critical(this, errTitle,
			TrText(QStringLiteral("msg_machineinfo_write_err"), QStringLiteral("MachineInfo.dat の書き込みに失敗しました:\n%1"))
				.arg(MachineInfoFilePath));
		return;
	}

	// データベースへ OutlineOffset を保存
	QString dbErrMsg;
	if(!SaveOutlineOffsetToDatabase(dbErrMsg)){
		QMessageBox::warning(this,
			TrText(QStringLiteral("dlg_save_partial_title"), QStringLiteral("一部保存完了（DB更新失敗）")),
			TrText(QStringLiteral("msg_save_partial"),
				QStringLiteral("Global.dat と MachineInfo.dat は保存しましたが、OutlineOffset のデータベース保存に失敗しました。\n\n%1"))
				.arg(dbErrMsg));
		return;
	}

	QMessageBox::information(this,
		TrText(QStringLiteral("dlg_save_done_title"), QStringLiteral("保存完了")),
		TrText(QStringLiteral("msg_save_done"),
			QStringLiteral("Global.dat、MachineInfo.dat、およびデータベースの OutlineOffset に保存しました。")));
}