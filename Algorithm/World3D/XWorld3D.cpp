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

#include "XWorld3D.h"
#include "XWorld3DFastAlloc.h"
#include "XWorld3DGpuRenderer.h"
#include "XDLLOnly.h"
#include "swap.h"
#include "XPointer.h"
#include "XDisplayBitImage.h"
#include "XImageProcess.h"
#include <omp.h>
#include "XDisplaySimPanel.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>
#include <QFile>
#include <QFileInfo>
#include <QPolygonF>
#include <QFont>

extern	const	char	*sRoot;
extern	const	char	*sName;

// Shared GPU-first (with CPU fallback) perspective rasterizer implemented in XWorld3DItem.cpp
extern void	World3DRasterizePerspectiveItems(
	QImage &pnt,
	const QVector<const World3DItem *> &items,
	const World3DBase *base,
	int movx, int movy,
	double zoomRate,
	double pageCx, double pageCy,
	AlgorithmDrawAttr *attr);

namespace {

inline QRgb	BlendAlphaRgb(QRgb dst, QRgb src)
{
	const int sa = qAlpha(src);
	if(sa >= 255){
		return src;
	}
	if(sa <= 0){
		return dst;
	}
	const int invA = 255 - sa;
	const int r = (qRed(src)   * sa + qRed(dst)   * invA) >> 8;
	const int g = (qGreen(src) * sa + qGreen(dst) * invA) >> 8;
	const int b = (qBlue(src)  * sa + qBlue(dst)  * invA) >> 8;
	return qRgba(r, g, b, 255);
}

inline QRgb	ShadeColorRgb(QRgb srcRgb, float shade)
{
	const int r = qBound(0, static_cast<int>(qRed(srcRgb)   * shade), 255);
	const int g = qBound(0, static_cast<int>(qGreen(srcRgb) * shade), 255);
	const int b = qBound(0, static_cast<int>(qBlue(srcRgb)  * shade), 255);
	return qRgba(r, g, b, qAlpha(srcRgb));
}

// CPU fallback Z-buffer triangle rasterizer for orthographic thumbnail views
void	RasterizeOrthoTriangleCpu(
	uchar *imgBits,
	qsizetype imgStride,
	float *zbuf,
	int w, int h,
	int clipTop,
	float x0, float y0, float d0,
	float x1, float y1, float d1,
	float x2, float y2, float d2,
	QRgb color)
{
	float minXf = (std::min)(x0, (std::min)(x1, x2));
	float maxXf = (std::max)(x0, (std::max)(x1, x2));
	float minYf = (std::min)(y0, (std::min)(y1, y2));
	float maxYf = (std::max)(y0, (std::max)(y1, y2));

	if(maxXf < 0.0f || minXf >= static_cast<float>(w) || maxYf < static_cast<float>(clipTop) || minYf >= static_cast<float>(h)){
		return;
	}

	int minX = (std::max)(0, static_cast<int>(std::floor(minXf)));
	int maxX = (std::min)(w - 1, static_cast<int>(std::ceil(maxXf)));
	int minY = (std::max)(clipTop, static_cast<int>(std::floor(minYf)));
	int maxY = (std::min)(h - 1, static_cast<int>(std::ceil(maxYf)));

	if(minX == maxX && minY == maxY){
		const float d = (d0 + d1 + d2) * (1.0f / 3.0f);
		const int idx = minY * w + minX;
		if(d < zbuf[idx]){
			zbuf[idx] = d;
			QRgb *row = reinterpret_cast<QRgb *>(imgBits + static_cast<qsizetype>(minY) * imgStride);
			row[minX] = BlendAlphaRgb(row[minX], color);
		}
		return;
	}

	float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
	if(std::fabs(area) < 1e-4f){
		return;
	}
	if(area < 0.0f){
		std::swap(x1, x2);
		std::swap(y1, y2);
		std::swap(d1, d2);
		area = -area;
	}
	const float invArea = 1.0f / area;

	const float a01 = y0 - y1, b01 = x1 - x0;
	const float a12 = y1 - y2, b12 = x2 - x1;
	const float a20 = y2 - y0, b20 = x0 - x2;

	const float startX = static_cast<float>(minX) + 0.5f;
	const float startY = static_cast<float>(minY) + 0.5f;

	float w0Row = (x2 - x1) * (startY - y1) - (y2 - y1) * (startX - x1);
	float w1Row = (x0 - x2) * (startY - y2) - (y0 - y2) * (startX - x2);
	float w2Row = (x1 - x0) * (startY - y0) - (y1 - y0) * (startX - x0);

	for(int y = minY; y <= maxY; y++){
		float w0 = w0Row;
		float w1 = w1Row;
		float w2 = w2Row;
		QRgb  *row  = reinterpret_cast<QRgb *>(imgBits + static_cast<qsizetype>(y) * imgStride);
		float *zRow = zbuf + y * w;

		for(int x = minX; x <= maxX; x++){
			if(w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f){
				const float d = (w0 * d0 + w1 * d1 + w2 * d2) * invArea;
				if(d < zRow[x]){
					zRow[x] = d;
					row[x]  = BlendAlphaRgb(row[x], color);
				}
			}
			w0 += a12;
			w1 += a20;
			w2 += a01;
		}
		w0Row += b12;
		w1Row += b20;
		w2Row += b01;
	}
}

} // namespace

