#include "model_renderer.h"
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
#include <map>
#include <string>
#include <algorithm>
#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"
#include <ctype.h>

typedef float vec3_t[3];
typedef unsigned char byte;
#include "HLSDK/engine/studio.h"

// OpenGL Extension definitions for FBO and pipeline shielding
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#define GL_RENDERBUFFER 0x8D41
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_READ_FRAMEBUFFER 0x8CA8
#define GL_DRAW_FRAMEBUFFER 0x8CA9
#define GL_FRAMEBUFFER_BINDING 0x8CA6
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#define GL_READ_FRAMEBUFFER_BINDING 0x8CAA
#define GL_RENDERBUFFER_BINDING 0x8D57
#define GL_DEPTH_COMPONENT 0x1902
#define GL_DEPTH_COMPONENT16 0x81A5
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_DEPTH_COMPONENT32 0x81A7
#define GL_CLAMP_TO_EDGE 0x812F
#endif

#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM 0x8B8D
#endif

#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE 0x84E0
#endif

#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif

#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#endif

#ifndef GL_ELEMENT_ARRAY_BUFFER
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#endif

#ifndef GL_ARRAY_BUFFER_BINDING
#define GL_ARRAY_BUFFER_BINDING 0x8894
#endif

#ifndef GL_ELEMENT_ARRAY_BUFFER_BINDING
#define GL_ELEMENT_ARRAY_BUFFER_BINDING 0x8895
#endif

typedef void (APIENTRY *PFN_glGenFramebuffers)(GLsizei n, GLuint *framebuffers);
typedef void (APIENTRY *PFN_glDeleteFramebuffers)(GLsizei n, const GLuint *framebuffers);
typedef void (APIENTRY *PFN_glBindFramebuffer)(GLenum target, GLuint framebuffer);
typedef void (APIENTRY *PFN_glFramebufferTexture2D)(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level);
typedef GLenum (APIENTRY *PFN_glCheckFramebufferStatus)(GLenum target);
typedef void (APIENTRY *PFN_glGenRenderbuffers)(GLsizei n, GLuint *renderbuffers);
typedef void (APIENTRY *PFN_glDeleteRenderbuffers)(GLsizei n, const GLuint *renderbuffers);
typedef void (APIENTRY *PFN_glBindRenderbuffer)(GLenum target, GLuint renderbuffer);
typedef void (APIENTRY *PFN_glRenderbufferStorage)(GLenum target, GLenum internalformat, GLsizei width, GLsizei height);
typedef void (APIENTRY *PFN_glFramebufferRenderbuffer)(GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer);
typedef void (APIENTRY *PFN_glUseProgram)(GLuint program);
typedef void (APIENTRY *PFN_glActiveTexture)(GLenum texture);
typedef void (APIENTRY *PFN_glBindBuffer)(GLenum target, GLuint buffer);
typedef void (APIENTRY *PFN_glBlendFuncSeparate)(GLenum srcRGB, GLenum dstRGB, GLenum srcAlpha, GLenum dstAlpha);

static PFN_glGenFramebuffers pglGenFramebuffers = NULL;
static PFN_glDeleteFramebuffers pglDeleteFramebuffers = NULL;
static PFN_glBindFramebuffer pglBindFramebuffer = NULL;
static PFN_glFramebufferTexture2D pglFramebufferTexture2D = NULL;
static PFN_glCheckFramebufferStatus pglCheckFramebufferStatus = NULL;
static PFN_glGenRenderbuffers pglGenRenderbuffers = NULL;
static PFN_glDeleteRenderbuffers pglDeleteRenderbuffers = NULL;
static PFN_glBindRenderbuffer pglBindRenderbuffer = NULL;
static PFN_glRenderbufferStorage pglRenderbufferStorage = NULL;
static PFN_glFramebufferRenderbuffer pglFramebufferRenderbuffer = NULL;
static PFN_glUseProgram pglUseProgram = NULL;
static PFN_glActiveTexture pglActiveTexture = NULL;
static PFN_glBindBuffer pglBindBuffer = NULL;
static PFN_glBlendFuncSeparate pglBlendFuncSeparate = NULL;

static bool g_bGLExtensionsLoaded = false;
static bool g_bFBOInitialized = false;
static bool g_bFBOSupported = false;
static GLuint g_uiFBO = 0;
static GLuint g_uiDepthRBO = 0;
static GLuint g_uiFBOTexture = 0;
static int g_iFBOWidth = 0;
static int g_iFBOHeight = 0;
static DWORD g_dwLastFBOResizeTime = 0;

struct Matrix3x4
{
	float m[3][4];
};

static inline void AngleQuaternion(const float angles[3], float q[4])
{
	float sy = sinf(angles[2] * 0.5f); float cy = cosf(angles[2] * 0.5f);
	float sp = sinf(angles[1] * 0.5f); float cp = cosf(angles[1] * 0.5f);
	float sr = sinf(angles[0] * 0.5f); float cr = cosf(angles[0] * 0.5f);

	q[0] = sr * cp * cy - cr * sp * sy;
	q[1] = cr * sp * cy + sr * cp * sy;
	q[2] = cr * cp * sy - sr * sp * cy;
	q[3] = cr * cp * cy + sr * sp * sy;
}

static inline void QuaternionMatrix(const float q[4], const float pos[3], Matrix3x4& out)
{
	float x = q[0], y = q[1], z = q[2], w = q[3];
	out.m[0][0] = 1.0f - 2.0f * (y * y + z * z);
	out.m[0][1] = 2.0f * (x * y - w * z);
	out.m[0][2] = 2.0f * (x * z + w * y);
	out.m[0][3] = pos[0];

	out.m[1][0] = 2.0f * (x * y + w * z);
	out.m[1][1] = 1.0f - 2.0f * (x * x + z * z);
	out.m[1][2] = 2.0f * (y * z - w * x);
	out.m[1][3] = pos[1];

	out.m[2][0] = 2.0f * (x * z - w * y);
	out.m[2][1] = 2.0f * (y * z + w * x);
	out.m[2][2] = 1.0f - 2.0f * (x * x + y * y);
	out.m[2][3] = pos[2];
}

static inline void QuaternionSlerp(const float p[4], const float q[4], float t, float qt[4])
{
	float cosom = p[0] * q[0] + p[1] * q[1] + p[2] * q[2] + p[3] * q[3];
	float q1[4];
	if (cosom < 0.0f)
	{
		cosom = -cosom;
		q1[0] = -q[0]; q1[1] = -q[1]; q1[2] = -q[2]; q1[3] = -q[3];
	}
	else
	{
		q1[0] = q[0]; q1[1] = q[1]; q1[2] = q[2]; q1[3] = q[3];
	}

	if (cosom > 1.0f) cosom = 1.0f;

	float sclp, sclq;
	if ((1.0f - cosom) > 0.0001f)
	{
		float omega = acosf(cosom);
		float sinom = sinf(omega);
		sclp = sinf((1.0f - t) * omega) / sinom;
		sclq = sinf(t * omega) / sinom;
	}
	else
	{
		sclp = 1.0f - t;
		sclq = t;
	}

	qt[0] = sclp * p[0] + sclq * q1[0];
	qt[1] = sclp * p[1] + sclq * q1[1];
	qt[2] = sclp * p[2] + sclq * q1[2];
	qt[3] = sclp * p[3] + sclq * q1[3];
}

static inline void ConcatTransforms(const Matrix3x4& m1, const Matrix3x4& m2, Matrix3x4& out)
{
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			out.m[i][j] = m1.m[i][0] * m2.m[0][j] +
			              m1.m[i][1] * m2.m[1][j] +
			              m1.m[i][2] * m2.m[2][j];
		}
		out.m[i][3] = m1.m[i][0] * m2.m[0][3] +
		              m1.m[i][1] * m2.m[1][3] +
		              m1.m[i][2] * m2.m[2][3] +
		              m1.m[i][3];
	}
}

static inline void TransformVector(const Matrix3x4& mat, const float in[3], float out[3])
{
	out[0] = mat.m[0][0] * in[0] + mat.m[0][1] * in[1] + mat.m[0][2] * in[2] + mat.m[0][3];
	out[1] = mat.m[1][0] * in[0] + mat.m[1][1] * in[1] + mat.m[1][2] * in[2] + mat.m[1][3];
	out[2] = mat.m[2][0] * in[0] + mat.m[2][1] * in[1] + mat.m[2][2] * in[2] + mat.m[2][3];
}

static inline void TransformNormal(const Matrix3x4& mat, const float in[3], float out[3])
{
	out[0] = mat.m[0][0] * in[0] + mat.m[0][1] * in[1] + mat.m[0][2] * in[2];
	out[1] = mat.m[1][0] * in[0] + mat.m[1][1] * in[1] + mat.m[1][2] * in[2];
	out[2] = mat.m[2][0] * in[0] + mat.m[2][1] * in[1] + mat.m[2][2] * in[2];
}

static inline float GetAnimVal(const byte* data, size_t fileSize, int panim_off, int dof, int frame, float base_val, float scale_val)
{
	if (panim_off <= 0 || (size_t)(panim_off + dof * 2 + 2) > fileSize)
		return base_val;

	unsigned short offset = *(const unsigned short*)(data + panim_off + dof * 2);
	if (offset == 0)
		return base_val;

	int v_off = panim_off + offset;
	int k = frame;
	while (v_off >= 0 && (size_t)(v_off + 2) <= fileSize)
	{
		unsigned char valid = data[v_off + 0];
		unsigned char total = data[v_off + 1];
		if (total == 0)
			return base_val;

		if (k < total)
		{
			short sh = 0;
			int sampleIdx = (k < valid) ? (k + 1) : valid;
			if ((size_t)(v_off + (sampleIdx + 1) * 2) <= fileSize)
			{
				sh = *(const short*)(data + v_off + sampleIdx * 2);
			}
			return base_val + (float)sh * scale_val;
		}

		k -= total;
		v_off += (valid + 1) * 2;
	}
	return base_val;
}

static void MyPerspective(double fovy, double aspect, double zNear, double zFar)
{
	double ymax = zNear * tan(fovy * 3.14159265358979323846 / 360.0);
	double ymin = -ymax;
	double xmin = ymin * aspect;
	double xmax = ymax * aspect;
	glFrustum(xmin, xmax, ymin, ymax, zNear, zFar);
}

struct CachedModel
{
	bool valid;
	std::vector<byte> fileData;
	std::vector<GLuint> textures;
	std::vector<int> texWidths;
	std::vector<int> texHeights;

	// Animation state machine
	int idleSeq;
	int inspectSeq;
	int unsilInspectSeq;
	std::vector<int> actionSeqs;
	int currentSeq;
	float currentFrame;
	double lastTime;
	double nextActionTime;
	bool isActionPlaying;

	// Auto-detected CS 1.6 handedness (true = authored left-handed, flip X to display right-handed)
	bool flipX;
};

static std::map<std::string, CachedModel> g_ModelCache;
static std::map<std::string, GLuint> g_PaintTexCache;

