#include <metahook.h>
#include <cvardef.h>
#include <entity_state.h>
#include <cl_entity.h>
#include <com_model.h>
#include <studio.h>
#include <r_studioint.h>
#include <GL/gl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <algorithm>

#include "plugins.h"
#include "valorant_hud.h"
#include "valorant_holo.h"
#include "imgui/imgui.h"
#include "imgui/imgui_internal.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// GL constants not always declared in MinGW GL/gl.h (OpenGL 1.1)
#ifndef GL_TEXTURE0
#define GL_TEXTURE0                    0x84C0
#endif
#ifndef GL_ACTIVE_TEXTURE
#define GL_ACTIVE_TEXTURE              0x84E0
#endif
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE               0x812F
#endif
#ifndef GL_CURRENT_PROGRAM
#define GL_CURRENT_PROGRAM             0x8B8D
#endif
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER                 0x8D40
#endif
#ifndef GL_READ_FRAMEBUFFER
#define GL_READ_FRAMEBUFFER            0x8CA8
#endif
#ifndef GL_DRAW_FRAMEBUFFER
#define GL_DRAW_FRAMEBUFFER            0x8CA9
#endif
#ifndef GL_FRAMEBUFFER_BINDING
#define GL_FRAMEBUFFER_BINDING         0x8CA6
#endif
#ifndef GL_READ_FRAMEBUFFER_BINDING
#define GL_READ_FRAMEBUFFER_BINDING    0x8CAA
#endif
#ifndef GL_COLOR_ATTACHMENT0
#define GL_COLOR_ATTACHMENT0           0x8CE0
#endif
#ifndef GL_FRAMEBUFFER_COMPLETE
#define GL_FRAMEBUFFER_COMPLETE        0x8CD5
#endif
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER                0x8892
#endif
#ifndef GL_ELEMENT_ARRAY_BUFFER
#define GL_ELEMENT_ARRAY_BUFFER        0x8893
#endif
#ifndef GL_ARRAY_BUFFER_BINDING
#define GL_ARRAY_BUFFER_BINDING        0x8894
#endif
#ifndef GL_ELEMENT_ARRAY_BUFFER_BINDING
#define GL_ELEMENT_ARRAY_BUFFER_BINDING 0x8895
#endif

#ifndef GL_PIXEL_UNPACK_BUFFER
#define GL_PIXEL_UNPACK_BUFFER         0x88EC
#endif
#ifndef GL_PIXEL_UNPACK_BUFFER_BINDING
#define GL_PIXEL_UNPACK_BUFFER_BINDING 0x88EF
#endif
#ifndef GL_TEXTURE_BASE_LEVEL
#define GL_TEXTURE_BASE_LEVEL          0x813C
#endif
#ifndef GL_TEXTURE_MAX_LEVEL
#define GL_TEXTURE_MAX_LEVEL           0x813D
#endif
#ifndef GL_UNPACK_SWAP_BYTES
#define GL_UNPACK_SWAP_BYTES           0x0CF0
#endif
#ifndef GL_UNPACK_LSB_FIRST
#define GL_UNPACK_LSB_FIRST            0x0CF1
#endif

#define HOLO_TEX_W 640
#define HOLO_TEX_H 320

// CVars
cvar_t *vh_holo_enable      = NULL;
cvar_t *vh_holo_hide_bottom = NULL;
cvar_t *vh_holo_depth_test  = NULL;
cvar_t *vh_holo_follow_mode = NULL;
cvar_t *vh_holo_knife_mode  = NULL;
cvar_t *vh_holo_scale       = NULL;
cvar_t *vh_holo_alpha       = NULL;
cvar_t *vh_holo_offset_x    = NULL;
cvar_t *vh_holo_offset_y    = NULL;
cvar_t *vh_holo_offset_z    = NULL;
cvar_t *vh_holo_tilt_yaw    = NULL;
cvar_t *vh_holo_tilt_pitch  = NULL;
cvar_t *vh_holo_show_ammo   = NULL;
cvar_t *vh_holo_show_hp     = NULL;
cvar_t *vh_holo_show_armor  = NULL;
cvar_t *vh_holo_show_wasd   = NULL;
cvar_t *vh_holo_show_spd    = NULL;
cvar_t *vh_holo_low_alert   = NULL;

// GL extension function pointers
typedef void   (APIENTRY *PFN_glGenFramebuffers_t)(GLsizei n, GLuint* ids);
typedef void   (APIENTRY *PFN_glDeleteFramebuffers_t)(GLsizei n, const GLuint* ids);
typedef void   (APIENTRY *PFN_glBindFramebuffer_t)(GLenum target, GLuint fb);
typedef void   (APIENTRY *PFN_glFramebufferTexture2D_t)(GLenum target, GLenum attachment, GLenum textarget, GLuint tex, GLint level);
typedef GLenum (APIENTRY *PFN_glCheckFramebufferStatus_t)(GLenum target);
typedef void   (APIENTRY *PFN_glUseProgram_t)(GLuint program);
typedef void   (APIENTRY *PFN_glActiveTexture_t)(GLenum texture);
typedef void   (APIENTRY *PFN_glBlendFuncSeparate_t)(GLenum srcRGB, GLenum dstRGB, GLenum srcAlpha, GLenum dstAlpha);
typedef void   (APIENTRY *PFN_glBindBuffer_t)(GLenum target, GLuint buffer);

static bool s_bGLProcsLoaded = false;
static PFN_glGenFramebuffers_t        pfnGenFramebuffers        = NULL;
static PFN_glDeleteFramebuffers_t     pfnDeleteFramebuffers     = NULL;
static PFN_glBindFramebuffer_t        pfnBindFramebuffer        = NULL;
static PFN_glFramebufferTexture2D_t   pfnFramebufferTexture2D   = NULL;
static PFN_glCheckFramebufferStatus_t pfnCheckFramebufferStatus = NULL;
static PFN_glUseProgram_t             pfnUseProgram             = NULL;
static PFN_glActiveTexture_t          pfnActiveTexture          = NULL;
static PFN_glBlendFuncSeparate_t      pfnBlendFuncSeparate      = NULL;
static PFN_glBindBuffer_t             pfnBindBuffer             = NULL;

static void EnsureHoloGLProcs(void)
{
	if (s_bGLProcsLoaded)
		return;
	s_bGLProcsLoaded = true;

	pfnGenFramebuffers = (PFN_glGenFramebuffers_t)wglGetProcAddress("glGenFramebuffers");
	if (!pfnGenFramebuffers) pfnGenFramebuffers = (PFN_glGenFramebuffers_t)wglGetProcAddress("glGenFramebuffersEXT");

	pfnDeleteFramebuffers = (PFN_glDeleteFramebuffers_t)wglGetProcAddress("glDeleteFramebuffers");
	if (!pfnDeleteFramebuffers) pfnDeleteFramebuffers = (PFN_glDeleteFramebuffers_t)wglGetProcAddress("glDeleteFramebuffersEXT");

	pfnBindFramebuffer = (PFN_glBindFramebuffer_t)wglGetProcAddress("glBindFramebuffer");
	if (!pfnBindFramebuffer) pfnBindFramebuffer = (PFN_glBindFramebuffer_t)wglGetProcAddress("glBindFramebufferEXT");

	pfnFramebufferTexture2D = (PFN_glFramebufferTexture2D_t)wglGetProcAddress("glFramebufferTexture2D");
	if (!pfnFramebufferTexture2D) pfnFramebufferTexture2D = (PFN_glFramebufferTexture2D_t)wglGetProcAddress("glFramebufferTexture2DEXT");

	pfnCheckFramebufferStatus = (PFN_glCheckFramebufferStatus_t)wglGetProcAddress("glCheckFramebufferStatus");
	if (!pfnCheckFramebufferStatus) pfnCheckFramebufferStatus = (PFN_glCheckFramebufferStatus_t)wglGetProcAddress("glCheckFramebufferStatusEXT");

	pfnUseProgram = (PFN_glUseProgram_t)wglGetProcAddress("glUseProgram");
	if (!pfnUseProgram) pfnUseProgram = (PFN_glUseProgram_t)wglGetProcAddress("glUseProgramObjectARB");

	pfnActiveTexture = (PFN_glActiveTexture_t)wglGetProcAddress("glActiveTexture");
	if (!pfnActiveTexture) pfnActiveTexture = (PFN_glActiveTexture_t)wglGetProcAddress("glActiveTextureARB");

	pfnBlendFuncSeparate = (PFN_glBlendFuncSeparate_t)wglGetProcAddress("glBlendFuncSeparate");
	if (!pfnBlendFuncSeparate) pfnBlendFuncSeparate = (PFN_glBlendFuncSeparate_t)wglGetProcAddress("glBlendFuncSeparateEXT");

	pfnBindBuffer = (PFN_glBindBuffer_t)wglGetProcAddress("glBindBuffer");
	if (!pfnBindBuffer) pfnBindBuffer = (PFN_glBindBuffer_t)wglGetProcAddress("glBindBufferARB");
}

// =========================================================================
// Pure-CPU GDI Antialiased + SDF Vector Rasterizer (Zero FBO / Zero Stale Pixels)
// =========================================================================
static HDC           s_hHoloDC          = NULL;
static HBITMAP       s_hHoloDIB         = NULL;
static HBITMAP       s_hHoloOldBmp      = NULL;
static unsigned int* s_pHoloDibBits     = NULL;
static HFONT         s_hHoloFontClip    = NULL;
static HFONT         s_hHoloFontReserve = NULL;
static HFONT         s_hHoloFontStat    = NULL;
static HFONT         s_hHoloFontLabel   = NULL;
static unsigned char s_HoloRGBA[HOLO_TEX_W * HOLO_TEX_H * 4];

static HFONT CreateHoloGdiFont(const char* faceName, int cellHeight, int weight)
{
	return CreateFontA(
		cellHeight, 0, 0, 0, weight,
		FALSE, FALSE, FALSE,
		ANSI_CHARSET,
		OUT_TT_ONLY_PRECIS,
		CLIP_DEFAULT_PRECIS,
		ANTIALIASED_QUALITY,
		DEFAULT_PITCH | FF_DONTCARE,
		faceName
	);
}

static void DestroyHoloRasterizer(void)
{
	if (s_hHoloFontClip)    { DeleteObject(s_hHoloFontClip);    s_hHoloFontClip    = NULL; }
	if (s_hHoloFontReserve) { DeleteObject(s_hHoloFontReserve); s_hHoloFontReserve = NULL; }
	if (s_hHoloFontStat)    { DeleteObject(s_hHoloFontStat);    s_hHoloFontStat    = NULL; }
	if (s_hHoloFontLabel)   { DeleteObject(s_hHoloFontLabel);   s_hHoloFontLabel   = NULL; }
	if (s_hHoloDC && s_hHoloOldBmp)
	{
		SelectObject(s_hHoloDC, s_hHoloOldBmp);
		s_hHoloOldBmp = NULL;
	}
	if (s_hHoloDIB) { DeleteObject(s_hHoloDIB); s_hHoloDIB = NULL; }
	if (s_hHoloDC)  { DeleteDC(s_hHoloDC);      s_hHoloDC  = NULL; }
	s_pHoloDibBits = NULL;
}

