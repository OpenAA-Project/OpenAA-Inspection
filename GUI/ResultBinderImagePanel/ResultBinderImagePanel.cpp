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
@dll_name: ResultBinderImagePanel
@default_zone: MAIN_LEFT
@container_type: panel
@role: Displays bound inspection result images (OK/NG) for the operator to review.
@END_OPENAA_CATALOG */

#include "ResultBinderImagePanelResource.h"


#define _USE_MATH_DEFINES
#include <math.h>
#include "ResultBinderImagePanel.h"
#include "XCrossObj.h"
#include "XGUI.h"
#include "ImageControlTools.h"
#include "XGeneralFunc.h"
#include <QBitmap>
#include "XResultBinder.h"
#include "XGUI.h"
#include "ImagePanelTools.h"
#include "PropertyResultBinderForm.h"
#include "XPropertyResultBinderPacket.h"

static	const	char	*sRoot=/**/"Inspection";
static	const	char	*sName=/**/"ResultBinderImagePanel";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"ResultBinderImagePanel");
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
	ResultBinderImagePanel	*B=new ResultBinderImagePanel(Base,parent);
	B->Initial(sRoot,sName);

	return(B);
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	ResultBinderImagePanel *InstancePtr=dynamic_cast<ResultBinderImagePanel *>((ResultBinderImagePanel *)Instance);
	if(InstancePtr!=NULL){
		int	N=InstancePtr->SetPropertyInDLL(Data ,maxDataDim);
		if(N<0)
			return -1;
		Data[N].Type				  =/**/"QString";
		Data[N].VariableNameWithRoute=/**/"ImageControlToolsName";
		Data[N].Pointer				=&((ResultBinderImagePanel *)Instance)->ImageControlToolsName;

		return(N+1);
	}
	return -1;
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/ResultBinderImagePanel.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"ResultBinder"));
}
DEFFUNCEX	int32	DLL_RegistMacroFunction(ExportFuncForMacro Functions[],int MaxBuffer)
{
	int32	ret=DisplayImageWithAlgorithm::RegistMacroFunction(Functions,MaxBuffer);
	return ret;
}

//====================================================================================

ResultBinderImagePanel::ResultBinderImagePanel(LayersBase *Base ,QWidget *parent)
:DisplayImageWithAlgorithm(Base,/**/"Basic" ,/**/"ResultBinder",QString(sRoot),QString(sName),__Master,parent)
{
}

void	ResultBinderImagePanel::Prepare(void)
{
	DisplayImageWithAlgorithm::Prepare();
	SetModeByOthers(fdRectangle ,Qt::red);
}

void	ResultBinderImagePanel::TransmitDirectly(GUIDirectMessage *packet)
{
	DisplayImage::TransmitDirectly(packet);
}

void	ResultBinderImagePanel::DrawBtnDown()
{
	SetModeByOthers(fdRectangle ,Qt::red);
}

AlgorithmDrawAttr	*ResultBinderImagePanel::CreateDrawAttrPointer(void)
{	
	GUIFormBase	*GProp=GetLayersBase()->FindByName(/**/"Button" ,/**/"PropertyResultBinder" ,/**/"");
	
	if(GProp!=NULL){
		CmdCreateDrawAttrPacket	Da(GetLayersBase());
		GProp->TransmitDirectly(&Da);
		return Da.Attr;
	}

	return new ResultBinderDrawAttr(GetLayersBase());
}

void	ResultBinderImagePanel::DrawEndAfterOperation(FlexArea &area)
{
	LayersBase	*LBase=GetLayersBase();
	AlgorithmBase	*Ab=LBase->GetAlgorithmBase(/**/"Basic",/**/"ResultBinder");
	if(Ab==NULL)
		return;
	GUIFormBase	*GProp=GetLayersBase()->FindByName(/**/"Button" ,/**/"PropertyResultBinder" ,/**/"");
	CmdCreateResultBinderManualPacket	Da(GetLayersBase());
	if(GProp!=NULL){
		GetActiveLayerList(Da.LayerList);
		Da.Area=area;
		Da.Vect=GetVectorLineBase();
		Da.ZoomRate=GetZoomRate();
		GProp->TransmitDirectly(&Da);
	}
}

void	ResultBinderImagePanel::StartPage(void)
{
	ExecuteClickButton(/**/"DrawBtn");
	DisplayImageWithAlgorithm::StartPage();
}

void	ResultBinderImagePanel::ExecuteMouseLDoubleClick(int globalX ,int globalY)
{
	GUIFormBase	*GProp=GetLayersBase()->FindByName(/**/"Button" ,/**/"PropertyResultBinder" ,/**/"");
	if(GProp!=NULL){
		CmdDoubleClickedPacket	RCmd(GetLayersBase());
		RCmd.ZoomRate	=GetZoomRate();
		RCmd.GlobalX	=globalX;
		RCmd.GlobalY	=globalY;
		GProp->TransmitDirectly(&RCmd);
	}
}