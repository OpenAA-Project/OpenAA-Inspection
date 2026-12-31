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
@dll_name: PropertyWorld3D
@default_zone: RIGHT_MIDDLE
@container_type: none
@role: Property panel for World3D algorithm parameters. Used by operator to adjust 3D inspection settings.
@END_OPENAA_CATALOG */

#include "PropertyWorld3D.h"
#include "PropertyWorld3DForm.h"
#include "XDisplayImage.h"
#include "XDisplayImagePacket.h"
#include "XMacroFunction.h"
#include <QStringList>
#include <QIcon>
#include <QPixmap>
#include "XPropertyWorld3DPacket.h"
#include "XDisplaySimPanel.h"
#include "XGUIPacketGeneral.h"

const	char	*sRoot=/**/"Button";
const	char	*sName=/**/"PropertyWorld3D";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}

DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Show Property for World3D");
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);

	(*Base) = new GUICmdLoadStepFile           (Base, QString(sRoot), QString(sName));
	(*Base) = new GUICmdAckLoadStepFile        (Base, QString(sRoot), QString(sName));
	(*Base) = new GUICmdSetWorld3DViewPoint    (Base, QString(sRoot), QString(sName));
	(*Base) = new GUICmdReqWorld3DRayIntersect (Base, QString(sRoot), QString(sName));
	(*Base) = new GUICmdAckWorld3DRayIntersect (Base, QString(sRoot), QString(sName));
	(*Base) = new GUICmdReqWorld3DOrthoViews   (Base, QString(sRoot), QString(sName));
	(*Base) = new GUICmdAckWorld3DOrthoViews   (Base, QString(sRoot), QString(sName));
	return true;
}

DEFFUNCEX	void	DLL_Close(void)
{
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	return(new PropertyWorld3DForm(Base,parent));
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
	return(new QIcon(QPixmap(/**/":Resources/PropertyWorld3D.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"World3D"));
}