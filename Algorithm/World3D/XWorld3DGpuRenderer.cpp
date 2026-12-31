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

#include "XWorld3DGpuRenderer.h"
#include "XWorld3D.h"

#include <QCoreApplication>
#include <QHash>
#include <QMatrix4x4>
#include <QMutex>
#include <QMutexLocker>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QSurfaceFormat>
#include <QThread>
#include <QPainter>
#include <omp.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

#ifndef GL_DEPTH_COMPONENT24
#define GL_DEPTH_COMPONENT24 0x81A6
#endif

namespace {

// 32-byte aligned interleaved vertex stored persistently in GPU VBO
struct GpuVertex
{
	float	px, py, pz;		// offset 0
	float	nx, ny, nz;		// offset 12
	quint8	r, g, b, a;		// offset 24
	quint8	hasColor;		// offset 28
	quint8	pad[3];			// offset 29 -> 32 bytes total
};
static_assert(sizeof(GpuVertex) == 32, "GpuVertex must be 32 bytes");

struct GpuMeshEntry
{
	GLuint	vbo;
	GLsizei	vertexCount;

	GpuMeshEntry(void) : vbo(0), vertexCount(0) {}
};

struct GpuFboTarget
{
	GLuint	fbo;
	GLuint	colorTex;
	GLuint	depthRbo;
	int		width;
	int		height;

	GpuFboTarget(void) : fbo(0), colorTex(0), depthRbo(0), width(0), height(0) {}
};

// Optional VAO function pointers resolved at runtime for OpenGL 3.3+ Core / GLES 3.0+
typedef void (QOPENGLF_APIENTRYP FnGenVertexArrays)(GLsizei, GLuint *);
typedef void (QOPENGLF_APIENTRYP FnBindVertexArray)(GLuint);
typedef void (QOPENGLF_APIENTRYP FnDeleteVertexArrays)(GLsizei, const GLuint *);

QMutex				s_deleteQueueMutex;
QVector<quint64>	s_pendingDeleteMeshes;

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

// RAII guard to restore any previously active OpenGL context in the host application
struct ScopedGLContextRestore
{
	QOpenGLContext	*prevCtx;
	QSurface		*prevSurface;
	QOpenGLContext	*activeCtx;

	explicit ScopedGLContextRestore(QOpenGLContext *ctx)
		: prevCtx(QOpenGLContext::currentContext())
		, prevSurface(prevCtx ? prevCtx->surface() : nullptr)
		, activeCtx(ctx)
	{}

	~ScopedGLContextRestore(void)
	{
		if(activeCtx != nullptr){
			activeCtx->doneCurrent();
		}
		if(prevCtx != nullptr && prevSurface != nullptr){
			prevCtx->makeCurrent(prevSurface);
		}
	}
};

} // namespace

struct World3DGpuRenderer::Impl
{
	QOpenGLContext		*context;
	QOffscreenSurface	*surface;
	QOpenGLFunctions	gl;
	QThread				*ownerThread;
	bool				initialized;
	bool				initFailed;
	bool				shutdownHooked;

	FnGenVertexArrays		fnGenVertexArrays;
	FnBindVertexArray		fnBindVertexArray;
	FnDeleteVertexArrays	fnDeleteVertexArrays;
	GLuint					vao;

	GLuint	program;
	GLint	locMvp;
	GLint	locLightDir;
	GLint	locDefaultColor;
	GLint	locSelectedColor;
	GLint	locIsSelected;
	GLint	locAmbient;
	GLint	locDiffuseScale;
	GLint	locSwizzleBGRA;

	GpuFboTarget					mainFbo;
	GpuFboTarget					orthoFbo;
	QHash<quint64, GpuMeshEntry>	meshCache;
	std::vector<QRgb>				readbackBuf;
	std::vector<GpuVertex>			uploadScratch;

	Impl(void)
		: context(nullptr)
		, surface(nullptr)
		, ownerThread(nullptr)
		, initialized(false)
		, initFailed(false)
		, shutdownHooked(false)
		, fnGenVertexArrays(nullptr)
		, fnBindVertexArray(nullptr)
		, fnDeleteVertexArrays(nullptr)
		, vao(0)
		, program(0)
		, locMvp(-1)
		, locLightDir(-1)
		, locDefaultColor(-1)
		, locSelectedColor(-1)
		, locIsSelected(-1)
		, locAmbient(-1)
		, locDiffuseScale(-1)
		, locSwizzleBGRA(-1)
	{}

	bool	EnsureInitialized(void);
	bool	BuildShaderProgram(bool isES, int majorVer);
	bool	EnsureFbo(GpuFboTarget &target, int w, int h);
	void	DestroyFbo(GpuFboTarget &target);
	void	FlushPendingDeletes(void);
	GpuMeshEntry *GetOrUploadMesh(const StepFileStructure &stepData);
	void	BindVertexAttribs(GLuint vbo);
	void	ReleaseAllResources(void);
};