//===========================================================================================

World3DInPage::World3DInPage(AlgorithmBase *parent)
	:AlgorithmInPagePITemplate<World3DItem,World3DBase>(parent)
{
}

World3DInPage::~World3DInPage(void)
{
}

AlgorithmItemRoot	*World3DInPage::CreateItem(int ItemClassType)
{
	return new World3DItem();
}

bool	World3DInPage::IntersectRayNearest(
	double viewPosX, double viewPosY, double viewPosZ,
	double viewDirX, double viewDirY, double viewDirZ,
	StepRayHitResult &outResult)
{
	outResult = StepRayHitResult();
	bool found = false;

	for(AlgorithmItemPI *a = GetFirstData(); a != NULL; a = a->GetNext()){
		World3DItem *item = dynamic_cast<World3DItem *>(a);
		if(item == NULL){
			continue;
		}
		StepRayHitResult tmp;
		if(item->IntersectRayCached(viewPosX, viewPosY, viewPosZ, viewDirX, viewDirY, viewDirZ, tmp) == true){
			if(!found || tmp.Distance < outResult.Distance){
				outResult = tmp;
				found = true;
			}
		}
	}
	return found;
}

void	World3DInPage::RenderOrthoViews(int imgW, int imgH, QImage outImages[6])
{
	if(imgW < 32) imgW = 32;
	if(imgH < 32) imgH = 32;

	World3DBase *Base = tGetParentBase();
	if(Base == NULL){
		return;
	}

	const QVector3D eye(
		static_cast<float>(Base->ViewPosX),
		static_cast<float>(Base->ViewPosY),
		static_cast<float>(Base->ViewPosZ));

	QVector3D camRight, camUp, camForward;
	ComputeWorld3DCameraBasis(Base->ViewYaw, Base->ViewPitch, Base->ViewRoll, camRight, camUp, camForward);

	QVector<const World3DItem *> items;
	bool hasShape = false;
	QVector3D shapeMin(0, 0, 0), shapeMax(0, 0, 0);

	for(AlgorithmItemPI *a = GetFirstData(); a != NULL; a = a->GetNext()){
		World3DItem *item = dynamic_cast<World3DItem *>(a);
		if(item == NULL || item->StepData.Triangles.isEmpty()){
			continue;
		}
		items.append(item);
		if(item->StepData.HasBBox){
			if(!hasShape){
				shapeMin = item->StepData.BBoxMin;
				shapeMax = item->StepData.BBoxMax;
				hasShape = true;
			}
			else{
				shapeMin.setX((std::min)(shapeMin.x(), item->StepData.BBoxMin.x()));
				shapeMin.setY((std::min)(shapeMin.y(), item->StepData.BBoxMin.y()));
				shapeMin.setZ((std::min)(shapeMin.z(), item->StepData.BBoxMin.z()));
				shapeMax.setX((std::max)(shapeMax.x(), item->StepData.BBoxMax.x()));
				shapeMax.setY((std::max)(shapeMax.y(), item->StepData.BBoxMax.y()));
				shapeMax.setZ((std::max)(shapeMax.z(), item->StepData.BBoxMax.z()));
			}
		}
	}

	QVector3D allMin = hasShape ? shapeMin : eye;
	QVector3D allMax = hasShape ? shapeMax : eye;
	allMin.setX((std::min)(allMin.x(), eye.x()));
	allMin.setY((std::min)(allMin.y(), eye.y()));
	allMin.setZ((std::min)(allMin.z(), eye.z()));
	allMax.setX((std::max)(allMax.x(), eye.x()));
	allMax.setY((std::max)(allMax.y(), eye.y()));
	allMax.setZ((std::max)(allMax.z(), eye.z()));

	float diag = (allMax - allMin).length();
	if(diag < 1.0f){
		diag = 100.0f;
	}
	const float arrowLen = (std::max)(10.0f, diag * 0.20f);
	const QVector3D arrowTip = eye + camForward * arrowLen;

	StepRayHitResult hitRes;
	const bool hasHit = IntersectRayNearest(
		Base->ViewPosX, Base->ViewPosY, Base->ViewPosZ,
		camForward.x(), camForward.y(), camForward.z(),
		hitRes);
	const QVector3D hitPnt(
		static_cast<float>(hitRes.PointX),
		static_cast<float>(hitRes.PointY),
		static_cast<float>(hitRes.PointZ));

	struct OrthoViewDef {
		const char *title;
		const char *axisH;
		const char *axisV;
		QVector3D   right;
		QVector3D   up;
		QVector3D   forward;
	};
	const OrthoViewDef views[6] = {
		{ "Top (+Z)",    "+X", "+Y", QVector3D( 1, 0, 0), QVector3D( 0, 1, 0), QVector3D( 0, 0,-1) },
		{ "Bottom (-Z)", "+X", "-Y", QVector3D( 1, 0, 0), QVector3D( 0,-1, 0), QVector3D( 0, 0, 1) },
		{ "Front (-Y)",  "+X", "+Z", QVector3D( 1, 0, 0), QVector3D( 0, 0, 1), QVector3D( 0, 1, 0) },
		{ "Back (+Y)",   "-X", "+Z", QVector3D(-1, 0, 0), QVector3D( 0, 0, 1), QVector3D( 0,-1, 0) },
		{ "Left (-X)",   "-Y", "+Z", QVector3D( 0,-1, 0), QVector3D( 0, 0, 1), QVector3D( 1, 0, 0) },
		{ "Right (+X)",  "+Y", "+Z", QVector3D( 0, 1, 0), QVector3D( 0, 0, 1), QVector3D(-1, 0, 0) },
	};

	const int    titleBarH = 16;
	const double usableW   = (std::max)(10.0, imgW - 14.0);
	const double usableH   = (std::max)(10.0, imgH - titleBarH - 12.0);
	const double centerSX  = imgW * 0.5;
	const double centerSY  = titleBarH + (imgH - titleBarH) * 0.5;

	World3DOrthoGpuViewParam gpuParams[6];

	for(int v = 0; v < 6; v++){
		const OrthoViewDef &vd = views[v];
		bool hasBounds = false;
		double minU = 0.0, maxU = 0.0, minV = 0.0, maxV = 0.0;
		double minD = 0.0, maxD = 0.0;

		auto addBound3D = [&](const QVector3D &p){
			const double u = QVector3D::dotProduct(p, vd.right);
			const double w = QVector3D::dotProduct(p, vd.up);
			const double d = QVector3D::dotProduct(p, vd.forward);
			if(!hasBounds){
				minU = maxU = u;
				minV = maxV = w;
				minD = maxD = d;
				hasBounds = true;
			}
			else{
				minU = (std::min)(minU, u);
				maxU = (std::max)(maxU, u);
				minV = (std::min)(minV, w);
				maxV = (std::max)(maxV, w);
				minD = (std::min)(minD, d);
				maxD = (std::max)(maxD, d);
			}
		};

		if(hasShape){
			const float xs[2] = { shapeMin.x(), shapeMax.x() };
			const float ys[2] = { shapeMin.y(), shapeMax.y() };
			const float zs[2] = { shapeMin.z(), shapeMax.z() };
			for(int ix = 0; ix < 2; ix++){
				for(int iy = 0; iy < 2; iy++){
					for(int iz = 0; iz < 2; iz++){
						addBound3D(QVector3D(xs[ix], ys[iy], zs[iz]));
					}
				}
			}
		}
		addBound3D(eye);
		addBound3D(arrowTip);

		double spanU = maxU - minU;
		double spanV = maxV - minV;
		const double maxSpan = (std::max)(spanU, spanV);
		if(maxSpan < 1e-3){
			spanU = spanV = 100.0;
		}
		else{
			if(spanU < maxSpan * 0.05) spanU = maxSpan * 0.05;
			if(spanV < maxSpan * 0.05) spanV = maxSpan * 0.05;
		}

		const double depthPad = (std::max)(1.0, (maxD - minD) * 0.05);
		gpuParams[v].right   = vd.right;
		gpuParams[v].up      = vd.up;
		gpuParams[v].forward = vd.forward;
		gpuParams[v].scale   = (std::min)(usableW / spanU, usableH / spanV) * 0.88;
		gpuParams[v].centerU = 0.5 * (minU + maxU);
		gpuParams[v].centerV = 0.5 * (minV + maxV);
		gpuParams[v].minD    = minD - depthPad;
		gpuParams[v].maxD    = maxD + depthPad;
	}

	// Render all 6 orthographic views on GPU first; fallback to parallel CPU Z-buffer if unavailable
	const bool gpuOk = World3DGpuRenderer::Instance().RenderOrthoViews(
		imgW, imgH, titleBarH, items, Base, gpuParams, outImages);

	if(!gpuOk){
		const QRgb defaultRgb = Base->ColorArea.rgba();
		uchar *orthoBits[6] = {};
		qsizetype orthoStride[6] = {};

		for(int v = 0; v < 6; v++){
			outImages[v] = QImage(imgW, imgH, QImage::Format_RGB32);
			outImages[v].fill(QColor(22, 24, 30));
			orthoBits[v]   = outImages[v].bits();
			orthoStride[v] = outImages[v].bytesPerLine();
		}

		const World3DItem *const *itemsPtr = items.constData();
		const int itemCount = items.size();

		#pragma omp parallel for schedule(static)
		for(int v = 0; v < 6; v++){
			const World3DOrthoGpuViewParam &vp = gpuParams[v];
			const float scale   = static_cast<float>(vp.scale);
			const float centerU = static_cast<float>(vp.centerU);
			const float centerV = static_cast<float>(vp.centerV);
			const float cSX     = static_cast<float>(centerSX);
			const float cSY     = static_cast<float>(centerSY);

			std::vector<float> zbuf(static_cast<std::size_t>(imgW * imgH), (std::numeric_limits<float>::max)());

			const float rx = vp.right.x(),   ry = vp.right.y(),   rz = vp.right.z();
			const float ux = vp.up.x(),      uy = vp.up.y(),      uz = vp.up.z();
			const float fx = vp.forward.x(), fy = vp.forward.y(), fz = vp.forward.z();

			for(int itemIdx = 0; itemIdx < itemCount; itemIdx++){
				const QVector<StepTriangle> &tris = itemsPtr[itemIdx]->StepData.GetOrthoTriangles();
				const StepTriangle *triData = tris.constData();
				const int nTris = tris.size();
				for(int ti = 0; ti < nTris; ti++){
					const StepTriangle &tri = triData[ti];

					const float x0 = cSX + (tri.v0.x() * rx + tri.v0.y() * ry + tri.v0.z() * rz - centerU) * scale;
					const float y0 = cSY - (tri.v0.x() * ux + tri.v0.y() * uy + tri.v0.z() * uz - centerV) * scale;
					const float d0 = tri.v0.x() * fx + tri.v0.y() * fy + tri.v0.z() * fz;

					const float x1 = cSX + (tri.v1.x() * rx + tri.v1.y() * ry + tri.v1.z() * rz - centerU) * scale;
					const float y1 = cSY - (tri.v1.x() * ux + tri.v1.y() * uy + tri.v1.z() * uz - centerV) * scale;
					const float d1 = tri.v1.x() * fx + tri.v1.y() * fy + tri.v1.z() * fz;

					const float x2 = cSX + (tri.v2.x() * rx + tri.v2.y() * ry + tri.v2.z() * rz - centerU) * scale;
					const float y2 = cSY - (tri.v2.x() * ux + tri.v2.y() * uy + tri.v2.z() * uz - centerV) * scale;
					const float d2 = tri.v2.x() * fx + tri.v2.y() * fy + tri.v2.z() * fz;

					const float diffuse = std::fabs(tri.normal.x() * fx + tri.normal.y() * fy + tri.normal.z() * fz);
					const float shade   = 0.30f + 0.70f * diffuse;
					const QRgb  col     = ShadeColorRgb(tri.hasColor ? tri.colorRgb : defaultRgb, shade);

					RasterizeOrthoTriangleCpu(orthoBits[v], orthoStride[v], zbuf.data(), imgW, imgH, titleBarH,
					                          x0, y0, d0, x1, y1, d1, x2, y2, d2, col);
				}
			}
		}
	}

	// Draw lightweight 2D overlays (origin cross, eye marker, ray arrow, labels)
	QFont titleFont;
	titleFont.setPointSize(8);
	titleFont.setBold(true);

	QFont axisFont;
	axisFont.setPointSize(7);

	for(int v = 0; v < 6; v++){
		const OrthoViewDef &vd = views[v];
		const double scale   = gpuParams[v].scale;
		const double centerU = gpuParams[v].centerU;
		const double centerV = gpuParams[v].centerV;

		auto toScreen = [&](const QVector3D &p) -> QPointF {
			const double u = QVector3D::dotProduct(p, vd.right);
			const double w = QVector3D::dotProduct(p, vd.up);
			return QPointF(
				centerSX + (u - centerU) * scale,
				centerSY - (w - centerV) * scale
			);
		};

		QPainter painter(&outImages[v]);
		painter.setRenderHint(QPainter::Antialiasing, true);

		const QPointF org2D = toScreen(QVector3D(0, 0, 0));
		painter.setPen(QPen(QColor(70, 76, 92, 140), 1.0, Qt::DotLine));
		if(org2D.x() >= 0 && org2D.x() <= imgW){
			painter.drawLine(QPointF(org2D.x(), titleBarH), QPointF(org2D.x(), imgH));
		}
		if(org2D.y() >= titleBarH && org2D.y() <= imgH){
			painter.drawLine(QPointF(0, org2D.y()), QPointF(imgW, org2D.y()));
		}

		const QPointF eye2D = toScreen(eye);
		const QPointF tip2D = toScreen(arrowTip);

		if(hasHit){
			const QPointF hit2D = toScreen(hitPnt);
			painter.setPen(QPen(QColor(255, 100, 100, 180), 1.0, Qt::DashLine));
			painter.drawLine(eye2D, hit2D);
			painter.setBrush(Qt::red);
			painter.setPen(QPen(Qt::white, 0.8));
			painter.drawEllipse(hit2D, 2.5, 2.5);
		}

		const QPointF dv = tip2D - eye2D;
		const double dvLen = std::hypot(dv.x(), dv.y());
		if(dvLen >= 4.0){
			painter.setPen(QPen(Qt::yellow, 1.8));
			painter.drawLine(eye2D, tip2D);

			const double ux = dv.x() / dvLen;
			const double uy = dv.y() / dvLen;
			const double headLen = (std::min)(7.0, dvLen * 0.45);
			const double headW   = headLen * 0.5;
			QPointF baseP(tip2D.x() - ux * headLen, tip2D.y() - uy * headLen);
			QPolygonF arrowHead;
			arrowHead << tip2D
					  << QPointF(baseP.x() - uy * headW, baseP.y() + ux * headW)
					  << QPointF(baseP.x() + uy * headW, baseP.y() - ux * headW);
			painter.setBrush(Qt::yellow);
			painter.setPen(Qt::NoPen);
			painter.drawPolygon(arrowHead);
		}

		painter.setBrush(QColor(0, 220, 255));
		painter.setPen(QPen(Qt::white, 1.2));
		painter.drawEllipse(eye2D, 4.0, 4.0);

		if(dvLen < 4.0){
			const double dFwd = QVector3D::dotProduct(camForward, vd.forward);
			painter.setPen(QPen(Qt::black, 1.2));
			if(dFwd >= 0.0){
				painter.drawLine(eye2D + QPointF(-2.2, -2.2), eye2D + QPointF(2.2, 2.2));
				painter.drawLine(eye2D + QPointF(-2.2,  2.2), eye2D + QPointF(2.2, -2.2));
			}
			else{
				painter.setBrush(Qt::yellow);
				painter.drawEllipse(eye2D, 1.6, 1.6);
			}
		}

		painter.fillRect(QRectF(0, 0, imgW, titleBarH), QColor(36, 40, 50, 220));
		painter.setFont(titleFont);
		painter.setPen(Qt::white);
		painter.drawText(QRectF(4, 0, imgW - 8, titleBarH), Qt::AlignVCenter | Qt::AlignLeft, QString::fromLatin1(vd.title));

		painter.setFont(axisFont);
		painter.setPen(QColor(190, 200, 220));
		painter.drawText(QRectF(4, imgH - 13, imgW - 8, 12), Qt::AlignVCenter | Qt::AlignLeft,
						 QString("%1%2 %3%4")
							 .arg(vd.axisH).arg(QChar(0x2192))
							 .arg(vd.axisV).arg(QChar(0x2191)));
	}
}

