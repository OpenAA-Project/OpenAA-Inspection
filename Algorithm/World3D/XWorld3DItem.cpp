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
#include "XWorld3DGpuRenderer.h"
#include "XDLLOnly.h"
#include "swap.h"
#include "XPointer.h"
#include "XDisplayBitImage.h"
#include "XImageProcess.h"
#include <omp.h>
#include "XDisplaySimPanel.h"
#include "XGeneralFunc.h"
#include "XCrossObj.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>
#include <QVector3D>

extern	const	char	*sRoot;
extern	const	char	*sName;

namespace {

struct ScreenTri
{
	float	x0, y0, invZ0;
	float	x1, y1, invZ1;
	float	x2, y2, invZ2;
	int		minX, maxX;
	int		minY, maxY;
	QRgb	color;
	bool	valid;
};

struct CamVert
{
	float x, y, z;
};

inline QRgb	BlendAlphaPixel(QRgb dst, QRgb src)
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

inline QRgb	ComputeTriangleColor(QRgb srcRgb, bool isSelected, QRgb selectedRgb, float shade)
{
	int r = qRed(srcRgb);
	int g = qGreen(srcRgb);
	int b = qBlue(srcRgb);
	const int a = qAlpha(srcRgb);

	if(isSelected){
		r = (r + qRed(selectedRgb))   >> 1;
		g = (g + qGreen(selectedRgb)) >> 1;
		b = (b + qBlue(selectedRgb))  >> 1;
	}
	return qRgba(
		qBound(0, static_cast<int>(r * shade), 255),
		qBound(0, static_cast<int>(g * shade), 255),
		qBound(0, static_cast<int>(b * shade), 255),
		a
	);
}

inline bool	ProjectCameraTriToScreen(
	const CamVert &c0, const CamVert &c1, const CamVert &c2,
	float scaleF, float offsetX, float offsetY,
	int imgW, int imgH,
	QRgb color,
	ScreenTri &outTri)
{
	const float invZ0 = 1.0f / c0.z;
	const float invZ1 = 1.0f / c1.z;
	const float invZ2 = 1.0f / c2.z;

	const float x0 = offsetX + c0.x * invZ0 * scaleF;
	const float y0 = offsetY - c0.y * invZ0 * scaleF;
	const float x1 = offsetX + c1.x * invZ1 * scaleF;
	const float y1 = offsetY - c1.y * invZ1 * scaleF;
	const float x2 = offsetX + c2.x * invZ2 * scaleF;
	const float y2 = offsetY - c2.y * invZ2 * scaleF;

	const float minXf = (std::min)(x0, (std::min)(x1, x2));
	const float maxXf = (std::max)(x0, (std::max)(x1, x2));
	const float minYf = (std::min)(y0, (std::min)(y1, y2));
	const float maxYf = (std::max)(y0, (std::max)(y1, y2));

	if(maxXf < 0.0f || minXf >= static_cast<float>(imgW) || maxYf < 0.0f || minYf >= static_cast<float>(imgH)){
		outTri.valid = false;
		return false;
	}

	outTri.x0    = x0; outTri.y0 = y0; outTri.invZ0 = invZ0;
	outTri.x1    = x1; outTri.y1 = y1; outTri.invZ1 = invZ1;
	outTri.x2    = x2; outTri.y2 = y2; outTri.invZ2 = invZ2;
	outTri.minX  = (std::max)(0, static_cast<int>(std::floor(minXf)));
	outTri.maxX  = (std::min)(imgW - 1, static_cast<int>(std::ceil(maxXf)));
	outTri.minY  = (std::max)(0, static_cast<int>(std::floor(minYf)));
	outTri.maxY  = (std::min)(imgH - 1, static_cast<int>(std::ceil(maxYf)));
	outTri.color = color;
	outTri.valid = true;
	return true;
}

inline CamVert	IntersectNearPlane(const CamVert &a, const CamVert &b, float nearZ)
{
	const float t = (nearZ - a.z) / (b.z - a.z);
	return CamVert{
		a.x + (b.x - a.x) * t,
		a.y + (b.y - a.y) * t,
		nearZ
	};
}

// CPU fallback scanline rasterizer clamped to horizontal band [bandY0, bandY1]
inline void	RasterizeScreenTriInBand(
	uchar *imgBits,
	qsizetype imgStride,
	float *invZBuf,
	int imgW,
	int bandY0,
	int bandY1,
	const ScreenTri &st)
{
	const int minY = (std::max)(bandY0, st.minY);
	const int maxY = (std::min)(bandY1, st.maxY);
	if(minY > maxY){
		return;
	}

	if(st.minX == st.maxX && st.minY == st.maxY){
		const float invZ = (st.invZ0 + st.invZ1 + st.invZ2) * (1.0f / 3.0f);
		float *zRow = invZBuf + static_cast<std::size_t>(minY) * static_cast<std::size_t>(imgW);
		if(invZ > zRow[st.minX]){
			zRow[st.minX] = invZ;
			QRgb *row = reinterpret_cast<QRgb *>(imgBits + static_cast<qsizetype>(minY) * imgStride);
			row[st.minX] = BlendAlphaPixel(row[st.minX], st.color);
		}
		return;
	}

	float x0 = st.x0, y0 = st.y0, iz0 = st.invZ0;
	float x1 = st.x1, y1 = st.y1, iz1 = st.invZ1;
	float x2 = st.x2, y2 = st.y2, iz2 = st.invZ2;

	float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
	if(std::fabs(area) < 1e-4f){
		return;
	}
	if(area < 0.0f){
		std::swap(x1, x2);
		std::swap(y1, y2);
		std::swap(iz1, iz2);
		area = -area;
	}
	const float invArea = 1.0f / area;

	const float a01 = y0 - y1, b01 = x1 - x0;
	const float a12 = y1 - y2, b12 = x2 - x1;
	const float a20 = y2 - y0, b20 = x0 - x2;

	const float startX = static_cast<float>(st.minX) + 0.5f;
	const float startY = static_cast<float>(minY) + 0.5f;

	float w0Row = (x2 - x1) * (startY - y1) - (y2 - y1) * (startX - x1);
	float w1Row = (x0 - x2) * (startY - y2) - (y0 - y2) * (startX - x2);
	float w2Row = (x1 - x0) * (startY - y0) - (y1 - y0) * (startX - x0);

	const bool opaque = (qAlpha(st.color) >= 255);

	for(int y = minY; y <= maxY; y++){
		float w0 = w0Row;
		float w1 = w1Row;
		float w2 = w2Row;
		QRgb  *row  = reinterpret_cast<QRgb *>(imgBits + static_cast<qsizetype>(y) * imgStride);
		float *zRow = invZBuf + static_cast<std::size_t>(y) * static_cast<std::size_t>(imgW);

		if(opaque){
			for(int x = st.minX; x <= st.maxX; x++){
				if(w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f){
					const float invZ = (w0 * iz0 + w1 * iz1 + w2 * iz2) * invArea;
					if(invZ > zRow[x]){
						zRow[x] = invZ;
						row[x]  = st.color;
					}
				}
				w0 += a12;
				w1 += a20;
				w2 += a01;
			}
		}
		else{
			for(int x = st.minX; x <= st.maxX; x++){
				if(w0 >= 0.0f && w1 >= 0.0f && w2 >= 0.0f){
					const float invZ = (w0 * iz0 + w1 * iz1 + w2 * iz2) * invArea;
					if(invZ > zRow[x]){
						zRow[x] = invZ;
						row[x]  = BlendAlphaPixel(row[x], st.color);
					}
				}
				w0 += a12;
				w1 += a20;
				w2 += a01;
			}
		}
		w0Row += b12;
		w1Row += b20;
		w2Row += b01;
	}
}

void	RasterizePerspectiveItemsCpu(
	QImage &pnt,
	const QVector<const World3DItem *> &items,
	const World3DBase *base,
	const QVector3D &eye,
	const QVector3D &right,
	const QVector3D &up,
	const QVector3D &forward,
	float scaleF, float offsetX, float offsetY,
	AlgorithmDrawAttr *attr)
{
	const int imgW = pnt.width();
	const int imgH = pnt.height();

	const bool direct32 = (pnt.format() == QImage::Format_RGB32
	                    || pnt.format() == QImage::Format_ARGB32
	                    || pnt.format() == QImage::Format_ARGB32_Premultiplied);
	QImage tempCanvas;
	if(!direct32){
		tempCanvas = QImage(imgW, imgH, QImage::Format_ARGB32_Premultiplied);
		tempCanvas.fill(0);
	}
	QImage &targetImg = direct32 ? pnt : tempCanvas;

	uchar *imgBits = targetImg.bits();
	const qsizetype imgStride = targetImg.bytesPerLine();
	if(imgBits == nullptr){
		return;
	}

	const float ex = eye.x(),     ey = eye.y(),     ez = eye.z();
	const float rx = right.x(),   ry = right.y(),   rz = right.z();
	const float ux = up.x(),      uy = up.y(),      uz = up.z();
	const float fx = forward.x(), fy = forward.y(), fz = forward.z();
	const float nearZ = 0.1f;

	const QRgb normalRgb   = (attr != nullptr) ? attr->NormalColor.rgba()   : base->ColorArea.rgba();
	const QRgb selectedRgb = (attr != nullptr) ? attr->SelectedColor.rgba() : base->ColorSelected.rgba();

	int totalTris = 0;
	for(int i = 0; i < items.size(); i++){
		totalTris += items[i]->StepData.Triangles.size();
	}
	if(totalTris <= 0){
		return;
	}

	thread_local std::vector<float>     tlInvZBuf;
	thread_local std::vector<ScreenTri> tlScreenTris;
	thread_local std::vector<ScreenTri> tlClippedTris;

	const std::size_t pixelCount = static_cast<std::size_t>(imgW) * static_cast<std::size_t>(imgH);
	if(tlInvZBuf.size() < pixelCount){
		tlInvZBuf.resize(pixelCount);
	}
	std::memset(tlInvZBuf.data(), 0, pixelCount * sizeof(float));

	tlScreenTris.resize(static_cast<std::size_t>(totalTris));
	tlClippedTris.clear();

	// Bind raw pointers on caller thread so OpenMP workers never touch thread_local storage directly
	ScreenTri *screenTrisPtr = tlScreenTris.data();
	std::vector<ScreenTri> *clippedVecPtr = &tlClippedTris;

	int baseOffset = 0;
	for(int itemIdx = 0; itemIdx < items.size(); itemIdx++){
		const World3DItem *item = items[itemIdx];
		const StepTriangle *triData = item->StepData.Triangles.constData();
		const int nTris = item->StepData.Triangles.size();
		const bool isSelected = (item->GetSelected() == true);

		#pragma omp parallel for schedule(static) if(nTris >= 2048)
		for(int i = 0; i < nTris; i++){
			const StepTriangle &tri = triData[i];
			ScreenTri &outSlot = screenTrisPtr[static_cast<std::size_t>(baseOffset + i)];
			outSlot.valid = false;

			const float dv0x = tri.v0.x() - ex, dv0y = tri.v0.y() - ey, dv0z = tri.v0.z() - ez;
			const float dv1x = tri.v1.x() - ex, dv1y = tri.v1.y() - ey, dv1z = tri.v1.z() - ez;
			const float dv2x = tri.v2.x() - ex, dv2y = tri.v2.y() - ey, dv2z = tri.v2.z() - ez;

			const float z0 = dv0x * fx + dv0y * fy + dv0z * fz;
			const float z1 = dv1x * fx + dv1y * fy + dv1z * fz;
			const float z2 = dv2x * fx + dv2y * fy + dv2z * fz;

			if(z0 <= nearZ && z1 <= nearZ && z2 <= nearZ){
				continue;
			}

			const CamVert c0{ dv0x * rx + dv0y * ry + dv0z * rz, dv0x * ux + dv0y * uy + dv0z * uz, z0 };
			const CamVert c1{ dv1x * rx + dv1y * ry + dv1z * rz, dv1x * ux + dv1y * uy + dv1z * uz, z1 };
			const CamVert c2{ dv2x * rx + dv2y * ry + dv2z * rz, dv2x * ux + dv2y * uy + dv2z * uz, z2 };

			const float diffuse = std::fabs(tri.normal.x() * fx + tri.normal.y() * fy + tri.normal.z() * fz);
			const float shade   = 0.25f + 0.75f * diffuse;
			const QRgb  col     = ComputeTriangleColor(tri.hasColor ? tri.colorRgb : normalRgb, isSelected, selectedRgb, shade);

			if(z0 > nearZ && z1 > nearZ && z2 > nearZ){
				ProjectCameraTriToScreen(c0, c1, c2, scaleF, offsetX, offsetY, imgW, imgH, col, outSlot);
			}
			else{
				const CamVert *inV[3];
				const CamVert *outV[3];
				int nIn = 0, nOut = 0;
				if(c0.z > nearZ) inV[nIn++] = &c0; else outV[nOut++] = &c0;
				if(c1.z > nearZ) inV[nIn++] = &c1; else outV[nOut++] = &c1;
				if(c2.z > nearZ) inV[nIn++] = &c2; else outV[nOut++] = &c2;

				if(nIn == 1){
					CamVert pA = IntersectNearPlane(*inV[0], *outV[0], nearZ);
					CamVert pB = IntersectNearPlane(*inV[0], *outV[1], nearZ);
					ProjectCameraTriToScreen(*inV[0], pA, pB, scaleF, offsetX, offsetY, imgW, imgH, col, outSlot);
				}
				else if(nIn == 2){
					CamVert pA = IntersectNearPlane(*inV[0], *outV[0], nearZ);
					CamVert pB = IntersectNearPlane(*inV[1], *outV[0], nearZ);
					ProjectCameraTriToScreen(*inV[0], *inV[1], pA, scaleF, offsetX, offsetY, imgW, imgH, col, outSlot);

					ScreenTri extraTri;
					if(ProjectCameraTriToScreen(*inV[1], pB, pA, scaleF, offsetX, offsetY, imgW, imgH, col, extraTri)){
						#pragma omp critical(World3DClippedAppend)
						{
							clippedVecPtr->push_back(extraTri);
						}
					}
				}
			}
		}
		baseOffset += nTris;
	}

	static constexpr int kBandHeight = 32;
	const int numBands = (imgH + kBandHeight - 1) / kBandHeight;

	thread_local std::vector<std::vector<int>> tlBands;
	if(static_cast<int>(tlBands.size()) < numBands){
		tlBands.resize(static_cast<std::size_t>(numBands));
	}
	for(int b = 0; b < numBands; b++){
		tlBands[static_cast<std::size_t>(b)].clear();
	}

	const int mainCount = static_cast<int>(tlScreenTris.size());
	for(int i = 0; i < mainCount; i++){
		const ScreenTri &st = screenTrisPtr[i];
		if(!st.valid){
			continue;
		}
		const int b0 = st.minY / kBandHeight;
		const int b1 = st.maxY / kBandHeight;
		for(int b = b0; b <= b1; b++){
			tlBands[static_cast<std::size_t>(b)].push_back(i);
		}
	}

	const int clipCount = static_cast<int>(tlClippedTris.size());
	const ScreenTri *clippedTrisPtr = tlClippedTris.data();
	for(int i = 0; i < clipCount; i++){
		const ScreenTri &st = clippedTrisPtr[i];
		if(!st.valid){
			continue;
		}
		const int encodedIdx = mainCount + i;
		const int b0 = st.minY / kBandHeight;
		const int b1 = st.maxY / kBandHeight;
		for(int b = b0; b <= b1; b++){
			tlBands[static_cast<std::size_t>(b)].push_back(encodedIdx);
		}
	}

	float *invZPtr = tlInvZBuf.data();
	const std::vector<int> *bandsPtr = tlBands.data();

	#pragma omp parallel for schedule(dynamic, 1) if(numBands > 1 && (mainCount + clipCount) >= 512)
	for(int b = 0; b < numBands; b++){
		const std::vector<int> &bin = bandsPtr[b];
		if(bin.empty()){
			continue;
		}
		const int bandY0 = b * kBandHeight;
		const int bandY1 = (std::min)(imgH - 1, bandY0 + kBandHeight - 1);

		const int count = static_cast<int>(bin.size());
		for(int k = 0; k < count; k++){
			const int idx = bin[static_cast<std::size_t>(k)];
			const ScreenTri &st = (idx < mainCount)
				? screenTrisPtr[idx]
				: clippedTrisPtr[idx - mainCount];
			RasterizeScreenTriInBand(imgBits, imgStride, invZPtr, imgW, bandY0, bandY1, st);
		}
	}

	if(!direct32){
		QPainter blit(&pnt);
		blit.drawImage(0, 0, targetImg);
	}
}

} // namespace