static void LoadGLExtensions(void)
{
	if (g_bGLExtensionsLoaded)
		return;

	pglGenFramebuffers = (PFN_glGenFramebuffers)wglGetProcAddress("glGenFramebuffers");
	if (!pglGenFramebuffers) pglGenFramebuffers = (PFN_glGenFramebuffers)wglGetProcAddress("glGenFramebuffersEXT");

	pglDeleteFramebuffers = (PFN_glDeleteFramebuffers)wglGetProcAddress("glDeleteFramebuffers");
	if (!pglDeleteFramebuffers) pglDeleteFramebuffers = (PFN_glDeleteFramebuffers)wglGetProcAddress("glDeleteFramebuffersEXT");

	pglBindFramebuffer = (PFN_glBindFramebuffer)wglGetProcAddress("glBindFramebuffer");
	if (!pglBindFramebuffer) pglBindFramebuffer = (PFN_glBindFramebuffer)wglGetProcAddress("glBindFramebufferEXT");

	pglFramebufferTexture2D = (PFN_glFramebufferTexture2D)wglGetProcAddress("glFramebufferTexture2D");
	if (!pglFramebufferTexture2D) pglFramebufferTexture2D = (PFN_glFramebufferTexture2D)wglGetProcAddress("glFramebufferTexture2DEXT");

	pglCheckFramebufferStatus = (PFN_glCheckFramebufferStatus)wglGetProcAddress("glCheckFramebufferStatus");
	if (!pglCheckFramebufferStatus) pglCheckFramebufferStatus = (PFN_glCheckFramebufferStatus)wglGetProcAddress("glCheckFramebufferStatusEXT");

	pglGenRenderbuffers = (PFN_glGenRenderbuffers)wglGetProcAddress("glGenRenderbuffers");
	if (!pglGenRenderbuffers) pglGenRenderbuffers = (PFN_glGenRenderbuffers)wglGetProcAddress("glGenRenderbuffersEXT");

	pglDeleteRenderbuffers = (PFN_glDeleteRenderbuffers)wglGetProcAddress("glDeleteRenderbuffers");
	if (!pglDeleteRenderbuffers) pglDeleteRenderbuffers = (PFN_glDeleteRenderbuffers)wglGetProcAddress("glDeleteRenderbuffersEXT");

	pglBindRenderbuffer = (PFN_glBindRenderbuffer)wglGetProcAddress("glBindRenderbuffer");
	if (!pglBindRenderbuffer) pglBindRenderbuffer = (PFN_glBindRenderbuffer)wglGetProcAddress("glBindRenderbufferEXT");

	pglRenderbufferStorage = (PFN_glRenderbufferStorage)wglGetProcAddress("glRenderbufferStorage");
	if (!pglRenderbufferStorage) pglRenderbufferStorage = (PFN_glRenderbufferStorage)wglGetProcAddress("glRenderbufferStorageEXT");

	pglFramebufferRenderbuffer = (PFN_glFramebufferRenderbuffer)wglGetProcAddress("glFramebufferRenderbuffer");
	if (!pglFramebufferRenderbuffer) pglFramebufferRenderbuffer = (PFN_glFramebufferRenderbuffer)wglGetProcAddress("glFramebufferRenderbufferEXT");

	pglUseProgram = (PFN_glUseProgram)wglGetProcAddress("glUseProgram");
	if (!pglUseProgram) pglUseProgram = (PFN_glUseProgram)wglGetProcAddress("glUseProgramObjectARB");

	pglActiveTexture = (PFN_glActiveTexture)wglGetProcAddress("glActiveTexture");
	if (!pglActiveTexture) pglActiveTexture = (PFN_glActiveTexture)wglGetProcAddress("glActiveTextureARB");

	pglBindBuffer = (PFN_glBindBuffer)wglGetProcAddress("glBindBuffer");
	if (!pglBindBuffer) pglBindBuffer = (PFN_glBindBuffer)wglGetProcAddress("glBindBufferARB");

	pglBlendFuncSeparate = (PFN_glBlendFuncSeparate)wglGetProcAddress("glBlendFuncSeparate");
	if (!pglBlendFuncSeparate) pglBlendFuncSeparate = (PFN_glBlendFuncSeparate)wglGetProcAddress("glBlendFuncSeparateEXT");

	if (pglGenFramebuffers && pglBindFramebuffer && pglFramebufferTexture2D && pglCheckFramebufferStatus)
	{
		g_bGLExtensionsLoaded = true;
	}
}

static bool EnsureFBO(int targetW, int targetH)
{
	LoadGLExtensions();

	if (!pglGenFramebuffers || !pglBindFramebuffer || !pglFramebufferTexture2D || !pglCheckFramebufferStatus)
	{
		g_bFBOSupported = false;
		return false;
	}

	if (targetW < 64) targetW = 64;
	if (targetH < 64) targetH = 64;
	if (targetW > 2048) targetW = 2048;
	if (targetH > 2048) targetH = 2048;

	// Quantize to 64px buckets so small pixel changes never reallocate GPU storage
	int qW = ((targetW + 63) / 64) * 64;
	int qH = ((targetH + 63) / 64) * 64;
	if (qW < 128) qW = 128;
	if (qH < 128) qH = 128;
	if (qW > 2048) qW = 2048;
	if (qH > 2048) qH = 2048;

	// Already initialized with matching quantized dimensions and valid FBO
	if (g_bFBOInitialized && g_bFBOSupported && g_uiFBO != 0 && g_uiFBOTexture != 0)
	{
		if (g_iFBOWidth == qW && g_iFBOHeight == qH)
			return true;

		// Debounce FBO reallocation during live window resize drag or rapid updates (<200ms)
		// to avoid Intel Arc / DWM GPU pipeline stalls from glRenderbufferStorage every frame.
		DWORD now = GetTickCount();
		bool bDragging = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
		if (bDragging || (now - g_dwLastFBOResizeTime < 200))
			return true;
	}

	targetW = qW;
	targetH = qH;

	GLint lastTex = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &lastTex);
	GLint lastDrawFBO = 0;
	GLint lastReadFBO = 0;
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &lastDrawFBO);
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &lastReadFBO);
	GLint lastRBO = 0;
	glGetIntegerv(GL_RENDERBUFFER_BINDING, &lastRBO);

	// 1. Color texture
	if (!g_uiFBOTexture)
		glGenTextures(1, &g_uiFBOTexture);

	glBindTexture(GL_TEXTURE_2D, g_uiFBOTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, targetW, targetH, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	// 2. Depth renderbuffer
	if (pglGenRenderbuffers && pglBindRenderbuffer && pglRenderbufferStorage)
	{
		if (!g_uiDepthRBO)
			pglGenRenderbuffers(1, &g_uiDepthRBO);
		pglBindRenderbuffer(GL_RENDERBUFFER, g_uiDepthRBO);
		// Try 24-bit depth first
		pglRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, targetW, targetH);
		pglBindRenderbuffer(GL_RENDERBUFFER, 0);
	}

	// 3. Framebuffer object
	if (!g_uiFBO)
		pglGenFramebuffers(1, &g_uiFBO);

	pglBindFramebuffer(GL_FRAMEBUFFER, g_uiFBO);
	pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_uiFBOTexture, 0);

	if (g_uiDepthRBO && pglFramebufferRenderbuffer)
	{
		pglFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_uiDepthRBO);
	}

	GLenum status = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
	if (status != GL_FRAMEBUFFER_COMPLETE && g_uiDepthRBO && pglBindRenderbuffer && pglRenderbufferStorage)
	{
		// Fallback 1: 16-bit depth
		pglBindRenderbuffer(GL_RENDERBUFFER, g_uiDepthRBO);
		pglRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, targetW, targetH);
		pglBindRenderbuffer(GL_RENDERBUFFER, 0);
		pglFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_uiDepthRBO);
		status = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
	}
	if (status != GL_FRAMEBUFFER_COMPLETE && g_uiDepthRBO && pglBindRenderbuffer && pglRenderbufferStorage)
	{
		// Fallback 2: generic GL_DEPTH_COMPONENT
		pglBindRenderbuffer(GL_RENDERBUFFER, g_uiDepthRBO);
		pglRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, targetW, targetH);
		pglBindRenderbuffer(GL_RENDERBUFFER, 0);
		pglFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_uiDepthRBO);
		status = pglCheckFramebufferStatus(GL_FRAMEBUFFER);
	}

	if (status == GL_FRAMEBUFFER_COMPLETE)
	{
		g_bFBOSupported = true;
		g_bFBOInitialized = true;
		g_iFBOWidth = targetW;
		g_iFBOHeight = targetH;
		g_dwLastFBOResizeTime = GetTickCount();
	}
	else
	{
		g_bFBOSupported = false;
		g_bFBOInitialized = false;
	}

	// Restore original bindings
	pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)lastDrawFBO);
	pglBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)lastReadFBO);
	if (pglBindRenderbuffer) pglBindRenderbuffer(GL_RENDERBUFFER, (GLuint)lastRBO);
	glBindTexture(GL_TEXTURE_2D, (GLuint)lastTex);

	return g_bFBOSupported;
}

bool ModelRenderer_Init(void)
{
	return EnsureFBO(512, 512);
}

static void DestroyHoloPreviewResources(void);

void ModelRenderer_Shutdown(void)
{
	DestroyHoloPreviewResources();
	ModelRenderer_ClearCache();

	if (g_uiFBO && pglDeleteFramebuffers)
	{
		pglDeleteFramebuffers(1, &g_uiFBO);
		g_uiFBO = 0;
	}
	if (g_uiDepthRBO && pglDeleteRenderbuffers)
	{
		pglDeleteRenderbuffers(1, &g_uiDepthRBO);
		g_uiDepthRBO = 0;
	}
	if (g_uiFBOTexture)
	{
		glDeleteTextures(1, &g_uiFBOTexture);
		g_uiFBOTexture = 0;
	}
	g_bFBOInitialized = false;
	g_bFBOSupported = false;
	g_iFBOWidth = 0;
	g_iFBOHeight = 0;
}

void ModelRenderer_ClearCache(void)
{
	for (auto& pair : g_ModelCache)
	{
		for (GLuint t : pair.second.textures)
		{
			if (t) glDeleteTextures(1, &t);
		}
	}
	g_ModelCache.clear();

	for (auto& pair : g_PaintTexCache)
	{
		if (pair.second) glDeleteTextures(1, &pair.second);
	}
	g_PaintTexCache.clear();
}

static FILE* OpenAssetFile(const std::string& path)
{
	FILE* f = fopen(path.c_str(), "rb");
	if (!f && path.find("cstrike/") != 0)
	{
		std::string csPath = "cstrike/" + path;
		f = fopen(csPath.c_str(), "rb");
	}
	if (!f && path.find("cstrike/") == 0)
	{
		std::string stripPath = path.substr(8);
		f = fopen(stripPath.c_str(), "rb");
	}
	return f;
}

