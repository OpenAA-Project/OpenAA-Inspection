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

#include <QString>
#include <QByteArray>
#include <QIODevice>
#include <QVector>
#include <QVector3D>
#include <QColor>
#include <memory>

// Forward declarations to keep OCCT and OpenGL headers isolated inside World3D.dll
struct StepOcctData;
struct StepGpuMeshToken;

// Compact triangle structure for cache-friendly rendering
struct StepTriangle
{
	QVector3D	v0, v1, v2;
	QVector3D	normal;
	QRgb		colorRgb;
	bool		hasColor;

	StepTriangle(void)
		: colorRgb(qRgba(128, 128, 128, 255))
		, hasColor(false)
	{}
};

// Exact ray intersection result (first hit point and tangent plane)
struct StepRayHitResult
{
	bool		Hit;
	double		Distance;
	double		PointX, PointY, PointZ;
	double		NormalX, NormalY, NormalZ;
	double		PlaneD;
	QString		FileName;
	QColor		Color;
	bool		HasColor;

	StepRayHitResult(void)
		: Hit(false), Distance(0.0)
		, PointX(0.0), PointY(0.0), PointZ(0.0)
		, NormalX(0.0), NormalY(0.0), NormalZ(1.0)
		, PlaneD(0.0), HasColor(false)
	{}
};

class StepFileStructure
{
public:
	QString					FileName;
	QString					LastError;			// Diagnostic error message on load failure
	QVector<StepTriangle>	Triangles;			// Full draw mesh cache
	QVector<StepTriangle>	OrthoTriangles;		// Reduced LOD mesh for CPU fallback ortho views
	QVector3D				BBoxMin;
	QVector3D				BBoxMax;
	bool					HasBBox;
	int						FaceCount;

private:
	std::unique_ptr<StepOcctData>		OcctData;
	std::shared_ptr<StepGpuMeshToken>	GpuToken;	// Shared GPU VBO lifetime token

public:
	StepFileStructure(void);
	~StepFileStructure(void);

	StepFileStructure(const StepFileStructure &src);
	StepFileStructure &operator=(const StepFileStructure &src);

	void	Clear(void);
	bool	LoadStepFromFile(const QString &filePath, const QString &displayName = QString(), double meshDeflection = 0.5);
	bool	LoadStepFromByteArray(const QByteArray &data, const QString &fileName = QString(), double meshDeflection = 0.5);
	bool	IsValid(void) const;
	quint64	GetGpuMeshId(void) const;

	const QVector<StepTriangle> &GetOrthoTriangles(void) const
	{
		return OrthoTriangles.isEmpty() ? Triangles : OrthoTriangles;
	}

	// Exact ray-surface intersection against B-Rep TopoDS_Shape
	bool	IntersectRay(double viewPosX, double viewPosY, double viewPosZ,
						 double viewDirX, double viewDirY, double viewDirZ,
						 StepRayHitResult &outResult) const;

	bool	Save(QIODevice *f);
	bool	Load(QIODevice *f);

private:
	bool	LoadFromXcafDoc(void *readerPtr, double meshDeflection);
	void	BuildDrawMeshAndFaceBoxes(double deflection);
	void	BuildOrthoLodMesh(void);
	void	AssignNewGpuMeshToken(void);
};