bool	World3DGpuRenderer::Impl::BuildShaderProgram(bool isES, int majorVer)
{
	QByteArray vsSrc;
	QByteArray fsSrc;

	if(isES && majorVer >= 3){
		vsSrc =
			"#version 300 es\n"
			"precision highp float;\n"
			"in vec3 aPos;\n"
			"in vec3 aNormal;\n"
			"in vec4 aColor;\n"
			"in float aHasColor;\n"
			"uniform mat4 uMvp;\n"
			"out vec3 vNormal;\n"
			"out vec4 vColor;\n"
			"out float vHasColor;\n"
			"void main() {\n"
			"    gl_Position = uMvp * vec4(aPos, 1.0);\n"
			"    vNormal = aNormal;\n"
			"    vColor = aColor;\n"
			"    vHasColor = aHasColor;\n"
			"}\n";
		fsSrc =
			"#version 300 es\n"
			"precision highp float;\n"
			"in vec3 vNormal;\n"
			"in vec4 vColor;\n"
			"in float vHasColor;\n"
			"uniform vec3 uLightDir;\n"
			"uniform vec4 uDefaultColor;\n"
			"uniform vec4 uSelectedColor;\n"
			"uniform float uIsSelected;\n"
			"uniform float uAmbient;\n"
			"uniform float uDiffuseScale;\n"
			"uniform float uSwizzleBGRA;\n"
			"out vec4 fragColor;\n"
			"void main() {\n"
			"    vec4 baseCol = (vHasColor > 0.5) ? vColor : uDefaultColor;\n"
			"    if(uIsSelected > 0.5) {\n"
			"        baseCol.rgb = 0.5 * (baseCol.rgb + uSelectedColor.rgb);\n"
			"    }\n"
			"    float diffuse = abs(dot(normalize(vNormal), uLightDir));\n"
			"    float shade = uAmbient + uDiffuseScale * diffuse;\n"
			"    vec4 shaded = vec4(clamp(baseCol.rgb * shade, 0.0, 1.0), baseCol.a);\n"
			"    fragColor = (uSwizzleBGRA > 0.5) ? shaded.bgra : shaded;\n"
			"}\n";
	}
	else if(!isES && majorVer >= 3){
		vsSrc =
			"#version 330 core\n"
			"in vec3 aPos;\n"
			"in vec3 aNormal;\n"
			"in vec4 aColor;\n"
			"in float aHasColor;\n"
			"uniform mat4 uMvp;\n"
			"out vec3 vNormal;\n"
			"out vec4 vColor;\n"
			"out float vHasColor;\n"
			"void main() {\n"
			"    gl_Position = uMvp * vec4(aPos, 1.0);\n"
			"    vNormal = aNormal;\n"
			"    vColor = aColor;\n"
			"    vHasColor = aHasColor;\n"
			"}\n";
		fsSrc =
			"#version 330 core\n"
			"in vec3 vNormal;\n"
			"in vec4 vColor;\n"
			"in float vHasColor;\n"
			"uniform vec3 uLightDir;\n"
			"uniform vec4 uDefaultColor;\n"
			"uniform vec4 uSelectedColor;\n"
			"uniform float uIsSelected;\n"
			"uniform float uAmbient;\n"
			"uniform float uDiffuseScale;\n"
			"uniform float uSwizzleBGRA;\n"
			"out vec4 fragColor;\n"
			"void main() {\n"
			"    vec4 baseCol = (vHasColor > 0.5) ? vColor : uDefaultColor;\n"
			"    if(uIsSelected > 0.5) {\n"
			"        baseCol.rgb = 0.5 * (baseCol.rgb + uSelectedColor.rgb);\n"
			"    }\n"
			"    float diffuse = abs(dot(normalize(vNormal), uLightDir));\n"
			"    float shade = uAmbient + uDiffuseScale * diffuse;\n"
			"    vec4 shaded = vec4(clamp(baseCol.rgb * shade, 0.0, 1.0), baseCol.a);\n"
			"    fragColor = (uSwizzleBGRA > 0.5) ? shaded.bgra : shaded;\n"
			"}\n";
	}
	else{
		const QByteArray header = isES
			? QByteArray("precision mediump float;\n")
			: QByteArray("#version 120\n");
		vsSrc = header +
			"attribute vec3 aPos;\n"
			"attribute vec3 aNormal;\n"
			"attribute vec4 aColor;\n"
			"attribute float aHasColor;\n"
			"uniform mat4 uMvp;\n"
			"varying vec3 vNormal;\n"
			"varying vec4 vColor;\n"
			"varying float vHasColor;\n"
			"void main() {\n"
			"    gl_Position = uMvp * vec4(aPos, 1.0);\n"
			"    vNormal = aNormal;\n"
			"    vColor = aColor;\n"
			"    vHasColor = aHasColor;\n"
			"}\n";
		fsSrc = header +
			"varying vec3 vNormal;\n"
			"varying vec4 vColor;\n"
			"varying float vHasColor;\n"
			"uniform vec3 uLightDir;\n"
			"uniform vec4 uDefaultColor;\n"
			"uniform vec4 uSelectedColor;\n"
			"uniform float uIsSelected;\n"
			"uniform float uAmbient;\n"
			"uniform float uDiffuseScale;\n"
			"uniform float uSwizzleBGRA;\n"
			"void main() {\n"
			"    vec4 baseCol = (vHasColor > 0.5) ? vColor : uDefaultColor;\n"
			"    if(uIsSelected > 0.5) {\n"
			"        baseCol.rgb = 0.5 * (baseCol.rgb + uSelectedColor.rgb);\n"
			"    }\n"
			"    float diffuse = abs(dot(normalize(vNormal), uLightDir));\n"
			"    float shade = uAmbient + uDiffuseScale * diffuse;\n"
			"    vec4 shaded = vec4(clamp(baseCol.rgb * shade, 0.0, 1.0), baseCol.a);\n"
			"    gl_FragColor = (uSwizzleBGRA > 0.5) ? shaded.bgra : shaded;\n"
			"}\n";
	}

	auto compileShader = [&](GLenum type, const QByteArray &src) -> GLuint {
		GLuint sh = gl.glCreateShader(type);
		const char *ptr = src.constData();
		GLint len = static_cast<GLint>(src.size());
		gl.glShaderSource(sh, 1, &ptr, &len);
		gl.glCompileShader(sh);
		GLint ok = 0;
		gl.glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
		if(!ok){
			gl.glDeleteShader(sh);
			return 0;
		}
		return sh;
	};

	GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc);
	if(vs == 0){
		return false;
	}
	GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);
	if(fs == 0){
		gl.glDeleteShader(vs);
		return false;
	}

	program = gl.glCreateProgram();
	gl.glAttachShader(program, vs);
	gl.glAttachShader(program, fs);

	// Bind fixed attribute indices prior to linking for both GLSL 120 and 330/300es
	gl.glBindAttribLocation(program, 0, "aPos");
	gl.glBindAttribLocation(program, 1, "aNormal");
	gl.glBindAttribLocation(program, 2, "aColor");
	gl.glBindAttribLocation(program, 3, "aHasColor");

	gl.glLinkProgram(program);
	gl.glDeleteShader(vs);
	gl.glDeleteShader(fs);

	GLint linked = 0;
	gl.glGetProgramiv(program, GL_LINK_STATUS, &linked);
	if(!linked){
		gl.glDeleteProgram(program);
		program = 0;
		return false;
	}

	locMvp           = gl.glGetUniformLocation(program, "uMvp");
	locLightDir      = gl.glGetUniformLocation(program, "uLightDir");
	locDefaultColor  = gl.glGetUniformLocation(program, "uDefaultColor");
	locSelectedColor = gl.glGetUniformLocation(program, "uSelectedColor");
	locIsSelected    = gl.glGetUniformLocation(program, "uIsSelected");
	locAmbient       = gl.glGetUniformLocation(program, "uAmbient");
	locDiffuseScale  = gl.glGetUniformLocation(program, "uDiffuseScale");
	locSwizzleBGRA   = gl.glGetUniformLocation(program, "uSwizzleBGRA");
	return (locMvp >= 0);
}

