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
@dll_name: AutoPCBHoleAlignerImagePanel
@default_zone: MAIN_LEFT
@container_type: none
@link_fields: ImageControlToolsName
@role: Displays PCB hole alignment images for operator inspection and alignment control.
@END_OPENAA_CATALOG */

#include "AutoPCBHoleAlignerImagePanel.h"
#include "XCrossObj.h"
#include "XGUI.h"
#include "XGeneralFunc.h"
#include "ImagePanelTools.h"
#include "XAutoPCBHoleAlignerPacket.h"

static	const	char	*sRoot="Inspection";
static	const	char	*sName="AutoPCBHoleAlignerImagePanel";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return("AutoPCBHoleAligner ImagePanel");
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);
	Q_INIT_RESOURCE(DisplayImage);

	DisplayImage::InitialDisplayImageInDLL(Base->GetGUICmdContainer(),Base ,sRoot ,sName ,__Target);

	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	Q_CLEANUP_RESOURCE(ServiceLib);
	Q_CLEANUP_RESOURCE(DisplayImage);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	AutoPCBHoleAlignerImagePanel	*B=new AutoPCBHoleAlignerImagePanel(Base,parent);
	B->Initial(sRoot,sName);
	return(B);
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	int	N=((AutoPCBHoleAlignerImagePanel *)Instance)->SetPropertyInDLL(Data ,maxDataDim);
	if(N<0)
		return -1;
	Data[N].Type				 	=/**/"QString";
	Data[N].VariableNameWithRoute	=/**/"ImageControlToolsName";
	Data[N].Pointer				 	=&((AutoPCBHoleAlignerImagePanel *)Instance)->ImageControlToolsName;
	Data[N+1].Type					=/**/"int32";
	Data[N+1].VariableNameWithRoute	=/**/"ShowFixedPhase";
	Data[N+1].Pointer				= &((AutoPCBHoleAlignerImagePanel *)Instance)->ShowFixedPhase;
	N+=2;
	return(N);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	char	*s;
	QList<QByteArray> DList=QImageReader::supportedImageFormats ();
	for(int i=0;i<DList.count();i++){
		QByteArray	M=DList.value(i);
		s=M.data();
		if(strcmp(s,"png")==0)
			break;
	}

	QPixmap	D(":Resources/AutoPCBHoleAlignerImagePanel.png");
	return(new QIcon(D));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList("Basic","AutoPCBHoleAligner"));
}

DEFFUNCEX	int32	DLL_RegistMacroFunction(ExportFuncForMacro Functions[],int MaxBuffer)
{
	int32	ret=DisplayImageWithAlgorithm::RegistMacroFunction(Functions,MaxBuffer);
	return ret;
}

//==================================================================================================
AutoPCBHoleAlignerImagePanel::AutoPCBHoleAlignerImagePanel(LayersBase *Base,QWidget *parent)
:DisplayImageWithAlgorithm(Base,"Basic" ,"AutoPCBHoleAligner",QString(sRoot),QString(sName),__Master,parent)
{
	ClickAreaSize=5;
}

void	AutoPCBHoleAlignerImagePanel::Prepare(void)
{
	DisplayImageWithAlgorithm::Prepare();
}

AlgorithmDrawAttr	*AutoPCBHoleAlignerImagePanel::CreateDrawAttrPointer(void)
{
	if(ShowFixedPhase!=-1)
		GetLayersBase()->TF_SetCurrentScanPhaseNumber(ShowFixedPhase); // phase function
	GUICmdReqAutoPCBHoleAlignerDrawMode	DrawMode(GetLayersBase());
	GUIFormBase	*GProp=GetLayersBase()->FindByName(/**/"Button" ,/**/"PropertyAutoPCBHoleAligner" ,/**/"");
	if(GProp!=NULL){
		GProp->TransmitDirectly(&DrawMode);
	}
	AutoPCBHoleAlignerDrawAttr	*A=new AutoPCBHoleAlignerDrawAttr();
	A->DrawHole			=DrawMode.DrawHole;
	A->DrawFringe		=DrawMode.DrawFringe;
	A->SelectedLDList	=DrawMode.SelectedLDList;
	return A;
}
void	AutoPCBHoleAlignerImagePanel::StartPage(void)
{
	ExecuteClickButton(/**/"DrawBtn");
	DisplayImageWithAlgorithm::StartPage();
}