void	World3DInPage::TransmitDirectly(GUIDirectMessage *packet)
{
	CmdAddWorld3DItemPacket	*AddBItem=dynamic_cast<CmdAddWorld3DItemPacket *>(packet);
	if(AddBItem!=NULL){
		return;
	}

	CmdLoadStepFile	*CmdLoadStepFileVar=dynamic_cast<CmdLoadStepFile *>(packet);
	if(CmdLoadStepFileVar!=NULL){
		World3DBase *Base = tGetParentBase();
		World3DItem *Item = new World3DItem();
		bool ok = false;

		const QString cacheKey = !CmdLoadStepFileVar->FilePath.isEmpty()
			? CmdLoadStepFileVar->FilePath
			: (CmdLoadStepFileVar->FileName + QString::number(CmdLoadStepFileVar->FArray.size()));

		if(Base != NULL && Base->LastLoadedStep && Base->LastLoadedKey == cacheKey && Base->LastLoadedStep->IsValid()){
			Item->StepData = *Base->LastLoadedStep;
			ok = true;
		}
		else{
			if(!CmdLoadStepFileVar->FilePath.isEmpty() && QFile::exists(CmdLoadStepFileVar->FilePath)){
				ok = Item->StepData.LoadStepFromFile(CmdLoadStepFileVar->FilePath, CmdLoadStepFileVar->FileName);
			}
			else if(!CmdLoadStepFileVar->FArray.isEmpty()){
				ok = Item->StepData.LoadStepFromByteArray(CmdLoadStepFileVar->FArray, CmdLoadStepFileVar->FileName);
			}
			else{
				Item->StepData.LastError = QStringLiteral("STEP file not found and payload is empty.");
			}

			if(ok && Base != NULL){
				Base->LastLoadedKey  = cacheKey;
				Base->LastLoadedStep = std::make_shared<StepFileStructure>(Item->StepData);
			}
		}

		if(ok == true){
			Item->InvalidateHitCache();
			Item->SetItemName(CmdLoadStepFileVar->FileName);
			Item->SetParent(this);
			AppendItem(Item);
			CmdLoadStepFileVar->Success       = true;
			CmdLoadStepFileVar->FaceCount     = Item->StepData.FaceCount;
			CmdLoadStepFileVar->TriangleCount = Item->StepData.Triangles.size();
			CmdLoadStepFileVar->HasBBox       = Item->StepData.HasBBox;
			if(Item->StepData.HasBBox){
				CmdLoadStepFileVar->BBoxMinX = Item->StepData.BBoxMin.x();
				CmdLoadStepFileVar->BBoxMinY = Item->StepData.BBoxMin.y();
				CmdLoadStepFileVar->BBoxMinZ = Item->StepData.BBoxMin.z();
				CmdLoadStepFileVar->BBoxMaxX = Item->StepData.BBoxMax.x();
				CmdLoadStepFileVar->BBoxMaxY = Item->StepData.BBoxMax.y();
				CmdLoadStepFileVar->BBoxMaxZ = Item->StepData.BBoxMax.z();
			}
		}
		else{
			CmdLoadStepFileVar->Success      = false;
			CmdLoadStepFileVar->ErrorMessage = Item->StepData.LastError.isEmpty()
				? QStringLiteral("Failed to load STEP file.")
				: Item->StepData.LastError;
			delete Item;
		}
		return;
	}

	CmdReqWorld3DRayIntersect *RayVar = dynamic_cast<CmdReqWorld3DRayIntersect *>(packet);
	if(RayVar != NULL){
		StepRayHitResult res;
		if(IntersectRayNearest(
			RayVar->ViewPosX, RayVar->ViewPosY, RayVar->ViewPosZ,
			RayVar->ViewDirX, RayVar->ViewDirY, RayVar->ViewDirZ,
			res) == true){
			RayVar->Hit         = true;
			RayVar->Distance    = res.Distance;
			RayVar->HitX        = res.PointX;
			RayVar->HitY        = res.PointY;
			RayVar->HitZ        = res.PointZ;
			RayVar->NormalX     = res.NormalX;
			RayVar->NormalY     = res.NormalY;
			RayVar->NormalZ     = res.NormalZ;
			RayVar->HitFileName = res.FileName;
		}
		else{
			RayVar->Hit = false;
		}
		return;
	}

	CmdReqWorld3DOrthoViews *OrthoVar = dynamic_cast<CmdReqWorld3DOrthoViews *>(packet);
	if(OrthoVar != NULL){
		RenderOrthoViews(OrthoVar->ImageWidth, OrthoVar->ImageHeight, OrthoVar->Images);
		return;
	}
}