static bool EnsureHoloRasterizer(void)
{
	if (s_hHoloDC && s_hHoloDIB && s_pHoloDibBits &&
	    s_hHoloFontClip && s_hHoloFontReserve && s_hHoloFontStat && s_hHoloFontLabel)
	{
		return true;
	}

	DestroyHoloRasterizer();

	s_hHoloDC = CreateCompatibleDC(NULL);
	if (!s_hHoloDC)
		return false;

	BITMAPINFO bmi;
	memset(&bmi, 0, sizeof(bmi));
	bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth       = HOLO_TEX_W;
	bmi.bmiHeader.biHeight      = -HOLO_TEX_H; // Top-down rows (row 0 = top)
	bmi.bmiHeader.biPlanes      = 1;
	bmi.bmiHeader.biBitCount    = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	void* bits = NULL;
	s_hHoloDIB = CreateDIBSection(s_hHoloDC, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
	if (!s_hHoloDIB || !bits)
	{
		DestroyHoloRasterizer();
		return false;
	}
	s_pHoloDibBits = (unsigned int*)bits;
	s_hHoloOldBmp = (HBITMAP)SelectObject(s_hHoloDC, s_hHoloDIB);

	SetBkMode(s_hHoloDC, TRANSPARENT);
	SetTextColor(s_hHoloDC, RGB(255, 255, 255));
	SetTextAlign(s_hHoloDC, TA_LEFT | TA_TOP);

	// Positive lfHeight == exact cell height (ascent + descent), matching ImGui AddFontFromFileTTF
	s_hHoloFontClip    = CreateHoloGdiFont("Franklin Gothic Medium", 104, FW_NORMAL);
	s_hHoloFontReserve = CreateHoloGdiFont("Franklin Gothic Medium",  40, FW_NORMAL);
	s_hHoloFontStat    = CreateHoloGdiFont("Franklin Gothic Medium",  46, FW_NORMAL);
	s_hHoloFontLabel   = CreateHoloGdiFont("Segoe UI",                24, FW_BOLD);

	if (!s_hHoloFontClip)    s_hHoloFontClip    = CreateHoloGdiFont("Arial", 104, FW_BOLD);
	if (!s_hHoloFontReserve) s_hHoloFontReserve = CreateHoloGdiFont("Arial",  40, FW_BOLD);
	if (!s_hHoloFontStat)    s_hHoloFontStat    = CreateHoloGdiFont("Arial",  46, FW_BOLD);
	if (!s_hHoloFontLabel)   s_hHoloFontLabel   = CreateHoloGdiFont("Arial",  24, FW_BOLD);

	if (!s_hHoloFontClip || !s_hHoloFontReserve || !s_hHoloFontStat || !s_hHoloFontLabel)
	{
		DestroyHoloRasterizer();
		return false;
	}
	return true;
}

static inline void BlendPremulPixel(int x, int y, float sr, float sg, float sb, float sa)
{
	if ((unsigned)x >= HOLO_TEX_W || (unsigned)y >= HOLO_TEX_H || sa <= 0.0005f)
		return;
	if (sa > 1.0f) sa = 1.0f;
	unsigned char* d = &s_HoloRGBA[(y * HOLO_TEX_W + x) * 4];
	float inv = 1.0f - sa;
	float nr = sr * sa + (float)d[0] * inv;
	float ng = sg * sa + (float)d[1] * inv;
	float nb = sb * sa + (float)d[2] * inv;
	float na = sa * 255.0f + (float)d[3] * inv;
	d[0] = (unsigned char)(nr >= 255.0f ? 255 : (int)(nr + 0.5f));
	d[1] = (unsigned char)(ng >= 255.0f ? 255 : (int)(ng + 0.5f));
	d[2] = (unsigned char)(nb >= 255.0f ? 255 : (int)(nb + 0.5f));
	d[3] = (unsigned char)(na >= 255.0f ? 255 : (int)(na + 0.5f));
}

static void MeasureGdiText(HFONT hFont, const char* text, int& outW, int& outH)
{
	outW = 0;
	outH = 0;
	if (!s_hHoloDC || !hFont || !text || !text[0])
		return;
	HGDIOBJ old = SelectObject(s_hHoloDC, hFont);
	SIZE sz = { 0, 0 };
	GetTextExtentPoint32A(s_hHoloDC, text, (int)strlen(text), &sz);
	SelectObject(s_hHoloDC, old);
	outW = sz.cx;
	outH = sz.cy;
}

static void DrawShadowTextCPU(HFONT hFont, float fx, float fy, unsigned char r, unsigned char g, unsigned char b, unsigned char a, const char* text, float shadowA = 0.62f)
{
	if (!s_hHoloDC || !s_pHoloDibBits || !hFont || !text || !text[0])
		return;

	int len = (int)strlen(text);
	int ix = (int)floorf(fx + 0.5f);
	int iy = (int)floorf(fy + 0.5f);

	HGDIOBJ old = SelectObject(s_hHoloDC, hFont);
	SIZE sz = { 0, 0 };
	GetTextExtentPoint32A(s_hHoloDC, text, len, &sz);

	int padL = 8, padT = 8, padR = 24, padB = 12;
	int rx0 = ix - padL; if (rx0 < 0) rx0 = 0;
	int ry0 = iy - padT; if (ry0 < 0) ry0 = 0;
	int rx1 = ix + sz.cx + padR; if (rx1 > HOLO_TEX_W) rx1 = HOLO_TEX_W;
	int ry1 = iy + sz.cy + padB; if (ry1 > HOLO_TEX_H) ry1 = HOLO_TEX_H;

	if (rx1 <= rx0 || ry1 <= ry0)
	{
		SelectObject(s_hHoloDC, old);
		return;
	}

	for (int y = ry0; y < ry1; ++y)
		memset(s_pHoloDibBits + y * HOLO_TEX_W + rx0, 0, (size_t)(rx1 - rx0) * sizeof(unsigned int));

	SetBkMode(s_hHoloDC, TRANSPARENT);
	SetTextColor(s_hHoloDC, RGB(255, 255, 255));
	TextOutA(s_hHoloDC, ix, iy, text, len);
	GdiFlush();
	SelectObject(s_hHoloDC, old);

	float sr = (float)r, sg = (float)g, sb = (float)b;
	float fa = (float)a / 255.0f;
	float sh2 = shadowA;
	float sh1 = shadowA * (110.0f / 255.0f);

	// Shadow pass 1: (+2, +2)
	for (int y = ry0; y < ry1; ++y)
	{
		const unsigned int* row = s_pHoloDibBits + y * HOLO_TEX_W;
		for (int x = rx0; x < rx1; ++x)
		{
			unsigned int px = row[x];
			unsigned int cov = (px & 0xFFu);
			unsigned int cg = (px >> 8) & 0xFFu;
			unsigned int cb = (px >> 16) & 0xFFu;
			if (cg > cov) cov = cg;
			if (cb > cov) cov = cb;
			if (cov)
				BlendPremulPixel(x + 2, y + 2, 0.0f, 0.0f, 0.0f, ((float)cov / 255.0f) * sh2);
		}
	}

	// Shadow pass 2: (+1, +1)
	for (int y = ry0; y < ry1; ++y)
	{
		const unsigned int* row = s_pHoloDibBits + y * HOLO_TEX_W;
		for (int x = rx0; x < rx1; ++x)
		{
			unsigned int px = row[x];
			unsigned int cov = (px & 0xFFu);
			unsigned int cg = (px >> 8) & 0xFFu;
			unsigned int cb = (px >> 16) & 0xFFu;
			if (cg > cov) cov = cg;
			if (cb > cov) cov = cb;
			if (cov)
				BlendPremulPixel(x + 1, y + 1, 0.0f, 0.0f, 0.0f, ((float)cov / 255.0f) * sh1);
		}
	}

	// Foreground glyph pass: (0, 0)
	for (int y = ry0; y < ry1; ++y)
	{
		const unsigned int* row = s_pHoloDibBits + y * HOLO_TEX_W;
		for (int x = rx0; x < rx1; ++x)
		{
			unsigned int px = row[x];
			unsigned int cov = (px & 0xFFu);
			unsigned int cg = (px >> 8) & 0xFFu;
			unsigned int cb = (px >> 16) & 0xFFu;
			if (cg > cov) cov = cg;
			if (cb > cov) cov = cb;
			if (cov)
				BlendPremulPixel(x, y, sr, sg, sb, ((float)cov / 255.0f) * fa);
		}
	}
}

static void FillRectCPU(float x0, float y0, float x1, float y1, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	if (x1 <= x0 || y1 <= y0 || a == 0)
		return;
	int ix0 = (int)floorf(x0); if (ix0 < 0) ix0 = 0;
	int iy0 = (int)floorf(y0); if (iy0 < 0) iy0 = 0;
	int ix1 = (int)ceilf(x1);  if (ix1 > HOLO_TEX_W) ix1 = HOLO_TEX_W;
	int iy1 = (int)ceilf(y1);  if (iy1 > HOLO_TEX_H) iy1 = HOLO_TEX_H;
	float fa = (float)a / 255.0f;
	for (int y = iy0; y < iy1; ++y)
	{
		float cy = (float)y;
		float covY = ((cy + 1.0f < y1) ? (cy + 1.0f) : y1) - ((cy > y0) ? cy : y0);
		if (covY <= 0.0f) continue;
		for (int x = ix0; x < ix1; ++x)
		{
			float cx = (float)x;
			float covX = ((cx + 1.0f < x1) ? (cx + 1.0f) : x1) - ((cx > x0) ? cx : x0);
			if (covX > 0.0f)
				BlendPremulPixel(x, y, (float)r, (float)g, (float)b, covX * covY * fa);
		}
	}
}

static bool PointInConvexPoly(float px, float py, const float* xs, const float* ys, int n)
{
	bool hasPos = false, hasNeg = false;
	for (int i = 0; i < n; ++i)
	{
		int j = (i + 1) % n;
		float cross = (xs[j] - xs[i]) * (py - ys[i]) - (ys[j] - ys[i]) * (px - xs[i]);
		if (cross > 1e-5f) hasPos = true;
		else if (cross < -1e-5f) hasNeg = true;
		if (hasPos && hasNeg) return false;
	}
	return true;
}

static float DistToSegment(float px, float py, float x0, float y0, float x1, float y1)
{
	float dx = x1 - x0, dy = y1 - y0;
	float len2 = dx * dx + dy * dy;
	float t = (len2 > 1e-6f) ? ((px - x0) * dx + (py - y0) * dy) / len2 : 0.0f;
	if (t < 0.0f) t = 0.0f;
	if (t > 1.0f) t = 1.0f;
	float cx = x0 + t * dx, cy = y0 + t * dy;
	return sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy));
}

static void FillConvexPolyAA(const float* xs, const float* ys, int n, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	float minX = xs[0], maxX = xs[0], minY = ys[0], maxY = ys[0];
	for (int i = 1; i < n; ++i)
	{
		if (xs[i] < minX) minX = xs[i];
		if (xs[i] > maxX) maxX = xs[i];
		if (ys[i] < minY) minY = ys[i];
		if (ys[i] > maxY) maxY = ys[i];
	}
	int ix0 = (int)floorf(minX) - 1; if (ix0 < 0) ix0 = 0;
	int iy0 = (int)floorf(minY) - 1; if (iy0 < 0) iy0 = 0;
	int ix1 = (int)ceilf(maxX) + 1;  if (ix1 > HOLO_TEX_W) ix1 = HOLO_TEX_W;
	int iy1 = (int)ceilf(maxY) + 1;  if (iy1 > HOLO_TEX_H) iy1 = HOLO_TEX_H;
	float fa = (float)a / 255.0f;

	for (int y = iy0; y < iy1; ++y)
	{
		for (int x = ix0; x < ix1; ++x)
		{
			int hits = 0;
			for (int sy = 0; sy < 4; ++sy)
			{
				float py = (float)y + (sy + 0.5f) * 0.25f;
				for (int sx = 0; sx < 4; ++sx)
				{
					float px = (float)x + (sx + 0.5f) * 0.25f;
					if (PointInConvexPoly(px, py, xs, ys, n))
						hits++;
				}
			}
			if (hits > 0)
				BlendPremulPixel(x, y, (float)r, (float)g, (float)b, ((float)hits / 16.0f) * fa);
		}
	}
}

static void StrokeClosedPolyAA(const float* xs, const float* ys, int n, float thick, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	float minX = xs[0], maxX = xs[0], minY = ys[0], maxY = ys[0];
	for (int i = 1; i < n; ++i)
	{
		if (xs[i] < minX) minX = xs[i];
		if (xs[i] > maxX) maxX = xs[i];
		if (ys[i] < minY) minY = ys[i];
		if (ys[i] > maxY) maxY = ys[i];
	}
	float hw = thick * 0.5f;
	int ix0 = (int)floorf(minX - hw - 1.5f); if (ix0 < 0) ix0 = 0;
	int iy0 = (int)floorf(minY - hw - 1.5f); if (iy0 < 0) iy0 = 0;
	int ix1 = (int)ceilf(maxX + hw + 1.5f);  if (ix1 > HOLO_TEX_W) ix1 = HOLO_TEX_W;
	int iy1 = (int)ceilf(maxY + hw + 1.5f);  if (iy1 > HOLO_TEX_H) iy1 = HOLO_TEX_H;
	float fa = (float)a / 255.0f;

	for (int y = iy0; y < iy1; ++y)
	{
		float py = (float)y + 0.5f;
		for (int x = ix0; x < ix1; ++x)
		{
			float px = (float)x + 0.5f;
			float best = 1e9f;
			for (int i = 0; i < n; ++i)
			{
				int j = (i + 1) % n;
				float d = DistToSegment(px, py, xs[i], ys[i], xs[j], ys[j]);
				if (d < best) best = d;
			}
			float cov = hw + 0.5f - best;
			if (cov > 0.0f)
				BlendPremulPixel(x, y, (float)r, (float)g, (float)b, (cov > 1.0f ? 1.0f : cov) * fa);
		}
	}
}

