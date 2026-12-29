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
@dll_name: PropertyHoughInspection
@default_zone: RIGHT_MIDDLE
@container_type: none
@role: Property panel for HoughInspection algorithm parameters, used by the operator to adjust detection settings.
@END_OPENAA_CATALOG */

#include "PropertyHoughInspectionFormResource.h"
#include "XGUIDLL.h"
#include "PropertyHoughInspection.h"
#include "PropertyHoughInspectionForm.h"
#include "XHoughInspectionPacket.h"
#include "XMacroFunction.h"

const	char	*sRoot=/**/"Button";
const	char	*sName=/**/"PropertyHoughInspection";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Show Property for HoughInspection");
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	LangSolver.SetLanguage(Pkg,LanguageCode);
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);
	(*Base)=new GUICmdSendAddManualBlock		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUIReqHoughListForPacketPack	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUIAckHoughListForPacketPack	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUIReqGenerateHoughItems		(Base,QString(sRoot),QString(sName));
	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	return(new PropertyHoughInspectionForm(Base,parent));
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
	return(new QIcon(QPixmap(/**/":Resources/PropertyHoughInspection.png")));
}
DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"Hough"));
}

static	bool	MacroGenerateBlocks(GUIFormBase *Instance ,QStringList &Args);

DEFFUNCEX	int32	DLL_RegistMacroFunction(ExportFuncForMacro Functions[],int MaxBuffer)
{
	int32	ret=0;

	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"Generate";
		Functions[ret].Explain.append(/**/"Generate blocks");
		Functions[ret].ArgName.append(/**/"Minimum X");
		Functions[ret].ArgName.append(/**/"Minimum Y");
		Functions[ret].ArgName.append(/**/"Maximum X");
		Functions[ret].ArgName.append(/**/"Maximum Y");
		Functions[ret].ArgName.append(/**/"Lib ID");
		Functions[ret].DLL_ExcuteMacro	=MacroGenerateBlocks;
		ret++;
	}
	return ret;
}
static	bool	MacroGenerateBlocks(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyHoughInspectionForm	*V=dynamic_cast<PropertyHoughInspectionForm *>(Instance);
	if(V==NULL){
		return false;
	}
	if(Args.count()<5){
		return false;
	}
	bool	ok;
	int	X1=Args[0].toInt(&ok);
	if(ok==false){
		return false;
	}
	int	Y1=Args[1].toInt(&ok);
	if(ok==false){
		return false;
	}
	int	X2=Args[2].toInt(&ok);
	if(ok==false){
		return false;
	}
	int	Y2=Args[3].toInt(&ok);
	if(ok==false){
		return false;
	}
	int	LibID=Args[4].toInt(&ok);
	if(ok==false){
		return false;
	}
	V->CommandGenerateBlocks(LibID,X1,Y1,X2,Y2);

	return true;
}