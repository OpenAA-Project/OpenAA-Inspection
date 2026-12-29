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
@dll_name: PropertyRaster
@default_zone: BOTTOM_BAR
@container_type: none
@role: Checkable operator toggle button that controls a sequence register bit with optional shortcut key.
@END_OPENAA_CATALOG */

#include "PropertyRasterResource.h"
#include "PropertyRaster.h"
#include "PropertyRasterForm.h"
#include "XGUIRasterPacket.h"
#include "XDisplayImage.h"
#include "XMacroFunction.h"

const	char	*sRoot=/**/"Button";
const	char	*sName=/**/"PropertyRaster";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Show Property for Raster");
}

DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	LangSolver.SetLanguage(Pkg,LanguageCode);
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);

	(*Base)=new GUICmdRasterDrawMode				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdMsgRasterSelectAll			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterDraw					(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdMsgRasterExtendWithCenter		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdMsgRasterRotateWithCenter		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdMsgRasterSlopeXWithCenter		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdMsgRasterSlopeYWithCenter		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdMsgRasterPaste				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterDrawArea				(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdRasterExec3PointAlignment		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterExecAddAlignmentPoint	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqRasterCenterize			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendRasterCenterize			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSendImagePointXY				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterSetAlignmentPoint		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterSendShowingLayerInfo	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdMakeImage						(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdMakeBitImage					(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAlgoPipeOut					(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqSaveConstruct				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqLoadConstruct				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqRasterInfo					(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckRasterInfo					(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSelectItemsRaster				(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdLoadRaster				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdDeliverRasterToOtherPhases(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckLoadRaster				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdTransferInfo				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqRasterArea				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckRasterArea				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdClearRaster				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterMove				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterRotate				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterZoom				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterShear				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterMirror				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterCenterize			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterCenterizeOnly		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSetDrawAttr				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdChangeCurrentPhase		(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdDrawAllSelected			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSelectLine				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRemoveLine				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSwapNext					(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdDuplicateLine				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckDuplicateLine			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterPickupByColor		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdRasterPickupByColorArea	(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdReqRasterElements			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckRasterElements			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqRasterElementData		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckRasterElementData		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSetRasterElementData		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqRefreshLines			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckRefreshLines			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUIRasterCmdDelMaskByCAD		(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdReqPickRasterColor		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckPickRasterColor		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSetPickupArea				(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdReqPickRasterColorProfile	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqRasterColorProfiles	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckRasterColorProfiles	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSetRasterColorProfiles	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdConvertColorProfiles		(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdAddMaskArea				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdDelMaskArea				(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqEnumMaskArea			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckEnumMaskArea			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSetPDFWithSelfTransform	(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdReqRasterTransformInfo	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckRasterTransformInfo	(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSetRasterTransformInfo	(Base,QString(sRoot),QString(sName));

	(*Base)=new GUICmdReqRasterProfileValue		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdAckRasterProfileValue		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdReqMakeProfileByImage		(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdSetColorProfile			(Base,QString(sRoot),QString(sName));
	(*Base)=new GUICmdMakeImageInMask			(Base,QString(sRoot),QString(sName));

	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	return(new PropertyRasterForm(Base,parent));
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
	return(new QIcon(QPixmap(/**/":Resources/PropertyRaster.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"Raster"));
}

static bool	MacroLoadPDF(GUIFormBase *Instance ,QStringList &Args);
static bool	MacroRotateRaster(GUIFormBase *Instance ,QStringList &Args);
static bool	MacroZoomRaster(GUIFormBase *Instance ,QStringList &Args);
static bool	MacroShiftRaster(GUIFormBase *Instance ,QStringList &Args);
static bool	MacroCopyToMaster(GUIFormBase *Instance ,QStringList &Args);


DEFFUNCEX	int32	DLL_RegistMacroFunction(ExportFuncForMacro Functions[],int MaxBuffer)
{
	int32	ret=0;

	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"LoadPDF";
		Functions[ret].ArgName.append(/**/"PDF file name");
		Functions[ret].Explain.append(/**/"LoadPDF");
		Functions[ret].DLL_ExcuteMacro	=MacroLoadPDF;
		ret++;
	}
	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"RotateRaster";
		Functions[ret].ArgName.append(/**/"RotationDegree");
		Functions[ret].Explain.append(/**/"Rotate raster");
		Functions[ret].DLL_ExcuteMacro	=MacroRotateRaster;
		ret++;
	}
	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"ZoomRaster";
		Functions[ret].ArgName.append(/**/"ZoomX");
		Functions[ret].ArgName.append(/**/"ZoomY");
		Functions[ret].Explain.append(/**/"Zoom raster");
		Functions[ret].DLL_ExcuteMacro	=MacroZoomRaster;
		ret++;
	}
	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"ShiftRaster";
		Functions[ret].ArgName.append(/**/"ShiftX");
		Functions[ret].ArgName.append(/**/"ShiftY");
		Functions[ret].Explain.append(/**/"Shift raster");
		Functions[ret].DLL_ExcuteMacro	=MacroShiftRaster;
		ret++;
	}
	if(MaxBuffer>ret){
		Functions[ret].FuncName	=/**/"CopyToMaster";
		Functions[ret].Explain.append(/**/"Copy to master image");
		Functions[ret].DLL_ExcuteMacro	=MacroCopyToMaster;
		ret++;
	}

	return ret;
}



static bool	MacroLoadPDF(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyRasterForm	*V=dynamic_cast<PropertyRasterForm *>(Instance);
	if(V==NULL){
		return false;
	}
	if(Args.count()>=1){
		QString	FileName=Args[0];
		V->LoadPDF(FileName);
	}
	return true;
}

static bool	MacroRotateRaster(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyRasterForm	*V=dynamic_cast<PropertyRasterForm *>(Instance);
	if(V==NULL){
		return false;
	}
	if(Args.count()>=1){
		bool	ok;
		double	RotationDegree=Args[0].toDouble(&ok);
		if(ok==false){
			return false;
		}
		V->CommandRotateItems(RotationDegree);
	}
	return true;
}

static bool	MacroZoomRaster(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyRasterForm	*V=dynamic_cast<PropertyRasterForm *>(Instance);
	if(V==NULL){
		return false;
	}
	if(Args.count()>=2){
		bool	ok;
		double	Zx=Args[0].toDouble(&ok);
		if(ok==false){
			return false;
		}
		double	Zy=Args[1].toDouble(&ok);
		if(ok==false){
			return false;
		}
		V->CommandZoomItems(Zx,Zy);
	}
	return true;
}

static bool	MacroShiftRaster(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyRasterForm	*V=dynamic_cast<PropertyRasterForm *>(Instance);
	if(V==NULL){
		return false;
	}
	if(Args.count()>=2){
		bool	ok;
		int	Dx=Args[0].toInt(&ok);
		if(ok==false){
			return false;
		}
		int	Dy=Args[1].toInt(&ok);
		if(ok==false){
			return false;
		}
		V->CommandMoveItems(Dx,Dy);
	}
	return true;
}

static bool	MacroCopyToMaster(GUIFormBase *Instance ,QStringList &Args)
{
	PropertyRasterForm	*V=dynamic_cast<PropertyRasterForm *>(Instance);
	if(V==NULL){
		return false;
	}
	V->CommandMakeImageToMaster();
	return true;
}