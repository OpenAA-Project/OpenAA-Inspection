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

#include "XStepFile.h"
#include "XWorld3DFastAlloc.h"
#include "XWorld3DGpuRenderer.h"
#include "XGeneralFunc.h"

#include <QTemporaryFile>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <exception>
#include <istream>
#include <sstream>
#include <streambuf>
#include <limits>
#include <vector>

#include <Standard_Version.hxx>
#include <Standard_Failure.hxx>
#include <STEPCAFControl_Reader.hxx>
#include <STEPControl_Reader.hxx>
#include <IFSelect_ReturnStatus.hxx>
#include <TDocStd_Document.hxx>
#include <XCAFApp_Application.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>
#include <XCAFDoc_ColorTool.hxx>
#include <TDF_Label.hxx>
#include <NCollection_Sequence.hxx>
#include <Quantity_ColorRGBA.hxx>
#include <Quantity_Color.hxx>

#include <BinTools.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Compound.hxx>
#include <TopoDS_Shape.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <IMeshTools_Parameters.hxx>
#include <Bnd_Box.hxx>
#include <BRepBndLib.hxx>
#include <TopExp_Explorer.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <BRep_Tool.hxx>
#include <Poly_Triangulation.hxx>
#include <TopLoc_Location.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepLProp_SLProps.hxx>
#include <IntCurvesFace_Intersector.hxx>
#include <Precision.hxx>
#include <gp_Pnt.hxx>
#include <gp_Dir.hxx>
#include <gp_Lin.hxx>

static constexpr quint32	kStepBinaryMagic   = 0x57334432U; // "W3D2"
static constexpr int		kMaxOrthoTriangles = 25000;

struct StepGpuMeshToken
{
	quint64	Id;

	explicit StepGpuMeshToken(quint64 id) : Id(id) {}
	~StepGpuMeshToken(void)
	{
		if(Id != 0){
			World3DGpuRenderer::QueueDeleteMesh(Id);
		}
	}
};

// Contiguous pool-backed face color map (eliminates tens of thousands of tiny per-bucket heap allocations)
struct FlatFaceColorNode
{
	TopoDS_Shape	Face;
	QRgb			ColorRgb;
	bool			HasColor;
	int				Next;
};

struct FlatFaceColorMap
{
	QHash<const void *, int>		HeadIndex;
	std::vector<FlatFaceColorNode>	Pool;

	void	Clear(void)
	{
		HeadIndex.clear();
		Pool.clear();
	}

	void	Reserve(int expectedFaces)
	{
		if(expectedFaces > 0){
			HeadIndex.reserve(expectedFaces);
			Pool.reserve(static_cast<std::size_t>(expectedFaces));
		}
	}

	void	Insert(const TopoDS_Face &placedFace, QRgb colorRgb, bool hasColor, bool overwrite)
	{
		if(placedFace.IsNull()){
			return;
		}
		const void *key = placedFace.TShape().get();
		auto it = HeadIndex.find(key);
		if(it != HeadIndex.end()){
			int idx = it.value();
			while(idx >= 0){
				FlatFaceColorNode &node = Pool[static_cast<std::size_t>(idx)];
				if(node.Face.IsSame(placedFace)){
					if(hasColor && (overwrite || !node.HasColor)){
						node.ColorRgb = colorRgb;
						node.HasColor = true;
					}
					return;
				}
				idx = node.Next;
			}
			const int newIdx = static_cast<int>(Pool.size());
			Pool.push_back(FlatFaceColorNode{ placedFace, colorRgb, hasColor, it.value() });
			it.value() = newIdx;
		}
		else{
			const int newIdx = static_cast<int>(Pool.size());
			Pool.push_back(FlatFaceColorNode{ placedFace, colorRgb, hasColor, -1 });
			HeadIndex.insert(key, newIdx);
		}
	}

	bool	Find(const TopoDS_Shape &face, QRgb &outRgb) const
	{
		if(face.IsNull()){
			return false;
		}
		const void *key = face.TShape().get();
		auto it = HeadIndex.constFind(key);
		if(it == HeadIndex.constEnd()){
			return false;
		}
		int idx = it.value();
		while(idx >= 0){
			const FlatFaceColorNode &node = Pool[static_cast<std::size_t>(idx)];
			if(node.Face.IsSame(face)){
				if(node.HasColor){
					outRgb = node.ColorRgb;
					return true;
				}
				return false;
			}
			idx = node.Next;
		}
		return false;
	}
};

struct StepFaceBox
{
	TopoDS_Face	Face;
	double		MinX, MinY, MinZ;
	double		MaxX, MaxY, MaxZ;
	QRgb		ColorRgb;
	bool		HasColor;

	StepFaceBox(void)
		: MinX(0.0), MinY(0.0), MinZ(0.0)
		, MaxX(0.0), MaxY(0.0), MaxZ(0.0)
		, ColorRgb(qRgba(128, 128, 128, 255))
		, HasColor(false)
	{}
};

struct StepOcctData
{
	TopoDS_Shape			Shape;
	FlatFaceColorMap		FaceColorMap;
	QVector<StepFaceBox>	FaceBoxes;

	bool	GetFaceColor(const TopoDS_Shape &face, QRgb &outRgb) const
	{
		return FaceColorMap.Find(face, outRgb);
	}
};

namespace {

// Zero-copy seekable read-only streambuf wrapping an existing memory buffer
class MemReadStreamBuf : public std::streambuf
{
public:
	MemReadStreamBuf(const char *data, std::size_t size)
		: m_begin(const_cast<char *>(data))
		, m_end(const_cast<char *>(data) + size)
	{
		setg(m_begin, m_begin, m_end);
	}

protected:
	pos_type seekoff(off_type off, std::ios_base::seekdir dir, std::ios_base::openmode which) override
	{
		if((which & std::ios_base::in) == 0){
			return pos_type(off_type(-1));
		}
		char *target = nullptr;
		if(dir == std::ios_base::beg){
			target = m_begin + off;
		}
		else if(dir == std::ios_base::cur){
			target = gptr() + off;
		}
		else if(dir == std::ios_base::end){
			target = m_end + off;
		}
		else{
			return pos_type(off_type(-1));
		}
		if(target < m_begin || target > m_end){
			return pos_type(off_type(-1));
		}
		setg(m_begin, target, m_end);
		return pos_type(target - m_begin);
	}