// =========================================================================
// Texture state (no offscreen FBO needed!)
// =========================================================================
static GLuint s_uiHoloTex = 0;
static bool   s_bTexReady = false;

struct HoloDirtyKey
{
	int clip;
	int reserve;
	int hp;
	int armor;
	int speed;
	int moveKeys;
	int weaponId;
	int maskFlags;
	GLuint texId;
	bool valid;
};

static HoloDirtyKey s_LastKey = { 0 };

// =========================================================================
// 3x4 Row-major math helpers
// =========================================================================
struct Vec3
{
	float x, y, z;
};

static inline Vec3 V3(float x, float y, float z) { Vec3 v = { x, y, z }; return v; }
static inline Vec3 VAdd(Vec3 a, Vec3 b) { return V3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline Vec3 VSub(Vec3 a, Vec3 b) { return V3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline Vec3 VScale(Vec3 a, float s) { return V3(a.x * s, a.y * s, a.z * s); }
static inline float VDot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline Vec3 VCross(Vec3 a, Vec3 b)
{
	return V3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}
static inline float VLen(Vec3 a) { return sqrtf(VDot(a, a)); }
static inline Vec3 VNorm(Vec3 a)
{
	float l = VLen(a);
	return (l > 1e-6f) ? VScale(a, 1.0f / l) : V3(0, 0, 0);
}

static inline Vec3 RotateAroundAxis(Vec3 v, Vec3 axis, float rad)
{
	axis = VNorm(axis);
	float c = cosf(rad);
	float s = sinf(rad);
	return VAdd(VAdd(VScale(v, c), VScale(VCross(axis, v), s)), VScale(axis, VDot(axis, v) * (1.0f - c)));
}

static void Mat3x4_Mul(const float a[3][4], const float b[3][4], float out[3][4])
{
	float tmp[3][4];
	for (int i = 0; i < 3; ++i)
	{
		for (int j = 0; j < 3; ++j)
			tmp[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
		tmp[i][3] = a[i][0] * b[0][3] + a[i][1] * b[1][3] + a[i][2] * b[2][3] + a[i][3];
	}
	memcpy(out, tmp, sizeof(tmp));
}

static void GLMat4_To_3x4(const GLfloat m[16], float out[3][4])
{
	for (int i = 0; i < 3; ++i)
	{
		out[i][0] = m[0 * 4 + i];
		out[i][1] = m[1 * 4 + i];
		out[i][2] = m[2 * 4 + i];
		out[i][3] = m[3 * 4 + i];
	}
}

static bool Mat3x4_Inv(const float m[3][4], float out[3][4])
{
	float a00 = m[0][0], a01 = m[0][1], a02 = m[0][2];
	float a10 = m[1][0], a11 = m[1][1], a12 = m[1][2];
	float a20 = m[2][0], a21 = m[2][1], a22 = m[2][2];

	float c00 =  (a11 * a22 - a12 * a21);
	float c01 = -(a10 * a22 - a12 * a20);
	float c02 =  (a10 * a21 - a11 * a20);

	float det = a00 * c00 + a01 * c01 + a02 * c02;
	if (fabsf(det) < 1e-8f)
		return false;

	float invDet = 1.0f / det;
	float r[3][3];
	r[0][0] = c00 * invDet;
	r[0][1] = -(a01 * a22 - a02 * a21) * invDet;
	r[0][2] =  (a01 * a12 - a02 * a11) * invDet;
	r[1][0] = c01 * invDet;
	r[1][1] =  (a00 * a22 - a02 * a20) * invDet;
	r[1][2] = -(a00 * a12 - a02 * a10) * invDet;
	r[2][0] = c02 * invDet;
	r[2][1] = -(a00 * a21 - a01 * a20) * invDet;
	r[2][2] =  (a00 * a11 - a01 * a10) * invDet;

	for (int i = 0; i < 3; ++i)
	{
		out[i][0] = r[i][0];
		out[i][1] = r[i][1];
		out[i][2] = r[i][2];
		out[i][3] = -(r[i][0] * m[0][3] + r[i][1] * m[1][3] + r[i][2] * m[2][3]);
	}
	return true;
}

static inline Vec3 Mat3x4_MulPoint(const float m[3][4], Vec3 p)
{
	return V3(
		m[0][0] * p.x + m[0][1] * p.y + m[0][2] * p.z + m[0][3],
		m[1][0] * p.x + m[1][1] * p.y + m[1][2] * p.z + m[1][3],
		m[2][0] * p.x + m[2][1] * p.y + m[2][2] * p.z + m[2][3]
	);
}

static inline Vec3 Mat3x4_MulVec(const float m[3][4], Vec3 v)
{
	return V3(
		m[0][0] * v.x + m[0][1] * v.y + m[0][2] * v.z,
		m[1][0] * v.x + m[1][1] * v.y + m[1][2] * v.z,
		m[2][0] * v.x + m[2][1] * v.y + m[2][2] * v.z
	);
}

// =========================================================================
// Rig Classifier & Weapon-Body Anchor Picker
// =========================================================================
static void LowerCopy(const char* src, char* dst, size_t dstSize)
{
	if (!src || dstSize == 0)
	{
		if (dstSize > 0) dst[0] = '\0';
		return;
	}
	size_t i = 0;
	for (; i + 1 < dstSize && src[i]; ++i)
		dst[i] = (char)tolower((unsigned char)src[i]);
	dst[i] = '\0';
}

static bool IsKnifeModelOrWeapon(int weaponId, const char* mdlName)
{
	if (mdlName && mdlName[0])
	{
		char low[128];
		LowerCopy(mdlName, low, sizeof(low));
		return (strstr(low, "knife") != NULL || strstr(low, "katana") != NULL);
	}
	return (weaponId == 29);
}

static int GetSafeStudioHdrLen(const studiohdr_t* hdr)
{
	if (!hdr)
		return 0;
	// GoldSrc HL25 overwrites hdr->length in memory with a small integer (observed: 6, 26, 48, 104).
	// Use hdr->length only when it plausibly covers the header; otherwise fall back to the end of
	// bones/sequences/animations/vertinfo (max of texturedataindex, textureindex, bodypartindex).
	int minNeed = 244;
	if (hdr->seqindex > minNeed)  minNeed = hdr->seqindex;
	if (hdr->boneindex > minNeed) minNeed = hdr->boneindex;
	if (hdr->length > minNeed && hdr->length < 64 * 1024 * 1024)
		return hdr->length;

	int est = 0;
	if (hdr->texturedataindex > est) est = hdr->texturedataindex;
	if (hdr->textureindex > est)     est = hdr->textureindex;
	if (hdr->bodypartindex > est)    est = hdr->bodypartindex;
	if (est > minNeed && est < 64 * 1024 * 1024)
		return est;

	return 0;
}

static bool IsExcludedWeaponBodyBone(const char* lowName)
{
	static const char* const kSkip[] = {
		"hand", "arm", "elbow", "shoulder", "clavicle", "forearm", "upperarm", "wrist",
		"finger", "thumb", "index", "middle", "ring", "pinky", "twist", "sleeve",
		"mag", "clip", "slide", "bolt", "charging", "trigger", "hammer", "bullet",
		"shell", "charm", "muzzle", "ejector", "spine", "pelvis", "neck", "head",
		"bip01", "root", "skeleton", "wing", "gunbuddy", "battery"
	};
	for (size_t i = 0; i < sizeof(kSkip) / sizeof(kSkip[0]); ++i)
	{
		if (strstr(lowName, kSkip[i]) != NULL)
			return true;
	}
	return false;
}

static int PickWeaponBodyByVertexCount(const studiohdr_t* hdr)
{
	int hdrLen = GetSafeStudioHdrLen(hdr);
	if (!hdr || hdr->numbones <= 0 || hdr->numbones > 128 || hdr->numbodyparts <= 0 || hdrLen <= 244)
		return -1;

	const unsigned char* base = (const unsigned char*)hdr;
	const unsigned char* end = base + hdrLen;
	const mstudiobone_t* bones = (const mstudiobone_t*)(base + hdr->boneindex);
	const mstudiobodyparts_t* bps = (const mstudiobodyparts_t*)(base + hdr->bodypartindex);
	if ((const unsigned char*)(bones + hdr->numbones) > end)
		return -1;
	if ((const unsigned char*)(bps + hdr->numbodyparts) > end)
		return -1;

	int vertCounts[128];
	memset(vertCounts, 0, sizeof(vertCounts));

	for (int bp = 0; bp < hdr->numbodyparts; ++bp)
	{
		if (bps[bp].nummodels <= 0 || bps[bp].modelindex <= 0)
			continue;
		const mstudiomodel_t* mods = (const mstudiomodel_t*)(base + bps[bp].modelindex);
		if ((const unsigned char*)(mods + bps[bp].nummodels) > end)
			continue;
		for (int m = 0; m < bps[bp].nummodels; ++m)
		{
			int nv = mods[m].numverts;
			if (nv <= 0 || mods[m].vertinfoindex <= 0)
				continue;
			const unsigned char* vinfo = base + mods[m].vertinfoindex;
			if (vinfo + nv > end)
				continue;
			for (int k = 0; k < nv; ++k)
			{
				int b = vinfo[k];
				if (b >= 0 && b < hdr->numbones)
					vertCounts[b]++;
			}
		}
	}

	int bestBone = -1;
	int bestCount = 0;
	char name[64];
	for (int i = 0; i < hdr->numbones; ++i)
	{
		if (vertCounts[i] <= bestCount)
			continue;
		LowerCopy(bones[i].name, name, sizeof(name));
		if (IsExcludedWeaponBodyBone(name))
			continue;
		bestCount = vertCounts[i];
		bestBone = i;
	}
	return (bestCount >= 20) ? bestBone : -1;
}

static int FindExactBone(const studiohdr_t* hdr, const char* const* keys, size_t count)
{
	const mstudiobone_t* bones = (const mstudiobone_t*)((const unsigned char*)hdr + hdr->boneindex);
	char name[64];
	for (size_t k = 0; k < count; ++k)
	{
		for (int i = 0; i < hdr->numbones; ++i)
		{
			LowerCopy(bones[i].name, name, sizeof(name));
			if (strcmp(name, keys[k]) == 0)
				return i;
		}
	}
	return -1;
}

static int PickAnchorBone(const studiohdr_t* hdr, int weaponId, const char* mdlName, int knifeMode)
{
	if (!hdr || hdr->numbones <= 0 || hdr->numbones > 128)
		return 0;

	const mstudiobone_t* bones = (const mstudiobone_t*)((const unsigned char*)hdr + hdr->boneindex);
	char name[64];

	static const char* const kRHandKeys[] = {
		"v_weapon.bip01_r_hand", "r_hand", "bip01 r hand", "fvarm-bone r hand", "right hand", "bone_righthand"
	};
	static const char* const kLHandKeys[] = {
		"v_weapon.bip01_l_hand", "l_hand", "bip01 l hand", "fvarm-bone l hand", "left hand", "bone_lefthand"
	};
	static const char* const kKnifeKeys[] = {
		"v_weapon.knife", "root2", "masterweapon", "r_weaponmaster"
	};
	static const char* const kValKeys[] = {
		"root2", "masterweapon", "r_weaponmaster"
	};

	bool isKnife = IsKnifeModelOrWeapon(weaponId, mdlName);
	if (isKnife)
	{
		if (knifeMode == 1) // Right hand
		{
			int b = FindExactBone(hdr, kRHandKeys, sizeof(kRHandKeys) / sizeof(kRHandKeys[0]));
			if (b >= 0) return b;
		}
		else if (knifeMode == 2) // Left hand
		{
			int b = FindExactBone(hdr, kLHandKeys, sizeof(kLHandKeys) / sizeof(kLHandKeys[0]));
			if (b >= 0) return b;
		}
		// Mode 0 (Knife bone) or fallback
		int bk = FindExactBone(hdr, kKnifeKeys, sizeof(kKnifeKeys) / sizeof(kKnifeKeys[0]));
		if (bk >= 0) return bk;
		int bv = PickWeaponBodyByVertexCount(hdr);
		if (bv >= 0) return bv;
		int br = FindExactBone(hdr, kRHandKeys, sizeof(kRHandKeys) / sizeof(kRHandKeys[0]));
		return (br >= 0) ? br : 0;
	}

	// Non-knife Priority 1: CS:GO/CS2 v_weapon.*_parent (skip magazines, slides, bullets, charms)
	for (int i = 0; i < hdr->numbones; ++i)
	{
		LowerCopy(bones[i].name, name, sizeof(name));
		if (strncmp(name, "v_weapon.", 9) == 0 && strstr(name, "_parent") != NULL)
		{
			if (!strstr(name, "mag") && !strstr(name, "slide") && !strstr(name, "bullet") &&
			    !strstr(name, "shell") && !strstr(name, "charm") && !strstr(name, "clip"))
			{
				return i;
			}
		}
	}

	// Priority 2: Valorant / custom rig weapon body root (Root2, MasterWeapon, R_WeaponMaster)
	int bVal = FindExactBone(hdr, kValKeys, sizeof(kValKeys) / sizeof(kValKeys[0]));
	if (bVal >= 0) return bVal;

	// Priority 3: Classic CS 1.6 skins -> pick the REAL WEAPON BODY bone by vertex count
	// (hits Bone_AK47, Bone02, Bone03, BONE_SteyrTMP, Bone47, Bone52, Bone01, m3_dragon — NOT the bolt-racking hand!)
	int bBody = PickWeaponBodyByVertexCount(hdr);
	if (bBody >= 0) return bBody;

	// Priority 4: Fallback right hand
	int bRH = FindExactBone(hdr, kRHandKeys, sizeof(kRHandKeys) / sizeof(kRHandKeys[0]));
	if (bRH >= 0) return bRH;

	return 0;
}

static int FindIdleSequence(const studiohdr_t* hdr)
{
	int hdrLen = GetSafeStudioHdrLen(hdr);
	if (!hdr || hdr->numseq <= 0 || hdr->seqindex <= 0 || hdrLen <= 244)
		return 0;
	const unsigned char* base = (const unsigned char*)hdr;
	const unsigned char* end = base + hdrLen;
	const mstudioseqdesc_t* seqs = (const mstudioseqdesc_t*)(base + hdr->seqindex);
	if ((const unsigned char*)(seqs + hdr->numseq) > end)
		return 0;

	char lbl[64];
	for (int s = 0; s < hdr->numseq; ++s)
	{
		LowerCopy(seqs[s].label, lbl, sizeof(lbl));
		if (strcmp(lbl, "idle") == 0 || strcmp(lbl, "idle1") == 0)
			return s;
	}
	for (int s = 0; s < hdr->numseq; ++s)
	{
		LowerCopy(seqs[s].label, lbl, sizeof(lbl));
		if (strstr(lbl, "idle") != NULL && strstr(lbl, "unsil") == NULL)
			return s;
	}
	return 0;
}

static void StudioAngleQuaternion(const float angles[3], float q[4])
{
	float sy = sinf(angles[2] * 0.5f), cy = cosf(angles[2] * 0.5f);
	float sp = sinf(angles[1] * 0.5f), cp = cosf(angles[1] * 0.5f);
	float sr = sinf(angles[0] * 0.5f), cr = cosf(angles[0] * 0.5f);
	q[0] = sr * cp * cy - cr * sp * sy;
	q[1] = cr * sp * cy + sr * cp * sy;
	q[2] = cr * cp * sy - sr * sp * cy;
	q[3] = cr * cp * cy + sr * sp * sy;
}

static void StudioQuatSlerp(const float p[4], const float q[4], float t, float qt[4])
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
		if (fabsf(sinom) > 1e-6f)
		{
			sclp = sinf((1.0f - t) * omega) / sinom;
			sclq = sinf(t * omega) / sinom;
		}
		else { sclp = 1.0f - t; sclq = t; }
	}
	else { sclp = 1.0f - t; sclq = t; }

	qt[0] = sclp * p[0] + sclq * q1[0];
	qt[1] = sclp * p[1] + sclq * q1[1];
	qt[2] = sclp * p[2] + sclq * q1[2];
	qt[3] = sclp * p[3] + sclq * q1[3];
}

static void StudioQuatMatrix(const float q[4], const float pos[3], float out[3][4])
{
	float x = q[0], y = q[1], z = q[2], w = q[3];
	out[0][0] = 1.0f - 2.0f * (y * y + z * z);
	out[0][1] = 2.0f * (x * y - w * z);
	out[0][2] = 2.0f * (x * z + w * y);
	out[0][3] = pos[0];
	out[1][0] = 2.0f * (x * y + w * z);
	out[1][1] = 1.0f - 2.0f * (x * x + z * z);
	out[1][2] = 2.0f * (y * z - w * x);
	out[1][3] = pos[1];
	out[2][0] = 2.0f * (x * z - w * y);
	out[2][1] = 2.0f * (y * z + w * x);
	out[2][2] = 1.0f - 2.0f * (x * x + y * y);
	out[2][3] = pos[2];
}

static float StudioGetAnimVal(const unsigned char* base, int hdrLen, int panimOff, int dof, int frame, float baseVal, float scaleVal)
{
	if (panimOff <= 0 || panimOff + dof * 2 + 2 > hdrLen)
		return baseVal;
	unsigned short offset = *(const unsigned short*)(base + panimOff + dof * 2);
	if (offset == 0)
		return baseVal;
	int vOff = panimOff + (int)offset;
	int k = frame;
	for (int iter = 0; iter < 4096 && vOff >= 0 && vOff + 2 <= hdrLen; ++iter)
	{
		unsigned char valid = base[vOff + 0];
		unsigned char total = base[vOff + 1];
		if (total == 0)
			return baseVal;
		if (k < (int)total)
		{
			int sampleIdx = (k < (int)valid) ? (k + 1) : (int)valid;
			if (vOff + (sampleIdx + 1) * 2 > hdrLen)
				return baseVal;
			short sh = *(const short*)(base + vOff + sampleIdx * 2);
			return baseVal + (float)sh * scaleVal;
		}
		k -= (int)total;
		vOff += ((int)valid + 1) * 2;
	}
	return baseVal;
}

static bool StudioEvalSingleBone(const studiohdr_t* hdr, int seqIdx, float frame, int targetBone, float outMat[3][4])
{
	int hdrLen = GetSafeStudioHdrLen(hdr);
	if (!hdr || hdrLen <= 244 || hdr->numbones <= 0 || hdr->numbones > 128 || hdr->boneindex <= 0 ||
	    hdr->numseq <= 0 || hdr->seqindex <= 0 || seqIdx < 0 || seqIdx >= hdr->numseq ||
	    targetBone < 0 || targetBone >= hdr->numbones)
	{
		return false;
	}
	const unsigned char* base = (const unsigned char*)hdr;
	if (hdr->boneindex + hdr->numbones * (int)sizeof(mstudiobone_t) > hdrLen)
		return false;
	if (hdr->seqindex + hdr->numseq * (int)sizeof(mstudioseqdesc_t) > hdrLen)
		return false;

	const mstudioseqdesc_t* pseqs = (const mstudioseqdesc_t*)(base + hdr->seqindex);
	const mstudiobone_t* pbones = (const mstudiobone_t*)(base + hdr->boneindex);
	const mstudioseqdesc_t* pseq = &pseqs[seqIdx];
	int numframes = (pseq->numframes > 0) ? pseq->numframes : 1;
	int animIndex = pseq->animindex;

	if (frame < 0.0f || !isfinite(frame)) frame = 0.0f;
	int f0 = (int)frame;
	int f1 = f0 + 1;
	float frac = frame - (float)f0;
	if (numframes <= 1)
	{
		f0 = f1 = 0;
		frac = 0.0f;
	}
	else if (pseq->flags & 1) // STUDIO_LOOPING
	{
		f0 = f0 % numframes;
		f1 = f1 % numframes;
	}
	else
	{
		if (f0 >= numframes - 1) { f0 = f1 = numframes - 1; frac = 0.0f; }
		else if (f1 >= numframes) f1 = numframes - 1;
	}

	float world[128][3][4];
	for (int b = 0; b <= targetBone && b < hdr->numbones; ++b)
	{
		float pos0[3], rot0[3], pos1[3], rot1[3], pos[3];
		int panim = (animIndex > 0) ? (animIndex + b * (int)sizeof(mstudioanim_t)) : 0;
		for (int j = 0; j < 3; ++j)
		{
			pos0[j] = StudioGetAnimVal(base, hdrLen, panim, j,     f0, pbones[b].value[j],     pbones[b].scale[j]);
			rot0[j] = StudioGetAnimVal(base, hdrLen, panim, j + 3, f0, pbones[b].value[j + 3], pbones[b].scale[j + 3]);
			if (f0 != f1)
			{
				pos1[j] = StudioGetAnimVal(base, hdrLen, panim, j,     f1, pbones[b].value[j],     pbones[b].scale[j]);
				rot1[j] = StudioGetAnimVal(base, hdrLen, panim, j + 3, f1, pbones[b].value[j + 3], pbones[b].scale[j + 3]);
			}
			else
			{
				pos1[j] = pos0[j];
				rot1[j] = rot0[j];
			}
			pos[j] = pos0[j] * (1.0f - frac) + pos1[j] * frac;
		}
		float q0[4], q1[4], q[4];
		StudioAngleQuaternion(rot0, q0);
		if (f0 != f1)
		{
			StudioAngleQuaternion(rot1, q1);
			StudioQuatSlerp(q0, q1, frac, q);
		}
		else
		{
			memcpy(q, q0, sizeof(q));
		}
		float localM[3][4];
		StudioQuatMatrix(q, pos, localM);
		if (pbones[b].parent < 0 || pbones[b].parent >= b)
			memcpy(world[b], localM, sizeof(localM));
		else
			Mat3x4_Mul(world[pbones[b].parent], localM, world[b]);
	}

	memcpy(outMat, world[targetBone], sizeof(float[3][4]));
	return true;
}

static bool IsIdleSequence(const studiohdr_t* hdr, int seqIdx, int idleSeq)
{
	if (seqIdx == idleSeq)
		return true;
	if (!hdr || seqIdx < 0 || seqIdx >= hdr->numseq || hdr->seqindex <= 0)
		return false;
	const mstudioseqdesc_t* seqs = (const mstudioseqdesc_t*)((const unsigned char*)hdr + hdr->seqindex);
	char lbl[64];
	LowerCopy(seqs[seqIdx].label, lbl, sizeof(lbl));
	if (strstr(lbl, "idle") != NULL)
		return true;
	return false;
}

// =========================================================================
// Weapon Class Placement & Calibration Cache
// =========================================================================
static void GetWeaponBasePlacement(int weaponId, bool isKnife, bool isRightHand, float& outNdcX, float& outNdcY, float& outHalfFracW)
{
	float sign = isRightHand ? 1.0f : -1.0f;

	if (isKnife || weaponId == 4 || weaponId == 6 || weaponId == 9 || weaponId == 25 || weaponId == 29)
	{
		outNdcX = sign * 0.27f;
		outNdcY = -0.36f;
		outHalfFracW = 0.128f;
		return;
	}

	switch (weaponId)
	{
	// Pistols — sit slightly higher & closer to screen center
	case 1:  // P228
	case 10: // Elite
	case 11: // FiveSeven
	case 16: // USP
	case 17: // Glock18
	case 26: // Deagle
		outNdcX = sign * 0.29f;
		outNdcY = -0.35f;
		outHalfFracW = 0.138f;
		break;

	// Rifles, SMGs, Snipers, Shotguns, M249
	default:
		outNdcX = sign * 0.34f;
		outNdcY = -0.39f;
		outHalfFracW = 0.150f;
		break;
	}
}

static int GetWeaponMaxClip(int weaponId)
{
	switch (weaponId)
	{
	case 1:  return 13;  // P228
	case 3:  return 10;  // Scout
	case 5:  return 7;   // XM1014
	case 7:  return 30;  // MAC10
	case 8:  return 30;  // AUG
	case 10: return 30;  // Elite
	case 11: return 20;  // FiveSeven
	case 12: return 25;  // UMP45
	case 13: return 30;  // SG550
	case 14: return 35;  // Galil
	case 15: return 25;  // FAMAS
	case 16: return 12;  // USP
	case 17: return 20;  // Glock18
	case 18: return 10;  // AWP
	case 19: return 30;  // MP5
	case 20: return 100; // M249
	case 21: return 8;   // M3
	case 22: return 30;  // M4A1
	case 23: return 30;  // TMP
	case 24: return 20;  // G3SG1
	case 26: return 7;   // Deagle
	case 27: return 30;  // SG552
	case 28: return 30;  // AK47
	case 30: return 50;  // P90
	default: return 0;
	}
}

struct HoloModelCacheEntry
{
	bool valid;
	bool hasCalib;
	bool idleRefined;
	bool hasPrevViewBone;
	char modelName[128];
	int weaponId;
	bool isKnife;
	bool isRightHand;
	int aspectKey;
	int knifeModeKey;
	int anchorBone;
	int idleSeq;
	int settledIdleFrames;
	Vec3 prevViewBonePos;
	Vec3 prevViewBoneFwd;
	Vec3 localCenter;
	Vec3 localRight;
	Vec3 localUp;
	Vec3 localFwd;
	float baseHW;
	float baseHH;
	float scaleUnit;
};

#define MAX_HOLO_MODEL_CACHE 64
static HoloModelCacheEntry s_ModelCache[MAX_HOLO_MODEL_CACHE];
static int s_ModelCacheCount = 0;
static int s_ModelCacheNextSlot = 0;

struct HoloCapturedFrame
{
	bool valid;
	bool hasBone;
	bool isKnife;
	float captureTime;
	int cacheIdx;
	int weaponId;
	bool isRightHand;
	GLfloat projMat[16];
	GLfloat mvMat[16];
	GLdouble depthRange[2];
	GLint viewport[4];
	float boneMat[3][4];
};

static HoloCapturedFrame s_HoloFrame = { 0 };
static float s_flLastFrameMarker = -1000.0f;
static int s_iCaptureSeqCounter = 0;
static int s_iRenderedSeqCounter = -1;

// Smooth roll state for optional follow_mode == 1 (stabilized roll)
static Vec3 s_SmoothedUp = { 0.0f, 1.0f, 0.0f };
static bool s_bSmoothedUpInit = false;
static float s_flLastRenderTime = 0.0f;

static bool IsRightHandEnabled(void)
{
	static cvar_t* s_pRH = NULL;
	if (!s_pRH && gEngfuncs.pfnGetCvarPointer)
		s_pRH = gEngfuncs.pfnGetCvarPointer("cl_righthand");
	return (!s_pRH || s_pRH->value != 0.0f);
}

static int GetKnifeMode(void)
{
	if (!vh_holo_knife_mode)
		return 3;
	int m = (int)vh_holo_knife_mode->value;
	if (m < 0) m = 0;
	if (m > 3) m = 3;
	return m;
}

static bool IsPlayerThirdPerson(void)
{
	if (gExportfuncs.CL_IsThirdPerson)
		return (gExportfuncs.CL_IsThirdPerson() != 0);
	return false;
}

static bool IsSnowballActiveQuick(void)
{
	if (!g_HUDState.snowball.active)
		return false;
	float curTime = gEngfuncs.GetClientTime();
	return (curTime - g_HUDState.snowball.lastUpdateTime < 3.0f);
}

static bool IsHoloMasterAllowed(void)
{
	if (!vh_enable || vh_enable->value <= 0.0f)
		return false;
	if (!vh_holo_enable || vh_holo_enable->value <= 0.0f)
		return false;
	if (!g_HUDState.isAlive || g_HUDState.isSpectating)
		return false;
	if (ValorantEndScreen_IsActive() || ValorantMapVote_IsActive())
		return false;
	if (g_HUDState.fov > 0.0f && g_HUDState.fov < 85.0f)
		return false;
	if (IsPlayerThirdPerson())
		return false;
	if (IsSnowballActiveQuick())
		return false;
	return true;
}

static int FindOrCreateModelCache(const char* modelName, int weaponId, bool isKnife, bool isRightHand, int aspectKey, int knifeModeKey)
{
	for (int i = 0; i < s_ModelCacheCount; ++i)
	{
		if (s_ModelCache[i].valid &&
		    s_ModelCache[i].isRightHand == isRightHand &&
		    s_ModelCache[i].weaponId == weaponId &&
		    s_ModelCache[i].aspectKey == aspectKey &&
		    s_ModelCache[i].knifeModeKey == knifeModeKey &&
		    strcmp(s_ModelCache[i].modelName, modelName) == 0)
		{
			return i;
		}
	}

	int slot;
	if (s_ModelCacheCount < MAX_HOLO_MODEL_CACHE)
	{
		slot = s_ModelCacheCount++;
	}
	else
	{
		slot = s_ModelCacheNextSlot;
		s_ModelCacheNextSlot = (s_ModelCacheNextSlot + 1) % MAX_HOLO_MODEL_CACHE;
	}

	memset(&s_ModelCache[slot], 0, sizeof(s_ModelCache[slot]));
	strncpy(s_ModelCache[slot].modelName, modelName, sizeof(s_ModelCache[slot].modelName) - 1);
	s_ModelCache[slot].weaponId = weaponId;
	s_ModelCache[slot].isKnife = isKnife;
	s_ModelCache[slot].isRightHand = isRightHand;
	s_ModelCache[slot].aspectKey = aspectKey;
	s_ModelCache[slot].knifeModeKey = knifeModeKey;
	s_ModelCache[slot].anchorBone = -1;
	s_ModelCache[slot].idleSeq = -1;
	s_ModelCache[slot].valid = true;
	return slot;
}

static bool CalibrateFromPose(
	HoloModelCacheEntry& entry,
	int anchorBone,
	const float boneWorldMat[3][4],
	const GLfloat mvMat[16],
	const GLfloat projMat[16],
	bool markRefined)
{
	float mv3x4[3][4], bvIdle[3][4];
	GLMat4_To_3x4(mvMat, mv3x4);
	Mat3x4_Mul(mv3x4, boneWorldMat, bvIdle);

	float dBone = -bvIdle[2][3];
	if (dBone < 2.0f || dBone > 600.0f || !isfinite(dBone))
		return false;

	float dTarget = dBone * 0.88f;
	if (dTarget < 3.0f) dTarget = 3.0f;
	if (dTarget > 300.0f) dTarget = 300.0f;

	float ndcX = 0.34f, ndcY = -0.39f, halfFracW = 0.150f;
	GetWeaponBasePlacement(entry.weaponId, entry.isKnife, entry.isRightHand, ndcX, ndcY, halfFracW);

	float px = projMat[0];
	float py = projMat[5];
	if (px < 0.05f || py < 0.05f)
		return false;

	Vec3 targetView = V3(
		ndcX * dTarget / px,
		ndcY * dTarget / py,
		-dTarget
	);

	float hw = halfFracW * dTarget / px;
	float hh = hw * ((float)HOLO_TEX_H / (float)HOLO_TEX_W);

	float invBVIdle[3][4];
	if (!Mat3x4_Inv(bvIdle, invBVIdle))
		return false;

	entry.anchorBone  = anchorBone;
	entry.localCenter = Mat3x4_MulPoint(invBVIdle, targetView);
	entry.localRight  = Mat3x4_MulVec(invBVIdle, V3(1.0f, 0.0f, 0.0f));
	entry.localUp     = Mat3x4_MulVec(invBVIdle, V3(0.0f, 1.0f, 0.0f));
	entry.localFwd    = Mat3x4_MulVec(invBVIdle, V3(0.0f, 0.0f, 1.0f));
	entry.baseHW      = hw;
	entry.baseHH      = hh;
	entry.scaleUnit   = hw * 0.14f;
	entry.hasCalib    = true;
	if (markRefined)
		entry.idleRefined = true;
	return true;
}

// =========================================================================
// Public Lifecycle & CVar Registration
// =========================================================================
void ValorantHolo_RegisterCVars(cvar_t* (*pfnReg)(const char*, const char*, int))
{
	if (!pfnReg)
		return;
	vh_holo_enable      = pfnReg("vh_holo_enable",      "1",    FCVAR_ARCHIVE);
	vh_holo_hide_bottom = pfnReg("vh_holo_hide_bottom", "1",    FCVAR_ARCHIVE);
	vh_holo_depth_test  = pfnReg("vh_holo_depth_test",  "1",    FCVAR_ARCHIVE);
	vh_holo_follow_mode = pfnReg("vh_holo_follow_mode", "0",    FCVAR_ARCHIVE);
	vh_holo_knife_mode  = pfnReg("vh_holo_knife_mode",  "3",    FCVAR_ARCHIVE);
	vh_holo_scale       = pfnReg("vh_holo_scale",       "1.0",  FCVAR_ARCHIVE);
	vh_holo_alpha       = pfnReg("vh_holo_alpha",       "0.96", FCVAR_ARCHIVE);
	vh_holo_offset_x    = pfnReg("vh_holo_offset_x",    "0.0",  FCVAR_ARCHIVE);
	vh_holo_offset_y    = pfnReg("vh_holo_offset_y",    "0.0",  FCVAR_ARCHIVE);
	vh_holo_offset_z    = pfnReg("vh_holo_offset_z",    "0.0",  FCVAR_ARCHIVE);
	vh_holo_tilt_yaw    = pfnReg("vh_holo_tilt_yaw",    "18.0", FCVAR_ARCHIVE);
	vh_holo_tilt_pitch  = pfnReg("vh_holo_tilt_pitch",  "-4.0", FCVAR_ARCHIVE);
	vh_holo_show_ammo   = pfnReg("vh_holo_show_ammo",   "1",    FCVAR_ARCHIVE);
	vh_holo_show_hp     = pfnReg("vh_holo_show_hp",     "1",    FCVAR_ARCHIVE);
	vh_holo_show_armor  = pfnReg("vh_holo_show_armor",  "1",    FCVAR_ARCHIVE);
	vh_holo_show_wasd   = pfnReg("vh_holo_show_wasd",   "1",    FCVAR_ARCHIVE);
	vh_holo_show_spd    = pfnReg("vh_holo_show_spd",    "1",    FCVAR_ARCHIVE);
	vh_holo_low_alert   = pfnReg("vh_holo_low_alert",   "1",    FCVAR_ARCHIVE);
}

static void DestroyHoloTexture(void)
{
	if (s_uiHoloTex)
	{
		glDeleteTextures(1, &s_uiHoloTex);
		s_uiHoloTex = 0;
	}
	s_bTexReady = false;
	memset(&s_LastKey, 0, sizeof(s_LastKey));
}

static bool EnsureHoloTexture(void)
{
	if (s_uiHoloTex)
		return true;

	EnsureHoloGLProcs();

	GLint prevActiveTex = GL_TEXTURE0, prevTex = 0, prevPBO = 0;
	GLint prevUnpackAlign = 4, prevUnpackRowLen = 0, prevUnpackSkipRows = 0, prevUnpackSkipPixels = 0;
	GLint prevSwap = 0, prevLsb = 0;
	glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
	if (pfnActiveTexture && prevActiveTex != GL_TEXTURE0)
		pfnActiveTexture(GL_TEXTURE0);
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
	if (pfnBindBuffer)
	{
		glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &prevPBO);
		if (prevPBO != 0) pfnBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
	}
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevUnpackAlign);
	glGetIntegerv(GL_UNPACK_ROW_LENGTH, &prevUnpackRowLen);
	glGetIntegerv(GL_UNPACK_SKIP_ROWS, &prevUnpackSkipRows);
	glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &prevUnpackSkipPixels);
	glGetIntegerv(GL_UNPACK_SWAP_BYTES, &prevSwap);
	glGetIntegerv(GL_UNPACK_LSB_FIRST, &prevLsb);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
	glPixelStorei(GL_UNPACK_SWAP_BYTES, 0);
	glPixelStorei(GL_UNPACK_LSB_FIRST, 0);

	memset(s_HoloRGBA, 0, sizeof(s_HoloRGBA));

	glGenTextures(1, &s_uiHoloTex);
	glBindTexture(GL_TEXTURE_2D, s_uiHoloTex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_BASE_LEVEL, 0);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, HOLO_TEX_W, HOLO_TEX_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, s_HoloRGBA);

	glPixelStorei(GL_UNPACK_ALIGNMENT, prevUnpackAlign);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, prevUnpackRowLen);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, prevUnpackSkipRows);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, prevUnpackSkipPixels);
	glPixelStorei(GL_UNPACK_SWAP_BYTES, prevSwap);
	glPixelStorei(GL_UNPACK_LSB_FIRST, prevLsb);
	if (pfnBindBuffer && prevPBO != 0)
		pfnBindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)prevPBO);
	glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);
	if (pfnActiveTexture && prevActiveTex != GL_TEXTURE0)
		pfnActiveTexture((GLenum)prevActiveTex);

	return (s_uiHoloTex != 0);
}