//=====================================================================================
// Shared GPU-first (with automatic CPU fallback) perspective rasterizer
//=====================================================================================

void	World3DRasterizePerspectiveItems(
	QImage &pnt,
	const QVector<const World3DItem *> &items,
	const World3DBase *base,
	int movx, int movy,
	double zoomRate,
	double pageCx, double pageCy,
	AlgorithmDrawAttr *attr)
{
	if(base == NULL || items.isEmpty() || pnt.isNull()){
		return;
	}
	if(pnt.width() <= 0 || pnt.height() <= 0){
		return;
	}

	const QVector3D eye(
		static_cast<float>(base->ViewPosX),
		static_cast<float>(base->ViewPosY),
		static_cast<float>(base->ViewPosZ));

	QVector3D right, up, forward;
	ComputeWorld3DCameraBasis(base->ViewYaw, base->ViewPitch, base->ViewRoll, right, up, forward);

	const float scaleF  = static_cast<float>(base->FocalLength * zoomRate);
	const float offsetX = static_cast<float>((pageCx + movx) * zoomRate);
	const float offsetY = static_cast<float>((pageCy + movy) * zoomRate);

	// Render on GPU via persistent VBO + FBO; fallback to parallel CPU Z-buffer if unavailable
	if(!World3DGpuRenderer::Instance().RenderPerspective(pnt, items, base, movx, movy, zoomRate, pageCx, pageCy, attr)){
		RasterizePerspectiveItemsCpu(pnt, items, base, eye, right, up, forward, scaleF, offsetX, offsetY, attr);
	}

	// Draw cached exact intersection marker and tangent-plane normal vector
	const float ex = eye.x(),     ey = eye.y(),     ez = eye.z();
	const float rx = right.x(),   ry = right.y(),   rz = right.z();
	const float ux = up.x(),      uy = up.y(),      uz = up.z();
	const float fx = forward.x(), fy = forward.y(), fz = forward.z();

	auto projectPointOverlay = [&](const QVector3D &p, QPointF &out2D) -> bool {
		const float dvx = p.x() - ex, dvy = p.y() - ey, dvz = p.z() - ez;
		const float zc = dvx * fx + dvy * fy + dvz * fz;
		if(zc <= 1e-3f){
			return false;
		}
		const float xc = dvx * rx + dvy * ry + dvz * rz;
		const float yc = dvx * ux + dvy * uy + dvz * uz;
		out2D.setX(offsetX + (xc / zc) * scaleF);
		out2D.setY(offsetY - (yc / zc) * scaleF);
		return true;
	};

	bool hasNearestHit = false;
	StepRayHitResult nearestHit;
	for(int i = 0; i < items.size(); i++){
		StepRayHitResult tmp;
		if(items[i]->IntersectRayCached(
				base->ViewPosX, base->ViewPosY, base->ViewPosZ,
				forward.x(), forward.y(), forward.z(),
				tmp) == true){
			if(!hasNearestHit || tmp.Distance < nearestHit.Distance){
				nearestHit    = tmp;
				hasNearestHit = true;
			}
		}
	}

	if(hasNearestHit){
		QVector3D hitV(static_cast<float>(nearestHit.PointX),
		               static_cast<float>(nearestHit.PointY),
		               static_cast<float>(nearestHit.PointZ));
		QVector3D normEnd = hitV + QVector3D(
			static_cast<float>(nearestHit.NormalX),
			static_cast<float>(nearestHit.NormalY),
			static_cast<float>(nearestHit.NormalZ)) * 20.0f;

		QPointF hit2D, norm2D;
		if(projectPointOverlay(hitV, hit2D)){
			QPainter painter(&pnt);
			painter.setRenderHint(QPainter::Antialiasing, true);
			painter.setBrush(Qt::red);
			painter.setPen(QPen(Qt::yellow, 1.5));
			painter.drawEllipse(hit2D, 4.0, 4.0);

			if(projectPointOverlay(normEnd, norm2D)){
				painter.setPen(QPen(Qt::yellow, 2.0));
				painter.drawLine(hit2D, norm2D);
			}
		}
	}
}