bool	World3DGpuRenderer::Impl::EnsureInitialized(void)
{
	if(initFailed){
		return false;
	}
	if(QCoreApplication::instance() == nullptr || QCoreApplication::closingDown()){
		return false;
	}
	if(initialized){
		return (QThread::currentThread() == ownerThread);
	}

	// QOffscreenSurface must be created on the Qt GUI thread
	if(QThread::currentThread() != QCoreApplication::instance()->thread()){
		return false;
	}

	ownerThread = QThread::currentThread();

	QSurfaceFormat fmt;
	fmt.setDepthBufferSize(24);
	fmt.setRedBufferSize(8);
	fmt.setGreenBufferSize(8);
	fmt.setBlueBufferSize(8);
	fmt.setAlphaBufferSize(8);
	fmt.setVersion(3, 3);
	fmt.setProfile(QSurfaceFormat::CoreProfile);

	context = new QOpenGLContext();
	context->setFormat(fmt);
	if(!context->create()){
		// Fallback to default platform OpenGL/GLES profile
		delete context;
		QSurfaceFormat fallbackFmt;
		fallbackFmt.setDepthBufferSize(24);
		fallbackFmt.setRedBufferSize(8);
		fallbackFmt.setGreenBufferSize(8);
		fallbackFmt.setBlueBufferSize(8);
		fallbackFmt.setAlphaBufferSize(8);
		context = new QOpenGLContext();
		context->setFormat(fallbackFmt);
		if(!context->create()){
			delete context;
			context = nullptr;
			initFailed = true;
			return false;
		}
	}

	surface = new QOffscreenSurface();
	surface->setFormat(context->format());
	surface->create();
	if(!surface->isValid()){
		delete surface;
		surface = nullptr;
		delete context;
		context = nullptr;
		initFailed = true;
		return false;
	}

	ScopedGLContextRestore guard(context);
	if(!context->makeCurrent(surface)){
		delete surface;
		surface = nullptr;
		delete context;
		context = nullptr;
		initFailed = true;
		return false;
	}

	gl.initializeOpenGLFunctions();

	// Resolve optional VAO functions (mandatory for OpenGL 3.3 Core Profile)
	fnGenVertexArrays    = reinterpret_cast<FnGenVertexArrays>(context->getProcAddress("glGenVertexArrays"));
	fnBindVertexArray    = reinterpret_cast<FnBindVertexArray>(context->getProcAddress("glBindVertexArray"));
	fnDeleteVertexArrays = reinterpret_cast<FnDeleteVertexArrays>(context->getProcAddress("glDeleteVertexArrays"));
	if(fnGenVertexArrays != nullptr && fnBindVertexArray != nullptr){
		fnGenVertexArrays(1, &vao);
	}

	const bool isES = context->isOpenGLES();
	const int majorVer = context->format().majorVersion();
	if(!BuildShaderProgram(isES, majorVer)){
		ReleaseAllResources();
		initFailed = true;
		return false;
	}

	if(!shutdownHooked){
		shutdownHooked = true;
		QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, [](){
			World3DGpuRenderer::Instance().Shutdown();
		});
	}

	initialized = true;
	return true;
}