void ValorantHolo_Init(void)
{
	memset(&s_HoloFrame, 0, sizeof(s_HoloFrame));
	memset(s_ModelCache, 0, sizeof(s_ModelCache));
	s_ModelCacheCount = 0;
	s_ModelCacheNextSlot = 0;
	s_bSmoothedUpInit = false;
	memset(&s_LastKey, 0, sizeof(s_LastKey));
}

void ValorantHolo_VidInit(void)
{
	DestroyHoloTexture();
	DestroyHoloRasterizer();
	memset(&s_HoloFrame, 0, sizeof(s_HoloFrame));
	memset(s_ModelCache, 0, sizeof(s_ModelCache));
	s_ModelCacheCount = 0;
	s_ModelCacheNextSlot = 0;
	s_bSmoothedUpInit = false;
}

void ValorantHolo_Shutdown(void)
{
	DestroyHoloTexture();
	DestroyHoloRasterizer();
	memset(&s_HoloFrame, 0, sizeof(s_HoloFrame));
}

bool ValorantHolo_ShouldHideBottomHUD(void)
{
	if (!IsHoloMasterAllowed())
		return false;
	if (!vh_holo_hide_bottom || vh_holo_hide_bottom->value <= 0.0f)
		return false;
	if (!s_HoloFrame.valid || !s_bTexReady)
		return false;
	float curTime = gEngfuncs.GetClientTime();
	return (curTime - s_HoloFrame.captureTime < 0.25f);
}

