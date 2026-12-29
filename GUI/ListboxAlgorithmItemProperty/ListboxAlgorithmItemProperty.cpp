/*
 * Copyright (C) 2023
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
@dll_name: ListboxAlgorithmItemProperty
@default_zone: RIGHT_MIDDLE
@container_type: none
@role: Listbox for viewing algorithm item properties. Used by operators to inspect and adjust algorithm parameters.
@END_OPENAA_CATALOG */

#include "ListboxAlgorithmItemPropertyResource.h"

#include "ListboxAlgorithmItemProperty.h"
#include "XAlgorithmBase.h"



DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=/**/"Inspection";
	Name=/**/"ListboxAlgorithmItemProperty";
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Listbox to view algorithm item property");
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
	return(new ListboxAlgorithmItemProperty(Base,parent));
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	return(0);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/ListboxAlgorithmItemProperty.png")));
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	LangSolver.SetLanguage(Pkg,LanguageCode);
}

//==================================================================================================

ListboxAlgorithmItemProperty::ListboxAlgorithmItemProperty(LayersBase *Base ,QWidget *parent)
:GUIFormBase(Base,parent),MainList(this)
{
	resize(250,250);
	MainList.setParent(this);
	//MainList.ShowGrid();
	connect(this,SIGNAL(SignalResize()), this ,SLOT(ResizeAction()));
}
ListboxAlgorithmItemProperty::~ListboxAlgorithmItemProperty(void)
{
}
void	ListboxAlgorithmItemProperty::Prepare(void)
{
}
void	ListboxAlgorithmItemProperty::ResizeAction()
{
	MainList.resize(width(),height());
}
