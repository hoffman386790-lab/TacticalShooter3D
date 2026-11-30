#include <jni.h>
#include <android/native_window_jni.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cmath>
#include <vector>
#include <chrono>
#include <atomic>
#include <thread>
#include "shaders.h"

struct Vec3 { float x, y, z; };
struct Mat4 { float m[16]; };

static Mat4 identity() {
    Mat4 r{}; r.m[0]=r.m[5]=r.m[10]=r.m[15]=1.0f; return r;
}
static Mat4 multiply(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for(int c=0;c g_running{false};
static int g_w = 1280, g_h = 720;
static float g_playerX = 0.0f, g_playerZ = 6.0f, g_yaw = 0.0f, g_pitch = 0.12f;
static bool g_inCover = false, g_firing = false, g_reloading = false;
static float g_reloadTimer = 0.0f, g_fireCooldown = 0.0f;
static int g_ammo = 30, g_movePtr = -1, g_lookPtr = -1;
static float g_moveStartX = 0, g_moveStartY = 0, g_moveDX = 0, g_moveDY = 0;
static float g_lastLookX = 0, g_lastLookY = 0;
struct Bullet { float x, y, z, vx, vy, vz, life; };
static std::vector<Bullet> g_bullets;

static GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    return s;
}

static void renderLoop() {
    EGLDisplay disp = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    eglInitialize(disp, nullptr, nullptr);
    const EGLint attribs[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
        EGL_DEPTH_SIZE, 24, EGL_NONE
    };
    EGLConfig cfg; EGLint nCfg;
    eglChooseConfig(disp, attribs, &cfg, 1, &nCfg);
    const EGLint ctxAttribs[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    EGLContext ctx = eglCreateContext(disp, cfg, EGL_NO_CONTEXT, ctxAttribs);
    EGLSurface surf = eglCreateWindowSurface(disp, cfg, g_win, nullptr);
    eglMakeCurrent(disp, surf, surf, ctx);
    eglSwapInterval(disp, 0);

    GLuint vs = compileShader(GL_VERTEX_SHADER, VERTEX_SHADER_SRC);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, FRAGMENT_SHADER_SRC);
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs); glAttachShader(prog, fs);
    glLinkProgram(prog);

    const float cubeVerts[] = {
        -0.5f,-0.5f, 0.5f,  0, 0, 1,  0,0,  0.5f,-0.5f, 0.5f,  0, 0, 1,  1,0,  0.5f, 0.5f, 0.5f,  0, 0, 1,  1,1,
        -0.5f,-0.5f, 0.5f,  0, 0, 1,  0,0,  0.5f, 0.5f, 0.5f,  0, 0, 1,  1,1, -0.5f, 0.5f, 0.5f,  0, 0, 1,  0,1,
        -0.5f,-0.5f,-0.5f,  0, 0,-1,  1,0, -0.5f, 0.5f,-0.5f,  0, 0,-1,  1,1,  0.5f, 0.5f,-0.5f,  0, 0,-1,  0,1,
        -0.5f,-0.5f,-0.5f,  0, 0,-1,  1,0,  0.5f, 0.5f,-0.5f,  0, 0,-1,  0,1,  0.5f,-0.5f,-0.5f,  0, 0,-1,  0,0,
        -0.5f, 0.5f,-0.5f,  0, 1, 0,  0,1, -0.5f, 0.5f, 0.5f,  0, 1, 0,  0,0,  0.5f, 0.5f, 0.5f,  0, 1, 0,  1,0,
        -0.5f, 0.5f,-0.5f,  0, 1, 0,  0,1,  0.5f, 0.5f, 0.5f,  0, 1, 0,  1,0,  0.5f, 0.5f,-0.5f,  0, 1, 0,  1,1,
        -0.5f,-0.5f,-0.5f,  0,-1, 0,  0,0,  0.5f,-0.5f,-0.5f,  0,-1, 0,  1,0,  0.5f,-0.5f, 0.5f,  0,-1, 0,  1,1,
        -0.5f,-0.5f,-0.5f,  0,-1, 0,  0,0,  0.5f,-0.5f, 0.5f,  0,-1, 0,  1,1, -0.5f,-0.5f, 0.5f,  0,-1, 0,  0,1,
         0.5f,-0.5f,-0.5f,  1, 0, 0,  1,0,  0.5f, 0.5f,-0.5f,  1, 0, 0,  1,1,  0.5f, 0.5f, 0.5f,  1, 0, 0,  0,1,
         0.5f,-0.5f,-0.5f,  1, 0, 0,  1,0,  0.5f, 0.5f, 0.5f,  1, 0, 0,  0,1,  0.5f,-0.5f, 0.5f,  1, 0, 0,  0,0,
        -0.5f,-0.5f,-0.5f, -1, 0, 0,  0,0, -0.5f,-0.5f, 0.5f, -1, 0, 0,  1,0, -0.5f, 0.5f, 0.5f, -1, 0, 0,  1,1,
        -0.5f,-0.5f,-0.5f, -1, 0, 0,  0,0, -0.5f, 0.5f, 0.5f, -1, 0, 0,  1,1, -0.5f, 0.5f,-0.5f, -1, 0, 0,  0,1,
    };

    GLuint vao, vbo;
    glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo);
    glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(cubeVerts), cubeVerts, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)0); glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(3*sizeof(float))); glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(6*sizeof(float))); glEnableVertexAttribArray(2);

    GLint uMVP = glGetUniformLocation(prog, "uMVP");
    GLint uModel = glGetUniformLocation(prog, "uModel");
    GLint uBaseColor = glGetUniformLocation(prog, "uBaseColor");
    GLint uLightDir = glGetUniformLocation(prog, "uLightDir");
    GLint uTime = glGetUniformLocation(prog, "uTime");
    GLint uMat = glGetUniformLocation(prog, "uMaterialType");

    auto t0 = std::chrono::steady_clock::now();
    auto lastT = t0;

    while (g_running) {
        auto now = std::chrono::steady_clock::now();
        float dt = std::chrono::duration<float>(now - lastT).count();
        if (dt > 0.05f) dt = 0.05f;
        lastT = now;
        float elapsed = std::chrono::duration<float>(now - t0).count();

        glViewport(0, 0, g_w, g_h);
        glEnable(GL_DEPTH_TEST);
        glClearColor(0.09f, 0.11f, 0.14f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float fwdX = -sinf(g_yaw), fwdZ = -cosf(g_yaw);
        float rightX = cosf(g_yaw), rightZ = -sinf(g_yaw);
        float speed = g_inCover ? 2.5f : 6.0f;
        g_playerX += (fwdX * (-g_moveDY) + rightX * g_moveDX) * speed * dt;
        g_playerZ += (fwdZ * (-g_moveDY) + rightZ * g_moveDX) * speed * dt;

        if (g_reloading) {
            g_reloadTimer += dt;
            if (g_reloadTimer >= 1.5f) { g_reloading = false; g_ammo = 30; }
        }

        if (g_fireCooldown > 0) g_fireCooldown -= dt;
        if (g_firing && !g_reloading && g_ammo > 0 && g_fireCooldown <= 0) {
            g_fireCooldown = 0.11f;
            g_ammo--;
            float h = g_inCover ? 0.9f : 1.4f;
            g_bullets.push_back({g_playerX + rightX*0.35f, h, g_playerZ + rightZ*0.35f,
                                 fwdX*45.0f, -sinf(g_pitch)*45.0f, fwdZ*45.0f, 1.2f});
            if (g_ammo == 0) { g_reloading = true; g_reloadTimer = 0.0f; }
        }

        float camDist = g_firing ? 2.1f : 3.2f;
        float camHeight = g_inCover ? 1.25f : 1.75f;
        Vec3 camEye{
            g_playerX - fwdX * camDist + rightX * 0.65f,
            camHeight + sinf(g_pitch) * 1.5f,
            g_playerZ - fwdZ * camDist + rightZ * 0.65f
        };
        Vec3 camTarget{
            g_playerX + fwdX * 6.0f + rightX * 0.45f,
            camHeight - 0.2f - sinf(g_pitch) * 3.0f,
            g_playerZ + fwdZ * 6.0f + rightZ * 0.45f
        };
        Mat4 proj = perspective(1.05f, (float)g_w / (float)g_h, 0.1f, 120.0f);
        Mat4 view = lookAt(camEye, camTarget, {0,1,0});
        Mat4 vp = multiply(proj, view);

        glUseProgram(prog);
        glBindVertexArray(vao);
        glUniform3f(uLightDir, 0.4f, 0.85f, 0.35f);
        glUniform1f(uTime, elapsed);

        auto drawBox = [&](Mat4 model, float r, float g, float b, int matType) {
            Mat4 mvp = multiply(vp, model);
            glUniformMatrix4fv(uMVP, 1, GL_FALSE, mvp.m);
            glUniformMatrix4fv(uModel, 1, GL_FALSE, model.m);
            glUniform3f(uBaseColor, r, g, b);
            glUniform1i(uMat, matType);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        };

        drawBox(multiply(translate(0, -0.25f, 0), scale(40.0f, 0.5f, 40.0f)), 0.22f, 0.23f, 0.25f, 0);
        drawBox(multiply(translate(0.0f, 0.55f, 2.0f), scale(4.5f, 1.1f, 0.6f)), 0.35f, 0.34f, 0.32f, 0);
        drawBox(multiply(translate(-5.0f, 0.55f, -3.0f), scale(4.0f, 1.1f, 0.6f)), 0.35f, 0.34f, 0.32f, 0);
        drawBox(multiply(translate(5.0f, 0.55f, -3.0f), scale(4.0f, 1.1f, 0.6f)), 0.35f, 0.34f, 0.32f, 0);
        drawBox(multiply(translate(0.0f, 1.2f, -10.0f), scale(6.0f, 2.4f, 1.0f)), 0.30f, 0.28f, 0.27f, 0);

        float bodyH = g_inCover ? 1.05f : 1.75f;
        Mat4 pBase = multiply(translate(g_playerX, bodyH * 0.5f, g_playerZ), rotateY(g_yaw));
        drawBox(multiply(pBase, scale(0.75f, bodyH, 0.45f)), 0.18f, 0.24f, 0.32f, 1);

        Mat4 gunBase = multiply(translate(g_playerX + rightX*0.42f, bodyH*0.72f, g_playerZ + rightZ*0.42f), rotateY(g_yaw));
        drawBox(multiply(gunBase, scale(0.14f, 0.22f, 0.95f)), 0.1f, 0.6f, 1.0f, 2);

        for (size_t i = 0; i < g_bullets.size(); ) {
            g_bullets[i].x += g_bullets[i].vx * dt;
            g_bullets[i].y += g_bullets[i].vy * dt;
            g_bullets[i].z += g_bullets[i].vz * dt;
            g_bullets[i].life -= dt;
            if (g_bullets[i].life <= 0) {
                            g_bullets.erase(g_bullets.begin() + i);
            } else {
                drawBox(multiply(translate(g_bullets[i].x, g_bullets[i].y, g_bullets[i].z), scale(0.08f, 0.08f, 0.45f)),
                        1.0f, 0.85f, 0.2f, 3);
                i++;
            }
        }

        glDisable(GL_DEPTH_TEST);
        vp = identity();
        drawBox(scale(0.015f, 0.025f, 0.01f), 1.0f, 1.0f, 1.0f, 3);
        drawBox(multiply(translate(0.78f, -0.68f, 0.0f), scale(0.22f, 0.28f, 0.01f)), 0.9f, 0.25f, 0.2f, 3);
        drawBox(multiply(translate(0.78f, -0.25f, 0.0f), scale(0.18f, 0.20f, 0.01f)), 0.2f, 0.65f, 0.9f, 3);
        drawBox(multiply(translate(0.54f, -0.55f, 0.0f), scale(0.16f, 0.18f, 0.01f)), 0.95f, 0.75f, 0.15f, 3);
        if (g_reloading) {
            float progR = (g_reloadTimer / 1.5f) * 0.5f - 0.25f;
            drawBox(multiply(translate(0.0f, 0.35f, 0.0f), scale(0.5f, 0.04f, 0.01f)), 0.2f, 0.2f, 0.2f, 3);
            drawBox(multiply(translate(0.06f, 0.35f, 0.0f), scale(0.08f, 0.045f, 0.01f)), 1.0f, 1.0f, 1.0f, 3);
            drawBox(multiply(translate(progR, 0.35f, 0.0f), scale(0.015f, 0.06f, 0.01f)), 0.1f, 1.0f, 0.4f, 3);
        }

        eglSwapBuffers(disp, surf);
    }
    eglDestroySurface(disp, surf);
    eglDestroyContext(disp, ctx);
    eglTerminate(disp);
}