	pos_type seekpos(pos_type pos, std::ios_base::openmode which) override
	{
		return seekoff(off_type(pos), std::ios_base::beg, which);
	}

private:
	char *m_begin;
	char *m_end;
};

// Fast branch-minimal slab-method ray-AABB intersection test
inline bool	RayIntersectsAABB(
	double ox, double oy, double oz,
	double invDx, double invDy, double invDz,
	double minX, double minY, double minZ,
	double maxX, double maxY, double maxZ,
	double maxDist,
	double &outTNear)
{
	double tx1 = (minX - ox) * invDx;
	double tx2 = (maxX - ox) * invDx;
	double tmin = (std::min)(tx1, tx2);
	double tmax = (std::max)(tx1, tx2);

	double ty1 = (minY - oy) * invDy;
	double ty2 = (maxY - oy) * invDy;
	tmin = (std::max)(tmin, (std::min)(ty1, ty2));
	tmax = (std::min)(tmax, (std::max)(ty1, ty2));

	double tz1 = (minZ - oz) * invDz;
	double tz2 = (maxZ - oz) * invDz;
	tmin = (std::max)(tmin, (std::min)(tz1, tz2));
	tmax = (std::min)(tmax, (std::max)(tz1, tz2));

	if(tmax < 0.0 || tmin > tmax || tmin > maxDist){
		return false;
	}
	outTNear = (tmin > 0.0) ? tmin : 0.0;
	return true;
}

QRgb	ToQRgb(const Quantity_ColorRGBA &rgba)
{
	const Quantity_Color &rgb = rgba.GetRGB();
	double r = 0.0, g = 0.0, b = 0.0;
#if OCC_VERSION_HEX >= 0x070500
	rgb.Values(r, g, b, Quantity_TOC_sRGB);
#else
	r = rgb.Red();
	g = rgb.Green();
	b = rgb.Blue();
#endif
	const double a = rgba.Alpha();

	return qRgba(
		qBound(0, static_cast<int>(std::round(r * 255.0)), 255),
		qBound(0, static_cast<int>(std::round(g * 255.0)), 255),
		qBound(0, static_cast<int>(std::round(b * 255.0)), 255),
		qBound(0, static_cast<int>(std::round(a * 255.0)), 255)
	);
}

bool	TryGetLabelColor(const Handle(XCAFDoc_ColorTool) &colorTool, const TDF_Label &label, QRgb &outRgb)
{
	if(colorTool.IsNull() || label.IsNull()){
		return false;
	}
	Quantity_ColorRGBA rgba;
	if(colorTool->GetColor(label, XCAFDoc_ColorSurf, rgba)
	|| colorTool->GetColor(label, XCAFDoc_ColorGen,  rgba)
	|| colorTool->GetColor(label, XCAFDoc_ColorCurv, rgba)){
		outRgb = ToQRgb(rgba);
		return true;
	}
	return false;
}

bool	TryGetShapeColor(const Handle(XCAFDoc_ColorTool) &colorTool, const TopoDS_Shape &shape, QRgb &outRgb)
{
	if(colorTool.IsNull() || shape.IsNull()){
		return false;
	}
	Quantity_ColorRGBA rgba;
	if(colorTool->GetColor(shape, XCAFDoc_ColorSurf, rgba)
	|| colorTool->GetColor(shape, XCAFDoc_ColorGen,  rgba)
	|| colorTool->GetColor(shape, XCAFDoc_ColorCurv, rgba)){
		outRgb = ToQRgb(rgba);
		return true;
	}
	if(!shape.Location().IsIdentity()){
		TopoDS_Shape unlocated = shape.Located(TopLoc_Location());
		if(colorTool->GetColor(unlocated, XCAFDoc_ColorSurf, rgba)
		|| colorTool->GetColor(unlocated, XCAFDoc_ColorGen,  rgba)
		|| colorTool->GetColor(unlocated, XCAFDoc_ColorCurv, rgba)){
			outRgb = ToQRgb(rgba);
			return true;
		}
	}
	return false;
}

// Fast XCAF color extraction: queries only explicit sub-labels and solids instead of every face
void	CollectColorsForLeafLabel(
	const TDF_Label &label,
	const TopoDS_Shape &localShape,
	const TopLoc_Location &parentLoc,
	const Handle(XCAFDoc_ShapeTool) &shapeTool,
	const Handle(XCAFDoc_ColorTool) &colorTool,
	QRgb inheritedRgb,
	bool hasInheritedColor,
	FlatFaceColorMap &faceColorMap)
{
	// Check explicit sub-labels first (covers face-level and solid-level overrides without per-face lookups)
	NCollection_Sequence<TDF_Label> subLabels;
	shapeTool->GetSubShapes(label, subLabels);
	for(Standard_Integer i = 1; i <= subLabels.Length(); i++){
		const TDF_Label &subLbl = subLabels.Value(i);
		QRgb subRgb = 0;
		if(TryGetLabelColor(colorTool, subLbl, subRgb)){
			TopoDS_Shape subShape = shapeTool->GetShape(subLbl);
			if(!subShape.IsNull()){
				const bool isFaceLevel = (subShape.ShapeType() == TopAbs_FACE);
				for(TopExp_Explorer fExp(subShape, TopAbs_FACE); fExp.More(); fExp.Next()){
					TopoDS_Face placedFace = TopoDS::Face(fExp.Current().Moved(parentLoc));
					faceColorMap.Insert(placedFace, subRgb, true, isFaceLevel);
				}
			}
		}
	}

	// Fallback check on solid-level shapes (few solids compared to faces)
	for(TopExp_Explorer sExp(localShape, TopAbs_SOLID); sExp.More(); sExp.Next()){
		QRgb solidRgb = 0;
		if(TryGetShapeColor(colorTool, sExp.Current(), solidRgb)){
			for(TopExp_Explorer fExp(sExp.Current(), TopAbs_FACE); fExp.More(); fExp.Next()){
				TopoDS_Face placedFace = TopoDS::Face(fExp.Current().Moved(parentLoc));
				faceColorMap.Insert(placedFace, solidRgb, true, false);
			}
		}
	}

	// Propagate inherited part/assembly color to remaining uncolored faces with zero ColorTool queries
	if(hasInheritedColor){
		for(TopExp_Explorer fExp(localShape, TopAbs_FACE); fExp.More(); fExp.Next()){
			TopoDS_Face placedFace = TopoDS::Face(fExp.Current().Moved(parentLoc));
			faceColorMap.Insert(placedFace, inheritedRgb, true, false);
		}
	}
}

void	TraverseXcafLabel(
	const TDF_Label &label,
	const TopLoc_Location &parentLoc,
	const Handle(XCAFDoc_ShapeTool) &shapeTool,
	const Handle(XCAFDoc_ColorTool) &colorTool,
	QRgb inheritedRgb,
	bool hasInheritedColor,
	BRep_Builder &builder,
	TopoDS_Compound &outCompound,
	FlatFaceColorMap &faceColorMap)
{
	QRgb curRgb = inheritedRgb;
	bool hasCurColor = hasInheritedColor;
	QRgb lblRgb = 0;
	if(TryGetLabelColor(colorTool, label, lblRgb)){
		curRgb = lblRgb;
		hasCurColor = true;
	}

	if(shapeTool->IsReference(label)){
		TDF_Label refLabel;
		if(shapeTool->GetReferredShape(label, refLabel)){
			TopLoc_Location nextLoc = parentLoc * shapeTool->GetLocation(label);
			TraverseXcafLabel(refLabel, nextLoc, shapeTool, colorTool,
			                  curRgb, hasCurColor, builder, outCompound,
			                  faceColorMap);
		}
		return;
	}

	if(shapeTool->IsAssembly(label)){
		NCollection_Sequence<TDF_Label> components;
		shapeTool->GetComponents(label, components);
		for(Standard_Integer i = 1; i <= components.Length(); i++){
			TraverseXcafLabel(components.Value(i), parentLoc, shapeTool, colorTool,
			                  curRgb, hasCurColor, builder, outCompound,
			                  faceColorMap);
		}
		return;
	}

	TopoDS_Shape localShape = shapeTool->GetShape(label);
	if(localShape.IsNull()){
		return;
	}

	CollectColorsForLeafLabel(label, localShape, parentLoc, shapeTool, colorTool,
	                          curRgb, hasCurColor, faceColorMap);

	TopoDS_Shape placedShape = localShape.Moved(parentLoc);
	builder.Add(outCompound, placedShape);
}

struct XcafDocGuard
{
	Handle(XCAFApp_Application)	app;
	Handle(TDocStd_Document)	doc;
	~XcafDocGuard(void)
	{
		if(!app.IsNull() && !doc.IsNull()){
			app->Close(doc);
		}
	}
};

void	ConfigureStepReaderForSpeed(STEPCAFControl_Reader &reader)
{
	reader.SetColorMode(Standard_True);
	reader.SetNameMode(Standard_False);
	reader.SetLayerMode(Standard_False);
	reader.SetPropsMode(Standard_False);
	reader.SetGDTMode(Standard_False);
	reader.SetMatMode(Standard_False);
	reader.SetSHUOMode(Standard_False);
}

} // namespace

