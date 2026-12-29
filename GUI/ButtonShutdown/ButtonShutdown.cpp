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
@dll_name: Shutdown
@default_zone: TOP_BAR
@container_type: none
@properties: Msg:QString, RebootMode:bool
@role: Operator shutdown button triggering system termination with optional reboot mode.
@END_OPENAA_CATALOG */

#include "ButtonShutdownResource.h"
#include <time.h>
#include "ButtonShutdown.h"
#include <QFile>
#include <QFileDialog>
#include <QMessageBox>
#include "XGeneralFunc.h"
#include "XForWindows.h"
#include "XEntryPoint.h"

const	char	*sRoot=/**/"Button";
const	char	*sName=/**/"Shutdown";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Button Shutdown");
}
DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	//LangSolver.SetLanguage(Pkg,LanguageCode);
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);
	(*Base)=new GUICmdShutDown(Base ,sRoot,sName);
	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	return(new ButtonShutdown(Base,parent));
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
	Data[0].VariableNameWithRoute=/**/"Msg";
	Data[0].Pointer				 =&((ButtonShutdown *)Instance)->Msg;
	Data[0].Translatable		 =true;
	Data[1].Type				 =/**/"bool";
	Data[1].VariableNameWithRoute=/**/"RebootMode";
	Data[1].Pointer				 =&((ButtonShutdown *)Instance)->RebootMode;

	return(2);
}

DEFFUNCEX	QIcon	*DLL_GetIcon(void)
{
	return(new QIcon(QPixmap(/**/":Resources/ButtonShutdown.png")));
}

//=========================================================================================================

ButtonShutdown::ButtonShutdown(LayersBase *Base ,QWidget *parent)
:GUIFormBase(Base,parent)
{
	Button.setParent(this);
	Button.move(0,0);
	Msg=/**/"Shutdown";
	setObjectName(/**/"ButtonShutdown");
	RebootMode=false;
	resize(60,25);
	connect(&Button,SIGNAL(clicked(bool)), this ,SLOT(SlotClicked(bool)));
	connect(this,SIGNAL(SignalResize()), this ,SLOT(ResizeAction()));
}


void	ButtonShutdown::Prepare(void)
{
	Button.setText(Msg);
	ResizeAction();
}
void	ButtonShutdown::ResizeAction()
{
	Button.resize(width(),height());
}

void ButtonShutdown::SlotClicked (bool checked)
{
	static	bool	ReEntrant=false;

	if(ReEntrant==true){
		return;
	}
	ReEntrant=true;

	for(int page=0;page<GetPageNumb();page++){
		GUICmdShutDown	RCmd(GetLayersBase(),sRoot,sName,page);
		RCmd.Send(NULL,page,0);
	}
	if(GetLayersBase()->GetEntryPoint()->IsMasterPC()==true){
		for(DWORD t=time(NULL);time(NULL)-t<3;){
			QCoreApplication::processEvents ();
		}
		MtShutdownSelfPC( true, RebootMode);
	}
	ReEntrant=false;
}

GUICmdShutDown::GUICmdShutDown(LayersBase *Base ,const QString &EmitterRoot,const QString &EmitterName ,int globalPage)
:GUICmdPacketBase(Base,EmitterRoot,EmitterName ,typeid(this).name(),globalPage)
{
}

bool	GUICmdShutDown::Load(QIODevice *f)
{
	if(::Load(f,RebootMode)==false){
		return false;
	}
	return true;
}
bool	GUICmdShutDown::Save(QIODevice *f)
{
	if(::Save(f,RebootMode)==false){
		return false;
	}
	return true;
}

void	GUICmdShutDown::Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName)
{
	MtShutdownSelfPC( true, RebootMode);
}
