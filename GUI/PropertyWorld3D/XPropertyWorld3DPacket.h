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

#include "XGUIDLL.h"
#include "XDLLOnly.h"
#include "XGUIPacketForDLL.h"
#include "XWorld3D.h"
#include "XServiceForLayers.h"
#include "XGeneralFunc.h"
#include <QColor>
#include <QImage>

class	World3DImagePanel;

class	CmdWorld3DDrawEnd : public GUIDirectMessage
{
public:
	FlexArea	Area;
	IntList		LayerList;
	World3DImagePanel	*ImagePanelPoint;

	CmdWorld3DDrawEnd(LayersBase *base):GUIDirectMessage(base){}
	CmdWorld3DDrawEnd(GUICmdPacketBase *gbase):GUIDirectMessage(gbase){}
};

// Load STEP file command (direct local path with lazy binary transfer for remote pages)
class	GUICmdLoadStepFile : public GUICmdPacketBase
{
public:
	QString		FilePath;
	QString		FileName;
	QByteArray	FArray;

	GUICmdLoadStepFile(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage=-1);

	virtual	bool	Load(QIODevice *f);
	virtual	bool	Save(QIODevice *f);
	virtual	void	Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName);
};

// Response for STEP file loading (diagnostics and bounding box)
class	GUICmdAckLoadStepFile : public GUICmdPacketBase
{
public:
	bool	Success;
	QString	ErrorMessage;
	int32	FaceCount;
	int32	TriangleCount;
	bool	HasBBox;
	double	BBoxMinX, BBoxMinY, BBoxMinZ;
	double	BBoxMaxX, BBoxMaxY, BBoxMaxZ;

	GUICmdAckLoadStepFile(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage=-1);

	virtual	bool	Load(QIODevice *f);
	virtual	bool	Save(QIODevice *f);
	virtual	void	Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName){}
};

// Set camera eye position, direction, and Euler angles
class	GUICmdSetWorld3DViewPoint : public GUICmdPacketBase
{
public:
	double	ViewPosX, ViewPosY, ViewPosZ;
	double	ViewDirX, ViewDirY, ViewDirZ;
	double	ViewRoll, ViewYaw, ViewPitch;

	GUICmdSetWorld3DViewPoint(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage=-1);

	virtual	bool	Load(QIODevice *f);
	virtual	bool	Save(QIODevice *f);
	virtual	void	Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName);
};

// Request exact ray-surface intersection
class	GUICmdReqWorld3DRayIntersect : public GUICmdPacketBase
{
public:
	double	ViewPosX, ViewPosY, ViewPosZ;
	double	ViewDirX, ViewDirY, ViewDirZ;

	GUICmdReqWorld3DRayIntersect(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage=-1);

	virtual	bool	Load(QIODevice *f);
	virtual	bool	Save(QIODevice *f);
	virtual	void	Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName);
};

// Response for exact ray-surface intersection
class	GUICmdAckWorld3DRayIntersect : public GUICmdPacketBase
{
public:
	bool	Hit;
	double	Distance;
	double	HitX, HitY, HitZ;
	double	NormalX, NormalY, NormalZ;
	QString	HitFileName;

	GUICmdAckWorld3DRayIntersect(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage=-1);

	virtual	bool	Load(QIODevice *f);
	virtual	bool	Save(QIODevice *f);
	virtual	void	Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName){}
};

// Request 6-direction orthographic view thumbnails
class	GUICmdReqWorld3DOrthoViews : public GUICmdPacketBase
{
public:
	int32	ImageWidth;
	int32	ImageHeight;

	GUICmdReqWorld3DOrthoViews(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage=-1);

	virtual	bool	Load(QIODevice *f);
	virtual	bool	Save(QIODevice *f);
	virtual	void	Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName);
};

// Response for 6-direction orthographic view thumbnails
class	GUICmdAckWorld3DOrthoViews : public GUICmdPacketBase
{
public:
	QImage	Images[6];	// 0:Top, 1:Bottom, 2:Front, 3:Back, 4:Left, 5:Right

	GUICmdAckWorld3DOrthoViews(LayersBase *Base ,const QString &emitterRoot ,const QString &emitterName,int globalPage=-1);

	virtual	bool	Load(QIODevice *f);
	virtual	bool	Save(QIODevice *f);
	virtual	void	Receive(int32 localPage, int32 cmd ,QString &EmitterRoot,QString &EmitterName){}
};