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
@dll_name: HookOverlapImage
@default_zone: MAIN_LEFT
@container_type: none
@link_fields: HookTargetListInst
@properties: HookTargetListInst:QStringList, ImageType:MasterImage,TargetImage,BitImage,CameraRawImage, ShowNGMarkInTarget:bool, SliderDirection:RightFaint,LeftFaint
@role: Overlays master and target images for visual inspection. Used by operators to compare images.
@END_OPENAA_CATALOG */

#include "HookOverlapImageForm.h"
#include <QFile>
#include <QFileDialog>
#include "XGeneralFunc.h"

const	char	*sRoot=/**/"General";
const	char	*sName=/**/"HookOverlapImage";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Hook to overlap image");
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
	return(new HookOverlapImageForm(Base,parent));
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
	Data[0].Pointer				 =&((HookOverlapImageForm *)Instance)->HookTargetListInst;
	Data[1].Type				 =/**/"MasterImage,TargetImage,BitImage,CameraRawImage";
	Data[1].VariableNameWithRoute=/**/"ImageType";
	Data[1].Pointer				 =&((HookOverlapImageForm *)Instance)->ImageType;
	Data[2].Type				 =/**/"bool";
	Data[2].VariableNameWithRoute=/**/"ShowNGMarkInTarget";
	Data[2].Pointer				 =&((HookOverlapImageForm *)Instance)->ShowNGMarkInTarget;
	Data[3].Type				 =/**/"RightFaint,LeftFaint";
	Data[3].VariableNameWithRoute=/**/"SliderDirection";
	Data[3].Pointer				 =&((HookOverlapImageForm *)Instance)->SliderDirection;

	return(4);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/HookOverlapImage.png")));
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}