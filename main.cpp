#include <mod/amlmod.h>
#include <android/log.h>
#include <android/imagedecoder.h>
#include <GLES2/gl2.h>
#include <EGL/egl.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <cstring>

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "0X-HUD", __VA_ARGS__)

MYMOD(net.0x.hud, 0X-HUD, 1.0, 0X)

static const char* TEX_DIR =
    "/storage/emulated/0/Android/data/com.rockstargames.gtasa/files/mods/0X-HUD/textures/";

static GLuint texFist=0, texPistol=0, texSmg=0, texShotgun=0,
              texRifle=0, texSniper=0, texMap=0, texWheel=0, texBars=0;
static GLuint prog=0;
static bool wheelOpen=false;
static int currentWeapon=0; // 0 fist,1 pistol,2 smg,3 shotgun,4 rifle,5 sniper

static GLuint LoadPNG(const char* name)
{
    char path[512];
    snprintf(path, sizeof(path), "%s%s", TEX_DIR, name);
    int fd = open(path, O_RDONLY);
    if(fd < 0){ LOG("Imeshindwa kufungua %s", path); return 0; }

    AImageDecoder* dec = nullptr;
    if(AImageDecoder_createFromFd(fd, &dec) != ANDROID_IMAGE_DECODER_SUCCESS){
        close(fd); LOG("Imeshindwa kusoma %s", name); return 0;
    }
    AImageDecoder_setAndroidBitmapFormat(dec, ANDROID_BITMAP_FORMAT_RGBA_8888);
    const AImageDecoderHeaderInfo* info = AImageDecoder_getHeaderInfo(dec);
    int w = AImageDecoderHeaderInfo_getWidth(info);
    int h = AImageDecoderHeaderInfo_getHeight(info);
    int stride = AImageDecoder_getMinimumStride(dec);

    unsigned char* pixels = new unsigned char[stride * h];
    AImageDecoder_decodeImage(dec, pixels, stride, stride * h);
    AImageDecoder_delete(dec);
    close(fd);

    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if(stride == w * 4){
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    } else {
        unsigned char* tight = new unsigned char[w * h * 4];
        for(int y = 0; y < h; y++)
            memcpy(tight + y * w * 4, pixels + y * stride, w * 4);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, tight);
        delete[] tight;
    }
    delete[] pixels;
    LOG("Imepakia %s (%dx%d)", name, w, h);
    return tex;
}

static GLuint CompileShader(GLenum type, const char* src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    return s;
}

static void InitGL()
{
    const char* vs =
        "attribute vec2 aPos; attribute vec2 aUV; varying vec2 vUV;"
        "void main(){ vUV=aUV; gl_Position=vec4(aPos,0.0,1.0); }";
    const char* fs =
        "precision mediump float; varying vec2 vUV; uniform sampler2D uTex;"
        "void main(){ gl_FragColor=texture2D(uTex,vUV); }";
    prog = glCreateProgram();
    glAttachShader(prog, CompileShader(GL_VERTEX_SHADER, vs));
    glAttachShader(prog, CompileShader(GL_FRAGMENT_SHADER, fs));
    glLinkProgram(prog);

    texFist    = LoadPNG("fist.png");
    texPistol  = LoadPNG("pistol.png");
    texSmg     = LoadPNG("smg.png");
    texShotgun = LoadPNG("shotgun.png");
    texRifle   = LoadPNG("rifle.png");
    texSniper  = LoadPNG("sniper.png");
    texMap     = LoadPNG("map_frame.png");
    texWheel   = LoadPNG("weapon_wheel.png");
    texBars    = LoadPNG("bars.png");
}

// x,y = kona ya chini kushoto, w,h = ukubwa, vyote kwa pixel za screen
static void DrawQuad(GLuint tex, float x, float y, float w, float h, int sw, int sh)
{
    if(!tex) return;
    float x0 = (x / sw) * 2.0f - 1.0f;
    float x1 = ((x + w) / sw) * 2.0f - 1.0f;
    float y0 = (y / sh) * 2.0f - 1.0f;
    float y1 = ((y + h) / sh) * 2.0f - 1.0f;
    float verts[] = {
        x0,y0, 0,1,   x1,y0, 1,1,   x0,y1, 0,0,
        x1,y0, 1,1,   x1,y1, 1,0,   x0,y1, 0,0
    };
    glUseProgram(prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
    GLint aPos = glGetAttribLocation(prog, "aPos");
    GLint aUV  = glGetAttribLocation(prog, "aUV");
    glEnableVertexAttribArray(aPos);
    glEnableVertexAttribArray(aUV);
    glVertexAttribPointer(aPos, 2, GL_FLOAT, GL_FALSE, 16, verts);
    glVertexAttribPointer(aUV,  2, GL_FLOAT, GL_FALSE, 16, verts + 2);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glDisableVertexAttribArray(aPos);
    glDisableVertexAttribArray(aUV);
}

static void DrawHUD(int sw, int sh)
{
    float u = sh / 720.0f; // kipimo cha kulinganisha screen
    DrawQuad(texMap,  30*u, 30*u, 220*u, 220*u, sw, sh);
    DrawQuad(texBars, 30*u, 260*u, 220*u, 40*u, sw, sh);

    GLuint icons[] = {texFist, texPistol, texSmg, texShotgun, texRifle, texSniper};
    DrawQuad(icons[currentWeapon], sw - 150*u, sh - 150*u, 120*u, 120*u, sw, sh);

    if(wheelOpen){
        float size = 420*u;
        DrawQuad(texWheel, (sw-size)/2, (sh-size)/2, size, size, sw, sh);
    }
}

typedef EGLBoolean (*SwapFn)(EGLDisplay, EGLSurface);
static SwapFn origSwap = nullptr;

static EGLBoolean HookSwap(EGLDisplay dpy, EGLSurface surf)
{
    static bool inited = false;
    EGLint sw = 0, sh = 0;
    eglQuerySurface(dpy, surf, EGL_WIDTH, &sw);
    eglQuerySurface(dpy, surf, EGL_HEIGHT, &sh);
    if(sw > 0 && sh > 0){
        if(!inited){ InitGL(); inited = true; }
        GLint vp[4]; glGetIntegerv(GL_VIEWPORT, vp);
        glViewport(0, 0, sw, sh);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_DEPTH_TEST);
        DrawHUD(sw, sh);
        glViewport(vp[0], vp[1], vp[2], vp[3]);
    }
    return origSwap(dpy, surf);
}

extern "C" void OnModLoad()
{
    LOG("0X-HUD loaded");
    void* addr = dlsym(RTLD_DEFAULT, "eglSwapBuffers");
    if(addr) aml->Hook(addr, (void*)HookSwap, (void**)&origSwap);
    else LOG("eglSwapBuffers haikupatikana");
}
