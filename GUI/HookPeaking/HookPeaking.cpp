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
@dll_name: HookPeaking
@default_zone: RIGHT_MIDDLE
@container_type: none
@link_fields: HookTargetListInst
@properties: HookTargetListInst:QStringList, ModeShowModeButton:bool, ModeShowColorButton:bool, MemoryType:Target,Master,CamTarget, InitialValue:int32, Isolation:int32, SensitivityVal:float, Radius:int32
@role: Peak image hook configuration panel for operators to adjust peak parameters and target selection.
@END_OPENAA_CATALOG */

#include "HookPeakingForm.h"
#include <QFile>
#include <QFileDialog>
#include "XGeneralFunc.h"

const	char	*sRoot=/**/"General";
const	char	*sName=/**/"HookPeaking";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Hook to peak image");
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);
	(*Base)=new GUICmdMakePeakData(Base ,sRoot,sName ,-1);
	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	return(new HookPeakingForm(Base,parent));
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	if(maxDataDim<5)
		return(-1);

	Data[0].Type				 =/**/"QStringList";
	Data[0].VariableNameWithRoute=/**/"HookTargetListInst";
	Data[0].Pointer				 =&((HookPeakingForm *)Instance)->HookTargetListInst;
	Data[1].Type				 =/**/"bool";
	Data[1].VariableNameWithRoute=/**/"ModeShowModeButton";
	Data[1].Pointer				 =&((HookPeakingForm *)Instance)->ModeShowModeButton;
	Data[2].Type				 =/**/"bool";
	Data[2].VariableNameWithRoute=/**/"ModeShowColorButton";
	Data[2].Pointer				 =&((HookPeakingForm *)Instance)->ModeShowColorButton;
	Data[3].Type				 =/**/"Target,Master,CamTarget";
	Data[3].VariableNameWithRoute=/**/"MemoryType";
	Data[3].Pointer				 =&((HookPeakingForm *)Instance)->MemoryType;
	Data[4].Type				 =/**/"int32";
	Data[4].VariableNameWithRoute=/**/"InitialValue";
	Data[4].Pointer				 =&((HookPeakingForm *)Instance)->InitialValue;
	Data[5].Type				 =/**/"int32";
	Data[5].VariableNameWithRoute=/**/"Isolation";
	Data[5].Pointer				 =&((HookPeakingForm *)Instance)->Isolation;
	Data[6].Type				 =/**/"float";
	Data[6].VariableNameWithRoute=/**/"SensitivityVal";
	Data[6].Pointer				 =&((HookPeakingForm *)Instance)->SensitivityVal;
	Data[7].Type				 =/**/"int32";
	Data[7].VariableNameWithRoute=/**/"Radius";
	Data[7].Pointer				 =&((HookPeakingForm *)Instance)->Radius;

	return(8);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/HookPeaking.png")));
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}