//===========================================================================================

StepFileStructure::StepFileStructure(void)
	: HasBBox(false)
	, FaceCount(0)
	, OcctData(std::make_unique<StepOcctData>())
{
}

StepFileStructure::~StepFileStructure(void) = default;

StepFileStructure::StepFileStructure(const StepFileStructure &src)
	: FileName(src.FileName)
	, LastError(src.LastError)
	, Triangles(src.Triangles)
	, OrthoTriangles(src.OrthoTriangles)
	, BBoxMin(src.BBoxMin)
	, BBoxMax(src.BBoxMax)
	, HasBBox(src.HasBBox)
	, FaceCount(src.FaceCount)
	, OcctData(std::make_unique<StepOcctData>())
	, GpuToken(src.GpuToken)
{
	if(src.OcctData){
		OcctData->Shape        = src.OcctData->Shape;
		OcctData->FaceColorMap = src.OcctData->FaceColorMap;
		OcctData->FaceBoxes    = src.OcctData->FaceBoxes;
	}
}

StepFileStructure &StepFileStructure::operator=(const StepFileStructure &src)
{
	if(this != &src){
		FileName		= src.FileName;
		LastError		= src.LastError;
		Triangles		= src.Triangles;
		OrthoTriangles	= src.OrthoTriangles;
		BBoxMin			= src.BBoxMin;
		BBoxMax			= src.BBoxMax;
		HasBBox			= src.HasBBox;
		FaceCount		= src.FaceCount;
		GpuToken		= src.GpuToken;
		if(!OcctData){
			OcctData = std::make_unique<StepOcctData>();
		}
		if(src.OcctData){
			OcctData->Shape        = src.OcctData->Shape;
			OcctData->FaceColorMap = src.OcctData->FaceColorMap;
			OcctData->FaceBoxes    = src.OcctData->FaceBoxes;
		}
		else{
			OcctData->Shape.Nullify();
			OcctData->FaceColorMap.Clear();
			OcctData->FaceBoxes.clear();
		}
	}
	return *this;
}

bool	StepFileStructure::IsValid(void) const
{
	return (OcctData && !OcctData->Shape.IsNull());
}

quint64	StepFileStructure::GetGpuMeshId(void) const
{
	return GpuToken ? GpuToken->Id : 0;
}

void	StepFileStructure::AssignNewGpuMeshToken(void)
{
	if(Triangles.isEmpty()){
		GpuToken.reset();
		return;
	}
	static std::atomic<quint64> s_nextMeshId{ 1 };
	GpuToken = std::make_shared<StepGpuMeshToken>(s_nextMeshId.fetch_add(1, std::memory_order_relaxed));
}