void	World3DGpuRenderer::Impl::DestroyFbo(GpuFboTarget &target)
{
	if(target.fbo != 0){
		gl.glDeleteFramebuffers(1, &target.fbo);
		target.fbo = 0;
	}
	if(target.colorTex != 0){
		gl.glDeleteTextures(1, &target.colorTex);
		target.colorTex = 0;
	}
	if(target.depthRbo != 0){
		gl.glDeleteRenderbuffers(1, &target.depthRbo);
		target.depthRbo = 0;
	}
	target.width  = 0;
	target.height = 0;
}

bool	World3DGpuRenderer::Impl::EnsureFbo(GpuFboTarget &target, int w, int h)
{
	if(target.fbo != 0 && target.width == w && target.height == h){
		return true;
	}

	DestroyFbo(target);

	gl.glGenFramebuffers(1, &target.fbo);
	gl.glBindFramebuffer(GL_FRAMEBUFFER, target.fbo);

	gl.glGenTextures(1, &target.colorTex);
	gl.glBindTexture(GL_TEXTURE_2D, target.colorTex);
	gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
	gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target.colorTex, 0);

	gl.glGenRenderbuffers(1, &target.depthRbo);
	gl.glBindRenderbuffer(GL_RENDERBUFFER, target.depthRbo);
	gl.glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
	gl.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, target.depthRbo);

	GLenum status = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER);
	if(status != GL_FRAMEBUFFER_COMPLETE){
		// Retry with 16-bit depth renderbuffer for restricted GLES drivers
		gl.glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, w, h);
		status = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER);
	}

	gl.glBindFramebuffer(GL_FRAMEBUFFER, 0);
	gl.glBindTexture(GL_TEXTURE_2D, 0);
	gl.glBindRenderbuffer(GL_RENDERBUFFER, 0);

	if(status != GL_FRAMEBUFFER_COMPLETE){
		DestroyFbo(target);
		return false;
	}

	target.width  = w;
	target.height = h;
	return true;
}

void	World3DGpuRenderer::Impl::FlushPendingDeletes(void)
{
	QVector<quint64> toDelete;
	{
		QMutexLocker locker(&s_deleteQueueMutex);
		if(s_pendingDeleteMeshes.isEmpty()){
			return;
		}
		toDelete.swap(s_pendingDeleteMeshes);
	}

	for(quint64 meshId : toDelete){
		auto it = meshCache.find(meshId);
		if(it != meshCache.end()){
			if(it->vbo != 0){
				gl.glDeleteBuffers(1, &it->vbo);
			}
			meshCache.erase(it);
		}
	}
}

