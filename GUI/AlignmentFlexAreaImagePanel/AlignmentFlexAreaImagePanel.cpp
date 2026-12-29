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
@dll_name: AlignmentFlexAreaImagePanel
@default_zone: MAIN_LEFT
@container_type: none
@role: Displays alignment flex area master and result images. Operator monitors alignment.
@END_OPENAA_CATALOG */

//#include "AlignmentFlexAreaImagePanelResource.h"

#include "AlignmentFlexAreaImagePanel.h"
#include "XCrossObj.h"
#include "XGUI.h"
#include "AlignmentFlexAreaImagePropertyPacket.h"
#include "XGeneralFunc.h"
#include "XPacketAlignmentFlexArea.h"
#include "ImagePanelTools.h"

const	char	*sRoot=/**/"Inspection";
const	char	*sName=/**/"AlignmentFlexAreaImagePanel";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"AlignmentFlexAreaImagePanel");
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);
	Q_INIT_RESOURCE(DisplayImage);

	DisplayImage::InitialDisplayImageInDLL(Base->GetGUICmdContainer(),Base ,sRoot ,sName ,__Master);
	DisplayImageWithAlgorithm::InitialDisplayImageWithAlgorithmInDLL(Base->GetGUICmdContainer(),Base ,sRoot ,sName ,__Master);

	(*Base)=new GUICmdReqAlignmentFlexAreaResultInfo	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdAckAlignmentFlexAreaResultInfo	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqAlignmentPointInfo				(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdAckAlignmentPointInfo				(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqSetAlignmentPointInfo			(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqAlignmentFlexAreaCheckBitBuff	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdAckAlignmentFlexAreaCheckBitBuff	(Base, QString(sRoot), QString(sName));

	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	Q_CLEANUP_RESOURCE(ServiceLib);
	Q_CLEANUP_RESOURCE(DisplayImage);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	AlignmentFlexAreaImagePanel	*B=new AlignmentFlexAreaImagePanel(Base,parent);
	B->Initial(sRoot,sName);
	return(B);
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	//_CrtCheckMemory();
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	int	N=((AlignmentFlexAreaImagePanel *)Instance)->SetPropertyInDLL(Data ,maxDataDim);
	if(N<0)
		return -1;
	Data[N].Type				 =/**/"QString";
	Data[N].VariableNameWithRoute=/**/"ImageControlToolsName";
	Data[N].Pointer				 =&((AlignmentFlexAreaImagePanel *)Instance)->ImageControlToolsName;
	N++;

	return(N);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	QPixmap	D(/**/":Resources/AlignmentFlexAreaImagePanel.png");
	return(new QIcon(D));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"AlignmentFlexArea"));
}

DEFFUNCEX	int32	DLL_RegistMacroFunction(ExportFuncForMacro Functions[],int MaxBuffer)
{
	int32	ret=DisplayImageWithAlgorithm::RegistMacroFunction(Functions,MaxBuffer);
	return ret;
}