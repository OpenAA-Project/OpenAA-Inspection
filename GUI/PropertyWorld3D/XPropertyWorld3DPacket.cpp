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

#include "XPropertyWorld3DPacket.h"
#include "XGeneralFunc.h"
#include "XWorld3D.h"
#include <QFile>
#include <cstring>

namespace {

bool	SaveQImageRaw(QIODevice *f, const QImage &img)
{
	QImage conv = img.isNull() ? QImage() : img.convertToFormat(QImage::Format_RGB32);
	int32 w = conv.width();
	int32 h = conv.height();
	if(::Save(f, w) == false) return false;
	if(::Save(f, h) == false) return false;
	if(w > 0 && h > 0){
		QByteArray ba(reinterpret_cast<const char *>(conv.constBits()), conv.sizeInBytes());
		if(::Save(f, ba) == false) return false;
	}
	return true;
}

bool	LoadQImageRaw(QIODevice *f, QImage &img)
{
	int32 w = 0, h = 0;
	if(::Load(f, w) == false) return false;
	if(::Load(f, h) == false) return false;
	if(w > 0 && h > 0){
		QByteArray ba;
		if(::Load(f, ba) == false) return false;
		QImage tmp(w, h, QImage::Format_RGB32);
		if(ba.size() == tmp.sizeInBytes()){
			std::memcpy(tmp.bits(), ba.constData(), static_cast<size_t>(ba.size()));
			img = tmp;
		}
		else{
			img = QImage();
		}
	}
	else{
		img = QImage();
	}
	return true;
}

} // namespace

//======================================================================

GUICmdLoadStepFile::GUICmdLoadStepFile(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage)
:GUICmdPacketBase(Base,emitterRoot,emitterName ,typeid(this).name(),globalPage)
{
}

bool	GUICmdLoadStepFile::Load(QIODevice *f)
{
	if(::Load(f,FilePath)==false)	return false;
	if(::Load(f,FileName)==false)	return false;
	if(::Load(f,FArray)==false)		return false;
	return true;
}

bool	GUICmdLoadStepFile::Save(QIODevice *f)
{
	// Lazy-load raw bytes only when actually serializing over network to a remote page
	if(FArray.isEmpty() && !FilePath.isEmpty()){
		QFile file(FilePath);
		if(file.open(QIODevice::ReadOnly)){
			FArray = file.readAll();
		}
	}
	if(::Save(f,FilePath)==false)	return false;
	if(::Save(f,FileName)==false)	return false;
	if(::Save(f,FArray)==false)		return false;
	return true;
}

void	GUICmdLoadStepFile::Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName)
{
	GUICmdAckLoadStepFile *SendBack = GetSendBack(GUICmdAckLoadStepFile, GetLayersBase(), EmitterRoot, EmitterName, localPage);

	AlgorithmBase *BBase=GetLayersBase()->GetAlgorithmBase(/**/"Basic",/**/"World3D");
	if(BBase!=NULL){
		AlgorithmInPageRoot	*PData=BBase->GetPageData(localPage);
		if(PData!=NULL){
			CmdLoadStepFile	Cmd(this);
			Cmd.FilePath	=FilePath;
			Cmd.FileName	=FileName;
			Cmd.FArray		=FArray;
			PData->TransmitDirectly(&Cmd);

			SendBack->Success       = Cmd.Success;
			SendBack->ErrorMessage  = Cmd.ErrorMessage;
			SendBack->FaceCount     = Cmd.FaceCount;
			SendBack->TriangleCount = Cmd.TriangleCount;
			SendBack->HasBBox       = Cmd.HasBBox;
			SendBack->BBoxMinX      = Cmd.BBoxMinX;
			SendBack->BBoxMinY      = Cmd.BBoxMinY;
			SendBack->BBoxMinZ      = Cmd.BBoxMinZ;
			SendBack->BBoxMaxX      = Cmd.BBoxMaxX;
			SendBack->BBoxMaxY      = Cmd.BBoxMaxY;
			SendBack->BBoxMaxZ      = Cmd.BBoxMaxZ;
		}
		else{
			SendBack->ErrorMessage = QStringLiteral("World3D page data not found.");
		}
	}
	else{
		SendBack->ErrorMessage = QStringLiteral("World3D algorithm DLL is not loaded.");
	}

	SendBack->Send(this, GetLayersBase()->GetGlobalPageFromLocal(localPage), 0);
	CloseSendBack(SendBack);
}

