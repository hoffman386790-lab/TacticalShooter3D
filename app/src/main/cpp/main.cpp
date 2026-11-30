#include <jni.h>
#include <android/native_window_jni.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <cmath>
#include <cstdlib>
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
static float g_playerX = 0.0f, g_playerZ = 6.5f, g_yaw = 0.0f, g_pitch = 0.08f;
static bool g_inCover = false, g_firing = false, g_reloading = false, g_activeBoost = false;
static float g_reloadTimer = 0.0f, g_fireCooldown = 0.0f, g_recoil = 0.0f, g_muzzle = 0.0f;
static int g_ammo = 30, g_movePtr = -1, g_lookPtr = -1;
static float g_moveStartX = 0, g_moveStartY = 0, g_moveDX = 0, g_moveDY = 0;
static float g_lastLookX = 0, g_lastLookY = 0;

struct Bullet { float x, y, z, vx, vy, vz, life; };
struct Spark { float x, y, z, vx, vy, vz, life; };
struct Enemy { float x, z, hp, dir; };
static std::vector<Bullet> g_bullets;
static std::vector<Spark> g_sparks;
static std::vector<Enemy> g_enemies = {{-4.5f, -5.0f, 100.0f, 1.0f}, {4.5f, -7.0f, 100.0f, -1.0f}, {0.0f, -12.0f, 120.0f, 1.0f}};