void	StepFileStructure::Clear(void)
{
	FileName.clear();
	Triangles.clear();
	OrthoTriangles.clear();
	BBoxMin = QVector3D(0.0f, 0.0f, 0.0f);
	BBoxMax = QVector3D(0.0f, 0.0f, 0.0f);
	HasBBox = false;
	FaceCount = 0;
	GpuToken.reset();
	if(OcctData){
		OcctData->Shape.Nullify();
		OcctData->FaceColorMap.Clear();
		OcctData->FaceBoxes.clear();
	}
}

bool	StepFileStructure::LoadStepFromFile(const QString &filePath, const QString &displayName, double meshDeflection)
{
	World3DFastAlloc::Initialize();

	Clear();
	LastError.clear();
	if(filePath.isEmpty()){
		LastError = QStringLiteral("STEP file path is empty.");
		return false;
	}
	FileName = displayName.isEmpty() ? QFileInfo(filePath).fileName() : displayName;

	try{
		STEPCAFControl_Reader reader;
		ConfigureStepReaderForSpeed(reader);

		// OCCT expects UTF-8 paths; fallback to QFile + ReadStream for non-ASCII or special paths
		IFSelect_ReturnStatus status = reader.ReadFile(filePath.toUtf8().constData());
		if(status != IFSelect_RetDone){
			QFile file(filePath);
			if(file.open(QIODevice::ReadOnly)){
				QByteArray raw = file.readAll();
				file.close();
				if(!raw.isEmpty()){
					return LoadStepFromByteArray(raw, FileName, meshDeflection);
				}
			}
			LastError = QStringLiteral("STEPCAFControl_Reader::ReadFile failed (status=%1).").arg(static_cast<int>(status));
			Clear();
			return false;
		}

		bool ok = LoadFromXcafDoc(&reader, meshDeflection);
		if(!ok){
			// Fallback to plain STEPControl_Reader (geometry without XCAF colors)
			STEPControl_Reader plainReader;
			if(plainReader.ReadFile(filePath.toUtf8().constData()) == IFSelect_RetDone){
				plainReader.TransferRoots();
				TopoDS_Shape plainShape = plainReader.OneShape();
				if(!plainShape.IsNull()){
					if(!OcctData){
						OcctData = std::make_unique<StepOcctData>();
					}
					OcctData->Shape = plainShape;
					BuildDrawMeshAndFaceBoxes(meshDeflection);
					BuildOrthoLodMesh();
					AssignNewGpuMeshToken();
					if(!Triangles.isEmpty()){
						LastError.clear();
						ok = true;
					}
				}
			}
		}

		World3DFastAlloc::PurgeAfterLoad();

		if(!ok){
			if(LastError.isEmpty()){
				LastError = QStringLiteral("Failed to extract geometry from STEP file.");
			}
			Clear();
			return false;
		}
		return true;
	}
	catch(const Standard_Failure &e){
		LastError = QStringLiteral("OCCT exception: %1").arg(QString::fromUtf8(e.GetMessageString() ? e.GetMessageString() : "unknown"));
		Clear();
		return false;
	}
	catch(const std::exception &e){
		LastError = QStringLiteral("C++ exception: %1").arg(QString::fromUtf8(e.what()));
		Clear();
		return false;
	}
	catch(...){
		LastError = QStringLiteral("Unknown exception while loading STEP file.");
		Clear();
		return false;
	}
}

bool	StepFileStructure::LoadStepFromByteArray(const QByteArray &data, const QString &fileName, double meshDeflection)
{
	World3DFastAlloc::Initialize();

	Clear();
	LastError.clear();
	FileName = fileName;

	if(data.isEmpty()){
		LastError = QStringLiteral("STEP data buffer is empty.");
		return false;
	}

	try{
		STEPCAFControl_Reader reader;
		ConfigureStepReaderForSpeed(reader);

#if OCC_VERSION_HEX >= 0x070600
		// Zero-copy direct parse from memory without touching disk
		MemReadStreamBuf memBuf(data.constData(), static_cast<std::size_t>(data.size()));
		std::istream memStream(&memBuf);
		IFSelect_ReturnStatus status = reader.ReadStream("memory.step", memStream);
#else
		QTemporaryFile tmpFile(QDir::tempPath() + /**/"/world3d_XXXXXX.step");
		if(tmpFile.open() == false){
			LastError = QStringLiteral("Failed to create temporary STEP file.");
			return false;
		}
		tmpFile.write(data);
		tmpFile.flush();
		QString tmpPath = tmpFile.fileName();
		tmpFile.close();
		IFSelect_ReturnStatus status = reader.ReadFile(tmpPath.toUtf8().constData());
#endif

		if(status != IFSelect_RetDone){
			LastError = QStringLiteral("STEPCAFControl_Reader::ReadStream failed (status=%1).").arg(static_cast<int>(status));
			Clear();
			return false;
		}

		bool ok = LoadFromXcafDoc(&reader, meshDeflection);
		if(!ok){
			// Fallback to plain STEPControl_Reader
			STEPControl_Reader plainReader;
#if OCC_VERSION_HEX >= 0x070600
			MemReadStreamBuf memBuf2(data.constData(), static_cast<std::size_t>(data.size()));
			std::istream memStream2(&memBuf2);
			if(plainReader.ReadStream("memory.step", memStream2) == IFSelect_RetDone){
				plainReader.TransferRoots();
				TopoDS_Shape plainShape = plainReader.OneShape();
				if(!plainShape.IsNull()){
					if(!OcctData){
						OcctData = std::make_unique<StepOcctData>();
					}
					OcctData->Shape = plainShape;
					BuildDrawMeshAndFaceBoxes(meshDeflection);
					BuildOrthoLodMesh();
					AssignNewGpuMeshToken();
					if(!Triangles.isEmpty()){
						LastError.clear();
						ok = true;
					}
				}
			}
#endif
		}

		World3DFastAlloc::PurgeAfterLoad();

		if(!ok){
			if(LastError.isEmpty()){
				LastError = QStringLiteral("Failed to extract geometry from STEP stream.");
			}
			Clear();
			return false;
		}
		return true;
	}
	catch(const Standard_Failure &e){
		LastError = QStringLiteral("OCCT exception: %1").arg(QString::fromUtf8(e.GetMessageString() ? e.GetMessageString() : "unknown"));
		Clear();
		return false;
	}
	catch(const std::exception &e){
		LastError = QStringLiteral("C++ exception: %1").arg(QString::fromUtf8(e.what()));
		Clear();
		return false;
	}
	catch(...){
		LastError = QStringLiteral("Unknown exception while loading STEP stream.");
		Clear();
		return false;
	}
}