//======================================================================

GUICmdAckLoadStepFile::GUICmdAckLoadStepFile(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage)
:GUICmdPacketBase(Base,emitterRoot,emitterName ,typeid(this).name(),globalPage)
{
	Success = false;
	FaceCount = 0;
	TriangleCount = 0;
	HasBBox = false;
	BBoxMinX = BBoxMinY = BBoxMinZ = 0.0;
	BBoxMaxX = BBoxMaxY = BBoxMaxZ = 0.0;
}

bool	GUICmdAckLoadStepFile::Load(QIODevice *f)
{
	if(::Load(f,Success)==false)		return false;
	if(::Load(f,ErrorMessage)==false)	return false;
	if(::Load(f,FaceCount)==false)		return false;
	if(::Load(f,TriangleCount)==false)	return false;
	if(::Load(f,HasBBox)==false)		return false;
	if(::Load(f,BBoxMinX)==false)		return false;
	if(::Load(f,BBoxMinY)==false)		return false;
	if(::Load(f,BBoxMinZ)==false)		return false;
	if(::Load(f,BBoxMaxX)==false)		return false;
	if(::Load(f,BBoxMaxY)==false)		return false;
	if(::Load(f,BBoxMaxZ)==false)		return false;
	return true;
}

bool	GUICmdAckLoadStepFile::Save(QIODevice *f)
{
	if(::Save(f,Success)==false)		return false;
	if(::Save(f,ErrorMessage)==false)	return false;
	if(::Save(f,FaceCount)==false)		return false;
	if(::Save(f,TriangleCount)==false)	return false;
	if(::Save(f,HasBBox)==false)		return false;
	if(::Save(f,BBoxMinX)==false)		return false;
	if(::Save(f,BBoxMinY)==false)		return false;
	if(::Save(f,BBoxMinZ)==false)		return false;
	if(::Save(f,BBoxMaxX)==false)		return false;
	if(::Save(f,BBoxMaxY)==false)		return false;
	if(::Save(f,BBoxMaxZ)==false)		return false;
	return true;
}

//======================================================================

GUICmdSetWorld3DViewPoint::GUICmdSetWorld3DViewPoint(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage)
:GUICmdPacketBase(Base,emitterRoot,emitterName ,typeid(this).name(),globalPage)
{
	ViewPosX = 0.0; ViewPosY = 0.0; ViewPosZ = 500.0;
	ViewDirX = 0.0; ViewDirY = 0.0; ViewDirZ = -1.0;
	ViewRoll = 0.0; ViewYaw  = 0.0; ViewPitch = 0.0;
}

bool	GUICmdSetWorld3DViewPoint::Load(QIODevice *f)
{
	if(::Load(f,ViewPosX)==false)	return false;
	if(::Load(f,ViewPosY)==false)	return false;
	if(::Load(f,ViewPosZ)==false)	return false;
	if(::Load(f,ViewDirX)==false)	return false;
	if(::Load(f,ViewDirY)==false)	return false;
	if(::Load(f,ViewDirZ)==false)	return false;
	if(::Load(f,ViewRoll)==false)	return false;
	if(::Load(f,ViewYaw)==false)	return false;
	if(::Load(f,ViewPitch)==false)	return false;
	return true;
}

bool	GUICmdSetWorld3DViewPoint::Save(QIODevice *f)
{
	if(::Save(f,ViewPosX)==false)	return false;
	if(::Save(f,ViewPosY)==false)	return false;
	if(::Save(f,ViewPosZ)==false)	return false;
	if(::Save(f,ViewDirX)==false)	return false;
	if(::Save(f,ViewDirY)==false)	return false;
	if(::Save(f,ViewDirZ)==false)	return false;
	if(::Save(f,ViewRoll)==false)	return false;
	if(::Save(f,ViewYaw)==false)	return false;
	if(::Save(f,ViewPitch)==false)	return false;
	return true;
}

