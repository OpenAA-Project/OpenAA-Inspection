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
@dll_root: General
@dll_name: PanelDockingBase
@default_zone: RIGHT_MIDDLE
@container_type: panel
@child_direction: vertical
@properties: BaseCol:QColor
@role: Base class for docking panels. Used by engineers to create custom panels for the RIGHT_MIDDLE zone.
@END_OPENAA_CATALOG */

#include "PanelDockingBase.h"
#include "XDataInLayer.h"
#include "XDLLOnly.h"
#include <QMessageBox>

static	char	*sRoot=/**/"General";
static	char	*sName=/**/"PanelDockingBase";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Add General panel");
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
	return(new PanelDockingBase(Base,parent));
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	if(maxDataDim<0)
		return(-1);
	Data[0].Type				 =/**/"QColor";
	Data[0].VariableNameWithRoute=/**/"BaseCol";
	Data[0].Pointer				 =&((PanelDockingBase *)Instance)->BaseCol;
	return(1);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/PanelDockingBase.png")));
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}

//==================================================================================================
PanelDockingBase::PanelDockingBase(LayersBase *Base ,QWidget *parent)
:GUIFormBase(Base,parent)
{
	resize(100,18);
	BaseCol=Qt::lightGray;
}

PanelDockingBase::~PanelDockingBase()
{

}

void	PanelDockingBase::Prepare(void)
{
	if(BaseCol.isValid()==true){
		setAutoFillBackground(true);
		QPalette	P=palette();
		P.setColor(QPalette::Window,BaseCol);
		setPalette(P);
	}
}