//=====================================================================================

World3DThreshold::World3DThreshold(World3DItem *parent)
:AlgorithmThreshold(parent)
{
}

void	World3DThreshold::CopyFrom(const AlgorithmThreshold &src)
{
	const World3DThreshold *s=(const World3DThreshold *)&src;
	(void)s;
}

bool	World3DThreshold::IsEqual(const AlgorithmThreshold &src)	const 
{
	const World3DThreshold *s=(const World3DThreshold *)&src;
	(void)s;
	return true;
}

bool	World3DThreshold::Save(QIODevice *f)
{
	WORD	Ver=World3DVersion;
	if(::Save(f,Ver)==false)
		return false;
	return true;
}

bool	World3DThreshold::Load(QIODevice *f)
{
	WORD	Ver;
	if(::Load(f,Ver)==false)
		return false;
	return true;
}

//===========================================================================================

World3DItem::World3DItem(void)
	: m_hitCacheValid(false)
{
	m_hitCacheEye[0] = m_hitCacheEye[1] = m_hitCacheEye[2] = 0.0;
	m_hitCacheDir[0] = m_hitCacheDir[1] = 0.0;
	m_hitCacheDir[2] = -1.0;
}

World3DItem::~World3DItem(void)
{
}

AlgorithmItemRoot	*World3DItem::Clone(void)
{
	return new World3DItem();
}

