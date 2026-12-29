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
@dll_root: List
@dll_name: ShowPartialImagingPanel
@default_zone: MAIN_LEFT
@container_type: none
@role: Displays partial image data for operator analysis of specific inspection regions.
@END_OPENAA_CATALOG */

#include "ShowPartialImagingPanelResource.h"
#include "PropertyPartialImagingFormResource.h"
#include "ShowPartialImagingPanel.h"
#include "XDLLOnly.h"
#include "XTypeDef.h"
#include "XGUIDLL.h"
#include "XPropertyPartialImagingPacket.h"

const	char	*sRoot=/**/"List";
const	char	*sName=/**/"ShowPartialImagingPanel";

DEFFUNCEX	bool	DLL_GetName(QString &Root ,QString &Name)
{
	Root=sRoot;
	Name=sName;
	return(true);
}
DEFFUNCEX	const char	*DLL_GetExplain(void)
{
	return(/**/"Show PartialImaging Panel");
}
DEFFUNCEX	void	DLL_SetLanguage(LanguagePackage &Pkg ,int LanguageCode)
{
	LangSolver.SetLanguage(Pkg,LanguageCode);
}

DEFFUNCEX	bool	DLL_Initial(LayersBase *Base)
{
	Q_INIT_RESOURCE(ServiceLib);

	//(*Base)=new GUICmdAddAreaManual				(Base,QString(sRoot),QString(sName));
	//(*Base)=new GUICmdReqItemInfo					(Base,QString(sRoot),QString(sName));
	//(*Base)=new GUICmdSendItemInfo				(Base,QString(sRoot),QString(sName));
	//(*Base)=new GUICmdReqPartialImagingInfoList	(Base,QString(sRoot),QString(sName));
	//(*Base)=new GUICmdSendPartialImagingInfoList	(Base,QString(sRoot),QString(sName));

	return true;
}
DEFFUNCEX	void	DLL_Close(void)
{
	
	Q_CLEANUP_RESOURCE(ServiceLib);
}

DEFFUNCEX	GUIFormBase	*DLL_CreateInstance(LayersBase *Base,QWidget *parent)
{
	return(new ShowPartialImagingPanel(Base,parent));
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
	return(new QIcon(QPixmap(/**/":Resources/ShowPartialImagingPanel.png")));
}

DEFFUNCEX	void	DLL_EntryAlgorithm(LayersBase *Base,RootNameListContainer &List)
{
	List.AppendList(new RootNameList(/**/"Basic",/**/"PartialImaging"));
}


//=====================================================================================================================

ShowPartialImagingPanel::ShowPartialImagingPanel(LayersBase *Base ,QWidget *parent)
	:GUIFormBase(Base,parent)
{
	PointData=NULL;
}

ShowPartialImagingPanel::~ShowPartialImagingPanel()
{
	PointData=NULL;
}

PartialImagingBase	*ShowPartialImagingPanel::GetPartialImagingBase(void)
{
	AlgorithmBase	*PBase=GetLayersBase()->GetAlgorithmBase(/**/"Basic" ,/**/"PartialImaging");
	return (PartialImagingBase *)PBase;
}
void	ShowPartialImagingPanel::BuildForShow(void)
{
}

void	ShowPartialImagingPanel::TransmitDirectly(GUIDirectMessage *packet)
{
	CmdSelectBufferInItem	*CmdSelectBufferInItemVar=dynamic_cast<CmdSelectBufferInItem *>(packet);
	if(CmdSelectBufferInItemVar!=NULL){
		PointData=CmdSelectBufferInItemVar->Point;
		Repaint();
		update();
		return;
	}
}

void ShowPartialImagingPanel::paintEvent ( QPaintEvent * event )
{
	QPainter	Pnt(this);
	QImage	Img(width(),height(),QImage::Format_RGB32);
	Img.fill(Qt::black);
	if(PointData!=NULL){
		MakeImage(Img,PointData);
	}
	Pnt.drawImage(0,0,Img);
}

void	ShowPartialImagingPanel::MakeImage(QImage &Img,WriteBufferInItem *Pointer)
{
	int	Gx=Pointer->Area.GetMinX();
	int	Gy=Pointer->Area.GetMinY();

	BYTE	*s[3];
	for(int Layer=0;Layer<Pointer->LayerNumb && Layer<3;Layer++){
		s[Layer]=Pointer->ImageData[Layer];
	}

	for(int i=0;i<Pointer->Area.GetFLineLen();i++){
		int		Y	=Pointer->Area.GetFLineAbsY(i)-Gy;
		int		Numb=Pointer->Area.GetFLineNumb(i);
		if(0<=Y && Y<Img.height()){
			QRgb	*d=(QRgb *)Img.scanLine(Y);
			int		X1	=Pointer->Area.GetFLineLeftX(i)-Gx;
			
			if(Pointer->LayerNumb==1){
				for(int n=0;n<Numb;n++){
					int	X=X1+n;
					if(0<=X && X<Img.width()){
						d[X]=qRgb(*(s[0]+n),*(s[0]+n),*(s[0]+n));
					}
				}
				s[0]+=Numb;
			}
			else if(Pointer->LayerNumb==2){
				for(int n=0;n<Numb;n++){
					int	X=X1+n;
					if(0<=X && X<Img.width()){
						d[X]=qRgb(*(s[0]+n),*(s[1]+n),*(s[1]+n));
					}
				}
				s[0]+=Numb;
				s[1]+=Numb;
			}
			else if(Pointer->LayerNumb==3){
				for(int n=0;n<Numb;n++){
					int	X=X1+n;
					if(0<=X && X<Img.width()){
						d[X]=qRgb(*(s[0]+n),*(s[1]+n),*(s[2]+n));
					}
				}
				s[0]+=Numb;
				s[1]+=Numb;
				s[2]+=Numb;
			}
		}
		else{
			for(int Layer=0;Layer<Pointer->LayerNumb && Layer<3;Layer++){
				s[Layer]+=Numb;
			}
		}
	}
}

void	ShowPartialImagingPanel::ResizeAction()
{
	Repaint();
}