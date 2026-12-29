/*
 * Copyright (C) 2024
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
@dll_root: Inspection
@dll_name: MatchShiftRotationImagePanel
@default_zone: MAIN_LEFT
@container_type: none
@role: Displays matched images with shift and rotation adjustments. Used by operators to verify alignment.
@END_OPENAA_CATALOG */

//#include "MatchShiftRotationImagePanelResource.h"


#define _USE_MATH_DEFINES
#include <math.h>
#include "MatchShiftRotationImagePanel.h"
#include "XCrossObj.h"
#include "XGUI.h"
#include "ImageControlTools.h"
#include "XGeneralFunc.h"
#include <QBitmap>
#include "XMatchShiftRotation.h"
#include "XGUI.h"
#include "ImagePanelTools.h"
#include "PropertyMatchShiftRotationForm.h"
#include "XPropertyMatchShiftRotationPacket.h"

static	const	char	*sRoot=/**/"Inspection";
static	const	char	*sName=/**/"MatchShiftRotationImagePanel";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"MatchShiftRotationImagePanel");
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
	MatchShiftRotationImagePanel	*B=new MatchShiftRotationImagePanel(Base,parent);
	B->Initial(sRoot,sName);

	return(B);
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	MatchShiftRotationImagePanel *InstancePtr=dynamic_cast<MatchShiftRotationImagePanel *>((MatchShiftRotationImagePanel *)Instance);
	if(InstancePtr!=NULL){
		int	N=InstancePtr->SetPropertyInDLL(Data ,maxDataDim);
		if(N<0)
			return -1;
		Data[N].Type				  =/**/"QString";
		Data[N].VariableNameWithRoute=/**/"ImageControlToolsName";
		Data[N].Pointer				=&((MatchShiftRotationImagePanel *)Instance)->ImageControlToolsName;

		return(N+1);
	}
	return -1;
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/MatchShiftRotationImagePanel.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"MatchShiftRotation"));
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

MatchShiftRotationImagePanel::MatchShiftRotationImagePanel(LayersBase *Base ,QWidget *parent)
:DisplayImageWithAlgorithm(Base,/**/"Basic" ,/**/"MatchShiftRotation",QString(sRoot),QString(sName),__Master,parent)
{
}

void	MatchShiftRotationImagePanel::Prepare(void)
{
	DisplayImageWithAlgorithm::Prepare();
	SetModeByOthers(fdRectangle ,Qt::red);
}

void	MatchShiftRotationImagePanel::TransmitDirectly(GUIDirectMessage *packet)
{
	DisplayImage::TransmitDirectly(packet);
}

void	MatchShiftRotationImagePanel::DrawBtnDown()
{
	SetModeByOthers(fdRectangle ,Qt::red);
}

AlgorithmDrawAttr	*MatchShiftRotationImagePanel::CreateDrawAttrPointer(void)
{	
	CmdMatchShiftRotationDrawModePacket	DrawMode(GetLayersBase());
	GUIFormBase	*GProp=GetLayersBase()->FindByName(/**/"Button" ,/**/"PropertyMatchShiftRotationForm" 
												,/**/"");
	if(GProp!=NULL){
		GProp->TransmitDirectly(&DrawMode);
	}
	AlgorithmBase	*Ab=GetLayersBase()->GetAlgorithmBase(/**/"Basic",/**/"MatchShiftRotation");
	if(Ab!=NULL){
		MatchShiftRotationBase	*M=(MatchShiftRotationBase *)Ab;
		MatchShiftRotationDrawAttr	*mattr=new MatchShiftRotationDrawAttr(GetLayersBase()
								  ,M->ColorArea				
								  ,M->ColorAreaSelected		
								  ,M->ColorAreaActive		,M->AlphaLevel);
		mattr->ModeDrawArea	=DrawMode.DrawArea;
		mattr->ModeDrawItem	=DrawMode.DrawMark;
		mattr->SelectedArea	=DrawMode.SelectedArea;
		
		return mattr;
	}
	return new MatchShiftRotationDrawAttr(GetLayersBase());
}

void	MatchShiftRotationImagePanel::DrawEndAfterOperation(FlexArea &area)
{
	LayersBase	*LBase=GetLayersBase();
	AlgorithmBase	*Ab=LBase->GetAlgorithmBase(/**/"Basic",/**/"MatchShiftRotation");
	if(Ab==NULL)
		return;
	GUIFormBase	*GProp=GetLayersBase()->FindByName(/**/"Button" ,/**/"PropertyMatchShiftRotationForm" ,/**/"");
	CmdMatchShiftRotationDrawEnd	Da(GetLayersBase());
	if(GProp!=NULL){
		Da.ImagePanelPoint=this;
		Da.Area=area;
		GProp->TransmitDirectly(&Da);
	}
}

void	MatchShiftRotationImagePanel::StartPage(void)
{
	ExecuteClickButton(/**/"DrawBtn");
	DisplayImageWithAlgorithm::StartPage();
}