World3DItem &World3DItem::operator=(const AlgorithmItemRoot &src)
{
	AlgorithmItemPI::operator=(src);
	const World3DItem *s = dynamic_cast<const World3DItem *>(&src);
	if(s != NULL){
		CopyThreshold(*const_cast<World3DItem *>(s));
		StepData = s->StepData;
		InvalidateHitCache();
	}
	return *this;
}

void	World3DItem::CopyThreshold(World3DItem &src)
{
	GetThresholdW()->CopyFrom(*((World3DThreshold *)src.GetThresholdR()));
}

void	World3DItem::CopyThresholdOnly(World3DItem &src)
{
	GetThresholdW()->CopyFrom(*((World3DThreshold *)src.GetThresholdR()));
}

bool    World3DItem::Save(QIODevice *file)
{
	if(AlgorithmItemPI::Save(file)==false)
		return false;
	if(StepData.Save(file)==false)
		return false;
	return true;
}

bool    World3DItem::Load(QIODevice *file,LayersBase *LBase)
{
	if(AlgorithmItemPI::Load(file,LBase)==false)
		return false;
	if(StepData.Load(file)==false)
		return false;
	InvalidateHitCache();
	return true;
}

void	World3DItem::SetIndependentItemData(int32 Command,int32 LocalPage,int32 Layer,AlgorithmItemRoot *Data,IntList &EdittedMemberID,QByteArray &Something,QByteArray &AckData)
{
	if(Command==SetIndependentItemDataCommand_OnlyOne){
		if(GetParentInPage()->GetPage()==LocalPage && GetID()==Data->GetID()){
			CopyThresholdOnly(*((World3DItem *)Data));
		}
	}
	else if(Command==SetIndependentItemDataCommand_All){
		if(GetLibID()==((World3DItem *)Data)->GetLibID()){
			CopyThresholdOnly(*((World3DItem *)Data));
		}
	}
}