// =========================================================================
// Studio Hook Capture (runs inside VH_Hook_StudioDrawPoints with live csldr matrices)
// =========================================================================
static float Mat3x4_Det(const float m[3][4])
{
	return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
	     - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
	     + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
}

static bool IsValidRigidMat3x4(const float m[3][4])
{
	for (int i = 0; i < 3; ++i)
	{
		float rowLen2 = 0.0f;
		for (int j = 0; j < 4; ++j)
		{
			if (!isfinite(m[i][j]))
				return false;
			if (j < 3)
				rowLen2 += m[i][j] * m[i][j];
		}
		if (rowLen2 < 0.25f || rowLen2 > 4.0f)
			return false;
	}
	float det = Mat3x4_Det(m);
	return (isfinite(det) && fabsf(det) >= 0.25f && fabsf(det) <= 4.0f);
}

void ValorantHolo_CaptureFromStudioDrawPoints(void* pStudioRenderer, struct engine_studio_api_s* pEngineStudio)
{
	if (!IsHoloMasterAllowed() || !pEngineStudio || !pEngineStudio->StudioGetBoneTransform)
		return;

	cl_entity_t* pViewModel = gEngfuncs.GetViewModel ? gEngfuncs.GetViewModel() : NULL;
	if (!pViewModel || !pViewModel->model)
		return;

	cl_entity_t* pCurEnt = pEngineStudio->GetCurrentEntity ? pEngineStudio->GetCurrentEntity() : NULL;
	if (!pCurEnt && pStudioRenderer && !IsBadReadPtr(pStudioRenderer, 0x48))
		pCurEnt = *(cl_entity_t**)((char*)pStudioRenderer + 0x30);

	if (pCurEnt != pViewModel)
		return;

	studiohdr_t* hdr = NULL;
	if (pStudioRenderer && !IsBadReadPtr(pStudioRenderer, 0x48))
		hdr = *(studiohdr_t**)((char*)pStudioRenderer + 0x44);
	if (!hdr && pEngineStudio->Mod_Extradata)
		hdr = (studiohdr_t*)pEngineStudio->Mod_Extradata(pViewModel->model);
	if (!hdr || IsBadReadPtr(hdr, sizeof(studiohdr_t)))
		return;
	if (hdr->numbones < 4 || hdr->numbones > 128)
		return;

	float curTime = gEngfuncs.GetClientTime();
	if (s_HoloFrame.valid && fabsf(curTime - s_flLastFrameMarker) < 0.0001f && s_iRenderedSeqCounter != s_iCaptureSeqCounter)
		return;

	GLfloat proj[16] = { 0 };
	GLfloat mv[16] = { 0 };
	glGetFloatv(GL_PROJECTION_MATRIX, proj);
	glGetFloatv(GL_MODELVIEW_MATRIX, mv);

	// Verify symmetric perspective projection (ignore ortho/2D passes)
	if (fabsf(proj[11] + 1.0f) > 0.05f || fabsf(proj[15]) > 0.05f || proj[0] < 0.05f || proj[5] < 0.05f)
		return;

	const char* mdlName = pViewModel->model->name;
	int wpnId = g_HUDState.weaponId;
	bool isKnife = IsKnifeModelOrWeapon(wpnId, mdlName);
	bool isRightHand = IsRightHandEnabled();
	float aspect = proj[5] / proj[0];
	int aspectKey = (int)(aspect * 100.0f + 0.5f);
	int knifeMode = isKnife ? GetKnifeMode() : 0;

	// Always save valid projection/viewport first so view-space static/pre-calibration fallback works immediately!
	int cacheIdx = FindOrCreateModelCache(mdlName, wpnId, isKnife, isRightHand, aspectKey, knifeMode);
	HoloModelCacheEntry& entry = s_ModelCache[cacheIdx];

	s_HoloFrame.valid = true;
	s_HoloFrame.hasBone = false;
	s_HoloFrame.isKnife = isKnife;
	s_HoloFrame.captureTime = curTime;
	s_HoloFrame.cacheIdx = cacheIdx;
	s_HoloFrame.weaponId = wpnId;
	s_HoloFrame.isRightHand = isRightHand;
	memcpy(s_HoloFrame.projMat, proj, sizeof(proj));
	memcpy(s_HoloFrame.mvMat, mv, sizeof(mv));
	glGetDoublev(GL_DEPTH_RANGE, s_HoloFrame.depthRange);
	glGetIntegerv(GL_VIEWPORT, s_HoloFrame.viewport);
	s_flLastFrameMarker = curTime;
	s_iCaptureSeqCounter++;

	// Knife Mode 3 = Static HUD-locked view-space (never flies off-screen during inspect!)
	if (isKnife && knifeMode == 3)
		return;

	float (*boneMat)[3][4] = (float (*)[3][4])pEngineStudio->StudioGetBoneTransform();
	if (!boneMat || IsBadReadPtr(boneMat, (size_t)hdr->numbones * sizeof(float[3][4])))
		return;

	if (entry.idleSeq < 0 || entry.idleSeq >= hdr->numseq)
		entry.idleSeq = FindIdleSequence(hdr);

	int anchorBone = (entry.anchorBone >= 0 && entry.anchorBone < hdr->numbones)
		? entry.anchorBone
		: PickAnchorBone(hdr, wpnId, mdlName, knifeMode);
	entry.anchorBone = anchorBone;

	int curSeq = pViewModel->curstate.sequence;
	bool isIdleNow = IsIdleSequence(hdr, curSeq, entry.idleSeq);
	bool notBlending = (pViewModel->latched.prevsequence == curSeq) ||
	                   (pViewModel->curstate.animtime > 0.0f && (curTime - pViewModel->curstate.animtime) >= 0.25f);

	// Track bone stability in view space so we never lock idleRefined onto a moving csldr inspect/draw pose
	float mv3x4[3][4], bvCur[3][4];
	GLMat4_To_3x4(mv, mv3x4);
	Mat3x4_Mul(mv3x4, boneMat[anchorBone], bvCur);
	Vec3 curViewPos = V3(bvCur[0][3], bvCur[1][3], bvCur[2][3]);
	Vec3 curViewFwd = VNorm(V3(bvCur[0][0], bvCur[1][0], bvCur[2][0]));
	bool boneStable = false;
	if (entry.hasPrevViewBone)
	{
		float posDelta = VLen(VSub(curViewPos, entry.prevViewBonePos));
		float fwdDot = VDot(curViewFwd, entry.prevViewBoneFwd);
		boneStable = (posDelta < 0.45f && fwdDot > 0.9985f);
	}
	entry.prevViewBonePos = curViewPos;
	entry.prevViewBoneFwd = curViewFwd;
	entry.hasPrevViewBone = true;

	// 1) Immediate Frame-1 bone calibration using the engine's live m_protationmatrix * animIdle(frame=0).
	//    Zero dependency on curstate.animtime, estFrame, prevsequence blending, draw/inspect/reload poses, or Mat3x4_Inv!
	if (!entry.hasCalib)
	{
		bool calibrated = false;
		float animIdle[3][4], exactIdleWorld[3][4];
		if (pEngineStudio->StudioGetRotationMatrix &&
		    StudioEvalSingleBone(hdr, entry.idleSeq, 0.0f, anchorBone, animIdle))
		{
			float (*rotMat)[4] = (float (*)[4])pEngineStudio->StudioGetRotationMatrix();
			if (rotMat && !IsBadReadPtr(rotMat, sizeof(float[3][4])) && IsValidRigidMat3x4(rotMat))
			{
				// GoldSrc cl_righthand 1 mirrors bone matrices across local Y (S = diag(1,-1,1),
				// boneMat = rotMat * S * anim), leaving rotMat and GL_MODELVIEW_MATRIX with det = +1.
				// Match the live bone matrix handedness directly so text and side are exact on Frame 1.
				if (Mat3x4_Det(boneMat[anchorBone]) * Mat3x4_Det(rotMat) < 0.0f)
				{
					for (int j = 0; j < 4; ++j)
						animIdle[1][j] = -animIdle[1][j];
				}
				Mat3x4_Mul(rotMat, animIdle, exactIdleWorld);
				calibrated = CalibrateFromPose(entry, anchorBone, exactIdleWorld, mv, proj, false);
			}
		}

		// Safe fallback only when genuinely in a calm non-blending idle pose (never lock a crooked draw/inspect/reload pose!)
		if (!calibrated && isIdleNow && notBlending)
		{
			calibrated = CalibrateFromPose(entry, anchorBone, boneMat[anchorBone], mv, proj, false);
		}
	}

	// 2) Refine once a genuinely calm, non-blending, non-inspecting idle pose settles for 3 consecutive frames
	if (!entry.idleRefined)
	{
		if (isIdleNow && notBlending && boneStable)
		{
			entry.settledIdleFrames++;
			if (entry.settledIdleFrames >= 3)
			{
				CalibrateFromPose(entry, anchorBone, boneMat[anchorBone], mv, proj, true);
			}
		}
		else
		{
			entry.settledIdleFrames = 0;
		}
	}

	if (entry.hasCalib)
	{
		memcpy(s_HoloFrame.boneMat, boneMat[anchorBone], sizeof(s_HoloFrame.boneMat));
		s_HoloFrame.hasBone = true;
	}
}