void	GUICmdSetWorld3DViewPoint::Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName)
{
	AlgorithmBase *BBase=GetLayersBase()->GetAlgorithmBase(/**/"Basic",/**/"World3D");
	if(BBase!=NULL){
		CmdSetWorld3DViewPoint Cmd(this);
		Cmd.ViewPosX  = ViewPosX;
		Cmd.ViewPosY  = ViewPosY;
		Cmd.ViewPosZ  = ViewPosZ;
		Cmd.ViewDirX  = ViewDirX;
		Cmd.ViewDirY  = ViewDirY;
		Cmd.ViewDirZ  = ViewDirZ;
		Cmd.ViewRoll  = ViewRoll;
		Cmd.ViewYaw   = ViewYaw;
		Cmd.ViewPitch = ViewPitch;
		BBase->TransmitDirectly(&Cmd);
	}
}

//======================================================================

GUICmdReqWorld3DRayIntersect::GUICmdReqWorld3DRayIntersect(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage)
:GUICmdPacketBase(Base,emitterRoot,emitterName ,typeid(this).name(),globalPage)
{
	ViewPosX = 0.0; ViewPosY = 0.0; ViewPosZ = 500.0;
	ViewDirX = 0.0; ViewDirY = 0.0; ViewDirZ = -1.0;
}

bool	GUICmdReqWorld3DRayIntersect::Load(QIODevice *f)
{
	if(::Load(f,ViewPosX)==false)	return false;
	if(::Load(f,ViewPosY)==false)	return false;
	if(::Load(f,ViewPosZ)==false)	return false;
	if(::Load(f,ViewDirX)==false)	return false;
	if(::Load(f,ViewDirY)==false)	return false;
	if(::Load(f,ViewDirZ)==false)	return false;
	return true;
}

bool	GUICmdReqWorld3DRayIntersect::Save(QIODevice *f)
{
	if(::Save(f,ViewPosX)==false)	return false;
	if(::Save(f,ViewPosY)==false)	return false;
	if(::Save(f,ViewPosZ)==false)	return false;
	if(::Save(f,ViewDirX)==false)	return false;
	if(::Save(f,ViewDirY)==false)	return false;
	if(::Save(f,ViewDirZ)==false)	return false;
	return true;
}

void	GUICmdReqWorld3DRayIntersect::Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName)
{
	GUICmdAckWorld3DRayIntersect *SendBack = GetSendBack(GUICmdAckWorld3DRayIntersect, GetLayersBase(), EmitterRoot, EmitterName, localPage);

	AlgorithmBase *BBase = GetLayersBase()->GetAlgorithmBase(/**/"Basic", /**/"World3D");
	if(BBase != NULL){
		AlgorithmInPageRoot *PData = BBase->GetPageData(localPage);
		if(PData != NULL){
			CmdReqWorld3DRayIntersect Cmd(this);
			Cmd.ViewPosX = ViewPosX;
			Cmd.ViewPosY = ViewPosY;
			Cmd.ViewPosZ = ViewPosZ;
			Cmd.ViewDirX = ViewDirX;
			Cmd.ViewDirY = ViewDirY;
			Cmd.ViewDirZ = ViewDirZ;
			PData->TransmitDirectly(&Cmd);

			SendBack->Hit         = Cmd.Hit;
			SendBack->Distance    = Cmd.Distance;
			SendBack->HitX        = Cmd.HitX;
			SendBack->HitY        = Cmd.HitY;
			SendBack->HitZ        = Cmd.HitZ;
			SendBack->NormalX     = Cmd.NormalX;
			SendBack->NormalY     = Cmd.NormalY;
			SendBack->NormalZ     = Cmd.NormalZ;
			SendBack->HitFileName = Cmd.HitFileName;
		}
	}
	SendBack->Send(this, GetLayersBase()->GetGlobalPageFromLocal(localPage), 0);
	CloseSendBack(SendBack);
}

//======================================================================