void	World3DItem::SetRefereneFrom(AlgorithmItemRoot *src,int OffsetX ,int OffsetY)
{
	AlgorithmItemPI::SetRefereneFrom(src,OffsetX ,OffsetY);
}

void	World3DItem::CopyArea(World3DItem &src)
{
	SetArea(src.GetArea());
}

bool	World3DItem::IntersectRay(
	double viewPosX, double viewPosY, double viewPosZ,
	double viewDirX, double viewDirY, double viewDirZ,
	StepRayHitResult &outResult) const
{
	return StepData.IntersectRay(viewPosX, viewPosY, viewPosZ, viewDirX, viewDirY, viewDirZ, outResult);
}

bool	World3DItem::IntersectRayCached(
	double viewPosX, double viewPosY, double viewPosZ,
	double viewDirX, double viewDirY, double viewDirZ,
	StepRayHitResult &outResult) const
{
	if(m_hitCacheValid
	&& std::fabs(m_hitCacheEye[0] - viewPosX) < 1e-9
	&& std::fabs(m_hitCacheEye[1] - viewPosY) < 1e-9
	&& std::fabs(m_hitCacheEye[2] - viewPosZ) < 1e-9
	&& std::fabs(m_hitCacheDir[0] - viewDirX) < 1e-9
	&& std::fabs(m_hitCacheDir[1] - viewDirY) < 1e-9
	&& std::fabs(m_hitCacheDir[2] - viewDirZ) < 1e-9){
		outResult = m_hitCacheResult;
		return m_hitCacheResult.Hit;
	}

	m_hitCacheEye[0] = viewPosX;
	m_hitCacheEye[1] = viewPosY;
	m_hitCacheEye[2] = viewPosZ;
	m_hitCacheDir[0] = viewDirX;
	m_hitCacheDir[1] = viewDirY;
	m_hitCacheDir[2] = viewDirZ;
	m_hitCacheResult = StepRayHitResult();
	StepData.IntersectRay(viewPosX, viewPosY, viewPosZ, viewDirX, viewDirY, viewDirZ, m_hitCacheResult);
	m_hitCacheValid = true;
	outResult = m_hitCacheResult;
	return m_hitCacheResult.Hit;
}