bool	StepFileStructure::LoadFromXcafDoc(void *readerPtr, double meshDeflection)
{
	if(!OcctData){
		OcctData = std::make_unique<StepOcctData>();
	}
	STEPCAFControl_Reader &reader = *static_cast<STEPCAFControl_Reader *>(readerPtr);

	{
		XcafDocGuard guard;
		guard.app = XCAFApp_Application::GetApplication();
		guard.app->NewDocument(/**/"MDTV-XCAF", guard.doc);

		if(!reader.Transfer(guard.doc)){
			LastError = QStringLiteral("STEPCAFControl_Reader::Transfer failed.");
			return false;
		}

		Handle(XCAFDoc_ShapeTool) shapeTool = XCAFDoc_DocumentTool::ShapeTool(guard.doc->Main());
		Handle(XCAFDoc_ColorTool) colorTool = XCAFDoc_DocumentTool::ColorTool(guard.doc->Main());

		NCollection_Sequence<TDF_Label> freeLabels;
		shapeTool->GetFreeShapes(freeLabels);

		// Pre-reserve flat face color pool to minimize reallocations on large assemblies
		OcctData->FaceColorMap.Reserve(4096);

		BRep_Builder builder;
		TopoDS_Compound compound;
		builder.MakeCompound(compound);

		for(Standard_Integer i = 1; i <= freeLabels.Length(); i++){
			TraverseXcafLabel(freeLabels.Value(i), TopLoc_Location(),
			                  shapeTool, colorTool,
			                  qRgba(128, 128, 128, 255), false,
			                  builder, compound,
			                  OcctData->FaceColorMap);
		}

		bool hasAnyFace = false;
		if(freeLabels.Length() > 0){
			TopExp_Explorer checkExp(compound, TopAbs_FACE);
			hasAnyFace = checkExp.More();
		}

		if(hasAnyFace){
			OcctData->Shape = compound;
		}
		else{
			OcctData->Shape = reader.Reader().OneShape();
		}
	} // Close XCAF document before meshing to free temporary STEP entities immediately

	if(OcctData->Shape.IsNull()){
		LastError = QStringLiteral("Loaded STEP shape is null.");
		return false;
	}

	BuildDrawMeshAndFaceBoxes(meshDeflection);
	BuildOrthoLodMesh();
	AssignNewGpuMeshToken();

	if(Triangles.isEmpty()){
		LastError = QStringLiteral("No display triangles were generated (FaceCount=%1).").arg(FaceCount);
		return false;
	}
	return true;
}