static void spawnSparks(float x, float y, float z, int count) {
    for (int i = 0; i < count; i++) {
        float vx = ((rand() % 100) / 50.0f - 1.0f) * 6.5f;
        float vy = ((rand() % 100) / 100.0f) * 5.5f + 1.5f;
        float vz = ((rand() % 100) / 50.0f - 1.0f) * 6.5f;
        g_sparks.push_back({x, y, z, vx, vy, vz, 0.35f});
    }
}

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
        EGL_DEPTH_SIZE, 24, EGL_SAMPLE_BUFFERS, 1, EGL_SAMPLES, 4, EGL_NONE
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
    GLint uCamPos = glGetUniformLocation(prog, "uCamPos");
    GLint uTime = glGetUniformLocation(prog, "uTime");
    GLint uMuzzleGlow = glGetUniformLocation(prog, "uMuzzleGlow");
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
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glClearColor(0.08f, 0.10f, 0.13f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        float fwdX = -sinf(g_yaw), fwdZ = -cosf(g_yaw);
        float rightX = cosf(g_yaw), rightZ = -sinf(g_yaw);
        float speed = g_inCover ? 2.8f : 6.4f;
        float nextX = g_playerX + (fwdX * (-g_moveDY) + rightX * g_moveDX) * speed * dt;
        float nextZ = g_playerZ + (fwdZ * (-g_moveDY) + rightZ * g_moveDX) * speed * dt;

        // Colision fisica con bordes de arena y muro central de cobertura
        if (nextX > -18.0f && nextX < 18.0f) g_playerX = nextX;
        if (nextZ > -18.0f && nextZ < 18.0f) {
            bool hitWall = (fabsf(g_playerX) < 2.6f && fabsf(nextZ - 2.0f) < 0.75f);
            if (!hitWall) g_playerZ = nextZ;
        }

        if (g_reloading) {
            g_reloadTimer += dt;
            if (g_reloadTimer >= 1.5f) { g_reloading = false; g_activeBoost = false; g_ammo = 30; }
        }

        g_recoil = fmaxf(0.0f, g_recoil - dt * 5.0f);
        g_muzzle = fmaxf(0.0f, g_muzzle - dt * 14.0f);
        if (g_fireCooldown > 0) g_fireCooldown -= dt;

        if (g_firing && !g_reloading && g_ammo > 0 && g_fireCooldown <= 0) {
            g_fireCooldown = g_activeBoost ? 0.08f : 0.11f;
            g_ammo--;
            g_recoil = 1.0f;
            g_muzzle = 1.0f;
            float h = g_inCover ? 1.15f : 1.45f;
            g_bullets.push_back({g_playerX + rightX*0.38f + fwdX*0.7f, h, g_playerZ + rightZ*0.38f + fwdZ*0.7f,
                                 fwdX*55.0f, -sinf(g_pitch)*55.0f, fwdZ*55.0f, 1.0f});
            if (g_ammo == 0) { g_reloading = true; g_reloadTimer = 0.0f; }
        }

        // Camara al hombro con sacudida dinamica al disparar
        float shake = g_recoil * 0.04f;
        float camDist = g_firing ? 2.15f : 3.25f;
        float camHeight = g_inCover ? 1.30f : 1.78f;
        Vec3 camEye{
            g_playerX - fwdX * camDist + rightX * 0.68f + shake,
            camHeight + sinf(g_pitch) * 1.5f + shake,
            g_playerZ - fwdZ * camDist + rightZ * 0.68f
        };
        Vec3 camTarget{
            g_playerX + fwdX * 7.0f + rightX * 0.45f,
            camHeight - 0.15f - sinf(g_pitch) * 3.2f,
            g_playerZ + fwdZ * 7.0f + rightZ * 0.45f
        };
        Mat4 proj = perspective(1.05f, (float)g_w / (float)g_h, 0.1f, 120.0f);
        Mat4 view = lookAt(camEye, camTarget, {0,1,0});
        Mat4 vp = multiply(proj, view);

        glUseProgram(prog);
        glBindVertexArray(vao);
        glUniform3f(uLightDir, 0.45f, 0.85f, 0.35f);
        glUniform3f(uCamPos, camEye.x, camEye.y, camEye.z);
        glUniform1f(uTime, elapsed);
        glUniform1f(uMuzzleGlow, g_muzzle);

        auto drawBox = [&](Mat4 model, float r, float g, float b, int matType) {
            Mat4 mvp = multiply(vp, model);
            glUniformMatrix4fv(uMVP, 1, GL_FALSE, mvp.m);
            glUniformMatrix4fv(uModel, 1, GL_FALSE, model.m);
            glUniform3f(uBaseColor, r, g, b);
            glUniform1i(uMat, matType);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        };

        // Suelo y muros de concreto procedural estilo Gears 3
        drawBox(multiply(translate(0, -0.25f, 0), scale(40.0f, 0.5f, 40.0f)), 0.24f, 0.25f, 0.28f, 0);
        drawBox(multiply(translate(0.0f, 0.55f, 2.0f), scale(4.8f, 1.1f, 0.65f)), 0.38f, 0.36f, 0.34f, 0);
        drawBox(multiply(translate(-5.5f, 0.55f, -3.0f), scale(4.2f, 1.1f, 0.65f)), 0.38f, 0.36f, 0.34f, 0);
        drawBox(multiply(translate(5.5f, 0.55f, -3.0f), scale(4.2f, 1.1f, 0.65f)), 0.38f, 0.36f, 0.34f, 0);
        drawBox(multiply(translate(0.0f, 1.3f, -11.0f), scale(7.0f, 2.6f, 1.0f)), 0.32f, 0.30f, 0.29f, 0);

        // Soldado articulado estilo Gears (casco con visor, hombreras blindadas y piernas animadas)
        float bodyH = g_inCover ? 1.05f : 1.78f;
        float moving = sqrtf(g_moveDX*g_moveDX + g_moveDY*g_moveDY);
        float swing = (moving > 0.05f && !g_inCover) ? sinf(elapsed * 11.0f) * 0.28f : 0.0f;
        Mat4 pRoot = multiply(translate(g_playerX, 0.0f, g_playerZ), rotateY(g_yaw));
        float legH = g_inCover ? 0.38f : 0.72f;
        float torsoY = legH + (g_inCover ? 0.32f : 0.44f);
        // Piernas animadas al caminar/correr
        drawBox(multiply(pRoot, multiply(translate(-0.20f, legH*0.5f, swing), scale(0.24f, legH, 0.28f))), 0.14f, 0.18f, 0.24f, 0);
        drawBox(multiply(pRoot, multiply(translate( 0.20f, legH*0.5f,-swing), scale(0.24f, legH, 0.28f))), 0.14f, 0.18f, 0.24f, 0);
        // Torso blindado con nucleo luminoso + hombreras pesadas
        drawBox(multiply(pRoot, multiply(translate(0.0f, torsoY, 0.0f), scale(0.68f, g_inCover ? 0.55f : 0.76f, 0.42f))), 0.18f, 0.26f, 0.36f, 1);
        drawBox(multiply(pRoot, multiply(translate(-0.46f, torsoY + 0.16f, 0.0f), scale(0.26f, 0.30f, 0.44f))), 0.22f, 0.30f, 0.40f, 0);
        drawBox(multiply(pRoot, multiply(translate( 0.46f, torsoY + 0.16f, 0.0f), scale(0.26f, 0.30f, 0.44f))), 0.22f, 0.30f, 0.40f, 0);
        // Casco tactico y visor brillante
        float headY = torsoY + (g_inCover ? 0.42f : 0.56f);
        drawBox(multiply(pRoot, multiply(translate(0.0f, headY, 0.0f), scale(0.36f, 0.36f, 0.38f))), 0.16f, 0.22f, 0.30f, 0);
        drawBox(multiply(pRoot, multiply(translate(0.0f, headY + 0.02f, -0.195f), scale(0.28f, 0.11f, 0.04f))), 0.15f, 0.85f, 1.0f, 4);

        // Rifle con retroceso fisico y SKIN LIQUIDA ANIMADA (matType=2)
        float kick = g_recoil * 0.14f;
        Mat4 gunBase = multiply(translate(g_playerX + rightX*0.42f - fwdX*kick, bodyH*0.74f, g_playerZ + rightZ*0.42f - fwdZ*kick), rotateY(g_yaw));
        drawBox(multiply(gunBase, scale(0.15f, 0.23f, 0.98f)), 0.1f, 0.6f, 1.0f, 2);

        // Destello de canon al disparar
        if (g_muzzle > 0.1f) {
            Mat4 flashPos = multiply(translate(g_playerX + rightX*0.42f + fwdX*0.62f, bodyH*0.74f, g_playerZ + rightZ*0.42f + fwdZ*0.62f), rotateY(g_yaw));
            drawBox(multiply(flashPos, scale(0.28f*g_muzzle, 0.28f*g_muzzle, 0.35f)), 1.0f, 0.72f, 0.22f, 4);
        }

        // Enemigos patrullando con barra de vida flotante
        for (auto& e : g_enemies) {
            if (e.hp <= 0.0f) continue;
            e.x += e.dir * 2.2f * dt;
            if (e.x > 7.5f || e.x < -7.5f) e.dir = -e.dir;
            drawBox(multiply(translate(e.x, 0.9f, e.z), scale(0.82f, 1.8f, 0.5f)), 0.42f, 0.14f, 0.14f, 1);
            drawBox(multiply(translate(e.x, 2.05f, e.z), scale((e.hp / 100.0f) * 0.9f, 0.10f, 0.08f)), 0.95f, 0.22f, 0.20f, 4);
        }

        // Balas, colision con muros/enemigos y generacion de chispas
        for (size_t i = 0; i < g_bullets.size(); ) {
            g_bullets[i].x += g_bullets[i].vx * dt;
            g_bullets[i].y += g_bullets[i].vy * dt;
            g_bullets[i].z += g_bullets[i].vz * dt;
            g_bullets[i].life -= dt;
            bool hit = false;

            if (g_bullets[i].y <= 0.0f || (fabsf(g_bullets[i].x) < 2.4f && fabsf(g_bullets[i].z - 2.0f) < 0.4f && g_bullets[i].y < 1.1f)) {
                spawnSparks(g_bullets[i].x, fmaxf(0.05f, g_bullets[i].y), g_bullets[i].z, 8);
                hit = true;
            }
            for (auto& e : g_enemies) {
                if (!hit && e.hp > 0.0f && fabsf(g_bullets[i].x - e.x) < 0.55f && fabsf(g_bullets[i].z - e.z) < 0.55f && g_bullets[i].y < 1.85f) {