// =========================================================================
// Crisp Strict Esports UI Drawing into CPU 640x320 Premultiplied RGBA Buffer
// =========================================================================
static void DrawBulletIconCPU(float x, float y, float h, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	float w = h * 0.30f;
	float tipH = h * 0.34f;
	float cx = x + w * 0.5f;
	float bodyTop = y + tipH;
	float bot = y + h;

	float txs[3] = { cx, x + w, x };
	float tys[3] = { y, bodyTop, bodyTop };
	float sxs[3] = { cx + 1.5f, x + w + 1.5f, x + 1.5f };
	float sys[3] = { y + 1.5f, bodyTop + 1.5f, bodyTop + 1.5f };

	FillConvexPolyAA(sxs, sys, 3, 0, 0, 0, 145);
	FillRectCPU(x + 1.5f, bodyTop + 1.5f, x + w + 1.5f, bot + 1.5f, 0, 0, 0, 145);

	FillConvexPolyAA(txs, tys, 3, r, g, b, a);
	FillRectCPU(x, bodyTop, x + w, bot - 4.0f, r, g, b, a);
	FillRectCPU(x - 1.0f, bot - 2.5f, x + w + 1.0f, bot, r, g, b, a);
}

static void DrawCrossIconCPU(float cx, float cy, float halfArm, float thick, unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
	FillRectCPU(cx - thick + 1.5f, cy - halfArm + 1.5f, cx + thick + 1.5f, cy + halfArm + 1.5f, 0, 0, 0, 155);
	FillRectCPU(cx - halfArm + 1.5f, cy - thick + 1.5f, cx + halfArm + 1.5f, cy + thick + 1.5f, 0, 0, 0, 155);

	FillRectCPU(cx - thick, cy - halfArm, cx + thick, cy + halfArm, r, g, b, a);
	FillRectCPU(cx - halfArm, cy - thick, cx + halfArm, cy + thick, r, g, b, a);
}