void	StepFileStructure::BuildDrawMeshAndFaceBoxes(double deflection)
{
	Triangles.clear();
	HasBBox = false;
	FaceCount = 0;
	if(!OcctData || OcctData->Shape.IsNull()){
		return;
	}
	OcctData->FaceBoxes.clear();

	// Estimate overall model diagonal to compute adaptive display deflection
	Bnd_Box coarseBox;
	BRepBndLib::Add(OcctData->Shape, coarseBox, Standard_False);
	double diag = 100.0;
	if(!coarseBox.IsVoid()){
		diag = std::sqrt(coarseBox.SquareExtent());
	}

	// Use absolute linear deflection (Relative = Standard_False) to prevent mesh collapse on large assemblies
	const double adaptiveDeflection = (std::max)(deflection, diag * 0.0015);

	IMeshTools_Parameters meshParams;
	meshParams.Deflection               = adaptiveDeflection;
	meshParams.Angle                    = 0.5;
	meshParams.Relative                 = Standard_False;
	meshParams.InParallel               = Standard_True;
	meshParams.MinSize                  = (std::min)(0.05, adaptiveDeflection * 0.1);
	meshParams.InternalVerticesMode     = Standard_False;
	meshParams.ControlSurfaceDeflection = Standard_True;

	BRepMesh_IncrementalMesh mesher(OcctData->Shape, meshParams);

	// First pass: count faces and triangles for single-shot allocation
	int totalFaces = 0;
	int totalTris  = 0;
	for(TopExp_Explorer exp(OcctData->Shape, TopAbs_FACE); exp.More(); exp.Next()){
		totalFaces++;
		TopoDS_Face face = TopoDS::Face(exp.Current());
		TopLoc_Location loc;
		Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
		if(!tri.IsNull()){
			totalTris += tri->NbTriangles();
		}
	}

	// Retry once with conservative parameters if meshing produced zero triangles
	if(totalFaces > 0 && totalTris == 0){
		IMeshTools_Parameters fallbackParams;
		fallbackParams.Deflection = 0.5;
		fallbackParams.Angle      = 0.5;
		fallbackParams.Relative   = Standard_False;
		fallbackParams.InParallel = Standard_True;
		BRepMesh_IncrementalMesh fallbackMesher(OcctData->Shape, fallbackParams);

		for(TopExp_Explorer exp(OcctData->Shape, TopAbs_FACE); exp.More(); exp.Next()){
			TopoDS_Face face = TopoDS::Face(exp.Current());
			TopLoc_Location loc;
			Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
			if(!tri.IsNull()){
				totalTris += tri->NbTriangles();
			}
		}
	}

	FaceCount = totalFaces;
	Triangles.reserve(totalTris);
	OcctData->FaceBoxes.reserve(totalFaces);

	const double boxMargin = adaptiveDeflection * 2.0 + 1e-2;
	float globalMinX = (std::numeric_limits<float>::max)();
	float globalMinY = (std::numeric_limits<float>::max)();
	float globalMinZ = (std::numeric_limits<float>::max)();
	float globalMaxX = -(std::numeric_limits<float>::max)();
	float globalMaxY = -(std::numeric_limits<float>::max)();
	float globalMaxZ = -(std::numeric_limits<float>::max)();

	// Single reusable scratch vector across all faces (zero per-face heap allocations)
	std::vector<QVector3D> faceNodes;
	faceNodes.reserve(256);

	for(TopExp_Explorer exp(OcctData->Shape, TopAbs_FACE); exp.More(); exp.Next()){
		TopoDS_Face face = TopoDS::Face(exp.Current());
		QRgb faceRgb = qRgba(128, 128, 128, 255);
		const bool hasFaceColor = OcctData->GetFaceColor(face, faceRgb);

		StepFaceBox fb;
		fb.Face     = face;
		fb.ColorRgb = faceRgb;
		fb.HasColor = hasFaceColor;

		TopLoc_Location loc;
		Handle(Poly_Triangulation) tri = BRep_Tool::Triangulation(face, loc);
		if(!tri.IsNull() && tri->NbTriangles() > 0){
			const gp_Trsf trsf = loc.Transformation();
			const bool isReversed = (face.Orientation() == TopAbs_REVERSED);
			const int nNodes = tri->NbNodes();
			const int nTriangles = tri->NbTriangles();

			faceNodes.resize(static_cast<std::size_t>(nNodes));
			double fMinX = (std::numeric_limits<double>::max)();
			double fMinY = (std::numeric_limits<double>::max)();
			double fMinZ = (std::numeric_limits<double>::max)();
			double fMaxX = -(std::numeric_limits<double>::max)();
			double fMaxY = -(std::numeric_limits<double>::max)();
			double fMaxZ = -(std::numeric_limits<double>::max)();

			for(int i = 1; i <= nNodes; i++){
				gp_Pnt p = tri->Node(i).Transformed(trsf);
				const double px = p.X();
				const double py = p.Y();
				const double pz = p.Z();
				if(px < fMinX) fMinX = px;
				if(py < fMinY) fMinY = py;
				if(pz < fMinZ) fMinZ = pz;
				if(px > fMaxX) fMaxX = px;
				if(py > fMaxY) fMaxY = py;
				if(pz > fMaxZ) fMaxZ = pz;
				faceNodes[static_cast<std::size_t>(i - 1)] = QVector3D(
					static_cast<float>(px), static_cast<float>(py), static_cast<float>(pz));
			}

			fb.MinX = fMinX - boxMargin;
			fb.MinY = fMinY - boxMargin;
			fb.MinZ = fMinZ - boxMargin;
			fb.MaxX = fMaxX + boxMargin;
			fb.MaxY = fMaxY + boxMargin;
			fb.MaxZ = fMaxZ + boxMargin;

			if(static_cast<float>(fMinX) < globalMinX) globalMinX = static_cast<float>(fMinX);
			if(static_cast<float>(fMinY) < globalMinY) globalMinY = static_cast<float>(fMinY);
			if(static_cast<float>(fMinZ) < globalMinZ) globalMinZ = static_cast<float>(fMinZ);
			if(static_cast<float>(fMaxX) > globalMaxX) globalMaxX = static_cast<float>(fMaxX);
			if(static_cast<float>(fMaxY) > globalMaxY) globalMaxY = static_cast<float>(fMaxY);
			if(static_cast<float>(fMaxZ) > globalMaxZ) globalMaxZ = static_cast<float>(fMaxZ);
			HasBBox = true;

			for(int i = 1; i <= nTriangles; i++){
				Standard_Integer n1, n2, n3;
				tri->Triangle(i).Get(n1, n2, n3);
				if(isReversed){
					std::swap(n2, n3);
				}
				if(n1 < 1 || n1 > nNodes || n2 < 1 || n2 > nNodes || n3 < 1 || n3 > nNodes){
					continue;
				}
				StepTriangle st;
				st.v0       = faceNodes[static_cast<std::size_t>(n1 - 1)];
				st.v1       = faceNodes[static_cast<std::size_t>(n2 - 1)];
				st.v2       = faceNodes[static_cast<std::size_t>(n3 - 1)];
				st.normal   = QVector3D::crossProduct(st.v1 - st.v0, st.v2 - st.v0).normalized();
				st.colorRgb = faceRgb;
				st.hasColor = hasFaceColor;
				Triangles.append(st);
			}
		}
		else{
			Bnd_Box b;
			BRepBndLib::Add(face, b, Standard_False);
			if(!b.IsVoid()){
				b.Get(fb.MinX, fb.MinY, fb.MinZ, fb.MaxX, fb.MaxY, fb.MaxZ);
				fb.MinX -= 1e-2; fb.MinY -= 1e-2; fb.MinZ -= 1e-2;
				fb.MaxX += 1e-2; fb.MaxY += 1e-2; fb.MaxZ += 1e-2;
			}
		}
		OcctData->FaceBoxes.append(fb);
	}

	if(HasBBox){
		BBoxMin = QVector3D(globalMinX, globalMinY, globalMinZ);
		BBoxMax = QVector3D(globalMaxX, globalMaxY, globalMaxZ);
	}
}

void	StepFileStructure::BuildOrthoLodMesh(void)
{
	OrthoTriangles.clear();
	const int n = Triangles.size();
	if(n <= kMaxOrthoTriangles){
		return; // Small enough; GetOrthoTriangles() uses Triangles directly
	}

	struct AreaIdx {
		float areaSq;
		int   index;
	};
	std::vector<AreaIdx> ranked(static_cast<std::size_t>(n));
	const StepTriangle *triData = Triangles.constData();
	for(int i = 0; i < n; i++){
		const StepTriangle &t = triData[i];
		QVector3D c = QVector3D::crossProduct(t.v1 - t.v0, t.v2 - t.v0);
		ranked[static_cast<std::size_t>(i)] = AreaIdx{ c.lengthSquared(), i };
	}

	const int keepLarge = (kMaxOrthoTriangles * 3) / 4;
	std::nth_element(ranked.begin(), ranked.begin() + keepLarge, ranked.end(),
		[](const AreaIdx &a, const AreaIdx &b){ return a.areaSq > b.areaSq; });

	OrthoTriangles.reserve(kMaxOrthoTriangles);
	for(int i = 0; i < keepLarge; i++){
		OrthoTriangles.append(triData[ranked[static_cast<std::size_t>(i)].index]);
	}

	const int remBudget = kMaxOrthoTriangles - keepLarge;
	const int remCount  = n - keepLarge;
	if(remBudget > 0 && remCount > 0){
		const double step = static_cast<double>(remCount) / static_cast<double>(remBudget);
		for(int i = 0; i < remBudget; i++){
			int idx = keepLarge + static_cast<int>(i * step);
			if(idx < n){
				OrthoTriangles.append(triData[ranked[static_cast<std::size_t>(idx)].index]);
			}
		}
	}
}

