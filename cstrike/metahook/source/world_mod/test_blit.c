#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>

typedef void (APIENTRY *PFNGLBLITFRAMEBUFFER)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);

int main() {
    WNDCLASSA wc = {0};
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = "TestGLBlit";
    RegisterClassA(&wc);

    HWND hWnd = CreateWindowA("TestGLBlit", "test", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, NULL, NULL, wc.hInstance, NULL);
    HDC hdc = GetDC(hWnd);

    PIXELFORMATDESCRIPTOR pfd = { sizeof(pfd), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32 };
    int pf = ChoosePixelFormat(hdc, &pfd);
    SetPixelFormat(hdc, pf, &pfd);
    HGLRC hrc = wglCreateContext(hdc);
    wglMakeCurrent(hdc, hrc);

    PFNGLBLITFRAMEBUFFER blit = (PFNGLBLITFRAMEBUFFER)wglGetProcAddress("glBlitFramebuffer");
    printf("glBlitFramebuffer pointer: %p\n", blit);

    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(hrc);
    ReleaseDC(hWnd, hdc);
    DestroyWindow(hWnd);
    return 0;
}