static GLuint LoadBmpTextureFromFile(const std::string& path)
{
	FILE* f = OpenAssetFile(path);
	if (!f) return 0;

	fseek(f, 0, SEEK_END);
	long fileSize = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (fileSize < 54 || fileSize > 16 * 1024 * 1024)
	{
		fclose(f);
		return 0;
	}

	std::vector<byte> buf(fileSize);
	if (fread(buf.data(), 1, fileSize, f) != (size_t)fileSize)
	{
		fclose(f);
		return 0;
	}
	fclose(f);

	if (buf[0] != 'B' || buf[1] != 'M')
		return 0;

	unsigned int dataOffset = *(const unsigned int*)(buf.data() + 10);
	unsigned int dibSize    = *(const unsigned int*)(buf.data() + 14);
	if (dibSize < 40 || (size_t)(14 + dibSize) > buf.size())
		return 0;

	int width  = *(const int*)(buf.data() + 18);
	int height = *(const int*)(buf.data() + 22);
	unsigned short bpp = *(const unsigned short*)(buf.data() + 28);
	unsigned int compression = *(const unsigned int*)(buf.data() + 30);
	unsigned int clrUsed = *(const unsigned int*)(buf.data() + 46);

	if (width <= 0 || height == 0 || width > 4096 || abs(height) > 4096)
		return 0;
	if (compression != 0)
		return 0;

	bool topDown = (height < 0);
	int h = abs(height);
	std::vector<byte> rgba((size_t)width * (size_t)h * 4);

	if (bpp == 8)
	{
		unsigned int palCount = (clrUsed > 0 && clrUsed <= 256) ? clrUsed : 256;
		size_t palOffset = 14 + dibSize;
		if (palOffset + palCount * 4 > buf.size())
			return 0;
		const byte* pal = buf.data() + palOffset;
		size_t rowStride = ((size_t)width + 3u) & ~3u;
		if (dataOffset + rowStride * (size_t)h > buf.size())
			return 0;

		for (int y = 0; y < h; y++)
		{
			int srcY = topDown ? y : (h - 1 - y);
			const byte* srcRow = buf.data() + dataOffset + (size_t)srcY * rowStride;
			byte* dstRow = rgba.data() + (size_t)y * (size_t)width * 4;
			for (int x = 0; x < width; x++)
			{
				unsigned int idx = srcRow[x];
				if (idx >= palCount) idx = 0;
				dstRow[x * 4 + 0] = pal[idx * 4 + 2];
				dstRow[x * 4 + 1] = pal[idx * 4 + 1];
				dstRow[x * 4 + 2] = pal[idx * 4 + 0];
				dstRow[x * 4 + 3] = 255;
			}
		}
	}
	else if (bpp == 24)
	{
		size_t rowStride = ((size_t)width * 3u + 3u) & ~3u;
		if (dataOffset + rowStride * (size_t)h > buf.size())
			return 0;

		for (int y = 0; y < h; y++)
		{
			int srcY = topDown ? y : (h - 1 - y);
			const byte* srcRow = buf.data() + dataOffset + (size_t)srcY * rowStride;
			byte* dstRow = rgba.data() + (size_t)y * (size_t)width * 4;
			for (int x = 0; x < width; x++)
			{
				dstRow[x * 4 + 0] = srcRow[x * 3 + 2];
				dstRow[x * 4 + 1] = srcRow[x * 3 + 1];
				dstRow[x * 4 + 2] = srcRow[x * 3 + 0];
				dstRow[x * 4 + 3] = 255;
			}
		}
	}
	else if (bpp == 32)
	{
		size_t rowStride = (size_t)width * 4u;
		if (dataOffset + rowStride * (size_t)h > buf.size())
			return 0;

		for (int y = 0; y < h; y++)
		{
			int srcY = topDown ? y : (h - 1 - y);
			const byte* srcRow = buf.data() + dataOffset + (size_t)srcY * rowStride;
			byte* dstRow = rgba.data() + (size_t)y * (size_t)width * 4;
			for (int x = 0; x < width; x++)
			{
				dstRow[x * 4 + 0] = srcRow[x * 4 + 2];
				dstRow[x * 4 + 1] = srcRow[x * 4 + 1];
				dstRow[x * 4 + 2] = srcRow[x * 4 + 0];
				dstRow[x * 4 + 3] = 255;
			}
		}
	}
	else
	{
		return 0;
	}

	if (!wglGetCurrentContext())
		return 0;

	LoadGLExtensions();

	GLint savedActiveTex = GL_TEXTURE0;
	glGetIntegerv(GL_ACTIVE_TEXTURE, &savedActiveTex);
	if (pglActiveTexture && savedActiveTex != GL_TEXTURE0)
		pglActiveTexture(GL_TEXTURE0);

	GLint savedTex = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &savedTex);

	GLint savedUnpackAlign = 4, savedUnpackRowLen = 0, savedUnpackSkipRows = 0, savedUnpackSkipPixels = 0;
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &savedUnpackAlign);
	glGetIntegerv(GL_UNPACK_ROW_LENGTH, &savedUnpackRowLen);
	glGetIntegerv(GL_UNPACK_SKIP_ROWS, &savedUnpackSkipRows);
	glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &savedUnpackSkipPixels);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);

	GLuint texId = 0;
	glGenTextures(1, &texId);
	glBindTexture(GL_TEXTURE_2D, texId);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

	glPixelStorei(GL_UNPACK_ALIGNMENT, savedUnpackAlign);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, savedUnpackRowLen);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, savedUnpackSkipRows);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, savedUnpackSkipPixels);
	glBindTexture(GL_TEXTURE_2D, (GLuint)savedTex);
	if (pglActiveTexture && savedActiveTex != GL_TEXTURE0)
		pglActiveTexture((GLenum)savedActiveTex);
	return texId;
}

GLuint ModelRenderer_GetOrLoadPaintTexture(const char* paintPath)
{
	if (!paintPath || !paintPath[0])
		return 0;

	std::string key(paintPath);
	auto it = g_PaintTexCache.find(key);
	if (it != g_PaintTexCache.end() && it->second != 0)
		return it->second;

	GLuint texId = LoadBmpTextureFromFile(key);
	if (texId != 0)
		g_PaintTexCache[key] = texId;
	return texId;
}

static bool LoadModelData(const std::string& path, CachedModel& outModel);

void ModelRenderer_TriggerInspect(const std::string& mdlPath)
{
	auto it = g_ModelCache.find(mdlPath);
	if (it == g_ModelCache.end())
	{
		CachedModel newModel;
		if (LoadModelData(mdlPath, newModel))
		{
			g_ModelCache[mdlPath] = newModel;
			it = g_ModelCache.find(mdlPath);
		}
	}

	if (it != g_ModelCache.end())
	{
		CachedModel& model = it->second;
		int seq = -1;
		if (model.inspectSeq >= 0)
			seq = model.inspectSeq;
		else if (model.unsilInspectSeq >= 0)
			seq = model.unsilInspectSeq;

		if (seq >= 0)
		{
			model.currentSeq = seq;
			model.currentFrame = 0.0f;
			model.isActionPlaying = true;
			model.nextActionTime = ImGui::GetTime() + 15.0;
		}
	}
}

void ModelRenderer_TriggerAction(const std::string& mdlPath)
{
	ModelRenderer_TriggerInspect(mdlPath);
}

int ModelRenderer_GetInspectSequence(const std::string& mdlPath)
{
	auto it = g_ModelCache.find(mdlPath);
	if (it == g_ModelCache.end())
	{
		CachedModel newModel;
		if (LoadModelData(mdlPath, newModel))
		{
			g_ModelCache[mdlPath] = newModel;
			it = g_ModelCache.find(mdlPath);
		}
	}

	if (it != g_ModelCache.end())
	{
		if (it->second.inspectSeq >= 0)
			return it->second.inspectSeq;
		if (it->second.unsilInspectSeq >= 0)
			return it->second.unsilInspectSeq;
	}
	return -1;
}