bool	StepFileStructure::IntersectRay(
	double viewPosX, double viewPosY, double viewPosZ,
	double viewDirX, double viewDirY, double viewDirZ,
	StepRayHitResult &outResult) const
{
	outResult = StepRayHitResult();
	if(!OcctData || OcctData->Shape.IsNull() || OcctData->FaceBoxes.isEmpty()){
		return false;
	}

	const double len = std::sqrt(viewDirX * viewDirX + viewDirY * viewDirY + viewDirZ * viewDirZ);
	if(len < 1e-12){
		return false;
	}
	const double dx = viewDirX / len;
	const double dy = viewDirY / len;
	const double dz = viewDirZ / len;

	const double invDx = (std::fabs(dx) > 1e-15) ? (1.0 / dx) : std::copysign(1e30, dx);
	const double invDy = (std::fabs(dy) > 1e-15) ? (1.0 / dy) : std::copysign(1e30, dy);
	const double invDz = (std::fabs(dz) > 1e-15) ? (1.0 / dz) : std::copysign(1e30, dz);

	// Fast rejection against overall item bounding box
	if(HasBBox){
		double dummyNear = 0.0;
		const double pad = 1.0;
		if(!RayIntersectsAABB(
				viewPosX, viewPosY, viewPosZ, invDx, invDy, invDz,
				BBoxMin.x() - pad, BBoxMin.y() - pad, BBoxMin.z() - pad,
				BBoxMax.x() + pad, BBoxMax.y() + pad, BBoxMax.z() + pad,
				RealLast(), dummyNear)){
			return false;
		}
	}

	// Collect only candidate faces whose AABB intersects the ray
	struct CandidateFace {
		int    index;
		double tNear;
	};
	QVector<CandidateFace> candidates;
	candidates.reserve(32);

	const int numFaces = OcctData->FaceBoxes.size();
	for(int i = 0; i < numFaces; i++){
		const StepFaceBox &fb = OcctData->FaceBoxes[i];
		double tNear = 0.0;
		if(RayIntersectsAABB(
				viewPosX, viewPosY, viewPosZ, invDx, invDy, invDz,
				fb.MinX, fb.MinY, fb.MinZ, fb.MaxX, fb.MaxY, fb.MaxZ,
				RealLast(), tNear)){
			candidates.append({ i, tNear });
		}
	}
	if(candidates.isEmpty()){
		return false;
	}

	// Process nearest AABBs first to enable early termination
	std::sort(candidates.begin(), candidates.end(), [](const CandidateFace &a, const CandidateFace &b){
		return a.tNear < b.tNear;
	});

	gp_Pnt eye(viewPosX, viewPosY, viewPosZ);
	gp_Dir dir(dx, dy, dz);
	gp_Lin ray(eye, dir);

	bool   found = false;
	double bestW = RealLast();
	double bestU = 0.0;
	double bestV = 0.0;
	gp_Pnt bestPnt;
	int    bestFaceIdx = -1;

	for(const CandidateFace &cand : candidates){
		if(found && cand.tNear > bestW){
			break;
		}

		const StepFaceBox &fb = OcctData->FaceBoxes[cand.index];
		IntCurvesFace_Intersector faceIntersector(fb.Face, Precision::Confusion());
		faceIntersector.Perform(ray, 0.0, bestW);

		if(faceIntersector.IsDone() && faceIntersector.NbPnt() > 0){
			const int nPnt = faceIntersector.NbPnt();
			for(int k = 1; k <= nPnt; k++){
				const double w = faceIntersector.WParameter(k);
				if(w >= 0.0 && w < bestW){
					found       = true;
					bestW       = w;
					bestU       = faceIntersector.UParameter(k);
					bestV       = faceIntersector.VParameter(k);
					bestPnt     = faceIntersector.Pnt(k);
					bestFaceIdx = cand.index;
				}
			}
		}
	}

	if(!found || bestFaceIdx < 0){
		return false;
	}

	const StepFaceBox &hitFb = OcctData->FaceBoxes[bestFaceIdx];
	BRepAdaptor_Surface surf(hitFb.Face, Standard_True);
	BRepLProp_SLProps props(surf, bestU, bestV, 1, Precision::Confusion());
	if(!props.IsNormalDefined()){
		return false;
	}

	gp_Dir normal = props.Normal();
	if(hitFb.Face.Orientation() == TopAbs_REVERSED){
		normal.Reverse();
	}

	outResult.Hit      = true;
	outResult.Distance = bestW;
	outResult.PointX   = bestPnt.X();
	outResult.PointY   = bestPnt.Y();
	outResult.PointZ   = bestPnt.Z();
	outResult.NormalX  = normal.X();
	outResult.NormalY  = normal.Y();
	outResult.NormalZ  = normal.Z();
	outResult.PlaneD   = -(normal.X() * bestPnt.X() + normal.Y() * bestPnt.Y() + normal.Z() * bestPnt.Z());
	outResult.FileName = FileName;
	outResult.HasColor = hitFb.HasColor;
	outResult.Color    = QColor::fromRgba(hitFb.ColorRgb);
	return true;
}