void	World3DInPage::Draw(QImage &pnt, IntList &LayerList ,int movx ,int movy ,double ZoomRate ,AlgorithmDrawAttr *Attr)
{
	World3DBase *Base = tGetParentBase();
	if(Base == NULL){
		return;
	}

	QVector<const World3DItem *> items;
	for(AlgorithmItemPI *a = GetFirstData(); a != NULL; a = a->GetNext()){
		const World3DItem *item = dynamic_cast<const World3DItem *>(a);
		if(item != NULL && !item->StepData.Triangles.isEmpty()){
			items.append(item);
		}
	}
	if(items.isEmpty()){
		return;
	}

	double pageCx = (GetDotPerLine() > 0) ? (GetDotPerLine() * 0.5) : (pnt.width()  * 0.5);
	double pageCy = (GetMaxLines()   > 0) ? (GetMaxLines()   * 0.5) : (pnt.height() * 0.5);

	// Render all items in this page together into a single shared GPU/CPU Z-buffer
	World3DRasterizePerspectiveItems(pnt, items, Base, movx, movy, ZoomRate, pageCx, pageCy, Attr);
}

ExeResult	World3DInPage::ExecuteStartByInspection(int ExeID ,ResultInPageRoot *Res)
{
	return AlgorithmInPagePITemplate<World3DItem,World3DBase>::ExecuteStartByInspection(ExeID ,Res);
}

