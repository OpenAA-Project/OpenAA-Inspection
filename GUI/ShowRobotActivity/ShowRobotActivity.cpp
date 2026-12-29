/*
 * Copyright (C) 2025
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

/* @OPENAA_CATALOG
@dll_root: Robot
@dll_name: ShowActivity
@default_zone: MAIN_LEFT
@container_type: none
@role: Graphical display of robot motion for operator monitoring during visual inspection.
@END_OPENAA_CATALOG */

#define _USE_MATH_DEFINES
#include <math.h>
#include "ShowRobotActivity.h"
#include "XCrossObj.h"
#include "XGUI.h"
//#include "ImageControlTools.h"
#include "XGeneralFunc.h"
#include <QBitmap>
#include "XRobotAction.h"
#include "SelectPages.h"
#include "mtGraphicUnit.h"

static	const	char	*sRoot=/**/"Robot";
static	const	char	*sName=/**/"ShowActivity";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Show Robot activity");
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);

	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	ShowRobotActivity	*B=new ShowRobotActivity(Base,parent);
	//B->Initial(sRoot,sName);

	return(B);
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	return 0;
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/ShowRobotActivity.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"RobotAction"));
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}

//====================================================================================

ShowRobotActivity::ShowRobotActivity(LayersBase *Base ,QWidget *parent)
:GUIFormBase(Base,parent)
{
	ABase=NULL;
	MainCanvas=NULL;
}

ShowRobotActivity::~ShowRobotActivity(void)
{
	if(MainCanvas!=NULL){
		delete	MainCanvas;
		MainCanvas=NULL;
	}
}

void	ShowRobotActivity::Prepare(void)
{
	MainCanvas=new mtGraphicUnit();

	MainCanvas->setParent(this);
	MainCanvas->move(0,0);
	int	W=width();
	int	H=height();
	if(W==0)
		W=20;
	if(H==0)
		H=20;
	MainCanvas->resize(W,H);

	connect(MainCanvas,SIGNAL(SignalOnPaint(QPainter &)),this,SLOT(SlotOnPaint(QPainter &)));
	connect(MainCanvas,SIGNAL(SignalJustMouseLRelease(int,int)),this,SLOT(SlotJustMouseLRelease(int,int)));

	ABase=(RobotActionBase *)GetLayersBase()->GetAlgorithmBase(/**/"Basic",/**/"RobotAction");
}

void	ShowRobotActivity::SlotOnPaint(QPainter &pnt)
{
	IntList LayerList;

	if(ABase!=NULL){
		AlgorithmDrawAttr	*attr=CreateDrawAttrPointer();
		::ClearImage(PntImage,0xFF);
		ABase->Draw(PntImage, LayerList ,MainCanvas->GetMovx() ,MainCanvas->GetMovy(),MainCanvas->GetZoomRate(),attr);

		pnt.drawImage(0,0,PntImage);
	}
}

void	ShowRobotActivity::resizeEvent ( QResizeEvent * event )
{
	int	W=width();
	int	H=height();
	MainCanvas->resize(W,H);
	PntImage=QImage(W,H,QImage::Format_ARGB32);
}

AlgorithmDrawAttr	*ShowRobotActivity::CreateDrawAttrPointer(void)
{
	return new RobotActionDrawAttr(GetLayersBase());
}