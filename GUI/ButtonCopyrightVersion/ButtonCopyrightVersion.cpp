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
@dll_name: CopyrightVersion
@default_zone: BOTTOM_BAR
@container_type: none
@properties: CopyrightMessage:QString
@role: Checkable operator toggle button that controls a sequence register bit with optional shortcut key.
@END_OPENAA_CATALOG */

#include "ButtonCopyrightVersionResource.h"

#include "ButtonCopyrightVersion.h"
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include "XGeneralFunc.h"
#include "VeisionInfoForm.h"
#include "XGeneralDialog.h"

static	const	char	*sRoot=/**/"Button";
static	const	char	*sName=/**/"CopyrightVersion";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Button for Copyright & Version");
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
	return(new ButtonCopyrightVersion(Base,parent));
}
DEFFUNCEX	void	DLL_DeleteInstance(GUIFormBase *Instance)
{
	delete	Instance;
}


DEFFUNCEX	int32	DLL_GetPropertyString(void	*Instance ,struct	PropertyClass Data[] ,WORD	maxDataDim)
{
	if(maxDataDim<1)
		return(-1);
	Data[0].Type				 =/**/"QString";
	Data[0].VariableNameWithRoute=/**/"CopyrightMessage";
	Data[0].Pointer				 =&((ButtonCopyrightVersion *)Instance)->CopyrightMessage;
	return(1);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/ButtonCopyrightVersion.png")));
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	LangSolver.SetLanguage(Pkg,LanguageCode);
}

//=========================================================================================================

ButtonCopyrightVersion::ButtonCopyrightVersion(LayersBase *Base ,QWidget *parent)
:GUIFormBase(Base,parent)
{
	CopyrightMessage=/**/"Copyright(C) MEGATRADE";
	Button.setParent(this);
	Button.move(0,0);
	resize(200,25);
	connect(&Button,SIGNAL(clicked(bool)), this ,SLOT(SlotClicked(bool)));
	connect(this,SIGNAL(SignalResize()), this ,SLOT(ResizeAction()));
}


void	ButtonCopyrightVersion::Prepare(void)
{
	Button.setText(CopyrightMessage);
	ResizeAction();
}
void	ButtonCopyrightVersion::ResizeAction()
{
	Button.resize(width(),height());
}

void ButtonCopyrightVersion::SlotClicked (bool checked)
{
	VeisionInfoForm	*MD=new VeisionInfoForm(GetLayersBase());
	GeneralDialog	D(GetLayersBase(),MD,this);
	D.exec();
}