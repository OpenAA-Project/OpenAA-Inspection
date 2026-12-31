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

#include <QImage>
#include <QVector>
#include <QVector3D>
#include <QColor>
#include <QtGlobal>

class World3DItem;
class World3DBase;
class AlgorithmDrawAttr;

struct World3DOrthoGpuViewParam
{
	QVector3D	right;
	QVector3D	up;
	QVector3D	forward;
	double		scale;
	double		centerU;
	double		centerV;
	double		minD;
	double		maxD;
};

class World3DGpuRenderer
{
public:
	static World3DGpuRenderer &Instance(void);

	// Thread-safe deferred VBO deletion request (called from StepGpuMeshToken destructor)
	static void	QueueDeleteMesh(quint64 meshId);

	// Render perspective view of all items into pnt; returns false to trigger CPU fallback
	bool	RenderPerspective(
		QImage &pnt,
		const QVector<const World3DItem *> &items,
		const World3DBase *base,
		int movx, int movy,
		double zoomRate,
		double pageCx, double pageCy,
		AlgorithmDrawAttr *attr);

	// Render 6 orthographic thumbnails directly into outImages[6]; returns false for CPU fallback
	bool	RenderOrthoViews(
		int imgW, int imgH,
		int titleBarH,
		const QVector<const World3DItem *> &items,
		const World3DBase *base,
		const World3DOrthoGpuViewParam views[6],
		QImage outImages[6]);

	void	Shutdown(void);

private:
	World3DGpuRenderer(void);
	~World3DGpuRenderer(void);
	World3DGpuRenderer(const World3DGpuRenderer &) = delete;
	World3DGpuRenderer &operator=(const World3DGpuRenderer &) = delete;

	struct Impl;
	Impl	*m_impl;
};