static void DrawShieldIconCPU(float cx, float cy, float w, float h, unsigned char r, unsigned char g, unsigned char b, unsigned char a, bool filled)
{
	float hw = w * 0.5f;
	float top = cy - h * 0.5f;
	float mid = cy + h * 0.08f;
	float bot = cy + h * 0.5f;
	float xs[6] = { cx, cx + hw, cx + hw * 0.82f, cx, cx - hw * 0.82f, cx - hw };
	float ys[6] = { top, top + h * 0.16f, mid, bot, mid, top + h * 0.16f };
	float sxs[6], sys[6];
	for (int i = 0; i < 6; ++i) { sxs[i] = xs[i] + 1.5f; sys[i] = ys[i] + 1.5f; }

	if (filled)
	{
		FillConvexPolyAA(sxs, sys, 6, 0, 0, 0, 150);
		FillConvexPolyAA(xs, ys, 6, r, g, b, a);
	}
	else
	{
		StrokeClosedPolyAA(sxs, sys, 6, 2.6f, 0, 0, 0, 145);
		StrokeClosedPolyAA(xs, ys, 6, 2.4f, r, g, b, a);
	}
}

void ValorantHolo_UpdateTexture(float curTime)
{
	(void)curTime;
	if (!IsHoloMasterAllowed())
		return;

	if (!EnsureHoloRasterizer() || !EnsureHoloTexture())
		return;

	bool showAmmo  = (!vh_holo_show_ammo  || vh_holo_show_ammo->value  > 0.0f);
	bool showHP    = (!vh_holo_show_hp    || vh_holo_show_hp->value    > 0.0f);
	bool showArmor = (!vh_holo_show_armor || vh_holo_show_armor->value > 0.0f);
	bool showWASD  = (!vh_holo_show_wasd  || vh_holo_show_wasd->value  > 0.0f);
	bool showSPD   = (!vh_holo_show_spd   || vh_holo_show_spd->value   > 0.0f);
	bool lowAlert  = (!vh_holo_low_alert  || vh_holo_low_alert->value  > 0.0f);

	int maskFlags = (showAmmo ? 1 : 0) | (showHP ? 2 : 0) | (showArmor ? 4 : 0) |
	                (showWASD ? 8 : 0) | (showSPD ? 16 : 0) | (lowAlert ? 32 : 0);

	int clip    = g_HUDState.clip;
	int reserve = g_HUDState.ammoReserve;
	int hp      = g_HUDState.health;
	if (hp < 0) hp = 0;
	int armor   = g_HUDState.armor;
	if (armor < 0) armor = 0;
	int spd     = (int)(g_HUDState.speed2D + 0.5f);
	int keys    = g_HUDState.moveKeys;
	int wpnId   = g_HUDState.weaponId;

	if (s_bTexReady && s_LastKey.valid &&
	    s_LastKey.clip == clip &&
	    s_LastKey.reserve == reserve &&
	    s_LastKey.hp == hp &&
	    s_LastKey.armor == armor &&
	    s_LastKey.speed == spd &&
	    s_LastKey.moveKeys == keys &&
	    s_LastKey.weaponId == wpnId &&
	    s_LastKey.maskFlags == maskFlags &&
	    s_LastKey.texId == s_uiHoloTex)
	{
		return;
	}

	s_LastKey.clip = clip;
	s_LastKey.reserve = reserve;
	s_LastKey.hp = hp;
	s_LastKey.armor = armor;
	s_LastKey.speed = spd;
	s_LastKey.moveKeys = keys;
	s_LastKey.weaponId = wpnId;
	s_LastKey.maskFlags = maskFlags;
	s_LastKey.texId = s_uiHoloTex;
	s_LastKey.valid = true;

	// Guaranteed clean transparent buffer in RAM (zero FBO clear hazards!)
	memset(s_HoloRGBA, 0, sizeof(s_HoloRGBA));

	const float szRsv   = 40.0f;
	const float szStat  = 46.0f;
	const float leftColX  = 46.0f;
	const float rightColX = 286.0f;
	const float colBarW   = 196.0f;

	// 1) AMMO ROW
	if (showAmmo && clip >= 0)
	{
		int maxClip = GetWeaponMaxClip(wpnId);
		bool isLowClip = lowAlert && (clip == 0 || (maxClip > 0 && clip * 4 <= maxClip));

		char clipBuf[16];
		snprintf(clipBuf, sizeof(clipBuf), "%d", clip);
		int clipW = 0, clipH = 0;
		MeasureGdiText(s_hHoloFontClip, clipBuf, clipW, clipH);
		float clipX = leftColX + 12.0f;
		float clipY = 32.0f;
		if (isLowClip)
			DrawShadowTextCPU(s_hHoloFontClip, clipX, clipY, 255, 86, 76, 255, clipBuf, 0.65f);
		else
			DrawShadowTextCPU(s_hHoloFontClip, clipX, clipY, 252, 253, 255, 255, clipBuf, 0.65f);

		if (reserve >= 0)
		{
			char rsvBuf[24];
			snprintf(rsvBuf, sizeof(rsvBuf), "/ %d", reserve);
			float rsvX = rightColX + 4.0f;
			if (rsvX < clipX + (float)clipW + 22.0f)
				rsvX = clipX + (float)clipW + 22.0f;
			float rsvY = clipY + ((float)clipH - szRsv) * 0.56f;
			DrawShadowTextCPU(s_hHoloFontReserve, rsvX, rsvY, 215, 220, 228, 215, rsvBuf, 0.58f);

			int rsvW = 0, rsvH = 0;
			MeasureGdiText(s_hHoloFontReserve, rsvBuf, rsvW, rsvH);
			DrawBulletIconCPU(rsvX + (float)rsvW + 18.0f, rsvY + 6.0f, szRsv - 10.0f, 215, 220, 228, 215);
		}
	}

	// 2) HP ROW
	const float statY = 148.0f;
	if (showHP)
	{
		bool isLowHP = lowAlert && hp <= 30;
		char hpBuf[16];
		snprintf(hpBuf, sizeof(hpBuf), "%d", hp);
		if (isLowHP)
		{
			DrawCrossIconCPU(leftColX + 26.0f, statY + szStat * 0.50f, 11.0f, 3.6f, 255, 86, 76, 255);
			DrawShadowTextCPU(s_hHoloFontStat, leftColX + 52.0f, statY, 255, 86, 76, 255, hpBuf, 0.62f);
		}
		else
		{
			DrawCrossIconCPU(leftColX + 26.0f, statY + szStat * 0.50f, 11.0f, 3.6f, 236, 114, 108, 255);
			DrawShadowTextCPU(s_hHoloFontStat, leftColX + 52.0f, statY, 252, 253, 255, 255, hpBuf, 0.62f);
		}

		float frac = (float)hp / 100.0f;
		if (frac < 0.0f) frac = 0.0f;
		if (frac > 1.0f) frac = 1.0f;
		float barY = statY + szStat + 3.0f;
		FillRectCPU(leftColX + 12.0f, barY + 1.5f, leftColX + 12.0f + colBarW, barY + 4.5f, 0, 0, 0, 120);
		FillRectCPU(leftColX + 12.0f, barY, leftColX + 12.0f + colBarW, barY + 3.0f, 255, 255, 255, 48);
		if (frac > 0.001f)
		{
			if (isLowHP)
				FillRectCPU(leftColX + 12.0f, barY, leftColX + 12.0f + colBarW * frac, barY + 3.0f, 255, 86, 76, 255);
			else
				FillRectCPU(leftColX + 12.0f, barY, leftColX + 12.0f + colBarW * frac, barY + 3.0f, 252, 253, 255, 255);
		}
	}

	// 3) ARMOR ROW
	if (showArmor)
	{
		char armBuf[16];
		snprintf(armBuf, sizeof(armBuf), "%d", armor);
		if (armor > 0)
		{
			DrawShieldIconCPU(rightColX + 22.0f, statY + szStat * 0.50f, 24.0f, 26.0f, 252, 253, 255, 255, true);
			DrawShadowTextCPU(s_hHoloFontStat, rightColX + 48.0f, statY, 252, 253, 255, 255, armBuf, 0.60f);
		}
		else
		{
			DrawShieldIconCPU(rightColX + 22.0f, statY + szStat * 0.50f, 24.0f, 26.0f, 205, 210, 218, 138, false);
			DrawShadowTextCPU(s_hHoloFontStat, rightColX + 48.0f, statY, 205, 210, 218, 138, armBuf, 0.60f);
		}

		float frac = (float)armor / 100.0f;
		if (frac < 0.0f) frac = 0.0f;
		if (frac > 1.0f) frac = 1.0f;
		float barY = statY + szStat + 3.0f;
		float armBarW = 166.0f;
		FillRectCPU(rightColX + 4.0f, barY + 1.5f, rightColX + 4.0f + armBarW, barY + 4.5f, 0, 0, 0, 120);
		FillRectCPU(rightColX + 4.0f, barY, rightColX + 4.0f + armBarW, barY + 3.0f, 255, 255, 255, 48);
		if (frac > 0.001f)
			FillRectCPU(rightColX + 4.0f, barY, rightColX + 4.0f + armBarW * frac, barY + 3.0f, 252, 253, 255, 255);
	}

	// 4) WASD KEYSTROKE INDICATOR
	if (showWASD)
	{
		const float cx = leftColX + 12.0f + colBarW * 0.50f;
		const float rowWY = 212.0f;
		const float rowASDY = 248.0f;
		const float stepX = 40.0f;

		auto drawKey = [&](const char* lbl, float kx, float ky, bool on)
		{
			int kw = 0, kh = 0;
			MeasureGdiText(s_hHoloFontLabel, lbl, kw, kh);
			float tx = kx - (float)kw * 0.5f;
			if (on)
			{
				DrawShadowTextCPU(s_hHoloFontLabel, tx, ky, 248, 204, 62, 255, lbl, 0.68f);
				FillRectCPU(tx - 2.0f, ky + (float)kh + 1.0f, tx + (float)kw + 2.0f, ky + (float)kh + 3.0f, 248, 204, 62, 255);
			}
			else
			{
				DrawShadowTextCPU(s_hHoloFontLabel, tx, ky, 205, 210, 218, 138, lbl, 0.48f);
			}
		};

		drawKey("W", cx, rowWY, (keys & 1) != 0);
		drawKey("A", cx - stepX, rowASDY, (keys & 4) != 0);
		drawKey("S", cx,         rowASDY, (keys & 2) != 0);
		drawKey("D", cx + stepX, rowASDY, (keys & 8) != 0);
	}

	// 5) SPEED ROW
	if (showSPD)
	{
		char spdNum[16];
		snprintf(spdNum, sizeof(spdNum), "%d", spd);
		const float spdY = 214.0f;
		DrawShadowTextCPU(s_hHoloFontLabel, rightColX + 4.0f, spdY, 215, 220, 228, 215, "SPD", 0.55f);
		int lblW = 0, lblH = 0;
		MeasureGdiText(s_hHoloFontLabel, "SPD", lblW, lblH);
		DrawShadowTextCPU(s_hHoloFontLabel, rightColX + 4.0f + (float)lblW + 12.0f, spdY, 252, 253, 255, 255, spdNum, 0.62f);
	}

	// Clean atomic texture upload with full unpack & PBO guard
	EnsureHoloGLProcs();
	GLint prevActiveTex = GL_TEXTURE0, prevTex = 0, prevPBO = 0;
	GLint prevUnpackAlign = 4, prevUnpackRowLen = 0, prevUnpackSkipRows = 0, prevUnpackSkipPixels = 0;
	GLint prevSwap = 0, prevLsb = 0;
	glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
	if (pfnActiveTexture && prevActiveTex != GL_TEXTURE0)
		pfnActiveTexture(GL_TEXTURE0);
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);
	if (pfnBindBuffer)
	{
		glGetIntegerv(GL_PIXEL_UNPACK_BUFFER_BINDING, &prevPBO);
		if (prevPBO != 0) pfnBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
	}
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &prevUnpackAlign);
	glGetIntegerv(GL_UNPACK_ROW_LENGTH, &prevUnpackRowLen);
	glGetIntegerv(GL_UNPACK_SKIP_ROWS, &prevUnpackSkipRows);
	glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &prevUnpackSkipPixels);
	glGetIntegerv(GL_UNPACK_SWAP_BYTES, &prevSwap);
	glGetIntegerv(GL_UNPACK_LSB_FIRST, &prevLsb);

	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
	glPixelStorei(GL_UNPACK_SWAP_BYTES, 0);
	glPixelStorei(GL_UNPACK_LSB_FIRST, 0);

	glBindTexture(GL_TEXTURE_2D, s_uiHoloTex);
	glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, HOLO_TEX_W, HOLO_TEX_H, GL_RGBA, GL_UNSIGNED_BYTE, s_HoloRGBA);

	glPixelStorei(GL_UNPACK_ALIGNMENT, prevUnpackAlign);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, prevUnpackRowLen);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, prevUnpackSkipRows);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, prevUnpackSkipPixels);
	glPixelStorei(GL_UNPACK_SWAP_BYTES, prevSwap);
	glPixelStorei(GL_UNPACK_LSB_FIRST, prevLsb);
	if (pfnBindBuffer && prevPBO != 0)
		pfnBindBuffer(GL_PIXEL_UNPACK_BUFFER, (GLuint)prevPBO);
	glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);
	if (pfnActiveTexture && prevActiveTex != GL_TEXTURE0)
		pfnActiveTexture((GLenum)prevActiveTex);

	s_bTexReady = true;
}