static bool LoadModelData(const std::string& path, CachedModel& outModel)
{
	outModel.valid = false;
	outModel.fileData.clear();
	outModel.textures.clear();
	outModel.texWidths.clear();
	outModel.texHeights.clear();
	outModel.actionSeqs.clear();
	outModel.idleSeq = 0;
	outModel.inspectSeq = -1;
	outModel.unsilInspectSeq = -1;
	outModel.currentSeq = 0;
	outModel.currentFrame = 0.0f;
	outModel.lastTime = 0.0;
	outModel.nextActionTime = 0.0;
	outModel.isActionPlaying = false;

	FILE* f = OpenAssetFile(path);
	if (!f) return false;

	fseek(f, 0, SEEK_END);
	long fileSize = ftell(f);
	fseek(f, 0, SEEK_SET);

	if (fileSize < (long)sizeof(studiohdr_t) || fileSize > 30 * 1024 * 1024)
	{
		fclose(f);
		return false;
	}

	outModel.fileData.resize(fileSize);
	if (fread(outModel.fileData.data(), 1, fileSize, f) != (size_t)fileSize)
	{
		fclose(f);
		outModel.fileData.clear();
		return false;
	}
	fclose(f);

	studiohdr_t* hdr = (studiohdr_t*)outModel.fileData.data();
	if (hdr->id != 0x54534449 || hdr->version != 10)
	{
		outModel.fileData.clear();
		return false;
	}

	GLint savedTex = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &savedTex);

	// 1. Textures
	mstudiotexture_t* ptex = (mstudiotexture_t*)(outModel.fileData.data() + hdr->textureindex);
	for (int i = 0; i < hdr->numtextures; i++)
	{
		int w = ptex[i].width;
		int h = ptex[i].height;
		outModel.texWidths.push_back(w);
		outModel.texHeights.push_back(h);

		if (w <= 0 || h <= 0 || ptex[i].index + w * h + 768 > fileSize)
		{
			outModel.textures.push_back(0);
			continue;
		}

		byte* indices = outModel.fileData.data() + ptex[i].index;
		byte* pal = indices + (w * h);

		std::vector<byte> rgba(w * h * 4);
		bool isTransparent = (ptex[i].name[0] == '{');

		for (int p = 0; p < w * h; p++)
		{
			byte idx = indices[p];
			rgba[p * 4 + 0] = pal[idx * 3 + 0];
			rgba[p * 4 + 1] = pal[idx * 3 + 1];
			rgba[p * 4 + 2] = pal[idx * 3 + 2];
			rgba[p * 4 + 3] = (isTransparent && idx == 255) ? 0 : 255;
		}

		GLuint texId = 0;
		glGenTextures(1, &texId);
		glBindTexture(GL_TEXTURE_2D, texId);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

		outModel.textures.push_back(texId);
	}

	glBindTexture(GL_TEXTURE_2D, (GLuint)savedTex);

	// 2. Identify Idle sequence and Action/Attack sequences
	if (hdr->numseq > 0 && hdr->seqindex > 0 &&
		hdr->seqindex + hdr->numseq * (int)sizeof(mstudioseqdesc_t) <= fileSize)
	{
		mstudioseqdesc_t* pseqs = (mstudioseqdesc_t*)(outModel.fileData.data() + hdr->seqindex);

		// Find idle sequence
		bool foundIdle = false;
		for (int s = 0; s < hdr->numseq; s++)
		{
			if (stricmp(pseqs[s].label, "idle") == 0)
			{
				outModel.idleSeq = s;
				foundIdle = true;
				break;
			}
		}
		if (!foundIdle)
		{
			for (int s = 0; s < hdr->numseq; s++)
			{
				std::string lbl = pseqs[s].label;
				std::transform(lbl.begin(), lbl.end(), lbl.begin(), ::tolower);
				if (lbl.find("idle") != std::string::npos)
				{
					outModel.idleSeq = s;
					foundIdle = true;
					break;
				}
			}
		}

		// Find inspect sequence
		for (int s = 0; s < hdr->numseq; s++)
		{
			std::string lbl = pseqs[s].label;
			std::transform(lbl.begin(), lbl.end(), lbl.begin(), ::tolower);

			if (lbl.find("unsil") != std::string::npos && (lbl.find("look") != std::string::npos || lbl.find("inspect") != std::string::npos))
			{
				outModel.unsilInspectSeq = s;
			}
			else if (lbl.find("lookat") != std::string::npos ||
					 lbl.find("inspect") != std::string::npos ||
					 lbl.find("look_at") != std::string::npos ||
					 (lbl.find("look") != std::string::npos && lbl.find("idle") == std::string::npos))
			{
				outModel.inspectSeq = s;
			}
		}

		// Fallback to standard CS weapon inspect sequence table if not found by label
		if (outModel.inspectSeq < 0)
		{
			std::string lowerPath = path;
			std::transform(lowerPath.begin(), lowerPath.end(), lowerPath.begin(), ::tolower);

			int targetSeq = -1;
			int unsilSeq = -1;
			if (lowerPath.find("knife") != std::string::npos) targetSeq = 8;
			else if (lowerPath.find("ak47") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("m4a1") != std::string::npos) { targetSeq = 14; unsilSeq = 15; }
			else if (lowerPath.find("deagle") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("usp") != std::string::npos) { targetSeq = 16; unsilSeq = 17; }
			else if (lowerPath.find("awp") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("glock") != std::string::npos) targetSeq = 13;
			else if (lowerPath.find("famas") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("scout") != std::string::npos) targetSeq = 5;
			else if (lowerPath.find("m3") != std::string::npos) targetSeq = 7;
			else if (lowerPath.find("elite") != std::string::npos) targetSeq = 16;
			else if (lowerPath.find("p228") != std::string::npos) targetSeq = 7;
			else if (lowerPath.find("xm1014") != std::string::npos) targetSeq = 7;
			else if (lowerPath.find("mac10") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("aug") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("fiveseven") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("ump45") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("sg550") != std::string::npos) targetSeq = 5;
			else if (lowerPath.find("galil") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("mp5") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("m249") != std::string::npos) targetSeq = 5;
			else if (lowerPath.find("tmp") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("g3sg1") != std::string::npos) targetSeq = 5;
			else if (lowerPath.find("sg552") != std::string::npos) targetSeq = 6;
			else if (lowerPath.find("p90") != std::string::npos) targetSeq = 6;

			if (targetSeq >= 0 && targetSeq < hdr->numseq)
				outModel.inspectSeq = targetSeq;
			if (unsilSeq >= 0 && unsilSeq < hdr->numseq && outModel.unsilInspectSeq < 0)
				outModel.unsilInspectSeq = unsilSeq;
		}

		// Find action / attack sequences (slash, stab, shoot, attack, fire, hit, punch, midslash)
		for (int s = 0; s < hdr->numseq; s++)
		{
			if (s == outModel.idleSeq || s == outModel.inspectSeq || s == outModel.unsilInspectSeq)
				continue;

			std::string lbl = pseqs[s].label;
			std::transform(lbl.begin(), lbl.end(), lbl.begin(), ::tolower);

			if (lbl.find("idle") != std::string::npos ||
				lbl.find("reload") != std::string::npos ||
				lbl.find("draw") != std::string::npos ||
				lbl.find("drop") != std::string::npos ||
				lbl.find("look") != std::string::npos ||
				lbl.find("inspect") != std::string::npos)
			{
				continue;
			}

			if (lbl.find("slash") != std::string::npos ||
				lbl.find("stab") != std::string::npos ||
				lbl.find("shoot") != std::string::npos ||
				lbl.find("attack") != std::string::npos ||
				lbl.find("fire") != std::string::npos ||
				lbl.find("hit") != std::string::npos ||
				lbl.find("punch") != std::string::npos ||
				lbl.find("midslash") != std::string::npos)
			{
				outModel.actionSeqs.push_back(s);
			}
		}

		// Fallback: if no keyword matched, accept any non-idle/reload/draw sequence
		if (outModel.actionSeqs.empty())
		{
			for (int s = 0; s < hdr->numseq; s++)
			{
				if (s == outModel.idleSeq || s == outModel.inspectSeq || s == outModel.unsilInspectSeq)
					continue;

				std::string lbl = pseqs[s].label;
				std::transform(lbl.begin(), lbl.end(), lbl.begin(), ::tolower);

				if (lbl.find("idle") != std::string::npos ||
					lbl.find("reload") != std::string::npos ||
					lbl.find("draw") != std::string::npos ||
					lbl.find("drop") != std::string::npos ||
					lbl.find("look") != std::string::npos ||
					lbl.find("inspect") != std::string::npos)
				{
					continue;
				}

				outModel.actionSeqs.push_back(s);
			}
		}
	}

	outModel.currentSeq = outModel.idleSeq;
	outModel.flipX = false;

	// Auto-detect left-handed CS 1.6 viewmodel from idleSeq frame 0 right-hand bone Y coordinate
	if (hdr->numbones > 0 && hdr->boneindex > 0 && hdr->numseq > 0 && hdr->seqindex > 0)
	{
		mstudioseqdesc_t* pseqs = (mstudioseqdesc_t*)(outModel.fileData.data() + hdr->seqindex);
		int idSeq = (outModel.idleSeq >= 0 && outModel.idleSeq < hdr->numseq) ? outModel.idleSeq : 0;
		int animIndex = pseqs[idSeq].animindex;
		mstudiobone_t* pbones = (mstudiobone_t*)(outModel.fileData.data() + hdr->boneindex);
		if (animIndex > 0 && (size_t)(hdr->boneindex + hdr->numbones * (int)sizeof(mstudiobone_t)) <= outModel.fileData.size())
		{
			std::vector<Matrix3x4> idleWorld(hdr->numbones);
			for (int b = 0; b < hdr->numbones; b++)
			{
				float pos[3], rot[3];
				int panim_off = animIndex + b * (int)sizeof(mstudioanim_t);
				for (int j = 0; j < 3; j++)
				{
					pos[j] = GetAnimVal(outModel.fileData.data(), outModel.fileData.size(), panim_off, j, 0, pbones[b].value[j], pbones[b].scale[j]);
					rot[j] = GetAnimVal(outModel.fileData.data(), outModel.fileData.size(), panim_off, j + 3, 0, pbones[b].value[j + 3], pbones[b].scale[j + 3]);
				}
				float q[4];
				AngleQuaternion(rot, q);
				Matrix3x4 localM;
				QuaternionMatrix(q, pos, localM);
				if (pbones[b].parent < 0 || pbones[b].parent >= b)
					idleWorld[b] = localM;
				else
					ConcatTransforms(idleWorld[pbones[b].parent], localM, idleWorld[b]);
			}

			auto lowCopy = [](const char* s, char* d, size_t n) {
				size_t i = 0;
				for (; i + 1 < n && s && s[i]; ++i) d[i] = (char)tolower((unsigned char)s[i]);
				d[i] = '\0';
			};
			static const char* const kRHandKeys[] = {
				"v_weapon.bip01_r_hand", "r_hand", "bip01 r hand", "fvarm-bone r hand", "right hand", "bone_righthand", "bone04"
			};
			char bname[64];
			int found = -1;
			for (size_t k = 0; k < sizeof(kRHandKeys) / sizeof(kRHandKeys[0]) && found < 0; ++k)
			{
				for (int b = 0; b < hdr->numbones; ++b)
				{
					lowCopy(pbones[b].name, bname, sizeof(bname));
					if (strcmp(bname, kRHandKeys[k]) == 0)
					{
						found = b;
						break;
					}
				}
			}
			if (found >= 0 && idleWorld[found].m[1][3] > 0.0f)
				outModel.flipX = true;
		}
	}

	outModel.valid = true;
	return true;
}

// =========================================================================
// Live 3D Hologram Preview Helpers (matches valorant_holo.cpp 1:1!)
// =========================================================================
#define HOLO_PREV_W 640
#define HOLO_PREV_H 320

static ImFontAtlas* s_pPrevHoloAtlas   = nullptr;
static ImFont*      s_pPrevFontClip    = nullptr;
static ImFont*      s_pPrevFontReserve = nullptr;
static ImFont*      s_pPrevFontStat    = nullptr;
static ImFont*      s_pPrevFontLabel   = nullptr;
static GLuint       s_uiPrevHoloFontTex = 0;
static GLuint       s_uiPrevHoloFBO    = 0;
static GLuint       s_uiPrevHoloTex    = 0;
static int          s_iPrevHoloKeyWpn  = -1;
static int          s_iPrevHoloKeyMask = -1;

struct PrevVec3 { float x, y, z; };
static inline PrevVec3 PV3(float x, float y, float z) { PrevVec3 v = { x, y, z }; return v; }
static inline PrevVec3 PVAdd(PrevVec3 a, PrevVec3 b) { return PV3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline PrevVec3 PVSub(PrevVec3 a, PrevVec3 b) { return PV3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline PrevVec3 PVScale(PrevVec3 a, float s) { return PV3(a.x * s, a.y * s, a.z * s); }
static inline float PVDot(PrevVec3 a, PrevVec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline PrevVec3 PVCross(PrevVec3 a, PrevVec3 b) { return PV3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float PVLen(PrevVec3 a) { return sqrtf(PVDot(a, a)); }
static inline PrevVec3 PVNorm(PrevVec3 a) { float l = PVLen(a); return (l > 1e-6f) ? PVScale(a, 1.0f / l) : PV3(0, 0, 0); }
static inline PrevVec3 PRotAxis(PrevVec3 v, PrevVec3 axis, float rad)
{
	axis = PVNorm(axis);
	float c = cosf(rad), s = sinf(rad);
	return PVAdd(PVAdd(PVScale(v, c), PVScale(PVCross(axis, v), s)), PVScale(axis, PVDot(axis, v) * (1.0f - c)));
}
static inline void PGLMat4To3x4(const GLfloat m[16], float out[3][4])
{
	for (int i = 0; i < 3; ++i)
	{
		out[i][0] = m[0 * 4 + i]; out[i][1] = m[1 * 4 + i];
		out[i][2] = m[2 * 4 + i]; out[i][3] = m[3 * 4 + i];
	}
}
static inline void PMat3x4Mul(const float a[3][4], const float b[3][4], float out[3][4])
{
	float t[3][4];
	for (int i = 0; i < 3; ++i)
	{
		for (int j = 0; j < 3; ++j)
			t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
		t[i][3] = a[i][0] * b[0][3] + a[i][1] * b[1][3] + a[i][2] * b[2][3] + a[i][3];
	}
	memcpy(out, t, sizeof(t));
}
static bool PMat3x4Inv(const float m[3][4], float out[3][4])
{
	float a00 = m[0][0], a01 = m[0][1], a02 = m[0][2];
	float a10 = m[1][0], a11 = m[1][1], a12 = m[1][2];
	float a20 = m[2][0], a21 = m[2][1], a22 = m[2][2];
	float c00 = (a11 * a22 - a12 * a21), c01 = -(a10 * a22 - a12 * a20), c02 = (a10 * a21 - a11 * a20);
	float det = a00 * c00 + a01 * c01 + a02 * c02;
	if (fabsf(det) < 1e-8f) return false;
	float inv = 1.0f / det;
	float r[3][3] = {
		{ c00 * inv, -(a01 * a22 - a02 * a21) * inv, (a01 * a12 - a02 * a11) * inv },
		{ c01 * inv,  (a00 * a22 - a02 * a20) * inv, -(a00 * a12 - a02 * a10) * inv },
		{ c02 * inv, -(a00 * a21 - a01 * a20) * inv,  (a00 * a11 - a01 * a10) * inv }
	};
	for (int i = 0; i < 3; ++i)
	{
		out[i][0] = r[i][0]; out[i][1] = r[i][1]; out[i][2] = r[i][2];
		out[i][3] = -(r[i][0] * m[0][3] + r[i][1] * m[1][3] + r[i][2] * m[2][3]);
	}
	return true;
}
static inline PrevVec3 PMulPt(const float m[3][4], PrevVec3 p)
{
	return PV3(m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3],
	           m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3],
	           m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3]);
}
static inline PrevVec3 PMulVec(const float m[3][4], PrevVec3 v)
{
	return PV3(m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
	           m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
	           m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z);
}

static void DestroyHoloPreviewResources(void)
{
	if (s_uiPrevHoloFBO && pglDeleteFramebuffers) { pglDeleteFramebuffers(1, &s_uiPrevHoloFBO); s_uiPrevHoloFBO = 0; }
	if (s_uiPrevHoloTex) { glDeleteTextures(1, &s_uiPrevHoloTex); s_uiPrevHoloTex = 0; }
	if (s_uiPrevHoloFontTex) { glDeleteTextures(1, &s_uiPrevHoloFontTex); s_uiPrevHoloFontTex = 0; }
	if (s_pPrevHoloAtlas) { delete s_pPrevHoloAtlas; s_pPrevHoloAtlas = nullptr; }
	s_pPrevFontClip = s_pPrevFontReserve = s_pPrevFontStat = s_pPrevFontLabel = nullptr;
	s_iPrevHoloKeyWpn = -1;
	s_iPrevHoloKeyMask = -1;
}

static bool EnsureHoloPreviewResources(void)
{
	LoadGLExtensions();
	if (!pglGenFramebuffers || !pglBindFramebuffer || !pglFramebufferTexture2D || !pglCheckFramebufferStatus)
		return false;

	if (!s_pPrevHoloAtlas || !s_uiPrevHoloFontTex)
	{
		if (s_uiPrevHoloFontTex) { glDeleteTextures(1, &s_uiPrevHoloFontTex); s_uiPrevHoloFontTex = 0; }
		if (s_pPrevHoloAtlas) { delete s_pPrevHoloAtlas; s_pPrevHoloAtlas = nullptr; }

		s_pPrevHoloAtlas = new ImFontAtlas();
		s_pPrevHoloAtlas->TexGlyphPadding = 4;
		ImFontConfig cfg;
		cfg.OversampleH = 2;
		cfg.OversampleV = 2;
		cfg.PixelSnapH = true;
		static const ImWchar kAscii[] = { 0x0020, 0x007E, 0 };
		s_pPrevFontClip    = s_pPrevHoloAtlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\framd.ttf",    104.0f, &cfg, kAscii);
		s_pPrevFontReserve = s_pPrevHoloAtlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\framd.ttf",     40.0f, &cfg, kAscii);
		s_pPrevFontStat    = s_pPrevHoloAtlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\framd.ttf",     46.0f, &cfg, kAscii);
		s_pPrevFontLabel   = s_pPrevHoloAtlas->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeuib.ttf",  24.0f, &cfg, kAscii);
		if (!s_pPrevFontClip || !s_pPrevFontLabel)
		{
			s_pPrevHoloAtlas->AddFontDefault(&cfg);
			if (!s_pPrevFontClip) s_pPrevFontClip = s_pPrevHoloAtlas->Fonts[0];
			if (!s_pPrevFontLabel) s_pPrevFontLabel = s_pPrevHoloAtlas->Fonts[0];
		}
		if (!s_pPrevFontReserve) s_pPrevFontReserve = s_pPrevFontClip;
		if (!s_pPrevFontStat) s_pPrevFontStat = s_pPrevFontReserve;

		unsigned char* px = nullptr;
		int fw = 0, fh = 0;
		s_pPrevHoloAtlas->GetTexDataAsRGBA32(&px, &fw, &fh);
		if (!px || fw <= 0 || fh <= 0) return false;

		GLint prevTex = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
		glGenTextures(1, &s_uiPrevHoloFontTex);
		glBindTexture(GL_TEXTURE_2D, s_uiPrevHoloFontTex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, fw, fh, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
		s_pPrevHoloAtlas->SetTexID((ImTextureID)(intptr_t)s_uiPrevHoloFontTex);
		glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);
	}

	if (!s_uiPrevHoloFBO || !s_uiPrevHoloTex)
	{
		GLint prevTex = 0, prevDraw = 0, prevRead = 0;
		glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
		glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDraw);
		glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevRead);

		std::vector<byte> zeros(HOLO_PREV_W * HOLO_PREV_H * 4, 0);
		glGenTextures(1, &s_uiPrevHoloTex);
		glBindTexture(GL_TEXTURE_2D, s_uiPrevHoloTex);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, HOLO_PREV_W, HOLO_PREV_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, zeros.data());

		pglGenFramebuffers(1, &s_uiPrevHoloFBO);
		pglBindFramebuffer(GL_FRAMEBUFFER, s_uiPrevHoloFBO);
		pglFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_uiPrevHoloTex, 0);
		GLenum st = pglCheckFramebufferStatus(GL_FRAMEBUFFER);

		pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prevDraw);
		pglBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)prevRead);
		glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);
		if (st != GL_FRAMEBUFFER_COMPLETE)
		{
			DestroyHoloPreviewResources();
			return false;
		}
	}
	return true;
}