GpuMeshEntry *World3DGpuRenderer::Impl::GetOrUploadMesh(const StepFileStructure &stepData)
{
	const quint64 meshId = stepData.GetGpuMeshId();
	if(meshId == 0 || stepData.Triangles.isEmpty()){
		return nullptr;
	}

	auto it = meshCache.find(meshId);
	if(it != meshCache.end()){
		return &it.value();
	}

	const int nTris = stepData.Triangles.size();
	const StepTriangle *tris = stepData.Triangles.constData();
	const std::size_t vertCount = static_cast<std::size_t>(nTris) * 3U;

	uploadScratch.resize(vertCount);
	GpuVertex *dst = uploadScratch.data();

	#pragma omp parallel for schedule(static) if(nTris >= 4096)
	for(int i = 0; i < nTris; i++){
		const StepTriangle &t = tris[i];
		const float nx = t.normal.x();
		const float ny = t.normal.y();
		const float nz = t.normal.z();
		const quint8 r = static_cast<quint8>(qRed(t.colorRgb));
		const quint8 g = static_cast<quint8>(qGreen(t.colorRgb));
		const quint8 b = static_cast<quint8>(qBlue(t.colorRgb));
		const quint8 a = static_cast<quint8>(qAlpha(t.colorRgb));
		const quint8 hc = t.hasColor ? 1 : 0;

		GpuVertex *v = dst + static_cast<std::size_t>(i) * 3U;
		v[0] = GpuVertex{ t.v0.x(), t.v0.y(), t.v0.z(), nx, ny, nz, r, g, b, a, hc, { 0, 0, 0 } };
		v[1] = GpuVertex{ t.v1.x(), t.v1.y(), t.v1.z(), nx, ny, nz, r, g, b, a, hc, { 0, 0, 0 } };
		v[2] = GpuVertex{ t.v2.x(), t.v2.y(), t.v2.z(), nx, ny, nz, r, g, b, a, hc, { 0, 0, 0 } };
	}

	GpuMeshEntry entry;
	gl.glGenBuffers(1, &entry.vbo);
	if(entry.vbo == 0){
		return nullptr;
	}

	gl.glBindBuffer(GL_ARRAY_BUFFER, entry.vbo);
	gl.glBufferData(
		GL_ARRAY_BUFFER,
		static_cast<GLsizeiptr>(vertCount * sizeof(GpuVertex)),
		uploadScratch.data(),
		GL_STATIC_DRAW);
	gl.glBindBuffer(GL_ARRAY_BUFFER, 0);

	entry.vertexCount = static_cast<GLsizei>(vertCount);
	auto inserted = meshCache.insert(meshId, entry);
	return &inserted.value();
}

void	World3DGpuRenderer::Impl::BindVertexAttribs(GLuint vbo)
{
	if(fnBindVertexArray != nullptr && vao != 0){
		fnBindVertexArray(vao);
	}
	gl.glBindBuffer(GL_ARRAY_BUFFER, vbo);
	gl.glEnableVertexAttribArray(0);
	gl.glEnableVertexAttribArray(1);
	gl.glEnableVertexAttribArray(2);
	gl.glEnableVertexAttribArray(3);

	gl.glVertexAttribPointer(0, 3, GL_FLOAT,         GL_FALSE, sizeof(GpuVertex), reinterpret_cast<const void *>(offsetof(GpuVertex, px)));
	gl.glVertexAttribPointer(1, 3, GL_FLOAT,         GL_FALSE, sizeof(GpuVertex), reinterpret_cast<const void *>(offsetof(GpuVertex, nx)));
	gl.glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE,  sizeof(GpuVertex), reinterpret_cast<const void *>(offsetof(GpuVertex, r)));
	gl.glVertexAttribPointer(3, 1, GL_UNSIGNED_BYTE, GL_FALSE, sizeof(GpuVertex), reinterpret_cast<const void *>(offsetof(GpuVertex, hasColor)));
}

void	World3DGpuRenderer::Impl::ReleaseAllResources(void)
{
	if(context != nullptr && surface != nullptr && surface->isValid()
	&& QThread::currentThread() == ownerThread){
		ScopedGLContextRestore guard(context);
		if(context->makeCurrent(surface)){
			for(auto it = meshCache.begin(); it != meshCache.end(); ++it){
				if(it->vbo != 0){
					gl.glDeleteBuffers(1, &it->vbo);
				}
			}
			meshCache.clear();
			DestroyFbo(mainFbo);
			DestroyFbo(orthoFbo);
			if(program != 0){
				gl.glDeleteProgram(program);
				program = 0;
			}
			if(fnDeleteVertexArrays != nullptr && vao != 0){
				fnDeleteVertexArrays(1, &vao);
				vao = 0;
			}
		}
	}
	else{
		meshCache.clear();
	}

	delete surface;
	surface = nullptr;
	delete context;
	context = nullptr;
	initialized = false;
}

//===========================================================================================

World3DGpuRenderer::World3DGpuRenderer(void)
	: m_impl(new Impl())
{
}

World3DGpuRenderer::~World3DGpuRenderer(void)
{
	if(QCoreApplication::instance() != nullptr && !QCoreApplication::closingDown()){
		Shutdown();
	}
	delete m_impl;
	m_impl = nullptr;
}

World3DGpuRenderer &World3DGpuRenderer::Instance(void)
{
	static World3DGpuRenderer s_instance;
	return s_instance;
}

void	World3DGpuRenderer::QueueDeleteMesh(quint64 meshId)
{
	if(meshId == 0){
		return;
	}
	QMutexLocker locker(&s_deleteQueueMutex);
	s_pendingDeleteMeshes.append(meshId);
}

