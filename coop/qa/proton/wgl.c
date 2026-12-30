// Exercise the x86 DLL loader and the same WGL 3.3 core request as the client.
#include <windows.h>
#include <GL/gl.h>
#include <stdio.h>
#include <string.h>

typedef HGLRC (WINAPI *CreateContext)(HDC, HGLRC, const int *);
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s failed (Win32 %lu)\n", #x, GetLastError()); return 1; } } while (0)

int main(void) {
    CHECK(freopen("opengl.result", "w", stdout));
    CHECK(LoadLibraryA("SDL3.dll"));
    CHECK(LoadLibraryA("DLL\\GliGL3vf.dll"));
    puts("Client DLLs loaded");
    HWND window = CreateWindowA("STATIC", "WGL test", WS_POPUP, 0, 0, 128, 128,
                                NULL, NULL, GetModuleHandle(NULL), NULL);
    CHECK(window);
    HDC dc = GetDC(window);
    CHECK(dc);
    PIXELFORMATDESCRIPTOR fmt;
    memset(&fmt, 0, sizeof fmt);
    fmt.nSize = sizeof fmt;
    fmt.nVersion = 1;
    fmt.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    fmt.iPixelType = PFD_TYPE_RGBA;
    fmt.cColorBits = 32;
    fmt.cDepthBits = 24;
    int index = ChoosePixelFormat(dc, &fmt);
    CHECK(index && SetPixelFormat(dc, index, &fmt));
    HGLRC boot = wglCreateContext(dc);
    CHECK(boot && wglMakeCurrent(dc, boot));
    CreateContext create = (CreateContext)wglGetProcAddress("wglCreateContextAttribsARB");
    CHECK(create);
    const int attrs[] = {0x2091, 3, 0x2092, 3, 0x9126, 1, 0};
    HGLRC gl = create(dc, NULL, attrs);
    CHECK(gl && wglMakeCurrent(dc, gl));
    GLint major = 0, minor = 0;
    glGetIntegerv(0x821B, &major);
    glGetIntegerv(0x821C, &minor);
    printf("OpenGL %s via %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));
    CHECK(major > 3 || (major == 3 && minor >= 3));
    glClearColor(0, 1, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT);
    unsigned char pixel[4] = {0};
    glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    CHECK(glGetError() == GL_NO_ERROR && pixel[1] > 240 && pixel[0] < 15);
    CHECK(SwapBuffers(dc));
    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(gl);
    wglDeleteContext(boot);
    ReleaseDC(window, dc);
    DestroyWindow(window);
    puts("WGL_OK");
    return 0;
}