static void PrevDrawShadowText(ImDrawList* dl, ImFont* font, float size, ImVec2 pos, ImU32 col, const char* text, float shA = 0.62f)
{
	dl->AddText(font, size, ImVec2(pos.x + 2.0f, pos.y + 2.0f), IM_COL32(0, 0, 0, (int)(255.0f * shA)), text);
	dl->AddText(font, size, ImVec2(pos.x + 1.0f, pos.y + 1.0f), IM_COL32(0, 0, 0, (int)(110.0f * shA)), text);
	dl->AddText(font, size, pos, col, text);
}

static void UpdateHoloPreviewTexture(const HoloPreviewParams& hp)
{
	if (!EnsureHoloPreviewResources() || !ImGui::GetCurrentContext())
		return;

	int mask = (hp.showAmmo ? 1 : 0) | (hp.showHP ? 2 : 0) | (hp.showArmor ? 4 : 0) |
	           (hp.showWASD ? 8 : 0) | (hp.showSPD ? 16 : 0) | (hp.lowAlert ? 32 : 0);
	if (s_iPrevHoloKeyWpn == hp.weaponId && s_iPrevHoloKeyMask == mask)
		return;
	s_iPrevHoloKeyWpn = hp.weaponId;
	s_iPrevHoloKeyMask = mask;

	int clip = 30, rsv = 90;
	if (hp.weaponId == 18) { clip = 7; rsv = 30; }
	else if (hp.weaponId == 3) { clip = 10; rsv = 90; }
	else if (hp.weaponId == 15) { clip = 25; rsv = 90; }
	else if (hp.weaponId == 22) { clip = 30; rsv = 90; }
	else if (hp.weaponId == 28) { clip = 30; rsv = 90; }
	else if (hp.weaponId == 26) { clip = 7; rsv = 35; }
	else if (hp.weaponId == 16) { clip = 12; rsv = 100; }
	else if (hp.weaponId == 17) { clip = 20; rsv = 120; }
	else if (hp.weaponId == 29) { clip = -1; rsv = -1; }

	ImDrawListSharedData* sd = ImGui::GetDrawListSharedData();
	ImFont* prevF = sd->Font; float prevFS = sd->FontSize;
	ImVec2 prevW = sd->TexUvWhitePixel; const ImVec4* prevL = sd->TexUvLines;
	sd->Font = s_pPrevFontLabel; sd->FontSize = s_pPrevFontLabel->FontSize;
	sd->TexUvWhitePixel = s_pPrevHoloAtlas->TexUvWhitePixel; sd->TexUvLines = s_pPrevHoloAtlas->TexUvLines;

	ImDrawList dl(sd);
	dl._ResetForNewFrame();
	dl.PushTextureID((ImTextureID)(intptr_t)s_uiPrevHoloFontTex);
	dl.PushClipRect(ImVec2(0, 0), ImVec2((float)HOLO_PREV_W, (float)HOLO_PREV_H), false);

	const ImU32 colWhite = IM_COL32(252, 253, 255, 255);
	const ImU32 colSoft  = IM_COL32(215, 220, 228, 215);
	const ImU32 colDim   = IM_COL32(205, 210, 218, 138);
	const ImU32 colTrack = IM_COL32(255, 255, 255, 48);
	const ImU32 colKeyOn = IM_COL32(248, 204, 62, 255);
	const ImU32 colCross = IM_COL32(236, 114, 108, 255);

	const float leftColX = 46.0f, rightColX = 286.0f, colBarW = 196.0f, statY = 148.0f;
	const float szClip = s_pPrevFontClip->FontSize, szRsv = s_pPrevFontReserve->FontSize;
	const float szStat = s_pPrevFontStat->FontSize, szLabel = s_pPrevFontLabel->FontSize;

	if (hp.showAmmo && clip >= 0)
	{
		char cbuf[16], rbuf[24];
		snprintf(cbuf, sizeof(cbuf), "%d", clip);
		snprintf(rbuf, sizeof(rbuf), "/ %d", rsv);
		ImVec2 csz = s_pPrevFontClip->CalcTextSizeA(szClip, 1000.0f, 0.0f, cbuf);
		PrevDrawShadowText(&dl, s_pPrevFontClip, szClip, ImVec2(leftColX + 12.0f, 32.0f), colWhite, cbuf, 0.65f);
		float rsvX = rightColX + 4.0f;
		if (rsvX < leftColX + 12.0f + csz.x + 22.0f) rsvX = leftColX + 12.0f + csz.x + 22.0f;
		float rsvY = 32.0f + (csz.y - szRsv) * 0.56f;
		PrevDrawShadowText(&dl, s_pPrevFontReserve, szRsv, ImVec2(rsvX, rsvY), colSoft, rbuf, 0.58f);
		ImVec2 rsz = s_pPrevFontReserve->CalcTextSizeA(szRsv, 1000.0f, 0.0f, rbuf);
		float bx = rsvX + rsz.x + 18.0f, by = rsvY + 6.0f, bh = szRsv - 10.0f, bw = bh * 0.30f, tip = bh * 0.34f;
		dl.AddTriangleFilled(ImVec2(bx + bw * 0.5f, by), ImVec2(bx, by + tip), ImVec2(bx + bw, by + tip), colSoft);
		dl.AddRectFilled(ImVec2(bx, by + tip), ImVec2(bx + bw, by + bh - 4.0f), colSoft);
		dl.AddRectFilled(ImVec2(bx - 1.0f, by + bh - 2.5f), ImVec2(bx + bw + 1.0f, by + bh), colSoft);
	}
	if (hp.showHP)
	{
		float cx = leftColX + 26.0f, cy = statY + szStat * 0.50f;
		dl.AddRectFilled(ImVec2(cx - 3.6f, cy - 11.0f), ImVec2(cx + 3.6f, cy + 11.0f), colCross);
		dl.AddRectFilled(ImVec2(cx - 11.0f, cy - 3.6f), ImVec2(cx + 11.0f, cy + 3.6f), colCross);
		PrevDrawShadowText(&dl, s_pPrevFontStat, szStat, ImVec2(leftColX + 52.0f, statY), colWhite, "100", 0.62f);
		float barY = statY + szStat + 3.0f;
		dl.AddRectFilled(ImVec2(leftColX + 12.0f, barY), ImVec2(leftColX + 12.0f + colBarW, barY + 3.0f), colTrack);
		dl.AddRectFilled(ImVec2(leftColX + 12.0f, barY), ImVec2(leftColX + 12.0f + colBarW, barY + 3.0f), colWhite);
	}
	if (hp.showArmor)
	{
		float cx = rightColX + 22.0f, cy = statY + szStat * 0.50f, w = 24.0f, h = 26.0f;
		ImVec2 pts[6] = { ImVec2(cx, cy - h * 0.5f), ImVec2(cx + w * 0.5f, cy - h * 0.34f), ImVec2(cx + w * 0.41f, cy + h * 0.08f),
		                  ImVec2(cx, cy + h * 0.5f), ImVec2(cx - w * 0.41f, cy + h * 0.08f), ImVec2(cx - w * 0.5f, cy - h * 0.34f) };
		dl.AddConvexPolyFilled(pts, 6, colWhite);
		PrevDrawShadowText(&dl, s_pPrevFontStat, szStat, ImVec2(rightColX + 48.0f, statY), colWhite, "100", 0.60f);
		float barY = statY + szStat + 3.0f;
		dl.AddRectFilled(ImVec2(rightColX + 4.0f, barY), ImVec2(rightColX + 170.0f, barY + 3.0f), colTrack);
		dl.AddRectFilled(ImVec2(rightColX + 4.0f, barY), ImVec2(rightColX + 170.0f, barY + 3.0f), colWhite);
	}
	if (hp.showWASD)
	{
		float cx = leftColX + 12.0f + colBarW * 0.50f;
		auto dk = [&](const char* lbl, float kx, float ky, bool on) {
			ImVec2 tsz = s_pPrevFontLabel->CalcTextSizeA(szLabel, 1000.0f, 0.0f, lbl);
			float tx = kx - tsz.x * 0.5f;
			PrevDrawShadowText(&dl, s_pPrevFontLabel, szLabel, ImVec2(tx, ky), on ? colKeyOn : colDim, lbl, on ? 0.68f : 0.48f);
			if (on) dl.AddRectFilled(ImVec2(tx - 2.0f, ky + tsz.y + 1.0f), ImVec2(tx + tsz.x + 2.0f, ky + tsz.y + 3.0f), colKeyOn);
		};
		dk("W", cx, 212.0f, true);
		dk("A", cx - 40.0f, 248.0f, false);
		dk("S", cx, 248.0f, false);
		dk("D", cx + 40.0f, 248.0f, false);
	}
	if (hp.showSPD)
	{
		PrevDrawShadowText(&dl, s_pPrevFontLabel, szLabel, ImVec2(rightColX + 4.0f, 214.0f), colSoft, "SPD", 0.55f);
		ImVec2 lsz = s_pPrevFontLabel->CalcTextSizeA(szLabel, 1000.0f, 0.0f, "SPD");
		PrevDrawShadowText(&dl, s_pPrevFontLabel, szLabel, ImVec2(rightColX + 4.0f + lsz.x + 12.0f, 214.0f), colWhite, "250", 0.62f);
	}
	dl.PopClipRect();
	dl.PopTextureID();
	sd->Font = prevF; sd->FontSize = prevFS; sd->TexUvWhitePixel = prevW; sd->TexUvLines = prevL;

	// Render premultiplied into s_uiPrevHoloFBO
	GLint prevDraw = 0, prevRead = 0, prevTex = 0, prevVP[4] = { 0 };
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDraw);
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevRead);
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
	glGetIntegerv(GL_VIEWPORT, prevVP);

	pglBindFramebuffer(GL_FRAMEBUFFER, s_uiPrevHoloFBO);
	glViewport(0, 0, HOLO_PREV_W, HOLO_PREV_H);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glDisable(GL_SCISSOR_TEST);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_LIGHTING);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_BLEND);
	glClearColor(0, 0, 0, 0);
	glClear(GL_COLOR_BUFFER_BIT);

	glEnable(GL_BLEND);
	if (pglBlendFuncSeparate)
		pglBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	else
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_SCISSOR_TEST);
	glEnable(GL_TEXTURE_2D);

	glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, HOLO_PREV_W, HOLO_PREV_H, 0, -1, 1);
	glMatrixMode(GL_MODELVIEW);  glPushMatrix(); glLoadIdentity();

	glEnableClientState(GL_VERTEX_ARRAY);
	glEnableClientState(GL_TEXTURE_COORD_ARRAY);
	glEnableClientState(GL_COLOR_ARRAY);
	glDisableClientState(GL_NORMAL_ARRAY);
	const ImDrawVert* vb = dl.VtxBuffer.Data;
	const ImDrawIdx* ib = dl.IdxBuffer.Data;
	glVertexPointer(2, GL_FLOAT, sizeof(ImDrawVert), (const GLvoid*)((const char*)vb + offsetof(ImDrawVert, pos)));
	glTexCoordPointer(2, GL_FLOAT, sizeof(ImDrawVert), (const GLvoid*)((const char*)vb + offsetof(ImDrawVert, uv)));
	glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(ImDrawVert), (const GLvoid*)((const char*)vb + offsetof(ImDrawVert, col)));
	for (int i = 0; i < dl.CmdBuffer.Size; ++i)
	{
		const ImDrawCmd* c = &dl.CmdBuffer[i];
		if (!c->ElemCount || c->UserCallback) continue;
		GLint sx = (GLint)c->ClipRect.x, sy = (GLint)(HOLO_PREV_H - c->ClipRect.w);
		GLint sw = (GLint)(c->ClipRect.z - c->ClipRect.x), sh = (GLint)(c->ClipRect.w - c->ClipRect.y);
		if (sw <= 0 || sh <= 0) continue;
		glScissor(sx, sy, sw, sh);
		glBindTexture(GL_TEXTURE_2D, (GLuint)(intptr_t)c->GetTexID());
		glDrawElements(GL_TRIANGLES, (GLsizei)c->ElemCount, sizeof(ImDrawIdx) == 2 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, ib + c->IdxOffset);
	}
	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);
	glFlush();

	glMatrixMode(GL_MODELVIEW); glPopMatrix();
	glMatrixMode(GL_PROJECTION); glPopMatrix();
	glDisable(GL_SCISSOR_TEST);
	glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);
	pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prevDraw);
	pglBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)prevRead);
	glViewport(prevVP[0], prevVP[1], prevVP[2], prevVP[3]);
}

