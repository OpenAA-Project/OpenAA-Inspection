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
@dll_root: Button
@dll_name: ShowCrossLine
@default_zone: BOTTOM_BAR
@container_type: none
@properties: ImagePanelInst:QStringList, CrossLine:bool, MatrixLine:bool
@role: Checkable operator toggle button that controls a sequence register bit with optional shortcut key.
@END_OPENAA_CATALOG */

//#include "ButtonToShowCrossLineResource.h"

#include "ButtonToShowCrossLineForm.h"
#include <QFile>
#include <QFileDialog>
#include "XGeneralFunc.h"

const	char	*sRoot=/**/"Button";
const	char	*sName=/**/"ShowCrossLine";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Button to show CrossLine");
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
	return(new ButtonToShowCrossLineForm(Base,parent));
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	if(maxDataDim<1)
		return(-1);
	Data[0].Type				 =/**/"QStringList";
	Data[0].VariableNameWithRoute=/**/"ImagePanelInst";
	Data[0].Pointer				 =&((ButtonToShowCrossLineForm *)Instance)->ImagePanelInst;
	//Data[1].Type				 =/**/"bool";
	//Data[1].VariableNameWithRoute=/**/"CrossLine";
	//Data[1].Pointer				 =&((ButtonToShowCrossLineForm *)Instance)->CrossLine;
	//Data[2].Type				 =/**/"bool";
	//Data[2].VariableNameWithRoute=/**/"MatrixLine";
	//Data[2].Pointer				 =&((ButtonToShowCrossLineForm *)Instance)->MatrixLine;
	return(1);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/ButtonToShowCrossLine.png")));
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}