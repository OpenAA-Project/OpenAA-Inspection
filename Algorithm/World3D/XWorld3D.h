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

#pragma once

#include "XDataInLayer.h"
#include "XDataModelPageItem.h"
#include "XAlgorithmLibrary.h"
#include <QColor>
#include <QPainter>
#include <QImage>
#include <QByteArray>
#include <QIODevice>
#include <QStringList>
#include <QVector3D>
#include <cmath>
#include <memory>
#include "XDoubleClass.h"
#include "XFlexAreaImage.h"
#include "XStepFile.h"

#define	World3DVersion	2

class	World3DItem;
class	World3DRegulation;
class	World3DInPage;
class	World3DBase;
class	World3DLibrary;

// Compute camera orthonormal basis (right, up, forward) from Yaw, Pitch, Roll (deg)
inline void	ComputeWorld3DCameraBasis(double yawDeg, double pitchDeg, double rollDeg,
									  QVector3D &outRight, QVector3D &outUp, QVector3D &outForward)
{
	const double deg2rad = 3.14159265358979323846 / 180.0;
	const double y = yawDeg   * deg2rad;
	const double p = pitchDeg * deg2rad;
	const double r = rollDeg  * deg2rad;

	const double cy = std::cos(y), sy = std::sin(y);
	const double cp = std::cos(p), sp = std::sin(p);
	const double cr = std::cos(r), sr = std::sin(r);

	QVector3D r0(static_cast<float>(cy), 0.0f, static_cast<float>(sy));
	QVector3D u0(static_cast<float>(-sy * sp), static_cast<float>(cp), static_cast<float>(cy * sp));
	QVector3D f0(static_cast<float>(sy * cp), static_cast<float>(sp), static_cast<float>(-cy * cp));

	outRight   = (r0 * static_cast<float>(cr) + u0 * static_cast<float>(sr)).normalized();
	outUp      = (-r0 * static_cast<float>(sr) + u0 * static_cast<float>(cr)).normalized();
	outForward = f0.normalized();
}

// Compute Yaw and Pitch (deg) from a view direction vector
inline void	ComputeWorld3DYawPitchFromDir(double dx, double dy, double dz,
										  double &outYawDeg, double &outPitchDeg)
{
	const double len = std::sqrt(dx * dx + dy * dy + dz * dz);
	if(len < 1e-12){
		outYawDeg   = 0.0;
		outPitchDeg = 0.0;
		return;
	}
	const double rad2deg = 180.0 / 3.14159265358979323846;
	const double nx = dx / len;
	const double ny = qBound(-1.0, dy / len, 1.0);
	const double nz = dz / len;
	outPitchDeg = std::asin(ny) * rad2deg;
	outYawDeg   = std::atan2(nx, -nz) * rad2deg;
}

//==========================================================================================

class	World3DDrawAttr : public AlgorithmDrawAttr , public ServiceForLayers
{
public:
	World3DDrawAttr(LayersBase *Base):ServiceForLayers(Base){}
	World3DDrawAttr(LayersBase *Base,QColor ncol,QColor scol ,QColor acol);
	World3DDrawAttr(LayersBase *Base
				, QColor ncol ,int ntranparentLevel
				, QColor scol ,int stranparentLevel
				, QColor acol ,int atranparentLevel);

	World3DDrawAttr	&operator=(World3DDrawAttr &src);
	virtual	bool	Save(QIODevice *f);
	virtual	bool	Load(QIODevice *f);
};

inline	World3DDrawAttr::World3DDrawAttr(LayersBase *Base
				, QColor ncol ,int ntranparentLevel
				, QColor scol ,int stranparentLevel
				, QColor acol ,int atranparentLevel)
:AlgorithmDrawAttr(ncol ,ntranparentLevel
				, scol ,stranparentLevel
				, acol ,atranparentLevel),ServiceForLayers(Base)
{
}