static int PickPreviewAnchorBone(const studiohdr_t* hdr, const std::vector<byte>& fileData, int weaponId, int knifeMode)
{
	if (!hdr || hdr->numbones <= 0 || hdr->numbones > 128) return 0;
	const mstudiobone_t* bones = (const mstudiobone_t*)(fileData.data() + hdr->boneindex);
	auto lowStr = [](const char* s) {
		std::string r;
		for (; s && *s; ++s) r.push_back((char)tolower((unsigned char)*s));
		return r;
	};
	auto findExact = [&](const char* const* keys, size_t n) -> int {
		for (size_t k = 0; k < n; ++k)
			for (int i = 0; i < hdr->numbones; ++i)
				if (lowStr(bones[i].name) == keys[k]) return i;
		return -1;
	};
	static const char* const kRH[] = { "v_weapon.bip01_r_hand", "r_hand", "bip01 r hand", "fvarm-bone r hand", "right hand", "bone_righthand" };
	static const char* const kLH[] = { "v_weapon.bip01_l_hand", "l_hand", "bip01 l hand", "fvarm-bone l hand", "left hand", "bone_lefthand" };
	static const char* const kKn[] = { "v_weapon.knife", "root2", "masterweapon", "r_weaponmaster" };
	static const char* const kVal[] = { "root2", "masterweapon", "r_weaponmaster" };

	if (weaponId == 29)
	{
		if (knifeMode == 1) { int b = findExact(kRH, 6); if (b >= 0) return b; }
		if (knifeMode == 2) { int b = findExact(kLH, 6); if (b >= 0) return b; }
		int bk = findExact(kKn, 4); if (bk >= 0) return bk;
	}
	else
	{
		for (int i = 0; i < hdr->numbones; ++i)
		{
			std::string n = lowStr(bones[i].name);
			if (n.rfind("v_weapon.", 0) == 0 && n.find("_parent") != std::string::npos &&
			    n.find("mag") == std::string::npos && n.find("slide") == std::string::npos &&
			    n.find("bullet") == std::string::npos && n.find("shell") == std::string::npos &&
			    n.find("charm") == std::string::npos && n.find("clip") == std::string::npos)
				return i;
		}
		int bv = findExact(kVal, 3); if (bv >= 0) return bv;
	}

	// Vertex-count weapon-body picker for classic CS 1.6 skins
	if (hdr->numbodyparts > 0 && hdr->bodypartindex > 0)
	{
		int vc[128] = { 0 };
		const mstudiobodyparts_t* bps = (const mstudiobodyparts_t*)(fileData.data() + hdr->bodypartindex);
		for (int bp = 0; bp < hdr->numbodyparts; ++bp)
		{
			if (bps[bp].modelindex <= 0 || bps[bp].nummodels <= 0) continue;
			const mstudiomodel_t* mods = (const mstudiomodel_t*)(fileData.data() + bps[bp].modelindex);
			for (int m = 0; m < bps[bp].nummodels; ++m)
			{
				if (mods[m].numverts <= 0 || mods[m].vertinfoindex <= 0) continue;
				const byte* vi = fileData.data() + mods[m].vertinfoindex;
				if ((size_t)(mods[m].vertinfoindex + mods[m].numverts) > fileData.size()) continue;
				for (int k = 0; k < mods[m].numverts; ++k)
					if (vi[k] < hdr->numbones) vc[vi[k]]++;
			}
		}
		static const char* const kSkip[] = {
			"hand","arm","elbow","shoulder","clavicle","forearm","upperarm","wrist",
			"finger","thumb","index","middle","ring","pinky","twist","sleeve",
			"mag","clip","slide","bolt","charging","trigger","hammer","bullet",
			"shell","charm","muzzle","ejector","spine","pelvis","neck","head",
			"bip01","root","skeleton","wing","gunbuddy","battery"
		};
		int bestB = -1, bestC = 0;
		for (int i = 0; i < hdr->numbones; ++i)
		{
			if (vc[i] <= bestC) continue;
			std::string n = lowStr(bones[i].name);
			bool skip = false;
			for (size_t s = 0; s < sizeof(kSkip) / sizeof(kSkip[0]); ++s)
				if (n.find(kSkip[s]) != std::string::npos) { skip = true; break; }
			if (!skip) { bestC = vc[i]; bestB = i; }
		}
		if (bestC >= 20) return bestB;
	}
	int br = findExact(kRH, 6);
	return (br >= 0) ? br : 0;
}

static void EvalModelBonesAt(const studiohdr_t* hdr, const std::vector<byte>& data, int seqIdx, int frame, std::vector<Matrix3x4>& out)
{
	out.resize(hdr->numbones);
	const mstudioseqdesc_t* pseqs = (const mstudioseqdesc_t*)(data.data() + hdr->seqindex);
	const mstudiobone_t* pbones = (const mstudiobone_t*)(data.data() + hdr->boneindex);
	int animIndex = pseqs[seqIdx].animindex;
	for (int b = 0; b < hdr->numbones; b++)
	{
		float pos[3], rot[3];
		int panim = animIndex ? (animIndex + b * (int)sizeof(mstudioanim_t)) : 0;
		for (int j = 0; j < 3; j++)
		{
			pos[j] = GetAnimVal(data.data(), data.size(), panim, j, frame, pbones[b].value[j], pbones[b].scale[j]);
			rot[j] = GetAnimVal(data.data(), data.size(), panim, j + 3, frame, pbones[b].value[j + 3], pbones[b].scale[j + 3]);
		}
		float q[4]; AngleQuaternion(rot, q);
		Matrix3x4 lm; QuaternionMatrix(q, pos, lm);
		if (pbones[b].parent < 0 || pbones[b].parent >= b) out[b] = lm;
		else ConcatTransforms(out[pbones[b].parent], lm, out[b]);
	}
}