// =========================================================================
// 3D Depth-Tested Quad Render (called by world_mod inside Hook_R_DrawViewModel)
// =========================================================================
extern "C" __declspec(dllexport) void ValorantHolo_Render3D(void)
{
	if (!s_bTexReady || !s_uiHoloTex || !s_HoloFrame.valid)
		return;
	if (!IsHoloMasterAllowed())
		return;
	if (s_HoloFrame.cacheIdx < 0 || s_HoloFrame.cacheIdx >= s_ModelCacheCount)
		return;

	float curTime = gEngfuncs.GetClientTime();
	if (curTime - s_HoloFrame.captureTime > 0.25f)
		return;

	const HoloModelCacheEntry& entry = s_ModelCache[s_HoloFrame.cacheIdx];
	if (!entry.valid)
		return;

	EnsureHoloGLProcs();

	bool useBoneFrame = s_HoloFrame.hasBone && entry.hasCalib &&
	                    !(s_HoloFrame.isKnife && GetKnifeMode() == 3);

	Vec3 center, right, up, fwd;
	float baseHW, baseHH, scaleUnit;

	if (useBoneFrame)
	{
		float mv3x4[3][4], bvLive[3][4];
		GLMat4_To_3x4(s_HoloFrame.mvMat, mv3x4);
		Mat3x4_Mul(mv3x4, s_HoloFrame.boneMat, bvLive);

		center = Mat3x4_MulPoint(bvLive, entry.localCenter);
		right  = VNorm(Mat3x4_MulVec(bvLive, entry.localRight));
		up     = VNorm(Mat3x4_MulVec(bvLive, entry.localUp));
		fwd    = VNorm(Mat3x4_MulVec(bvLive, entry.localFwd));

		if (VLen(right) < 0.1f || VLen(up) < 0.1f)
			useBoneFrame = false;
		else
		{
			fwd = VNorm(VCross(right, up));
			up  = VNorm(VCross(fwd, right));
			if (VLen(fwd) < 0.1f || VLen(up) < 0.1f)
				useBoneFrame = false;
		}
		baseHW = entry.baseHW;
		baseHH = entry.baseHH;
		scaleUnit = entry.scaleUnit;
	}

	if (useBoneFrame)
	{
		// Optional follow_mode == 1: gently damp extreme roll during reload flips; default 0 = rigid 1:1
		int followMode = vh_holo_follow_mode ? (int)vh_holo_follow_mode->value : 0;
		if (followMode == 1)
		{
			float dt = curTime - s_flLastRenderTime;
			if (dt < 0.0f || dt > 0.2f) dt = 0.016f;
			s_flLastRenderTime = curTime;
			Vec3 targetUp = VAdd(VScale(up, 0.35f), VScale(V3(0.0f, 1.0f, 0.0f), 0.65f));
			if (!s_bSmoothedUpInit)
			{
				s_SmoothedUp = VNorm(targetUp);
				s_bSmoothedUpInit = true;
			}
			else
			{
				float k = 1.0f - expf(-12.0f * dt);
				s_SmoothedUp = VNorm(VAdd(VScale(s_SmoothedUp, 1.0f - k), VScale(VNorm(targetUp), k)));
			}
			Vec3 rNew = VNorm(VCross(s_SmoothedUp, fwd));
			if (VLen(rNew) > 0.1f)
			{
				right = rNew;
				up = VNorm(VCross(fwd, right));
			}
		}
		else
		{
			s_bSmoothedUpInit = false;
			s_flLastRenderTime = curTime;
		}
	}
	else
	{
		// Static HUD-locked view-space fallback (for knife mode 3 OR first-draw frames before calm idle!)
		float px = s_HoloFrame.projMat[0];
		float py = s_HoloFrame.projMat[5];
		if (px < 0.05f || py < 0.05f)
			return;
		float dTarget = 22.0f;
		float ndcX = 0.34f, ndcY = -0.39f, halfFracW = 0.150f;
		GetWeaponBasePlacement(s_HoloFrame.weaponId, s_HoloFrame.isKnife, s_HoloFrame.isRightHand, ndcX, ndcY, halfFracW);

		center = V3(ndcX * dTarget / px, ndcY * dTarget / py, -dTarget);
		right  = V3(1.0f, 0.0f, 0.0f);
		up     = V3(0.0f, 1.0f, 0.0f);
		fwd    = V3(0.0f, 0.0f, 1.0f);
		baseHW = halfFracW * dTarget / px;
		baseHH = baseHW * ((float)HOLO_TEX_H / (float)HOLO_TEX_W);
		scaleUnit = baseHW * 0.14f;
		s_bSmoothedUpInit = false;
		s_flLastRenderTime = curTime;
	}

	float userScale = vh_holo_scale ? vh_holo_scale->value : 1.0f;
	if (userScale < 0.4f) userScale = 0.4f;
	if (userScale > 2.5f) userScale = 2.5f;

	float userAlpha = vh_holo_alpha ? vh_holo_alpha->value : 0.96f;
	if (userAlpha < 0.1f) userAlpha = 0.1f;
	if (userAlpha > 1.0f) userAlpha = 1.0f;

	float sign = s_HoloFrame.isRightHand ? 1.0f : -1.0f;
	float offX = (vh_holo_offset_x ? vh_holo_offset_x->value : 0.0f) * sign;
	float offY = (vh_holo_offset_y ? vh_holo_offset_y->value : 0.0f);
	float offZ = (vh_holo_offset_z ? vh_holo_offset_z->value : 0.0f);
	float tiltYawDeg   = (vh_holo_tilt_yaw   ? vh_holo_tilt_yaw->value   : 18.0f) * sign;
	float tiltPitchDeg = (vh_holo_tilt_pitch ? vh_holo_tilt_pitch->value : -4.0f);

	center = VAdd(center, VScale(right, offX * scaleUnit));
	center = VAdd(center, VScale(up,    offZ * scaleUnit));
	center = VAdd(center, VScale(fwd,   offY * scaleUnit));

	float yawRad = tiltYawDeg * (float)(M_PI / 180.0);
	float pitchRad = tiltPitchDeg * (float)(M_PI / 180.0);
	right = RotateAroundAxis(right, up, yawRad);
	fwd   = RotateAroundAxis(fwd,   up, yawRad);
	up    = RotateAroundAxis(up,    right, pitchRad);
	fwd   = RotateAroundAxis(fwd,   right, pitchRad);

	Vec3 uExt = VScale(right, baseHW * userScale);
	Vec3 vExt = VScale(up,    baseHH * userScale);

	Vec3 tl = VAdd(VSub(center, uExt), vExt);
	Vec3 tr = VAdd(VAdd(center, uExt), vExt);
	Vec3 br = VSub(VAdd(center, uExt), vExt);
	Vec3 bl = VSub(VSub(center, uExt), vExt);

	GLint prevProg = 0, prevActiveTex = GL_TEXTURE0, prevTex = 0, prevMatrixMode = GL_MODELVIEW;
	GLint prevArrayBuf = 0, prevElemBuf = 0;

	glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
	glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
	glGetIntegerv(GL_MATRIX_MODE, &prevMatrixMode);
	if (pfnBindBuffer)
	{
		glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &prevArrayBuf);
		glGetIntegerv(GL_ELEMENT_ARRAY_BUFFER_BINDING, &prevElemBuf);
	}

	// Include GL_VIEWPORT_BIT so glPopAttrib restores viewport & depth range directly
	// inside the driver without re-entering world_mod's Hook_glViewport.
	glPushAttrib(GL_ENABLE_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_TEXTURE_BIT | GL_POLYGON_BIT | GL_CURRENT_BIT | GL_VIEWPORT_BIT);

	if (pfnUseProgram && prevProg != 0)
		pfnUseProgram(0);
	if (pfnActiveTexture)
		pfnActiveTexture(GL_TEXTURE0);
	if (pfnBindBuffer)
	{
		pfnBindBuffer(GL_ARRAY_BUFFER, 0);
		pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
	}
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);

	// Keep the live viewport (never re-apply s_HoloFrame.viewport through Hook_glViewport,
	// which would double-scale scaled Scene FBO coordinates or apply a stale viewport on toggle).
	// Restore only the viewmodel depth range [0, 0.3] since GoldSrc resets it after R_DrawViewModel.
	glDepthRange(s_HoloFrame.depthRange[0], s_HoloFrame.depthRange[1]);

	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadMatrixf(s_HoloFrame.projMat);

	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_LIGHTING);
	glDisable(GL_FOG);
	glDisable(GL_CULL_FACE);
	glDisable(GL_ALPHA_TEST);
	glDisable(GL_SCISSOR_TEST);
	glEnable(GL_TEXTURE_2D);
	glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);

	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

	// Only depth-test when attached to a bone; static view-space knife HUD stays cleanly on top
	bool depthTest = useBoneFrame && (!vh_holo_depth_test || vh_holo_depth_test->value > 0.0f);
	if (depthTest)
	{
		glEnable(GL_DEPTH_TEST);
		glDepthFunc(GL_LEQUAL);
	}
	else
	{
		glDisable(GL_DEPTH_TEST);
	}
	glDepthMask(GL_FALSE);

	glBindTexture(GL_TEXTURE_2D, s_uiHoloTex);
	glColor4f(userAlpha, userAlpha, userAlpha, userAlpha);

	// s_HoloRGBA is top-down (row 0 = top -> OpenGL v = 0.0)
	glBegin(GL_QUADS);
		glTexCoord2f(0.0f, 0.0f); glVertex3f(tl.x, tl.y, tl.z);
		glTexCoord2f(1.0f, 0.0f); glVertex3f(tr.x, tr.y, tr.z);
		glTexCoord2f(1.0f, 1.0f); glVertex3f(br.x, br.y, br.z);
		glTexCoord2f(0.0f, 1.0f); glVertex3f(bl.x, bl.y, bl.z);
	glEnd();

	glBindTexture(GL_TEXTURE_2D, (GLuint)prevTex);
	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glPopAttrib();

	glMatrixMode(prevMatrixMode);
	if (pfnBindBuffer)
	{
		if (prevArrayBuf != 0) pfnBindBuffer(GL_ARRAY_BUFFER, (GLuint)prevArrayBuf);
		if (prevElemBuf != 0)  pfnBindBuffer(GL_ELEMENT_ARRAY_BUFFER, (GLuint)prevElemBuf);
	}
	if (pfnActiveTexture && prevActiveTex != GL_TEXTURE0)
		pfnActiveTexture((GLenum)prevActiveTex);
	if (pfnUseProgram && prevProg != 0)
		pfnUseProgram((GLuint)prevProg);

	s_iRenderedSeqCounter = s_iCaptureSeqCounter;
}