void	World3DGpuRenderer::Shutdown(void)
{
	if(m_impl != nullptr){
		m_impl->ReleaseAllResources();
	}
}

bool	World3DGpuRenderer::RenderPerspective(
	QImage &pnt,
	const QVector<const World3DItem *> &items,
	const World3DBase *base,
	int movx, int movy,
	double zoomRate,
	double pageCx, double pageCy,
	AlgorithmDrawAttr *attr)
{
	if(base == nullptr || items.isEmpty() || pnt.isNull()){
		return false;
	}
	const int imgW = pnt.width();
	const int imgH = pnt.height();
	if(imgW <= 0 || imgH <= 0){
		return false;
	}

	if(!m_impl->EnsureInitialized()){
		return false;
	}

	ScopedGLContextRestore ctxGuard(m_impl->context);
	if(!m_impl->context->makeCurrent(m_impl->surface)){
		return false;
	}

	m_impl->FlushPendingDeletes();

	if(!m_impl->EnsureFbo(m_impl->mainFbo, imgW, imgH)){
		return false;
	}

	const QVector3D eye(
		static_cast<float>(base->ViewPosX),
		static_cast<float>(base->ViewPosY),
		static_cast<float>(base->ViewPosZ));

	QVector3D right, up, forward;
	ComputeWorld3DCameraBasis(base->ViewYaw, base->ViewPitch, base->ViewRoll, right, up, forward);

	// Compute dynamic near/far clip planes from all items' bounding boxes for optimal 24-bit depth precision
	float minZc = (std::numeric_limits<float>::max)();
	float maxZc = 0.0f;
	for(const World3DItem *item : items){
		if(!item->StepData.HasBBox){
			continue;
		}
		const float xs[2] = { item->StepData.BBoxMin.x(), item->StepData.BBoxMax.x() };
		const float ys[2] = { item->StepData.BBoxMin.y(), item->StepData.BBoxMax.y() };
		const float zs[2] = { item->StepData.BBoxMin.z(), item->StepData.BBoxMax.z() };
		for(int ix = 0; ix < 2; ix++){
			for(int iy = 0; iy < 2; iy++){
				for(int iz = 0; iz < 2; iz++){
					const QVector3D p(xs[ix], ys[iy], zs[iz]);
					const float zc = QVector3D::dotProduct(p - eye, forward);
					if(zc < minZc) minZc = zc;
					if(zc > maxZc) maxZc = zc;
				}
			}
		}
	}

	const float farZ  = (std::max)(1000.0f, maxZc * 1.25f + 10.0f);
	const float nearZ = (minZc > 0.2f)
		? (std::max)(0.1f, (std::min)(minZc * 0.5f, farZ * 0.0005f))
		: (std::max)(0.1f, farZ * 0.0002f);

	const float scaleF  = static_cast<float>(base->FocalLength * zoomRate);
	const float offsetX = static_cast<float>((pageCx + movx) * zoomRate);
	const float offsetY = static_cast<float>((pageCy + movy) * zoomRate);

	// View matrix (world -> camera with +Z forward)
	const QMatrix4x4 viewMat(
		right.x(),   right.y(),   right.z(),   -QVector3D::dotProduct(right, eye),
		up.x(),      up.y(),      up.z(),      -QVector3D::dotProduct(up, eye),
		forward.x(), forward.y(), forward.z(), -QVector3D::dotProduct(forward, eye),
		0.0f,        0.0f,        0.0f,         1.0f);

	// Projection matrix matching (imgX + movx) * ZoomRate and top-down QImage row order
	const float ax =  2.0f * scaleF  / static_cast<float>(imgW);
	const float bx =  2.0f * offsetX / static_cast<float>(imgW) - 1.0f;
	const float ay = -2.0f * scaleF  / static_cast<float>(imgH);
	const float by =  2.0f * offsetY / static_cast<float>(imgH) - 1.0f;
	const float az =  (farZ + nearZ) / (farZ - nearZ);
	const float bz = -(2.0f * farZ * nearZ) / (farZ - nearZ);

	const QMatrix4x4 projMat(
		ax,   0.0f, bx,   0.0f,
		0.0f, ay,   by,   0.0f,
		0.0f, 0.0f, az,   bz,
		0.0f, 0.0f, 1.0f, 0.0f);

	const QMatrix4x4 mvp = projMat * viewMat;

	const QColor normalCol   = (attr != nullptr) ? attr->NormalColor   : base->ColorArea;
	const QColor selectedCol = (attr != nullptr) ? attr->SelectedColor : base->ColorSelected;

	QOpenGLFunctions &gl = m_impl->gl;
	gl.glBindFramebuffer(GL_FRAMEBUFFER, m_impl->mainFbo.fbo);
	gl.glViewport(0, 0, imgW, imgH);
	gl.glDisable(GL_SCISSOR_TEST);
	gl.glDisable(GL_BLEND);
	gl.glDisable(GL_CULL_FACE);
	gl.glEnable(GL_DEPTH_TEST);
	gl.glDepthFunc(GL_LESS);
	gl.glDepthMask(GL_TRUE);
	gl.glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

	// Clear transparent so untouched pixels preserve the underlying 2D canvas in pnt
	gl.glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
	gl.glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	gl.glUseProgram(m_impl->program);
	gl.glUniformMatrix4fv(m_impl->locMvp, 1, GL_FALSE, mvp.constData());
	gl.glUniform3f(m_impl->locLightDir, forward.x(), forward.y(), forward.z());
	gl.glUniform4f(m_impl->locDefaultColor,  normalCol.redF(),   normalCol.greenF(),   normalCol.blueF(),   normalCol.alphaF());
	gl.glUniform4f(m_impl->locSelectedColor, selectedCol.redF(), selectedCol.greenF(), selectedCol.blueF(), selectedCol.alphaF());
	gl.glUniform1f(m_impl->locAmbient, 0.25f);
	gl.glUniform1f(m_impl->locDiffuseScale, 0.75f);
	gl.glUniform1f(m_impl->locSwizzleBGRA, 1.0f); // Output native little-endian QRgb directly

	for(const World3DItem *item : items){
		GpuMeshEntry *mesh = m_impl->GetOrUploadMesh(item->StepData);
		if(mesh == nullptr || mesh->vertexCount <= 0){
			continue;
		}
		gl.glUniform1f(m_impl->locIsSelected, item->GetSelected() ? 1.0f : 0.0f);
		m_impl->BindVertexAttribs(mesh->vbo);
		gl.glDrawArrays(GL_TRIANGLES, 0, mesh->vertexCount);
	}

	gl.glBindBuffer(GL_ARRAY_BUFFER, 0);
	gl.glUseProgram(0);

	// Read back pre-swizzled top-down QRgb pixels into reusable host buffer
	const std::size_t pixelCount = static_cast<std::size_t>(imgW) * static_cast<std::size_t>(imgH);
	if(m_impl->readbackBuf.size() < pixelCount){
		m_impl->readbackBuf.resize(pixelCount);
	}
	gl.glPixelStorei(GL_PACK_ALIGNMENT, 4);
	gl.glReadPixels(0, 0, imgW, imgH, GL_RGBA, GL_UNSIGNED_BYTE, m_impl->readbackBuf.data());
	gl.glBindFramebuffer(GL_FRAMEBUFFER, 0);

	// Composite rendered geometry onto pnt in parallel (preserving background where alpha == 0)
	const bool direct32 = (pnt.format() == QImage::Format_RGB32
	                    || pnt.format() == QImage::Format_ARGB32
	                    || pnt.format() == QImage::Format_ARGB32_Premultiplied);
	if(direct32){
		uchar *dstBits = pnt.bits();
		const qsizetype dstStride = pnt.bytesPerLine();
		const QRgb *srcBuf = m_impl->readbackBuf.data();

		#pragma omp parallel for schedule(static) if(imgH >= 128)
		for(int y = 0; y < imgH; y++){
			const QRgb *srcRow = srcBuf + static_cast<std::size_t>(y) * static_cast<std::size_t>(imgW);
			QRgb *dstRow = reinterpret_cast<QRgb *>(dstBits + static_cast<qsizetype>(y) * dstStride);
			for(int x = 0; x < imgW; x++){
				const QRgb s = srcRow[x];
				const int sa = qAlpha(s);
				if(sa == 255){
					dstRow[x] = s;
				}
				else if(sa > 0){
					dstRow[x] = BlendAlphaPixel(dstRow[x], s);
				}
			}
		}
	}
	else{
		QImage overlay(reinterpret_cast<const uchar *>(m_impl->readbackBuf.data()),
		               imgW, imgH, imgW * 4, QImage::Format_ARGB32);
		QPainter blit(&pnt);
		blit.drawImage(0, 0, overlay);
	}

	return true;
}