extern "C" {
JNIEXPORT void JNICALL Java_com_hoffman_tactical3d_MainActivity_nativeOnSurfaceCreated(JNIEnv* env, jclass, jobject surface) {
    g_win = ANativeWindow_fromSurface(env, surface);
    g_running = true;
    std::thread(renderLoop).detach();
}
JNIEXPORT void JNICALL Java_com_hoffman_tactical3d_MainActivity_nativeOnSurfaceChanged(JNIEnv*, jclass, jint w, jint h) {
    g_w = w; g_h = h;
}
JNIEXPORT void JNICALL Java_com_hoffman_tactical3d_MainActivity_nativeOnSurfaceDestroyed(JNIEnv*, jclass) {
    g_running = false;
    if (g_win) { ANativeWindow_release(g_win); g_win = nullptr; }
}
JNIEXPORT void JNICALL Java_com_hoffman_tactical3d_MainActivity_nativeOnTouch(JNIEnv*, jclass, jint action, jint id, jfloat x, jfloat y, jint w, jint h) {
    float nx = (x / (float)w) * 2.0f - 1.0f;
    float ny = 1.0f - (y / (float)h) * 2.0f;
    if (action == 0 || action == 5) {
        if (nx > 0.65f && ny < -0.50f) { g_firing = true; return; }
        if (nx > 0.65f && ny >= -0.40f && ny < -0.10f) { g_inCover = !g_inCover; return; }
        if (nx > 0.42f && nx <= 0.65f && ny < -0.42f) {
            if (g_reloading) {
                if (g_reloadTimer >= 0.75f && g_reloadTimer <= 1.05f) { g_reloading = false; g_ammo = 30; }
            } else if (g_ammo < 30) { g_reloading = true; g_reloadTimer = 0.0f; }
            return;
        }
        if (nx < 0.0f && g_movePtr == -1) {
            g_movePtr = id; g_moveStartX = x; g_moveStartY = y;
        } else if (nx >= 0.0f && g_lookPtr == -1) {
            g_lookPtr = id; g_lastLookX = x; g_lastLookY = y;
        }
    } else if (action == 2) {
        if (id == g_movePtr) {
            g_moveDX = fmaxf(-1.0f, fminf(1.0f, (x - g_moveStartX) / 140.0f));
            g_moveDY = fmaxf(-1.0f, fminf(1.0f, (y - g_moveStartY) / 140.0f));
        } else if (id == g_lookPtr) {
            g_yaw -= (x - g_lastLookX) * 0.0045f;
            g_pitch = fmaxf(-0.5f, fminf(0.6f, g_pitch + (y - g_lastLookY) * 0.0035f));
            g_lastLookX = x; g_lastLookY = y;
        }
    } else if (action == 1 || action == 6 || action == 3) {
        if (id == g_movePtr) { g_movePtr = -1; g_moveDX = 0; g_moveDY = 0; }
        if (id == g_lookPtr) { g_lookPtr = -1; }
        if (nx > 0.60f) g_firing = false;
    }
}
}
