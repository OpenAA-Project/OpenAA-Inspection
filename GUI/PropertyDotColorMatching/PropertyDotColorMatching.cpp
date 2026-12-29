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
@dll_root: Button
@dll_name: PropertyDotColorMatching
@default_zone: BOTTOM_BAR
@container_type: none
@role: Checkable operator toggle button that controls a sequence register bit with optional shortcut key.
@END_OPENAA_CATALOG */

//#include "CreateManualDotColorMatchingFormResource.h"
#include "PropertyDotColorMatchingResource.h"
#include "PropertyDotColorMatching.h"
#include "PropertyDotColorMatchingForm.h"
#include "XDisplayImage.h"
#include "XDisplayImagePacket.h"
#include "XMacroFunction.h"
#include <QStringList>
#include "XPropertyDotColorMatchingPacket.h"
#include "XDisplaySimPanel.h"
#include "XGUIPacketGeneral.h"

static	bool	MacroClearLibList(GUIFormBase *Instance ,QStringList &Args);
static	bool	MacroSetLib(GUIFormBase *Instance ,QStringList &Args);
static	bool	MacroGenerateDotColorMatchings(GUIFormBase *Instance ,QStringList &Args);
static	bool	MacroShowEditLibrary(GUIFormBase *Instance ,QStringList &Args);

const	char	*sRoot=/**/"Button";
const	char	*sName=/**/"PropertyDotColorMatching";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Show Property for DotColorMatching Inspection");
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	LangSolver.SetLanguage(Pkg,LanguageCode);
}
DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	//new GUICmdAddLimitedMask(QString(sRoot),QString(sName));
	Q_INIT_RESOURCE(ServiceLib);

	(*Base)=new GUICmdSendAddManualDotColorMatching			(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdSendModifySelectedDotColorMatching		(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqSelectedDotColorMatchingItemAttr		(Base, QString(sRoot), QString(sName));
	(*Base)=new	GUICmdSendSelectedDotColorMatchingItemAttr	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqDotColorMatchingInfoList				(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdSendDotColorMatchingInfoList			(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqDotColorMatchingFromList				(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdAckDotColorMatchingFromList				(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdPickupTestList							(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdGenerateDotColorMatchings				(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqAreaHistgramInMaster					(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdSendAreaHistgramInMaster				(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdTestClear								(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReleaseSelectImagePanel					(Base, QString(sRoot), QString(sName));
	//(*Base)=new GUICmdReqSetButtonMode						(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqItemListForPageContainer				(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdAckItemListForPageContainer				(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqDSimPanelImage	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdAckDSimPanelImage	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqBlockListInfo	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdAckBlockListInfo	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdSetItemsByLibID	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdReqItemsByLibID	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdAckItemsByLibID	(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdSetSpecialData	(Base, QString(sRoot), QString(sName));

	(*Base)=new GUICmdAddDotColorMatching			(Base, QString(sRoot), QString(sName));
	(*Base)=new GUICmdDeleteDotColorMatchingByName	(Base, QString(sRoot), QString(sName));

	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	AlgorithmBase	*BBase=Base->GetAlgorithmBase(/**/"Basic",/**/"DotColorMatching");
	if(BBase!=NULL){
		new GUICmdSelectByLibs	(BBase, QString(sRoot), QString(sName));
	}

	return(new PropertyDotColorMatchingForm(Base,parent));
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	if(maxDataDim<1)
		return(-1);

	return(0);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/PropertyDotColorMatching.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"DotColorMatching"));
}

DEFFUNCEX	int32	DLL_RegistMacroFunction(ExportFuncForMacro Functions[],int MaxBuffer)
{
	int32	ret=0;

	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"ClearLibList";
		Functions[ret].Explain.append(/**/"Clear all LibID in current list");
		Functions[ret].DLL_ExcuteMacro	=MacroClearLibList;
		ret++;
	}
	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"SetLib";
		Functions[ret].ArgName.append(/**/"LibID");
		Functions[ret].Explain.append(/**/"Set LibID in current list");
		Functions[ret].DLL_ExcuteMacro	=MacroSetLib;
		ret++;
	}
	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"Generate";
		Functions[ret].Explain.append(/**/"Generate DotColorMatchings");
		Functions[ret].DLL_ExcuteMacro	=MacroGenerateDotColorMatchings;
		ret++;
	}
	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"ShowEditLibrary";
		Functions[ret].Explain.append(/**/"open edit-library dialog");
		Functions[ret].DLL_ExcuteMacro	=MacroShowEditLibrary;
		ret++;
	}
	return ret;
}


static	bool	MacroClearLibList(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyDotColorMatchingForm	*V=dynamic_cast<PropertyDotColorMatchingForm *>(Instance);
	if(V==NULL){
		return false;
	}
	V->ClearLibList();

	return true;
}

static	bool	MacroSetLib(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyDotColorMatchingForm	*V=dynamic_cast<PropertyDotColorMatchingForm *>(Instance);
	if(V==NULL){
		return false;
	}
	if(Args.count()<1){
		return false;
	}
	bool	ok;
	int	LibID=Args[0].toInt(&ok);
	if(ok==false){
		return false;
	}
	V->SetLib(LibID);

	return true;
}

static	bool	MacroGenerateDotColorMatchings(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyDotColorMatchingForm	*V=dynamic_cast<PropertyDotColorMatchingForm *>(Instance);
	if(V==NULL){
		return false;
	}
	V->GenerateDotColorMatchings();

	return true;
}

static	bool	MacroShowEditLibrary(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyDotColorMatchingForm	*V=dynamic_cast<PropertyDotColorMatchingForm *>(Instance);
	if(V==NULL){
		return false;
	}
	V->ShowEditLibrary();

	return true;
}