static	bool AutoPCBHoleAlignerFunctionLater(FunctionServerClass *Obj,GUIFormBase *TargetObj,QPainter &pnt ,QImage &PntImage)
{
	DisplayImage	*DImage=dynamic_cast<DisplayImage *>(TargetObj);
	if(DImage!=NULL){
		AutoPCBHoleAlignerImagePanel	*Form=dynamic_cast<AutoPCBHoleAlignerImagePanel *>(Obj);
		if(Form!=NULL){
			if(Form->GetLayersBase()->TryLockWeakDraw()==true){
				Form->DrawItems(DImage,pnt,DImage->GetZoomRate(),DImage->GetMovx(),DImage->GetMovy());
				Form->GetLayersBase()->UnlockWeakDraw();
			}
			return false;
		}
	}
	return true;
}

static	bool AutoPCBHoleAlignerFunctionLClicked(FunctionServerClass *Obj,GUIFormBase *TartgetForm,int GlobalPosX,int GlobalPosY)
{
	DisplayImageWithAlgorithm	*a=dynamic_cast<DisplayImageWithAlgorithm	*>(TartgetForm);
	if(a!=NULL){
		if(a->GetImageDrawingMode()!=DisplayImage::_Normal){
			return true;
		}
	}
	AutoPCBHoleAlignerImagePanel	*Form=dynamic_cast<AutoPCBHoleAlignerImagePanel *>(Obj);
	if(Form!=NULL){
		FlexArea	RectArea;
		RectArea.SetRectangle(GlobalPosX-Form->ClickAreaSize/2,GlobalPosY-Form->ClickAreaSize/2
							, GlobalPosX+Form->ClickAreaSize/2,GlobalPosY+Form->ClickAreaSize/2);
		Form->ExecuteDrawEnd(RectArea);
		return false;
	}
	return true;
}

static	bool AutoPCBHoleAlignerFunctionDrawEnd(FunctionServerClass *Obj,GUIFormBase *TartgetForm)
{
	DisplayImageWithAlgorithm	*a=dynamic_cast<DisplayImageWithAlgorithm	*>(TartgetForm);
	if(a!=NULL){
		if(a->GetImageDrawingMode()!=DisplayImage::_Normal){
			return true;
		}
	}
	AutoPCBHoleAlignerImagePanel	*Form=dynamic_cast<AutoPCBHoleAlignerImagePanel *>(Obj);
	if(Form!=NULL){
		FlexArea resultarea;
		a->ToFlexArea( *a->GetRawSDataPoint(),resultarea);
		Form->ExecuteDrawEnd(resultarea);
		return false;
	}
	return true;
}

void	AutoPCBHoleAlignerImagePanel::RequireHooks(GUIFormBase *mother)
{
	DisplayImage	*DImg=dynamic_cast<DisplayImage *>(mother);
	if(DImg!=NULL){
		DImg->SetHookInPaintLast(this,AutoPCBHoleAlignerFunctionLater);
///		DImg->SetHookInMouseLClick(this,AutoPCBHoleAlignerFunctionLClicked);
///		DImg->SetHookInDrawEnd(this,AutoPCBHoleAlignerFunctionDrawEnd);
	}
}

void	AutoPCBHoleAlignerImagePanel::ExecuteDrawEnd(FlexArea &Area)
{
	GUIFormBase	*GProp=GetLayersBase()->FindByName(/**/"Button" ,/**/"PropertyAutoPCBHoleAligner" ,/**/"");
	if(GProp!=NULL){
		CmdAutoPCBHoleAlignerExecuteDrawEnd	RCmd(GetLayersBase());
		RCmd.GlobalArea=Area;
		GProp->TransmitDirectly(&RCmd);
	}
}
//=======================================================================
