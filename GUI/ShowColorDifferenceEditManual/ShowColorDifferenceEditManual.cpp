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
@dll_name: ShowColorDifferenceEditManual
@default_zone: RIGHT_MIDDLE
@container_type: none
@properties: Horizontal:bool
@role: Operator interface for manually editing ColorDifference result list entries (adjusting deltaE and dense values).
@END_OPENAA_CATALOG */

#include "ShowColorDifferenceEditManual.h"
#include "ShowColorDifferenceEditManualForm.h"
#include <QFile>
#include <QFileDialog>
#include "XGeneralFunc.h"

const	char	*sRoot=/**/"Inspection";
const	char	*sName=/**/"ShowColorDifferenceEditManual";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Edit ColorDifference Result List");
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);

	(*Base)=new GUICmdReqColorDifferenceResult		(Base,sRoot,sName);
	(*Base)=new GUICmdAckColorDifferenceResult		(Base,sRoot,sName);
	(*Base)=new GUICmdSetColorDifferenceManualDeltaE(Base,sRoot,sName);
	(*Base)=new GUICmdSetColorDifferenceManualDense	(Base,sRoot,sName);
	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	return(new ShowColorDifferenceEditManualForm(Base,parent));
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	//if(maxDataDim<4)
	//	return(-1);
	//
	//Data[0].Type				 =/**/"bool";
	//Data[0].VariableNameWithRoute=/**/"Horizontal";
	//Data[0].Pointer				 =&((ShowColorDifferenceEditManualForm *)Instance)->Horizontal;

	return(0);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/ShowColorDifferenceEditManual.png")));
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}