GLuint ModelRenderer_RenderModel(const std::string& mdlPath, float yaw, float pitch, float zoom, bool showHands, int viewW, int viewH, const char* paintPath, unsigned int paintSlotMask, const HoloPreviewParams* holo, bool leftHand)
{
	(void)showHands;

	if (viewW < 64) viewW = 64;
	if (viewH < 64) viewH = 64;
	if (viewW > 2048) viewW = 2048;
	if (viewH > 2048) viewH = 2048;

	if (!EnsureFBO(viewW, viewH) || g_uiFBO == 0)
		return 0;

	auto it = g_ModelCache.find(mdlPath);
	if (it == g_ModelCache.end())
	{
		CachedModel newModel;
		if (!LoadModelData(mdlPath, newModel))
		{
			newModel.valid = false;
		}
		g_ModelCache[mdlPath] = newModel;
		it = g_ModelCache.find(mdlPath);
	}

	if (!it->second.valid || it->second.fileData.empty())
		return 0;

	CachedModel& model = it->second;
	studiohdr_t* hdr = (studiohdr_t*)model.fileData.data();
	if (hdr->numseq <= 0 || hdr->seqindex <= 0 || hdr->numbones <= 0)
		return 0;

	mstudioseqdesc_t* pseqs = (mstudioseqdesc_t*)(model.fileData.data() + hdr->seqindex);

	// Animation time delta
	double curTime = ImGui::GetTime();
	if (model.lastTime <= 0.0 || (curTime - model.lastTime) > 0.5)
	{
		// Initial setup or resuming after switching weapons / menu tabs:
		// Reset animation timer so action sequence does NOT trigger immediately upon switching
		model.lastTime = curTime;
		model.nextActionTime = curTime + 8.0 + (double)(rand() % 4000) / 1000.0;
		model.currentSeq = model.idleSeq;
		model.currentFrame = 0.0f;
		model.isActionPlaying = false;
	}

	float dt = (float)(curTime - model.lastTime);
	if (dt < 0.0f) dt = 0.0f;
	if (dt > 0.1f) dt = 0.1f;
	model.lastTime = curTime;

	// Check if rare inspect/action sequence should trigger (every 8-12 seconds)
	if (!model.isActionPlaying)
	{
		if (curTime >= model.nextActionTime)
		{
			if (model.inspectSeq >= 0)
			{
				model.currentSeq = model.inspectSeq;
				model.currentFrame = 0.0f;
				model.isActionPlaying = true;
			}
			else if (!model.actionSeqs.empty())
			{
				int choice = rand() % (int)model.actionSeqs.size();
				model.currentSeq = model.actionSeqs[choice];
				model.currentFrame = 0.0f;
				model.isActionPlaying = true;
			}
		}
	}

	if (model.currentSeq < 0 || model.currentSeq >= hdr->numseq)
	{
		model.currentSeq = model.idleSeq;
		model.isActionPlaying = false;
	}

	mstudioseqdesc_t* pseq = &pseqs[model.currentSeq];
	float fps = pseq->fps;
	if (fps <= 0.0f) fps = 30.0f;
	int numframes = pseq->numframes;
	if (numframes < 1) numframes = 1;

	model.currentFrame += dt * fps;

	if (model.isActionPlaying)
	{
		if (model.currentFrame >= (float)(numframes - 1))
		{
			// Attack sequence finished; smoothly return to idle and schedule next action
			model.isActionPlaying = false;
			model.currentSeq = model.idleSeq;
			model.currentFrame = 0.0f;
			model.nextActionTime = curTime + 8.0 + (double)(rand() % 4000) / 1000.0;
		}
	}
	else
	{
		if (numframes > 1)
		{
			model.currentFrame = fmodf(model.currentFrame, (float)numframes);
		}
		else
		{
			model.currentFrame = 0.0f;
		}
	}

	// Always sync pseq and numframes to active currentSeq
	pseq = &pseqs[model.currentSeq];
	numframes = pseq->numframes;
	if (numframes < 1) numframes = 1;

	// Bone matrix evaluation with frame interpolation
	int animIndex = pseq->animindex;
	float flFrame = model.currentFrame;
	if (flFrame < 0.0f) flFrame = 0.0f;

	int frame0 = (int)flFrame;
	int frame1 = frame0 + 1;
	if (model.isActionPlaying)
	{
		if (frame0 >= numframes - 1)
		{
			frame0 = numframes - 1;
			frame1 = numframes - 1;
		}
		else if (frame1 >= numframes)
		{
			frame1 = numframes - 1;
		}
	}
	else
	{
		if (numframes > 1)
		{
			frame0 = frame0 % numframes;
			frame1 = frame1 % numframes;
		}
		else
		{
			frame0 = 0;
			frame1 = 0;
		}
	}

	float s_frac = flFrame - (float)(int)flFrame;
	if (s_frac < 0.0f) s_frac = 0.0f;
	if (s_frac > 1.0f) s_frac = 1.0f;
	if (frame0 == frame1) s_frac = 0.0f;

	mstudiobone_t* pbones = (mstudiobone_t*)(model.fileData.data() + hdr->boneindex);
	std::vector<Matrix3x4> boneWorld(hdr->numbones);

	for (int b = 0; b < hdr->numbones; b++)
	{
		float pos0[3], pos1[3], pos[3];
		float rot0[3], rot1[3];
		int panim_off = animIndex ? (animIndex + b * (int)sizeof(mstudioanim_t)) : 0;

		for (int j = 0; j < 3; j++)
		{
			pos0[j] = GetAnimVal(model.fileData.data(), model.fileData.size(), panim_off, j, frame0, pbones[b].value[j], pbones[b].scale[j]);
			rot0[j] = GetAnimVal(model.fileData.data(), model.fileData.size(), panim_off, j + 3, frame0, pbones[b].value[j + 3], pbones[b].scale[j + 3]);

			if (frame0 != frame1)
			{
				pos1[j] = GetAnimVal(model.fileData.data(), model.fileData.size(), panim_off, j, frame1, pbones[b].value[j], pbones[b].scale[j]);
				rot1[j] = GetAnimVal(model.fileData.data(), model.fileData.size(), panim_off, j + 3, frame1, pbones[b].value[j + 3], pbones[b].scale[j + 3]);
			}
			else
			{
				pos1[j] = pos0[j];
				rot1[j] = rot0[j];
			}

			pos[j] = pos0[j] * (1.0f - s_frac) + pos1[j] * s_frac;
		}

		float q0[4], q1[4], q[4];
		AngleQuaternion(rot0, q0);
		if (frame0 != frame1)
		{
			AngleQuaternion(rot1, q1);
			QuaternionSlerp(q0, q1, s_frac, q);
		}
		else
		{
			q[0] = q0[0]; q[1] = q0[1]; q[2] = q0[2]; q[3] = q0[3];
		}

		Matrix3x4 localM;
		QuaternionMatrix(q, pos, localM);

		if (pbones[b].parent < 0 || pbones[b].parent >= b)
		{
			boneWorld[b] = localM;
		}
		else
		{
			ConcatTransforms(boneWorld[pbones[b].parent], localM, boneWorld[b]);
		}
	}

	// Save existing GL state & client arrays
	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glPushClientAttrib(GL_CLIENT_ALL_ATTRIB_BITS);

	GLint lastDrawFBO = 0;
	GLint lastReadFBO = 0;
	glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &lastDrawFBO);
	glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &lastReadFBO);

	GLint lastProg = 0;
	glGetIntegerv(GL_CURRENT_PROGRAM, &lastProg);
	if (pglUseProgram && lastProg != 0)
	{
		pglUseProgram(0);
	}

	GLint lastActiveTex = GL_TEXTURE0;
	glGetIntegerv(GL_ACTIVE_TEXTURE, &lastActiveTex);
	if (pglActiveTexture && lastActiveTex != GL_TEXTURE0)
	{
		pglActiveTexture(GL_TEXTURE0);
	}

	GLint lastArrayBuf = 0;
	glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &lastArrayBuf);
	if (pglBindBuffer && lastArrayBuf != 0)
	{
		pglBindBuffer(GL_ARRAY_BUFFER, 0);
	}

	GLint lastElemBuf = 0;
	glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &lastElemBuf);
	if (pglBindBuffer && lastElemBuf != 0)
	{
		pglBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	}

	pglBindFramebuffer(GL_FRAMEBUFFER, g_uiFBO);
	glViewport(0, 0, g_iFBOWidth, g_iFBOHeight);

	// Explicitly configure clean 3D FBO clearing & rasterization state
	glDisable(GL_SCISSOR_TEST);
	glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
	glDepthMask(GL_TRUE);

	glClearColor(0.08f, 0.10f, 0.14f, 1.0f);
	glClearDepth(1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	glDisable(GL_BLEND);
	glDisable(GL_STENCIL_TEST);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glShadeModel(GL_SMOOTH);

	// Setup Projection: Perspective matching ImGui viewport aspect ratio and comfortable viewmodel FOV
	double aspect = (viewH > 0) ? ((double)viewW / (double)viewH) : ((double)g_iFBOWidth / (double)g_iFBOHeight);
	double desired_fov_x = 90.0;
	if (zoom > 0.1f) desired_fov_x /= (double)zoom;

	double half_x = tan(desired_fov_x * 3.14159265358979323846 / 360.0);
	double half_y = half_x / aspect;
	double fovy = 2.0 * atan(half_y) * 180.0 / 3.14159265358979323846;

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	MyPerspective(fovy, aspect, 1.0, 3000.0);

	// Setup ModelView: Camera framing & GoldSrc to OpenGL eye space transformation
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	// Framing pullback and centering so right-handed weapons sit cleanly on the right
	bool effFlipX = leftHand ? !model.flipX : model.flipX;
	glTranslatef(effFlipX ? -0.15f : 0.15f, -0.35f, -2.8f);

	if (pitch != 0.0f) glRotatef(pitch, 1.0f, 0.0f, 0.0f);
	if (yaw != 0.0f) glRotatef(yaw, 0.0f, 1.0f, 0.0f);

	// Mirror left-handed CS 1.6 viewmodels to true right-handed view (matches cl_righthand 1!)
	if (effFlipX)
		glScalef(-1.0f, 1.0f, 1.0f);

	// Convert GoldSrc coordinate space (+X fwd, +Y left, +Z up) to OpenGL eye space (+X right, +Y up, -Z fwd)
	glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
	glRotatef(90.0f, 0.0f, 0.0f, 1.0f);

	GLfloat curProjMat[16] = { 0 };
	GLfloat curMVMat[16] = { 0 };
	glGetFloatv(GL_PROJECTION_MATRIX, curProjMat);
	glGetFloatv(GL_MODELVIEW_MATRIX, curMVMat);

	// Lighting (Key light from top-left, fill light from front)
	glEnable(GL_NORMALIZE);
	glEnable(GL_LIGHTING);
	glEnable(GL_LIGHT0);
	glEnable(GL_LIGHT1);

	GLfloat l0_pos[] = { 50.0f, 30.0f, 80.0f, 0.0f };
	GLfloat l0_diff[] = { 0.95f, 0.95f, 0.95f, 1.0f };
	GLfloat l0_amb[] = { 0.40f, 0.40f, 0.45f, 1.0f };
	glLightfv(GL_LIGHT0, GL_POSITION, l0_pos);
	glLightfv(GL_LIGHT0, GL_DIFFUSE, l0_diff);
	glLightfv(GL_LIGHT0, GL_AMBIENT, l0_amb);

	GLfloat l1_pos[] = { 20.0f, -40.0f, -20.0f, 0.0f };
	GLfloat l1_diff[] = { 0.45f, 0.45f, 0.55f, 1.0f };
	glLightfv(GL_LIGHT1, GL_POSITION, l1_pos);
	glLightfv(GL_LIGHT1, GL_DIFFUSE, l1_diff);

	glEnable(GL_COLOR_MATERIAL);
	glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	glEnable(GL_DEPTH_TEST);
	glDepthFunc(GL_LEQUAL);
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	glDisable(GL_CULL_FACE);

	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glEnable(GL_ALPHA_TEST);
	glAlphaFunc(GL_GREATER, 0.1f);

	glDisableClientState(GL_VERTEX_ARRAY);
	glDisableClientState(GL_NORMAL_ARRAY);
	glDisableClientState(GL_COLOR_ARRAY);
	glDisableClientState(GL_TEXTURE_COORD_ARRAY);

	// Dynamic mesh rendering with deformed vertices
	struct StudioVec3
	{
		float v[3];
	};
	static std::vector<StudioVec3> s_tverts;
	static std::vector<StudioVec3> s_tnorms;

	mstudiobodyparts_t* pbodyparts = (mstudiobodyparts_t*)(model.fileData.data() + hdr->bodypartindex);
	short* pskinref = (hdr->numskinref > 0 && hdr->skinindex > 0 && hdr->skinindex + hdr->numskinref * 2 <= (int)model.fileData.size()) ?
		(short*)(model.fileData.data() + hdr->skinindex) : NULL;

	GLuint paintTex = (paintPath && paintPath[0] && paintSlotMask != 0u) ? ModelRenderer_GetOrLoadPaintTexture(paintPath) : 0;

	for (int bp = 0; bp < hdr->numbodyparts; bp++)
	{
		if (pbodyparts[bp].modelindex < 0 || (size_t)pbodyparts[bp].modelindex >= model.fileData.size())
			continue;

		mstudiomodel_t* psubmodels = (mstudiomodel_t*)(model.fileData.data() + pbodyparts[bp].modelindex);
		for (int m_idx = 0; m_idx < pbodyparts[bp].nummodels; m_idx++)
		{
			mstudiomodel_t* pmodel = &psubmodels[m_idx];

			if (pmodel->numverts <= 0 || (size_t)(pmodel->vertindex + pmodel->numverts * 12) > model.fileData.size() ||
				(size_t)(pmodel->vertinfoindex + pmodel->numverts) > model.fileData.size())
				continue;

			vec3_t* pverts = (vec3_t*)(model.fileData.data() + pmodel->vertindex);
			vec3_t* pnorms = (vec3_t*)(model.fileData.data() + pmodel->normindex);
			byte* pvertinfo = (byte*)(model.fileData.data() + pmodel->vertinfoindex);
			byte* pnorminfo = (byte*)(model.fileData.data() + pmodel->norminfoindex);

			if (s_tverts.size() < (size_t)pmodel->numverts) s_tverts.resize(pmodel->numverts);
			if (s_tnorms.size() < (size_t)pmodel->numnorms) s_tnorms.resize(pmodel->numnorms);

			for (int v = 0; v < pmodel->numverts; v++)
			{
				int b = pvertinfo[v];
				if (b >= 0 && b < hdr->numbones)
					TransformVector(boneWorld[b], pverts[v], s_tverts[v].v);
				else
				{
					s_tverts[v].v[0] = pverts[v][0];
					s_tverts[v].v[1] = pverts[v][1];
					s_tverts[v].v[2] = pverts[v][2];
				}
			}

			for (int n = 0; n < pmodel->numnorms; n++)
			{
				int b = pnorminfo[n];
				if (b >= 0 && b < hdr->numbones)
					TransformNormal(boneWorld[b], pnorms[n], s_tnorms[n].v);
				else
				{
					s_tnorms[n].v[0] = pnorms[n][0];
					s_tnorms[n].v[1] = pnorms[n][1];
					s_tnorms[n].v[2] = pnorms[n][2];
				}
			}

			mstudiomesh_t* pmesh = (mstudiomesh_t*)(model.fileData.data() + pmodel->meshindex);
			for (int m = 0; m < pmodel->nummesh; m++)
			{
				int skinref = pmesh[m].skinref;
				int texIdx = skinref;
				if (pskinref && skinref >= 0 && skinref < hdr->numskinref)
				{
					texIdx = pskinref[skinref];
				}

				if (paintTex != 0 && texIdx >= 0 && texIdx < 32 && (paintSlotMask & (1u << texIdx)) != 0u)
				{
					glBindTexture(GL_TEXTURE_2D, paintTex);
				}
				else if (texIdx >= 0 && texIdx < (int)model.textures.size() && model.textures[texIdx])
				{
					glBindTexture(GL_TEXTURE_2D, model.textures[texIdx]);
				}
				else
				{
					glBindTexture(GL_TEXTURE_2D, 0);
				}

				float tw = (texIdx >= 0 && texIdx < (int)model.texWidths.size()) ? (float)model.texWidths[texIdx] : 512.0f;
				float th = (texIdx >= 0 && texIdx < (int)model.texHeights.size()) ? (float)model.texHeights[texIdx] : 512.0f;
				if (tw <= 0.0f) tw = 512.0f;
				if (th <= 0.0f) th = 512.0f;

				short* ptricmds = (short*)(model.fileData.data() + pmesh[m].triindex);
				while ((byte*)ptricmds + 2 <= model.fileData.data() + model.fileData.size())
				{
					short count = *ptricmds++;
					if (count == 0) break;
					GLenum mode = (count > 0) ? GL_TRIANGLE_STRIP : GL_TRIANGLE_FAN;
					int numv = abs(count);

					glBegin(mode);
					for (int k = 0; k < numv; k++)
					{
						short vidx = ptricmds[0];
						short nidx = ptricmds[1];
						short s_tc = ptricmds[2];
						short t_tc = ptricmds[3];
						ptricmds += 4;

						if (vidx >= 0 && vidx < pmodel->numverts && nidx >= 0 && nidx < pmodel->numnorms)
						{
							glTexCoord2f((float)s_tc / tw, (float)t_tc / th);
							glNormal3fv(s_tnorms[nidx].v);
							glVertex3fv(s_tverts[vidx].v);
						}
					}
					glEnd();
				}
			}
		}
	}

	// Live 3D Hologram Quad Overlay (matches in-game ValorantHolo_Render3D!)
	if (holo && holo->enable)
	{
		UpdateHoloPreviewTexture(*holo);
		if (s_uiPrevHoloTex)
		{
			bool isKnife = (holo->weaponId == 29);
			float ndcX = isKnife ? 0.27f : ((holo->weaponId == 26 || holo->weaponId == 16 || holo->weaponId == 17) ? 0.29f : 0.34f);
			float ndcY = isKnife ? -0.36f : ((holo->weaponId == 26 || holo->weaponId == 16 || holo->weaponId == 17) ? -0.35f : -0.39f);
			float halfFracW = isKnife ? 0.128f : ((holo->weaponId == 26 || holo->weaponId == 16 || holo->weaponId == 17) ? 0.138f : 0.150f);
			float px = curProjMat[0], py = curProjMat[5];

			if (px > 0.05f && py > 0.05f)
			{
				bool useBone = !(isKnife && holo->knifeMode == 3);
				PrevVec3 center, right, up, fwd;
				float baseHW = 0.0f, baseHH = 0.0f, scaleUnit = 1.0f;

				if (useBone)
				{
					int anchorBone = PickPreviewAnchorBone(hdr, model.fileData, holo->weaponId, holo->knifeMode);
					std::vector<Matrix3x4> idleBones;
					EvalModelBonesAt(hdr, model.fileData, model.idleSeq, 0, idleBones);

					float mv3x4[3][4], bvIdle[3][4], bvLive[3][4], invBVIdle[3][4];
					PGLMat4To3x4(curMVMat, mv3x4);
					PMat3x4Mul(mv3x4, idleBones[anchorBone].m, bvIdle);
					PMat3x4Mul(mv3x4, boneWorld[anchorBone].m, bvLive);

					float dBone = -bvIdle[2][3];
					if (dBone >= 2.0f && dBone <= 600.0f && PMat3x4Inv(bvIdle, invBVIdle))
					{
						float dTarget = dBone * 0.88f;
						if (dTarget < 3.0f) dTarget = 3.0f;
						if (dTarget > 300.0f) dTarget = 300.0f;
						PrevVec3 targetView = PV3(ndcX * dTarget / px, ndcY * dTarget / py, -dTarget);
						PrevVec3 lCenter = PMulPt(invBVIdle, targetView);
						PrevVec3 lRight  = PMulVec(invBVIdle, PV3(1, 0, 0));
						PrevVec3 lUp     = PMulVec(invBVIdle, PV3(0, 1, 0));
						PrevVec3 lFwd    = PMulVec(invBVIdle, PV3(0, 0, 1));

						center = PMulPt(bvLive, lCenter);
						right  = PVNorm(PMulVec(bvLive, lRight));
						up     = PVNorm(PMulVec(bvLive, lUp));
						fwd    = PVNorm(PVCross(right, up));
						up     = PVNorm(PVCross(fwd, right));
						baseHW = halfFracW * dTarget / px;
						baseHH = baseHW * ((float)HOLO_PREV_H / (float)HOLO_PREV_W);
						scaleUnit = baseHW * 0.14f;

						if (holo->followMode == 1)
						{
							PrevVec3 tUp = PVNorm(PVAdd(PVScale(up, 0.35f), PVScale(PV3(0, 1, 0), 0.65f)));
							PrevVec3 rN = PVNorm(PVCross(tUp, fwd));
							if (PVLen(rN) > 0.1f) { right = rN; up = PVNorm(PVCross(fwd, right)); }
						}
					}
					else
					{
						useBone = false;
					}
				}

				if (!useBone)
				{
					float dTarget = 22.0f;
					center = PV3(ndcX * dTarget / px, ndcY * dTarget / py, -dTarget);
					right = PV3(1, 0, 0); up = PV3(0, 1, 0); fwd = PV3(0, 0, 1);
					baseHW = halfFracW * dTarget / px;
					baseHH = baseHW * ((float)HOLO_PREV_H / (float)HOLO_PREV_W);
					scaleUnit = baseHW * 0.14f;
				}

				float sc = holo->scale; if (sc < 0.4f) sc = 0.4f; if (sc > 2.5f) sc = 2.5f;
				float al = holo->alpha; if (al < 0.1f) al = 0.1f; if (al > 1.0f) al = 1.0f;
				center = PVAdd(center, PVScale(right, holo->offsetX * scaleUnit));
				center = PVAdd(center, PVScale(up,    holo->offsetZ * scaleUnit));
				center = PVAdd(center, PVScale(fwd,   holo->offsetY * scaleUnit));
				float yRad = holo->tiltYaw * (3.14159265f / 180.0f);
				float pRad = holo->tiltPitch * (3.14159265f / 180.0f);
				right = PRotAxis(right, up, yRad); fwd = PRotAxis(fwd, up, yRad);
				up = PRotAxis(up, right, pRad); fwd = PRotAxis(fwd, right, pRad);
				PrevVec3 uE = PVScale(right, baseHW * sc), vE = PVScale(up, baseHH * sc);
				PrevVec3 tl = PVAdd(PVSub(center, uE), vE), tr = PVAdd(PVAdd(center, uE), vE);
				PrevVec3 br = PVSub(PVAdd(center, uE), vE), bl = PVSub(PVSub(center, uE), vE);

				glMatrixMode(GL_MODELVIEW);
				glPushMatrix();
				glLoadIdentity();
				glDisable(GL_LIGHTING);
				glDisable(GL_ALPHA_TEST);
				glDisable(GL_CULL_FACE);
				glEnable(GL_TEXTURE_2D);
				glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
				glEnable(GL_BLEND);
				glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
				if (useBone && holo->depthTest) { glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); }
				else glDisable(GL_DEPTH_TEST);
				glDepthMask(GL_FALSE);
				glBindTexture(GL_TEXTURE_2D, s_uiPrevHoloTex);
				glColor4f(al, al, al, al);
				glBegin(GL_QUADS);
					glTexCoord2f(0.0f, 1.0f); glVertex3f(tl.x, tl.y, tl.z);
					glTexCoord2f(1.0f, 1.0f); glVertex3f(tr.x, tr.y, tr.z);
					glTexCoord2f(1.0f, 0.0f); glVertex3f(br.x, br.y, br.z);
					glTexCoord2f(0.0f, 0.0f); glVertex3f(bl.x, bl.y, bl.z);
				glEnd();
				glDepthMask(GL_TRUE);
				glPopMatrix();
			}
		}
	}

	// Flush all FBO commands to GPU queue before unbinding
	glFlush();

	// Restore GL matrices & attributes
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();

	glMatrixMode(GL_PROJECTION);
	glPopMatrix();

	pglBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)lastDrawFBO);
	pglBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)lastReadFBO);

	if (pglBindBuffer && lastElemBuf != 0)
	{
		pglBindBuffer(GL_ELEMENT_ARRAY_BUFFER, (GLuint)lastElemBuf);
	}
	if (pglBindBuffer && lastArrayBuf != 0)
	{
		pglBindBuffer(GL_ARRAY_BUFFER, (GLuint)lastArrayBuf);
	}
	if (pglActiveTexture && lastActiveTex != GL_TEXTURE0)
	{
		pglActiveTexture((GLenum)lastActiveTex);
	}
	if (pglUseProgram && lastProg != 0)
	{
		pglUseProgram((GLuint)lastProg);
	}

	glPopClientAttrib();
	glPopAttrib();

	return g_uiFBOTexture;
}