GUICmdAckWorld3DRayIntersect::GUICmdAckWorld3DRayIntersect(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage)
:GUICmdPacketBase(Base,emitterRoot,emitterName ,typeid(this).name(),globalPage)
{
	Hit = false;
	Distance = 0.0;
	HitX = HitY = HitZ = 0.0;
	NormalX = NormalY = 0.0; NormalZ = 1.0;
}

bool	GUICmdAckWorld3DRayIntersect::Load(QIODevice *f)
{
	if(::Load(f,Hit)==false)			return false;
	if(::Load(f,Distance)==false)		return false;
	if(::Load(f,HitX)==false)			return false;
	if(::Load(f,HitY)==false)			return false;
	if(::Load(f,HitZ)==false)			return false;
	if(::Load(f,NormalX)==false)		return false;
	if(::Load(f,NormalY)==false)		return false;
	if(::Load(f,NormalZ)==false)		return false;
	if(::Load(f,HitFileName)==false)	return false;
	return true;
}

bool	GUICmdAckWorld3DRayIntersect::Save(QIODevice *f)
{
	if(::Save(f,Hit)==false)			return false;
	if(::Save(f,Distance)==false)		return false;
	if(::Save(f,HitX)==false)			return false;
	if(::Save(f,HitY)==false)			return false;
	if(::Save(f,HitZ)==false)			return false;
	if(::Save(f,NormalX)==false)		return false;
	if(::Save(f,NormalY)==false)		return false;
	if(::Save(f,NormalZ)==false)		return false;
	if(::Save(f,HitFileName)==false)	return false;
	return true;
}

//======================================================================

GUICmdReqWorld3DOrthoViews::GUICmdReqWorld3DOrthoViews(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage)
:GUICmdPacketBase(Base,emitterRoot,emitterName ,typeid(this).name(),globalPage)
{
	ImageWidth  = 113;
	ImageHeight = 93;
}

bool	GUICmdReqWorld3DOrthoViews::Load(QIODevice *f)
{
	if(::Load(f,ImageWidth)==false)	return false;
	if(::Load(f,ImageHeight)==false)	return false;
	return true;
}

bool	GUICmdReqWorld3DOrthoViews::Save(QIODevice *f)
{
	if(::Save(f,ImageWidth)==false)	return false;
	if(::Save(f,ImageHeight)==false)	return false;
	return true;
}

void	GUICmdReqWorld3DOrthoViews::Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName)
{
	GUICmdAckWorld3DOrthoViews *SendBack = GetSendBack(GUICmdAckWorld3DOrthoViews, GetLayersBase(), EmitterRoot, EmitterName, localPage);

	AlgorithmBase *BBase = GetLayersBase()->GetAlgorithmBase(/**/"Basic", /**/"World3D");
	if(BBase != NULL){
		AlgorithmInPageRoot *PData = BBase->GetPageData(localPage);
		if(PData != NULL){
			CmdReqWorld3DOrthoViews Cmd(this);
			Cmd.ImageWidth  = ImageWidth;
			Cmd.ImageHeight = ImageHeight;
			PData->TransmitDirectly(&Cmd);

			for(int i = 0; i < 6; i++){
				SendBack->Images[i] = Cmd.Images[i];
			}
		}
	}
	SendBack->Send(this, GetLayersBase()->GetGlobalPageFromLocal(localPage), 0);
	CloseSendBack(SendBack);
}

//======================================================================

GUICmdAckWorld3DOrthoViews::GUICmdAckWorld3DOrthoViews(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage)
:GUICmdPacketBase(Base,emitterRoot,emitterName ,typeid(this).name(),globalPage)
{
}

bool	GUICmdAckWorld3DOrthoViews::Load(QIODevice *f)
{
	for(int i = 0; i < 6; i++){
		if(LoadQImageRaw(f, Images[i]) == false) return false;
	}
	return true;
}

bool	GUICmdAckWorld3DOrthoViews::Save(QIODevice *f)
{
	for(int i = 0; i < 6; i++){
		if(SaveQImageRaw(f, Images[i]) == false) return false;
	}
	return true;
}