inline	World3DDrawAttr	&World3DDrawAttr::operator=(World3DDrawAttr &src)
{
	AlgorithmDrawAttr::operator=(*((AlgorithmDrawAttr *)&src));
	return *this;
}

inline	bool	World3DDrawAttr::Save(QIODevice *f)
{
	if(AlgorithmDrawAttr::Save(f)==false)
		return false;
	return true;
}

inline	bool	World3DDrawAttr::Load(QIODevice *f)
{
	if(AlgorithmDrawAttr::Load(f)==false)
		return false;
	return true;
}

//========================================================================================

class	World3DThreshold : public AlgorithmThreshold
{
public:
	World3DThreshold(World3DItem *parent);

	virtual	void	CopyFrom(const AlgorithmThreshold &src)	override;
	virtual	bool	IsEqual(const AlgorithmThreshold &src)	const override;
	virtual	bool	Save(QIODevice *f)					override;
	virtual	bool	Load(QIODevice *f)					override;
	virtual	int		GetSize(void)	const override	{	return sizeof(this);	}
};

class	World3DItem : public AlgorithmItemPITemplate<World3DInPage,World3DBase>
{
public:
	StepFileStructure	StepData;

private:
	// Cached ray intersection result to avoid re-running B-Rep raycast during zoom/pan
	mutable bool				m_hitCacheValid;
	mutable double				m_hitCacheEye[3];
	mutable double				m_hitCacheDir[3];
	mutable StepRayHitResult	m_hitCacheResult;

public:
	World3DItem(void);
	virtual	~World3DItem(void);
	virtual	AlgorithmItemRoot	*Clone(void)	override;
	virtual	bool		Save(QIODevice *f)					override;
	virtual	bool		Load(QIODevice *f,LayersBase *LBase)override;
	const	World3DThreshold	*GetThresholdR(LayersBase *base=NULL){	return (const World3DThreshold *)GetThresholdBaseReadable(base);	}
	World3DThreshold			*GetThresholdW(LayersBase *base=NULL){	return (World3DThreshold *)GetThresholdBaseWritable(base);			}
	virtual	AlgorithmThreshold	*CreateThresholdInstance(void)	override{	return new World3DThreshold(this);	}

	virtual	void	Draw(QImage &pnt, int movx ,int movy ,double ZoomRate ,AlgorithmDrawAttr *Attr)	override;
	virtual	void	DrawResultItem(ResultInItemRoot *Res,QImage &IData ,QPainter &PData ,int MovX ,int MovY ,double ZoomRate,bool OnlyNG)	override;
	virtual	void	SetRefereneFrom(AlgorithmItemRoot *src,int OffsetX ,int OffsetY)	override;

	virtual	World3DItem &operator=(const AlgorithmItemRoot &src) override;
	void	CopyThreshold(World3DItem &src);
	void	CopyThresholdOnly(World3DItem &src);
	void	CopyArea(World3DItem &src);
	virtual	void	SetIndependentItemData(int32 Command,int32 LocalPage,int32 Layer,AlgorithmItemRoot *Data,IntList &EdittedMemberID,QByteArray &Something,QByteArray &AckData)	override;
	virtual	void	MakeIndependentItems(AlgorithmItemIndependent *AInd,int LocalX ,int LocalY)	override;
	virtual	void	TransmitDirectly(GUIDirectMessage *packet)	override;

	virtual	ExeResult	ExecuteInitialAfterEdit	(int ExeID ,int ThreadNo,ResultInItemRoot *Res,ExecuteInitialAfterEditInfo &EInfo)	override;
	virtual	ExeResult	ExecuteProcessing		(int ExeID ,int ThreadNo,ResultInItemRoot *Res)	override;

	void	InvalidateHitCache(void) const { m_hitCacheValid = false; }

	bool	IntersectRay(double viewPosX, double viewPosY, double viewPosZ,
						 double viewDirX, double viewDirY, double viewDirZ,
						 StepRayHitResult &outResult) const;

