/*
 * Copyright (C) 2024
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
@dll_name: PropertyTrueColorBlockForm
@default_zone: RIGHT_MIDDLE
@container_type: panel
@child_direction: vertical
@role: Property panel for True Color Block inspection parameters. Used by operators to adjust settings.
@END_OPENAA_CATALOG */

#include "TrueColorFormResource.h"
#include "PropertyTrueColorBlock.h"
#include "PropertyTrueColorBlockForm.h"
#include "XDisplayImage.h"
#include "XDisplayImagePacket.h"
#include "XGUIPacketGeneral.h"
#include "XPropertyTrueColorBlockPacket.h"

const	char	*sRoot=/**/"Button";
const	char	*sName=/**/"PropertyTrueColorBlockForm";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Show Property for True Color Block Inspection");
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	LangSolver.SetLanguage(Pkg,LanguageCode);
}
DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	//new GUICmdAddLimitedMask(QString(sRoot),QString(sName));
	Q_INIT_RESOURCE(ServiceLib);
	(*Base)=new GUICmdPickupTestList					(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdTestClear							(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdGenerateTrueColorBlocks			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqAreaHistgramInMaster			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendAreaHistgramInMaster			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendAddManualTrueColorBlock		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendModifySelectedTrueColorBlock	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqSelectedTrueColorBlockItemAttr	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendSelectedTrueColorBlockItemAttr(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqTrueColorBlockInfoList			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendTrueColorBlockInfoList		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqTrueColorBlockFromList			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckTrueColorBlockFromList			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqSetButtonMode					(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqRGBStockFromArea				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendRGBStockFromArea				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReleaseSelectImagePanel			(Base,QString(sRoot),QString(sName));
	
	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	AlgorithmBase	*BBase=Base->GetAlgorithmBase(/**/"Basic",/**/"TrueColorBlock");
	if(BBase!=NULL){
		new GUICmdSelectByLibs	(BBase, QString(sRoot), QString(sName));
	}
	return(new PropertyTrueColorBlockForm(Base,parent));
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
	return(new QIcon(QPixmap(/**/":Resources/PropertyTrueColorBlock.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"TrueColorBlock"));
}