void	World3DItem::Draw(QImage &pnt, int movx ,int movy ,double ZoomRate ,AlgorithmDrawAttr *Attr)
{
	World3DBase *Base = tGetParentBase();
	if(Base == NULL || StepData.Triangles.isEmpty()){
		return;
	}

	double pageCx = pnt.width()  * 0.5;
	double pageCy = pnt.height() * 0.5;
	AlgorithmInPageRoot *page = GetParentInPage();
	if(page != NULL){
		if(page->GetDotPerLine() > 0)	pageCx = page->GetDotPerLine() * 0.5;
		if(page->GetMaxLines()   > 0)	pageCy = page->GetMaxLines()   * 0.5;
	}

	QVector<const World3DItem *> singleItem;
	singleItem.append(this);
	World3DRasterizePerspectiveItems(pnt, singleItem, Base, movx, movy, ZoomRate, pageCx, pageCy, Attr);
}

void	World3DItem::DrawResultItem(ResultInItemRoot *Res,QImage &IData ,QPainter &PData ,int MovX ,int MovY ,double ZoomRate,bool OnlyNG)
{
	if(Res==NULL){
		Res=GetCurrentResult();
	}
	if(Res!=NULL){
		QColor	c=Qt::red;
		c.setAlpha(100);
		GetArea().Draw(Res->GetTotalShiftedX(),Res->GetTotalShiftedY(),&IData ,c.rgba()
						,ZoomRate ,MovX ,MovY);

		PData.setBrush(Qt::yellow);
		PData.setPen(Qt::yellow);
	}
}

void	World3DItem::TransmitDirectly(GUIDirectMessage *packet)
{
}

void	World3DItem::MakeIndependentItems(AlgorithmItemIndependent *AInd,int LocalX ,int LocalY)
{
	AlgorithmItemPITemplate<World3DInPage,World3DBase>::MakeIndependentItems(AInd,LocalX ,LocalY);

	QBuffer	Buff;
	Buff.open(QIODevice::ReadWrite);
	AInd->Something=Buff.buffer();
}

ExeResult	World3DItem::ExecuteInitialAfterEdit	(int ExeID ,int ThreadNo
												,ResultInItemRoot *Res
												,ExecuteInitialAfterEditInfo &EInfo)
{
	ExeResult	Ret=AlgorithmItemPI::ExecuteInitialAfterEdit(ExeID ,ThreadNo,Res,EInfo);
	return Ret;
}

ExeResult	World3DItem::ExecuteProcessing		(int ExeID ,int ThreadNo,ResultInItemRoot *Res)
{
	return _ER_true;
}