bool	StepFileStructure::Save(QIODevice *f)
{
	// Binary cache format (W3D2): skips STEP text re-parsing and re-meshing on reload
	if(::Save(f, kStepBinaryMagic) == false)	return false;
	if(::Save(f, FileName) == false)			return false;
	if(::Save(f, HasBBox) == false)				return false;
	if(::Save(f, BBoxMin.x()) == false)			return false;
	if(::Save(f, BBoxMin.y()) == false)			return false;
	if(::Save(f, BBoxMin.z()) == false)			return false;
	if(::Save(f, BBoxMax.x()) == false)			return false;
	if(::Save(f, BBoxMax.y()) == false)			return false;
	if(::Save(f, BBoxMax.z()) == false)			return false;
	if(::Save(f, FaceCount) == false)			return false;

	// Serialize OCCT B-Rep shape using fast native BinTools format
	QByteArray shapeBin;
	if(OcctData && !OcctData->Shape.IsNull()){
		std::ostringstream oss(std::ios::binary);
		BinTools::Write(OcctData->Shape, oss);
		const std::string &str = oss.str();
		shapeBin = QByteArray(str.data(), static_cast<int>(str.size()));
	}
	if(::Save(f, shapeBin) == false)			return false;

	// Serialize pre-built draw triangles as a single contiguous block
	int32 triCount = Triangles.size();
	if(::Save(f, triCount) == false)			return false;
	if(triCount > 0){
		QByteArray triBytes(reinterpret_cast<const char *>(Triangles.constData()),
		                    triCount * static_cast<int>(sizeof(StepTriangle)));
		if(::Save(f, triBytes) == false)		return false;
	}

	// Serialize per-face AABBs and colors in TopExp_Explorer order
	int32 fbCount = (OcctData ? OcctData->FaceBoxes.size() : 0);
	if(::Save(f, fbCount) == false)				return false;
	for(int i = 0; i < fbCount; i++){
		const StepFaceBox &fb = OcctData->FaceBoxes[i];
		if(::Save(f, fb.MinX) == false)		return false;
		if(::Save(f, fb.MinY) == false)		return false;
		if(::Save(f, fb.MinZ) == false)		return false;
		if(::Save(f, fb.MaxX) == false)		return false;
		if(::Save(f, fb.MaxY) == false)		return false;
		if(::Save(f, fb.MaxZ) == false)		return false;
		quint32 rgb = static_cast<quint32>(fb.ColorRgb);
		if(::Save(f, rgb) == false)			return false;
		if(::Save(f, fb.HasColor) == false)	return false;
	}
	return true;
}

bool	StepFileStructure::Load(QIODevice *f)
{
	World3DFastAlloc::Initialize();

	Clear();
	LastError.clear();
	if(!OcctData){
		OcctData = std::make_unique<StepOcctData>();
	}

	const qint64 startPos = f->pos();
	quint32 magic = 0;
	if(::Load(f, magic) == false){
		return false;
	}

	if(magic != kStepBinaryMagic){
		// Backward compatibility with legacy format (FileName + raw STEP text)
		if(!f->seek(startPos)){
			return false;
		}
		QString fName;
		QByteArray raw;
		if(::Load(f, fName) == false)	return false;
		if(::Load(f, raw) == false)		return false;
		if(!raw.isEmpty()){
			return LoadStepFromByteArray(raw, fName);
		}
		FileName = fName;
		return true;
	}

	float minX = 0.0f, minY = 0.0f, minZ = 0.0f;
	float maxX = 0.0f, maxY = 0.0f, maxZ = 0.0f;
	if(::Load(f, FileName) == false)	return false;
	if(::Load(f, HasBBox) == false)		return false;
	if(::Load(f, minX) == false)		return false;
	if(::Load(f, minY) == false)		return false;
	if(::Load(f, minZ) == false)		return false;
	if(::Load(f, maxX) == false)		return false;
	if(::Load(f, maxY) == false)		return false;
	if(::Load(f, maxZ) == false)		return false;
	if(::Load(f, FaceCount) == false)	return false;
	BBoxMin = QVector3D(minX, minY, minZ);
	BBoxMax = QVector3D(maxX, maxY, maxZ);

	QByteArray shapeBin;
	if(::Load(f, shapeBin) == false)	return false;
	if(!shapeBin.isEmpty()){
		MemReadStreamBuf memBuf(shapeBin.constData(), static_cast<std::size_t>(shapeBin.size()));
		std::istream iss(&memBuf);
		BinTools::Read(OcctData->Shape, iss);
	}

	int32 triCount = 0;
	if(::Load(f, triCount) == false)	return false;
	if(triCount > 0){
		QByteArray triBytes;
		if(::Load(f, triBytes) == false)	return false;
		if(triBytes.size() != triCount * static_cast<int>(sizeof(StepTriangle))){
			return false;
		}
		Triangles.resize(triCount);
		std::memcpy(Triangles.data(), triBytes.constData(), static_cast<std::size_t>(triBytes.size()));
	}

	int32 fbCount = 0;
	if(::Load(f, fbCount) == false)		return false;
	OcctData->FaceBoxes.resize(fbCount);
	for(int i = 0; i < fbCount; i++){
		StepFaceBox &fb = OcctData->FaceBoxes[i];
		if(::Load(f, fb.MinX) == false)		return false;
		if(::Load(f, fb.MinY) == false)		return false;
		if(::Load(f, fb.MinZ) == false)		return false;
		if(::Load(f, fb.MaxX) == false)		return false;
		if(::Load(f, fb.MaxY) == false)		return false;
		if(::Load(f, fb.MaxZ) == false)		return false;
		quint32 rgb = 0;
		if(::Load(f, rgb) == false)			return false;
		fb.ColorRgb = static_cast<QRgb>(rgb);
		if(::Load(f, fb.HasColor) == false)	return false;
	}

	// Re-bind TopoDS_Face handles to restored FaceBoxes in identical TopExp_Explorer order
	if(!OcctData->Shape.IsNull()){
		int idx = 0;
		for(TopExp_Explorer exp(OcctData->Shape, TopAbs_FACE); exp.More() && idx < fbCount; exp.Next(), idx++){
			OcctData->FaceBoxes[idx].Face = TopoDS::Face(exp.Current());
		}
	}

	BuildOrthoLodMesh();
	AssignNewGpuMeshToken();
	return true;
}