ExeResult	World3DInPage::ExecuteInitialAfterEdit	(int ExeID ,ResultInPageRoot *Res,ExecuteInitialAfterEditInfo &EInfo)
{
	return AlgorithmInPagePITemplate<World3DItem,World3DBase>::ExecuteInitialAfterEdit(ExeID ,Res,EInfo);
}

ExeResult	World3DInPage::ExecuteProcessing		(int ExeID ,ResultInPageRoot *Res)
{
	ExeResult	Ret=AlgorithmInPagePITemplate<World3DItem,World3DBase>::ExecuteProcessing(ExeID ,Res);
	return Ret;
}

//===========================================================================================

World3DBase::World3DBase(LayersBase *Base)
:AlgorithmBase(Base)
{
	World3DFastAlloc::Initialize();

	ModeParallelForPhase.ModeParallelExecuteProcessing=false;

	ColorArea		=Qt::darkGreen;
	ColorSelected	=Qt::green;
	ColorActive		=Qt::red;
	PickupLineVar	=20;
	AffinParam[0]	=1;
	AffinParam[1]	=0;
	AffinParam[2]	=0;
	AffinParam[3]	=0;
	AffinParam[4]	=1;
	AffinParam[5]	=0;
	MinAvrage		=45;

	ViewPosX		=0.0;
	ViewPosY		=0.0;
	ViewPosZ		=500.0;
	ViewDirX		=0.0;
	ViewDirY		=0.0;
	ViewDirZ		=-1.0;
	ViewRoll		=0.0;
	ViewYaw			=0.0;
	ViewPitch		=0.0;
	FocalLength		=500.0;

	SetParam(&ColorArea			, /**/"Color"		,/**/"ColorNormal"		,"Color for Area");
	SetParam(&ColorSelected		, /**/"Color"		,/**/"ColorSelected"	,"Color for Selected Area");
	SetParam(&ColorActive		, /**/"Color"		,/**/"ColorActive"		,"Color for Active Area");

	SetParam(&PickupLineVar		, /**/"Threshold"	,/**/"PickupLineVar"	,"Pickup Line Var");
	SetParam(&MinAvrage			, /**/"Threshold"	,/**/"MinAvrage"		,"Average of background threshold");

	SetParam(&AffinParam[0]		, /**/"AffinParam"	,/**/"AffinParam0"	,"AffinParam 0");
	SetParam(&AffinParam[1]		, /**/"AffinParam"	,/**/"AffinParam1"	,"AffinParam 1");
	SetParam(&AffinParam[2]		, /**/"AffinParam"	,/**/"AffinParam2"	,"AffinParam 2");
	SetParam(&AffinParam[3]		, /**/"AffinParam"	,/**/"AffinParam3"	,"AffinParam 3");
	SetParam(&AffinParam[4]		, /**/"AffinParam"	,/**/"AffinParam4"	,"AffinParam 4");
	SetParam(&AffinParam[5]		, /**/"AffinParam"	,/**/"AffinParam5"	,"AffinParam 5");

	SetParam(&ViewPosX			, /**/"Camera"		,/**/"ViewPosX"		,"Camera Eye Position X");
	SetParam(&ViewPosY			, /**/"Camera"		,/**/"ViewPosY"		,"Camera Eye Position Y");
	SetParam(&ViewPosZ			, /**/"Camera"		,/**/"ViewPosZ"		,"Camera Eye Position Z");
	SetParam(&ViewDirX			, /**/"Camera"		,/**/"ViewDirX"		,"Camera View Direction X");
	SetParam(&ViewDirY			, /**/"Camera"		,/**/"ViewDirY"		,"Camera View Direction Y");
	SetParam(&ViewDirZ			, /**/"Camera"		,/**/"ViewDirZ"		,"Camera View Direction Z");
	SetParam(&ViewRoll			, /**/"Camera"		,/**/"ViewRoll"		,"Camera Roll Angle (deg)");
	SetParam(&ViewYaw			, /**/"Camera"		,/**/"ViewYaw"		,"Camera Yaw Angle (deg)");
	SetParam(&ViewPitch			, /**/"Camera"		,/**/"ViewPitch"	,"Camera Pitch Angle (deg)");
	SetParam(&FocalLength		, /**/"Camera"		,/**/"FocalLength"	,"Projection Focal Length");
}