	bool	IntersectRayCached(double viewPosX, double viewPosY, double viewPosZ,
							   double viewDirX, double viewDirY, double viewDirZ,
							   StepRayHitResult &outResult) const;
};

//========================================================================================

class   World3DInPage : public AlgorithmInPagePITemplate<World3DItem,World3DBase>
{
public:
	World3DInPage(AlgorithmBase *parent);
	~World3DInPage(void);

	virtual	AlgorithmItemRoot	*CreateItem(int ItemClassType)	override;

	virtual	void	TransmitDirectly(GUIDirectMessage *packet)	override;
	virtual	ExeResult	ExecuteStartByInspection(int ExeID ,ResultInPageRoot *Res)	override;
	virtual	ExeResult	ExecuteInitialAfterEdit	(int ExeID ,ResultInPageRoot *Res,ExecuteInitialAfterEditInfo &EInfo)	override;
	virtual	ExeResult	ExecuteProcessing		(int ExeID ,ResultInPageRoot *Res)	override;

	virtual	void	Draw(QImage &pnt, IntList &LayerList ,int movx ,int movy ,double ZoomRate ,AlgorithmDrawAttr *Attr)	override;

	// Exact nearest ray intersection across all World3DItems in this page
	bool	IntersectRayNearest(double viewPosX, double viewPosY, double viewPosZ,
								double viewDirX, double viewDirY, double viewDirZ,
								StepRayHitResult &outResult);

	// Parallel 6-direction orthographic view rendering (0:Top, 1:Bottom, 2:Front, 3:Back, 4:Left, 5:Right)
	void	RenderOrthoViews(int imgW, int imgH, QImage outImages[6]);

	void	UndoSetIndependentItemDataCommand(QIODevice *f);
	void	UndoAppendManualItem(QIODevice *f);
	void	UndoSetIndependentItemNameDataCommand(QIODevice *f);
};

class	World3DBase : public AlgorithmBase
{
public:
	QColor	ColorArea;
	QColor	ColorSelected;
	QColor	ColorActive;
	double	PickupLineVar;
	double	AffinParam[6];
	double	MinAvrage;

	// Camera eye position, direction, Euler angles (deg), and projection focal length
	double	ViewPosX;
	double	ViewPosY;
	double	ViewPosZ;
	double	ViewDirX;
	double	ViewDirY;
	double	ViewDirZ;
	double	ViewRoll;
	double	ViewYaw;
	double	ViewPitch;
	double	FocalLength;

	// Last parsed STEP cache to avoid redundant parsing across multiple local pages
	QString									LastLoadedKey;
	std::shared_ptr<StepFileStructure>		LastLoadedStep;

	World3DBase(LayersBase *Base);

	virtual	AlgorithmInPagePI	*NewChild(AlgorithmBase *parent)	override;
	virtual	AlgorithmDrawAttr	*CreateDrawAttr(void)				override;
	virtual	void	TransmitDirectly(GUIDirectMessage *packet)		override;
	virtual	QString	GetDataText(void)			override{	return QString("World3D");					}
	virtual	QString	GetDefaultFileName(void)	override{	return QString("ConfigWorld3D.dat");		}

	virtual	bool	GeneralDataRelease(int32 Command,void *data)			override;
	virtual	void	*GeneralDataCreate(int32 Command ,void *reqData)		override;
	virtual	bool	GeneralDataLoad(QIODevice *f,int32 Command,void *data)	override;
	virtual	bool	GeneralDataSave(QIODevice *f,int32 Command,void *data)	override;
	virtual	bool	GeneralDataReply(int32 Command,void *data)				override;
};

