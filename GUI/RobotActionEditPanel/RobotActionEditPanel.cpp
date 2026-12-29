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
@dll_name: ActionEditPanel
@default_zone: BOTTOM_BAR
@container_type: none
@role: Checkable operator toggle button that controls a sequence register bit with optional shortcut key.
@END_OPENAA_CATALOG */

#define _USE_MATH_DEFINES
#include <math.h>
#include "RobotActionEditPanel.h"
#include "XCrossObj.h"
#include "XGUI.h"
#include "ImageControlTools.h"
#include "XGeneralFunc.h"
#include <QBitmap>
#include "XRobotAction.h"
#include "SelectPages.h"
#include "XGUI.h"
//#include "ImagePanelTools.h"
#include "PropertyRobotActionForm.h"
#include "XPropertyRobotActionPacket.h"
#include "XDisplayImagePacket.h"

static	const	char	*sRoot=/**/"Robot";
static	const	char	*sName=/**/"ActionEditPanel";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Robot ActionEdit ImagePanel");
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);
	Q_INIT_RESOURCE(DisplayImage);

	DisplayImage::InitialDisplayImageInDLL(Base->GetGUICmdContainer(),Base ,sRoot ,sName ,__Master);
	DisplayImageWithAlgorithm::InitialDisplayImageWithAlgorithmInDLL(Base->GetGUICmdContainer(),Base ,sRoot ,sName ,__Master);

	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	
	Q_CLEANUP_RESOURCE(ServiceLib);
	Q_CLEANUP_RESOURCE(DisplayImage);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	RobotActionEditPanel	*B=new RobotActionEditPanel(Base,parent);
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
	return(new QIcon(QPixmap(/**/":Resources/RobotActionEditPanel.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"RobotAction"));
}
DEFFUNCEX	int32	DLL_RegistMacroFunction(ExportFuncForMacro Functions[],int MaxBuffer)
{
	int32	ret=DisplayImageWithAlgorithm::RegistMacroFunction(Functions,MaxBuffer);
	return ret;
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}

//====================================================================================

RobotActionEditPanel::RobotActionEditPanel(LayersBase *Base ,QWidget *parent)
:GUIFormBase(Base,parent)
{
	ABase=NULL;
	MainCanvas=NULL;
}

RobotActionEditPanel::~RobotActionEditPanel(void)
{
	if(MainCanvas!=NULL){
		delete	MainCanvas;
		MainCanvas=NULL;
	}
}

void	RobotActionEditPanel::Prepare(void)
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

void	RobotActionEditPanel::SlotOnPaint(QPainter &pnt)
{
	IntList LayerList;

	if(ABase!=NULL){
		AlgorithmDrawAttr	*attr=CreateDrawAttrPointer();
		::ClearImage(PntImage,0xFF);
		ABase->Draw(PntImage, LayerList ,MainCanvas->GetMovx() ,MainCanvas->GetMovy(),MainCanvas->GetZoomRate(),attr);

		pnt.drawImage(0,0,PntImage);
	}
}

void	RobotActionEditPanel::resizeEvent ( QResizeEvent * event )
{
	int	W=width();
	int	H=height();
	MainCanvas->resize(W,H);
	PntImage=QImage(W,H,QImage::Format_ARGB32);
}

AlgorithmDrawAttr	*RobotActionEditPanel::CreateDrawAttrPointer(void)
{
	return new RobotActionDrawAttr(GetLayersBase());
}

void	RobotActionEditPanel::SlotJustMouseLRelease(int UniversalDx,int UniversalDy)
{
	GUIFormBase	*PropertyRobotForm=GetLayersBase()->FindByName(/**/"Button",/**/"PropertyRobotAction",/**/"");
	if(PropertyRobotForm!=NULL){
		CmdRobotActionClicked	RCmd(GetLayersBase());
		RCmd.UniversalDx=UniversalDx;
		RCmd.UniversalDy=UniversalDy;
		PropertyRobotForm->TransmitDirectly(&RCmd);
	}
}