AlgorithmInPagePI	*World3DBase::NewChild(AlgorithmBase *parent)
{
	return new World3DInPage(parent);
}

AlgorithmDrawAttr	*World3DBase::CreateDrawAttr(void)
{
	return new World3DDrawAttr(GetLayersBase());
}

void	World3DBase::TransmitDirectly(GUIDirectMessage *packet)
{
	CmdSetWorld3DViewPoint *SetViewVar = dynamic_cast<CmdSetWorld3DViewPoint *>(packet);
	if(SetViewVar != NULL){
		ViewPosX  = SetViewVar->ViewPosX;
		ViewPosY  = SetViewVar->ViewPosY;
		ViewPosZ  = SetViewVar->ViewPosZ;
		ViewDirX  = SetViewVar->ViewDirX;
		ViewDirY  = SetViewVar->ViewDirY;
		ViewDirZ  = SetViewVar->ViewDirZ;
		ViewRoll  = SetViewVar->ViewRoll;
		ViewYaw   = SetViewVar->ViewYaw;
		ViewPitch = SetViewVar->ViewPitch;
		return;
	}

	CmdGetWorld3DLibraryListPacket	*AListPacket=dynamic_cast<CmdGetWorld3DLibraryListPacket *>(packet);
	if(AListPacket!=NULL){
		if(GetLibraryContainer()!=NULL){
			GetLibraryContainer()->EnumLibrary(GetLibType(),AListPacket->LibFolderID 
												,AListPacket->AList);
		}
		return;
	}
	CmdGetWorld3DLibraryNamePacket	*ANamePacket=dynamic_cast<CmdGetWorld3DLibraryNamePacket *>(packet);
	if(ANamePacket!=NULL){
		if(GetLibraryContainer()!=NULL){
			GetLibraryContainer()->GetLibraryNames(ANamePacket->AList);
		}
		return;
	}
	CmdInsertWorld3DLibraryPacket	*BInsLib=dynamic_cast<CmdInsertWorld3DLibraryPacket *>(packet);
	if(BInsLib!=NULL){
		if(GetLibraryContainer()!=NULL){
			BInsLib->Point->SetDataVersion(World3DVersion);
			GetLibraryContainer()->SaveNew(*BInsLib->Point);
		}
		return;
	}
	CmdUpdateWorld3DLibraryPacket	*BUpdLib=dynamic_cast<CmdUpdateWorld3DLibraryPacket *>(packet);
	if(BUpdLib!=NULL){
		if(GetLibraryContainer()!=NULL){
			BUpdLib->Point->SetDataVersion(World3DVersion);
			GetLibraryContainer()->Update(*BUpdLib->Point);
		}
		return;
	}
	CmdLoadWorld3DLibraryPacket	*BLoadLib=dynamic_cast<CmdLoadWorld3DLibraryPacket *>(packet);
	if(BLoadLib!=NULL){
		if(GetLibraryContainer()!=NULL){
			BLoadLib->Success=GetLibraryContainer()->Load(*BLoadLib->Point);
		}
		return;
	}
	CmdCreateTempWorld3DLibraryPacket	*BCreateLib=dynamic_cast<CmdCreateTempWorld3DLibraryPacket *>(packet);
	if(BCreateLib!=NULL){
		BCreateLib->Point=new AlgorithmLibraryLevelContainer(this);
		return;
	}
	CmdClearWorld3DLibraryPacket	*CmdClearWorld3DLibraryPacketVar=dynamic_cast<CmdClearWorld3DLibraryPacket *>(packet);
	if(CmdClearWorld3DLibraryPacketVar!=NULL){
		CmdClearWorld3DLibraryPacketVar->Point->Clear();
		return;
	}
	CmdDeleteWorld3DLibraryPacket	*BDeleteLib=dynamic_cast<CmdDeleteWorld3DLibraryPacket *>(packet);
	if(BDeleteLib!=NULL){
		if(GetLibraryContainer()!=NULL){
			GetLibraryContainer()->Delete(BDeleteLib->Point->GetLibID());
		}
		return;
	}
	CmdCreateTempWorld3DItemPacket	*CreateBlockItem=dynamic_cast<CmdCreateTempWorld3DItemPacket *>(packet);
	if(CreateBlockItem!=NULL){
		CreateBlockItem->Point=new World3DItem();
		return;
	}
	CmdCreateByteArrayFromWorld3DItemPacket	*BAFromBlockItem=dynamic_cast<CmdCreateByteArrayFromWorld3DItemPacket *>(packet);
	if(BAFromBlockItem!=NULL){
		QBuffer	Buff(&BAFromBlockItem->Buff);
		Buff.open(QIODevice::ReadWrite);
		BAFromBlockItem->Point->Save(&Buff);
		return;
	}
	CmdLoadWorld3DItemPacketFromByteArray	*FromBA=dynamic_cast<CmdLoadWorld3DItemPacketFromByteArray *>(packet);
	if(FromBA!=NULL){
		QBuffer	MBuff(&FromBA->Buff);
		MBuff.open(QIODevice::ReadWrite);
		FromBA->BItemPoint->Load(&MBuff,GetLayersBase());
		return;
	}
}

bool	World3DBase::GeneralDataRelease(int32 Command,void *data)
{
	if(Command==World3DHistogramListSendCommand
	|| Command==World3DHistogramListReqCommand
	|| Command==World3DReqThresholdReqCommand
	|| Command==World3DReqThresholdSendCommand
	|| Command==World3DReqTryThresholdCommand
	|| Command==World3DSendTryThresholdCommand
	|| Command==World3DReqChangeShiftCommand){
		delete	data;
		return true;
	}
	return AlgorithmBase::GeneralDataRelease(Command,data);
}

void	*World3DBase::GeneralDataCreate(int32 Command ,void *reqData)
{
	return NULL;
}

bool	World3DBase::GeneralDataLoad(QIODevice *f,int32 Command,void *data)
{
	return false;
}

bool	World3DBase::GeneralDataSave(QIODevice *f,int32 Command,void *data)
{
	return false;
}

bool	World3DBase::GeneralDataReply(int32 Command,void *data)
{
	return false;
}