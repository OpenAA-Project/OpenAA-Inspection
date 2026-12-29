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
@dll_root: Button
@dll_name: PropertyShiftMark
@default_zone: RIGHT_MIDDLE
@container_type: panel
@child_direction: vertical
@role: Property panel for ShiftMark inspection parameters, used by operators to adjust detection settings.
@END_OPENAA_CATALOG */

#include "PropertyShiftMarkResource.h"
#include "PropertyShiftMark.h"
#include "PropertyShiftMarkForm.h"
#include "XDisplayImage.h"
#include "XGUIDLL.h"
#include "XPropertyShiftMarkPacket.h"

const	char	*sRoot=/**/"Button";
const	char	*sName=/**/"PropertyShiftMark";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Show Property for ShiftMark Inspection");
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	LangSolver.SetLanguage(Pkg,LanguageCode);
}
DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);

	(*Base)=new GUICmdSendAddManualShiftMark(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendAddEdgeMark		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqItemList			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendItemList			(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdReqItemThreshold		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckItemThreshold		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSetItemThreshold		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdChangeDirection		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqRotationPoint		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckRotationPoint		(Base,QString(sRoot),QString(sName));
	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	return(new PropertyShiftMarkForm(Base,parent));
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
	return(new QIcon(QPixmap(/**/":Resources/PropertyShiftMark.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"ShiftMark"));
}