//=================================================================================================
#define	SetIndependentItemDataCommand_OnlyOne	1
#define	SetIndependentItemDataCommand_All		2
#define	World3DHistogramListReqCommand			3
#define	World3DHistogramListSendCommand			4
#define	World3DReqThresholdReqCommand			5
#define	World3DReqThresholdSendCommand			6
#define	World3DReqTryThresholdCommand			7
#define	World3DSendTryThresholdCommand			8
#define	World3DReqChangeShiftCommand			9
#define	SetIndependentItemNameDataCommand_All	10
//==================================================================================

class	CmdGetWorld3DLibraryListPacket : public GUIDirectMessage
{
public:
	int			LibFolderID;
	AlgorithmLibraryListContainer	AList;
	CmdGetWorld3DLibraryListPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdGetWorld3DLibraryListPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdGetWorld3DLibraryNamePacket : public GUIDirectMessage
{
public:
	AlgorithmLibraryListContainer	AList;
	CmdGetWorld3DLibraryNamePacket(LayersBase *base):GUIDirectMessage(base){}
	CmdGetWorld3DLibraryNamePacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdCreateTempWorld3DLibraryPacket : public GUIDirectMessage
{
public:
	AlgorithmLibraryLevelContainer	*Point;
	CmdCreateTempWorld3DLibraryPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdCreateTempWorld3DLibraryPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdClearWorld3DLibraryPacket: public GUIDirectMessage
{
public:
	AlgorithmLibraryLevelContainer	*Point;
	CmdClearWorld3DLibraryPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdClearWorld3DLibraryPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdInsertWorld3DLibraryPacket : public GUIDirectMessage
{
public:
	AlgorithmLibraryLevelContainer	*Point;
	CmdInsertWorld3DLibraryPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdInsertWorld3DLibraryPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdUpdateWorld3DLibraryPacket : public GUIDirectMessage
{
public:
	AlgorithmLibraryLevelContainer	*Point;
	CmdUpdateWorld3DLibraryPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdUpdateWorld3DLibraryPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdLoadWorld3DLibraryPacket : public GUIDirectMessage
{
public:
	AlgorithmLibraryLevelContainer	*Point;
	bool				Success;
	CmdLoadWorld3DLibraryPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdLoadWorld3DLibraryPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdDeleteWorld3DLibraryPacket : public GUIDirectMessage
{
public:
	AlgorithmLibraryLevelContainer	*Point;
	CmdDeleteWorld3DLibraryPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdDeleteWorld3DLibraryPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdCreateTempWorld3DItemPacket : public GUIDirectMessage
{
public:
	World3DItem	*Point;
	CmdCreateTempWorld3DItemPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdCreateTempWorld3DItemPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdCreateByteArrayFromWorld3DItemPacket : public GUIDirectMessage
{
public:
	World3DItem	*Point;
	QByteArray	Buff;
	CmdCreateByteArrayFromWorld3DItemPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdCreateByteArrayFromWorld3DItemPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdAddWorld3DItemPacket : public GUIDirectMessage
{
public:
	FlexArea	Area;
	QString		ItemName;
	int			LibID;

	CmdAddWorld3DItemPacket(LayersBase *base):GUIDirectMessage(base){}
	CmdAddWorld3DItemPacket(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdLoadWorld3DItemPacketFromByteArray : public GUIDirectMessage
{
public:
	World3DItem	*BItemPoint;
	QByteArray	Buff;
	CmdLoadWorld3DItemPacketFromByteArray(LayersBase *base):GUIDirectMessage(base){}
	CmdLoadWorld3DItemPacketFromByteArray(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdWorld3DResultInItem : public GUIDirectMessage
{
public:
	double	Radian;
	int		XoomSize;
	int		ResultIndex;
	CmdWorld3DResultInItem(LayersBase *base):GUIDirectMessage(base){}
	CmdWorld3DResultInItem(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

class	CmdLoadStepFile : public GUIDirectMessage
{
public:
	QString		FilePath;		// Direct local file path (used when accessible)
	QString		FileName;		// Display name
	QByteArray	FArray;			// Fallback payload for remote pages

	// Output diagnostics and model bounds
	bool		Success;
	QString		ErrorMessage;
	int32		FaceCount;
	int32		TriangleCount;
	bool		HasBBox;
	double		BBoxMinX, BBoxMinY, BBoxMinZ;
	double		BBoxMaxX, BBoxMaxY, BBoxMaxZ;

	CmdLoadStepFile(LayersBase *base)
		:GUIDirectMessage(base),Success(false),FaceCount(0),TriangleCount(0),HasBBox(false)
		,BBoxMinX(0),BBoxMinY(0),BBoxMinZ(0),BBoxMaxX(0),BBoxMaxY(0),BBoxMaxZ(0){}
	CmdLoadStepFile(GUICmdPacketBase *gbase)
		:GUIDirectMessage(gbase),Success(false),FaceCount(0),TriangleCount(0),HasBBox(false)
		,BBoxMinX(0),BBoxMinY(0),BBoxMinZ(0),BBoxMaxX(0),BBoxMaxY(0),BBoxMaxZ(0){}
};

class	CmdSetWorld3DViewPoint : public GUIDirectMessage
{
public:
	double	ViewPosX, ViewPosY, ViewPosZ;
	double	ViewDirX, ViewDirY, ViewDirZ;
	double	ViewRoll, ViewYaw, ViewPitch;

	CmdSetWorld3DViewPoint(LayersBase *base)
		:GUIDirectMessage(base)
		,ViewPosX(0),ViewPosY(0),ViewPosZ(500)
		,ViewDirX(0),ViewDirY(0),ViewDirZ(-1)
		,ViewRoll(0),ViewYaw(0),ViewPitch(0){}
	CmdSetWorld3DViewPoint(GUICmdPacketBase *gbase)
		:GUIDirectMessage(gbase)
		,ViewPosX(0),ViewPosY(0),ViewPosZ(500)
		,ViewDirX(0),ViewDirY(0),ViewDirZ(-1)
		,ViewRoll(0),ViewYaw(0),ViewPitch(0){}
};

class	CmdReqWorld3DRayIntersect : public GUIDirectMessage
{
public:
	double	ViewPosX, ViewPosY, ViewPosZ;
	double	ViewDirX, ViewDirY, ViewDirZ;

	bool	Hit;
	double	Distance;
	double	HitX, HitY, HitZ;
	double	NormalX, NormalY, NormalZ;
	QString	HitFileName;

	CmdReqWorld3DRayIntersect(LayersBase *base)
		:GUIDirectMessage(base),ViewPosX(0),ViewPosY(0),ViewPosZ(500),ViewDirX(0),ViewDirY(0),ViewDirZ(-1)
		,Hit(false),Distance(0),HitX(0),HitY(0),HitZ(0),NormalX(0),NormalY(0),NormalZ(1){}
	CmdReqWorld3DRayIntersect(GUICmdPacketBase *gbase)
		:GUIDirectMessage(gbase),ViewPosX(0),ViewPosY(0),ViewPosZ(500),ViewDirX(0),ViewDirY(0),ViewDirZ(-1)
		,Hit(false),Distance(0),HitX(0),HitY(0),HitZ(0),NormalX(0),NormalY(0),NormalZ(1){}
};

class	CmdReqWorld3DOrthoViews : public GUIDirectMessage
{
public:
	int		ImageWidth;
	int		ImageHeight;
	QImage	Images[6];	// 0:Top, 1:Bottom, 2:Front, 3:Back, 4:Left, 5:Right

	CmdReqWorld3DOrthoViews(LayersBase *base)
		:GUIDirectMessage(base),ImageWidth(113),ImageHeight(93){}
	CmdReqWorld3DOrthoViews(GUICmdPacketBase *gbase)
		:GUIDirectMessage(gbase),ImageWidth(113),ImageHeight(93){}
};