bool	World3DGpuRenderer::RenderOrthoViews(
	int imgW, int imgH,
	int titleBarH,
	const QVector<const World3DItem *> &items,
	const World3DBase *base,
	const World3DOrthoGpuViewParam views[6],
	QImage outImages[6])
{
	if(base == nullptr || imgW <= 0 || imgH <= 0){
		return false;
	}
	if(!m_impl->EnsureInitialized()){
		return false;
	}

	ScopedGLContextRestore ctxGuard(m_impl->context);
	if(!m_impl->context->makeCurrent(m_impl->surface)){
		return false;
	}

	m_impl->FlushPendingDeletes();

	if(!m_impl->EnsureFbo(m_impl->orthoFbo, imgW, imgH)){
		return false;
	}

	// Upload any new meshes once before drawing all 6 orthographic views
	QVector<GpuMeshEntry *> meshes;
	meshes.reserve(items.size());
	for(const World3DItem *item : items){
		GpuMeshEntry *m = m_impl->GetOrUploadMesh(item->StepData);
		if(m != nullptr && m->vertexCount > 0){
			meshes.append(m);
		}
	}

	const QColor defaultCol = base->ColorArea;
	const float centerSX = static_cast<float>(imgW) * 0.5f;
	const float centerSY = static_cast<float>(titleBarH) + static_cast<float>(imgH - titleBarH) * 0.5f;

	QOpenGLFunctions &gl = m_impl->gl;
	gl.glBindFramebuffer(GL_FRAMEBUFFER, m_impl->orthoFbo.fbo);
	gl.glViewport(0, 0, imgW, imgH);
	gl.glDisable(GL_BLEND);
	gl.glDisable(GL_CULL_FACE);
	gl.glEnable(GL_DEPTH_TEST);
	gl.glDepthFunc(GL_LESS);
	gl.glDepthMask(GL_TRUE);
	gl.glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	gl.glPixelStorei(GL_PACK_ALIGNMENT, 4);

	gl.glUseProgram(m_impl->program);
	gl.glUniform4f(m_impl->locDefaultColor,  defaultCol.redF(), defaultCol.greenF(), defaultCol.blueF(), 1.0f);
	gl.glUniform4f(m_impl->locSelectedColor, defaultCol.redF(), defaultCol.greenF(), defaultCol.blueF(), 1.0f);
	gl.glUniform1f(m_impl->locIsSelected, 0.0f);
	gl.glUniform1f(m_impl->locAmbient, 0.30f);
	gl.glUniform1f(m_impl->locDiffuseScale, 0.70f);
	gl.glUniform1f(m_impl->locSwizzleBGRA, 1.0f);

	for(int v = 0; v < 6; v++){
		const World3DOrthoGpuViewParam &vp = views[v];
		const float scale   = static_cast<float>(vp.scale);
		const float centerU = static_cast<float>(vp.centerU);
		const float centerV = static_cast<float>(vp.centerV);
		const float minD    = static_cast<float>(vp.minD);
		const float maxD    = (vp.maxD > vp.minD + 1e-3) ? static_cast<float>(vp.maxD) : (minD + 100.0f);

		// Swizzled background clear color matching QColor(22, 24, 30)
		gl.glDisable(GL_SCISSOR_TEST);
		gl.glClearColor(30.0f / 255.0f, 24.0f / 255.0f, 22.0f / 255.0f, 1.0f);
		gl.glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

		// Protect top title bar region (top-down row order maps titleBarH to GL rows [0..titleBarH-1])
		if(titleBarH > 0 && titleBarH < imgH){
			gl.glEnable(GL_SCISSOR_TEST);
			gl.glScissor(0, titleBarH, imgW, imgH - titleBarH);
		}

		const QMatrix4x4 viewMat(
			vp.right.x(),   vp.right.y(),   vp.right.z(),   -centerU,
			vp.up.x(),      vp.up.y(),      vp.up.z(),      -centerV,
			vp.forward.x(), vp.forward.y(), vp.forward.z(),  0.0f,
			0.0f,           0.0f,           0.0f,            1.0f);

		const float ax =  2.0f * scale    / static_cast<float>(imgW);
		const float bx =  2.0f * centerSX / static_cast<float>(imgW) - 1.0f;
		const float ay = -2.0f * scale    / static_cast<float>(imgH);
		const float by =  2.0f * centerSY / static_cast<float>(imgH) - 1.0f;
		const float az =  2.0f / (maxD - minD);
		const float bz = -(maxD + minD) / (maxD - minD);

		const QMatrix4x4 projMat(
			ax,   0.0f, 0.0f, bx,
			0.0f, ay,   0.0f, by,
			0.0f, 0.0f, az,   bz,
			0.0f, 0.0f, 0.0f, 1.0f);

		const QMatrix4x4 mvp = projMat * viewMat;

		gl.glUniformMatrix4fv(m_impl->locMvp, 1, GL_FALSE, mvp.constData());
		gl.glUniform3f(m_impl->locLightDir, vp.forward.x(), vp.forward.y(), vp.forward.z());

		for(GpuMeshEntry *mesh : meshes){
			m_impl->BindVertexAttribs(mesh->vbo);
			gl.glDrawArrays(GL_TRIANGLES, 0, mesh->vertexCount);
		}

		gl.glDisable(GL_SCISSOR_TEST);

		// Read back directly into QImage::Format_RGB32 with zero flip and zero byte swap
		outImages[v] = QImage(imgW, imgH, QImage::Format_RGB32);
		gl.glReadPixels(0, 0, imgW, imgH, GL_RGBA, GL_UNSIGNED_BYTE, outImages[v].bits());
	}

	gl.glBindBuffer(GL_ARRAY_BUFFER, 0);
	gl.glUseProgram(0);
	gl.glBindFramebuffer(GL_FRAMEBUFFER, 0);
	return true;
}