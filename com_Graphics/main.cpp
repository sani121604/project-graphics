#ifdef __APPLE__
#include <GLUT/glut.h>
#else
#include <GL/glut.h>
#endif
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>

const float PI = 3.14159265f;
const int   NSCENE = 6;
const float DUR[NSCENE] = {9, 12, 12, 12, 12, 10};
float START[NSCENE + 1];

const char* CHAPTER[NSCENE] = {
    "THE DIVE BEGINS", "THE CORAL KINGDOM", "INTO THE DEEP",
    "DANGER! SHARK!", "THE HIDDEN TREASURE", "VICTORY AT SUNRISE"};

const char* SUB[NSCENE][3] = {
    {"A calm sunrise over the ocean...", "Our diver checks the gear and jumps!", "Splash! A new world opens below."},
    {"Colourful fish welcome the visitor.", "Corals and seaweed dance in the current.", "An old sea turtle glides past."},
    {"Deeper... the light fades away.", "A giant whale sings in the dark.", "Something glows ahead... an anglerfish!"},
    {"A shark has spotted the diver!", "Swim! Swim faster!", "A narrow cave... the shark gives up."},
    {"A secret crystal cave.", "The ancient chest creaks open...", "A glowing pearl! But an octopus watches."},
    {"Up to the surface with the treasure.", "A dolphin celebrates the success!", "Fireworks light up the sky."}};

// ---------------------------------------------------------------- globals --
float film = 0.0f, T = 0.0f, speedMul = 1.0f;
bool  paused = false, hudOn = true, wantShot = false;
int   lastMs = 0, winW = 1000, winH = 700, shotCount = 0;
float mx = 50, my = 35;
bool  mouseDown = false;
float ringAge = 9, ringX = 0, ringY = 0;
float shake = 0;
float dvx = 0, dvy = 0;       // regulator position (bubble source)
bool  dvOn = false;
float msgTimer = 0;
char  msg[96] = "";

// -------------------------------------------------------------- utilities --
float lerpf(float a, float b, float t) { return a + (b - a) * t; }
float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
float sm(float x) { x = clamp01(x); return x * x * (3 - 2 * x); }
void  setC(float r, float g, float b, float a = 1.0f) { glColor4f(r, g, b, a); }

void ell(float x, float y, float rx, float ry) {
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x, y);
    for (int i = 0; i <= 36; i++) {
        float a = 2 * PI * i / 36;
        glVertex2f(x + cosf(a) * rx, y + sinf(a) * ry);
    }
    glEnd();
}
void ellLine(float x, float y, float rx, float ry) {
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 36; i++) {
        float a = 2 * PI * i / 36;
        glVertex2f(x + cosf(a) * rx, y + sinf(a) * ry);
    }
    glEnd();
}
void ln(float x1, float y1, float x2, float y2) {
    glBegin(GL_LINES); glVertex2f(x1, y1); glVertex2f(x2, y2); glEnd();
}
void tri(float x1, float y1, float x2, float y2, float x3, float y3) {
    glBegin(GL_TRIANGLES); glVertex2f(x1, y1); glVertex2f(x2, y2); glVertex2f(x3, y3); glEnd();
}
void quad(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4) {
    glBegin(GL_QUADS);
    glVertex2f(x1, y1); glVertex2f(x2, y2); glVertex2f(x3, y3); glVertex2f(x4, y4);
    glEnd();
}
// vertical gradient rectangle (full width) from y0 (bottom colour) to y1 (top colour)
void vgrad(float y0, float y1, float r0, float g0, float b0, float r1, float g1, float b1, float a = 1) {
    glBegin(GL_QUADS);
    glColor4f(r0, g0, b0, a); glVertex2f(0, y0); glVertex2f(100, y0);
    glColor4f(r1, g1, b1, a); glVertex2f(100, y1); glVertex2f(0, y1);
    glEnd();
}
// soft additive glow
void glow(float x, float y, float r, float cr, float cg, float cb, float a) {
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBegin(GL_TRIANGLE_FAN);
    glColor4f(cr, cg, cb, a); glVertex2f(x, y);
    glColor4f(cr, cg, cb, 0);
    for (int i = 0; i <= 30; i++) {
        float an = 2 * PI * i / 30;
        glVertex2f(x + cosf(an) * r, y + sinf(an) * r);
    }
    glEnd();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
// additive light beam
void beam(float ox, float oy, float ang, float len, float spread, float a) {
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBegin(GL_TRIANGLES);
    glColor4f(1.0f, 0.95f, 0.6f, a); glVertex2f(ox, oy);
    glColor4f(1.0f, 0.95f, 0.6f, 0.0f);
    glVertex2f(ox + cosf(ang - spread) * len, oy + sinf(ang - spread) * len);
    glVertex2f(ox + cosf(ang + spread) * len, oy + sinf(ang + spread) * len);
    glEnd();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
void textC(float x, float y, const char* s, void* font = GLUT_BITMAP_HELVETICA_18) {
    int w = glutBitmapLength(font, (const unsigned char*)s);
    glRasterPos2f(x - w * 100.0f / winW / 2.0f, y);
    for (int i = 0; s[i]; i++) glutBitmapCharacter(font, s[i]);
}
void textL(float x, float y, const char* s, void* font = GLUT_BITMAP_HELVETICA_12) {
    glRasterPos2f(x, y);
    for (int i = 0; s[i]; i++) glutBitmapCharacter(font, s[i]);
}
void strokeC(float x, float y, float sc, const char* s) {
    float w = 0;
    for (const char* p = s; *p; p++) w += glutStrokeWidth(GLUT_STROKE_ROMAN, *p);
    w *= sc;
    glPushMatrix();
    glTranslatef(x - w / 2, y, 0);
    glScalef(sc, sc, 1);
    for (const char* p = s; *p; p++) glutStrokeCharacter(GLUT_STROKE_ROMAN, *p);
    glPopMatrix();
}

// ---------------------------------------------------------------- bubbles --
struct Bub { float x, y, vy, r, life; bool on; };
Bub bubs[260];

void spawnBub(float x, float y, float r = 0) {
    for (int i = 0; i < 260; i++)
        if (!bubs[i].on) {
            bubs[i].on = true;
            bubs[i].x = x + (rand() % 100 - 50) / 100.0f;
            bubs[i].y = y;
            bubs[i].vy = 5 + rand() % 60 / 10.0f;
            bubs[i].r = r > 0 ? r : 0.25f + (rand() % 40) / 100.0f;
            bubs[i].life = 6;
            return;
        }
}
void drawBubs() {
    for (int i = 0; i < 260; i++) {
        if (!bubs[i].on) continue;
        float x = bubs[i].x + sinf(T * 3 + i) * 0.3f, y = bubs[i].y, r = bubs[i].r;
        setC(0.6f, 0.9f, 1.0f, 0.18f); ell(x, y, r, r);
        glLineWidth(1.5f); setC(0.8f, 0.96f, 1.0f, 0.85f); ellLine(x, y, r, r);
        setC(1, 1, 1, 0.9f); ell(x - r * 0.3f, y + r * 0.35f, r * 0.2f, r * 0.2f);
    }
    glLineWidth(1);
}

// ------------------------------------------------------------------- fish --
struct SF { float x, y, sp, sz, r, g, b, ph; };
SF school[32];

void fish(float x, float y, float sz, float r, float g, float b, float dir = 1) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(sz * dir, sz, 1);
    float w = sinf(T * 9 + x * 0.5f) * 0.6f;
    setC(r * 0.7f, g * 0.7f, b * 0.7f); tri(-1.8f, 0, -3.4f, 1.2f + w, -3.4f, -1.2f + w);
    setC(r, g, b); ell(0, 0, 2.2f, 1.25f);
    setC(1, 1, 1, 0.35f); ell(0.2f, -0.55f, 1.5f, 0.45f);
    setC(r * 0.7f, g * 0.7f, b * 0.7f); tri(-0.4f, 0.9f, 0.5f, 1.9f, 1.1f, 0.9f);
    setC(1, 1, 1); ell(1.35f, 0.35f, 0.25f, 0.25f);
    setC(0, 0, 0); ell(1.42f, 0.35f, 0.11f, 0.11f);
    glPopMatrix();
}
void drawSchool(float xoff, float speedMulS, int count, float yShift = 0, float dir = 1) {
    for (int i = 0; i < count; i++) {
        SF& f = school[i];
        float x = fmodf(f.x + xoff * f.sp * speedMulS, 130.0f);
        if (x < 0) x += 130;
        x -= 15;
        fish(x, f.y + yShift + sinf(T * 1.5f + f.ph) * 0.7f, f.sz, f.r, f.g, f.b, dir);
    }
}

// ------------------------------------------------------------ sea animals --
void whale(float x, float y, float sc, float tint) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(sc, sc, 1);
    setC(0.10f * tint, 0.26f * tint, 0.42f * tint);
    tri(-7, 0, -11, 3.0f + sinf(T * 1.5f), -10, -2.6f + sinf(T * 1.5f));
    ell(0, 0, 8, 3.6f);
    setC(0.55f * tint, 0.72f * tint, 0.78f * tint); ell(1, -1.5f, 5.5f, 1.7f);
    setC(0.07f * tint, 0.2f * tint, 0.34f * tint); tri(-1, 3, 1, 5.2f, 2.2f, 3);
    tri(1.5f, -2.2f, 3.5f, -4.8f + sinf(T * 2) * 0.4f, 4.5f, -2);
    setC(1, 1, 1); ell(5.3f, 1.0f, 0.4f, 0.4f);
    setC(0, 0, 0); ell(5.4f, 1.0f, 0.18f, 0.18f);
    glPopMatrix();
}
void shark(float x, float y, float sc, float dir, float open) {
    glPushMatrix();
    glTranslatef(x, y + sinf(T * 1.5f) * 0.5f, 0);
    glScalef(sc * dir, sc, 1);
    float w = sinf(T * 4) * 0.6f;
    setC(0.32f, 0.41f, 0.48f); tri(-5, 0, -7.2f, 2.9f + w, -7.2f, -2.8f + w);
    setC(0.38f, 0.49f, 0.57f); ell(0, 0, 5.2f, 2.1f);
    setC(0.8f, 0.85f, 0.85f); ell(1, -1.0f, 3.7f, 0.9f);
    setC(0.27f, 0.37f, 0.45f); tri(-1, 1.6f, 0.3f, 4.2f, 2, 1.6f);
    tri(-1, -0.6f, 1, -3.0f, 2, -0.7f);
    if (open > 0.05f) {
        setC(0.55f, 0.02f, 0.05f);
        tri(2.0f, -0.5f, 5.1f, -0.1f, 3.0f, -1.9f * open);
        setC(1, 1, 1);
        for (int i = 0; i < 4; i++)
            tri(2.6f + i * 0.6f, -0.45f, 2.9f + i * 0.6f, -1.0f * open, 3.2f + i * 0.6f, -0.45f);
    }
    setC(1, 1, 1); ell(3.5f, 0.7f, 0.28f, 0.28f);
    setC(0.8f, 0, 0); ell(3.58f, 0.7f, 0.12f, 0.12f);
    setC(0.12f, 0.22f, 0.28f);
    for (int i = 0; i < 3; i++) ln(1.4f + i * 0.45f, 0.7f, 1.2f + i * 0.45f, -0.7f);
    glPopMatrix();
}
void turtle(float x, float y, float dir) {
    glPushMatrix();
    glTranslatef(x, y + sinf(T) * 0.5f, 0);
    glScalef(dir, 1, 1);
    float f = sinf(T * 2.5f) * 18;
    setC(0.2f, 0.62f, 0.28f);
    glPushMatrix(); glTranslatef(0.5f, 0.8f, 0); glRotatef(30 + f, 0, 0, 1); ell(0.8f, 0.9f, 0.4f, 1.5f); glPopMatrix();
    glPushMatrix(); glTranslatef(0.5f, -0.8f, 0); glRotatef(-30 - f, 0, 0, 1); ell(0.8f, -0.9f, 0.4f, 1.5f); glPopMatrix();
    ell(-2.0f, 0, 1.0f, 0.4f);
    setC(0.15f, 0.48f, 0.22f); ell(0, 0, 2.6f, 1.8f);
    setC(0.5f, 0.33f, 0.15f); ell(-0.2f, 0.1f, 2.0f, 1.35f);
    setC(0.35f, 0.22f, 0.1f);
    for (int i = -1; i <= 1; i++) ell(i * 0.8f - 0.2f, 0.1f, 0.35f, 0.5f);
    setC(0.25f, 0.7f, 0.3f); ell(3.1f, 0.3f, 0.8f, 0.7f);
    setC(0, 0, 0); ell(3.4f, 0.5f, 0.12f, 0.12f);
    glPopMatrix();
}
void jelly(float x, float y, float sc, float hue) {
    float py = y + sinf(T * 1.5f + x) * 1.2f;
    float pulse = 1 + 0.12f * sinf(T * 3 + x);
    glow(x, py, 6 * sc, 0.5f + hue * 0.4f, 0.3f, 1.0f - hue * 0.5f, 0.35f);
    setC(0.8f + hue * 0.2f, 0.35f, 0.95f - hue * 0.4f, 0.7f);
    ell(x, py, 1.8f * sc * pulse, 1.4f * sc / pulse);
    setC(0.9f, 0.7f, 1, 0.8f); glLineWidth(1.5f);
    for (int i = -2; i <= 2; i++) {
        glBegin(GL_LINE_STRIP);
        glVertex2f(x + i * 0.5f * sc, py - 0.7f * sc);
        glVertex2f(x + i * 0.6f * sc + sinf(T * 2 + i) * 0.3f, py - 1.8f * sc);
        glVertex2f(x + i * 0.5f * sc + sinf(T * 2 + i + 1) * 0.5f, py - 3.0f * sc);
        glEnd();
    }
    glLineWidth(1);
}
void angler(float x, float y, float sz) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(-sz, sz, 1);
    float w = sinf(T * 3) * 0.7f;
    setC(0.08f, 0.09f, 0.14f);
    tri(-3.5f, 0, -6, 2.2f + w, -6, -2.2f + w);
    ell(0, 0, 4, 3);
    setC(0.02f, 0, 0.02f); ell(2.2f, -0.8f, 2.0f, 1.1f);
    setC(1, 1, 1);
    for (int i = 0; i < 5; i++) tri(1.2f + i * 0.5f, -0.2f, 1.45f + i * 0.5f, -1.2f, 1.7f + i * 0.5f, -0.2f);
    setC(1, 0.95f, 0.5f); ell(2.2f, 1.0f, 0.55f, 0.55f);
    setC(0, 0, 0); ell(2.35f, 1.0f, 0.25f, 0.25f);
    setC(0.2f, 0.2f, 0.25f); glLineWidth(2);
    glBegin(GL_LINE_STRIP); glVertex2f(1, 2.8f); glVertex2f(2.5f, 5.5f); glVertex2f(4.2f, 5.0f); glEnd();
    glLineWidth(1);
    float p = 0.7f + 0.3f * sinf(T * 4);
    glow(4.2f, 5.0f, 5.0f, 1.0f, 0.9f, 0.3f, 0.7f * p);
    setC(1, 1, 0.7f); ell(4.2f, 5.0f, 0.5f, 0.5f);
    glPopMatrix();
}
void dolphin(float x, float y, float ang) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    glRotatef(ang, 0, 0, 1);
    setC(0.45f, 0.58f, 0.7f);
    tri(-3.5f, 0, -5.8f, 1.8f, -5.8f, -1.2f);
    ell(0, 0, 4.2f, 1.5f);
    ell(4.4f, -0.2f, 1.4f, 0.45f);
    setC(0.35f, 0.47f, 0.6f); tri(-0.5f, 1.3f, 0.8f, 3.2f, 1.8f, 1.2f);
    setC(0.85f, 0.9f, 0.95f); ell(0.3f, -0.7f, 3.2f, 0.6f);
    setC(0, 0, 0); ell(2.8f, 0.5f, 0.2f, 0.2f);
    glPopMatrix();
}
void coral(float x, float y, float s, float r, float g, float b) {
    glLineWidth(5); setC(r, g, b);
    glBegin(GL_LINE_STRIP); glVertex2f(x, y); glVertex2f(x, y + 3 * s); glVertex2f(x - 2 * s, y + 5 * s); glEnd();
    glBegin(GL_LINE_STRIP); glVertex2f(x, y + 2 * s); glVertex2f(x + 2 * s, y + 4 * s); glVertex2f(x + 3 * s, y + 5.2f * s); glEnd();
    glBegin(GL_LINE_STRIP); glVertex2f(x, y + 1.5f * s); glVertex2f(x - 3 * s, y + 3 * s); glVertex2f(x - 4 * s, y + 4.2f * s); glEnd();
    glLineWidth(1);
    setC(r, g, b); ell(x, y, 1.1f * s, 0.8f * s);
    setC(1, 1, 1, 0.8f);
    ell(x - 2 * s, y + 5 * s, 0.2f * s, 0.2f * s);
    ell(x + 3 * s, y + 5.2f * s, 0.2f * s, 0.2f * s);
    ell(x - 4 * s, y + 4.2f * s, 0.2f * s, 0.2f * s);
}
void weed(float x, float y, float h, float ph) {
    glLineWidth(3);
    glBegin(GL_LINE_STRIP);
    for (int i = 0; i <= 8; i++) {
        float f = i / 8.0f;
        glColor3f(lerpf(0.03f, 0.3f, f), lerpf(0.25f, 0.75f, f), lerpf(0.1f, 0.3f, f));
        glVertex2f(x + sinf(T * 1.2f + ph + f * 3) * f * 1.6f, y + f * h);
    }
    glEnd();
    for (int i = 1; i <= 5; i++) {
        float f = i / 6.0f;
        float px = x + sinf(T * 1.2f + ph + f * 3) * f * 1.6f, py = y + f * h;
        setC(0.1f, 0.6f, 0.25f, 0.9f);
        ell(px + (i % 2 ? 1.0f : -1.0f), py, 1.0f, 0.38f);
    }
    glLineWidth(1);
}
void redOctopus(float x, float y, float sc, float rise) {
    glPushMatrix();
    glTranslatef(x, y + rise, 0);
    glScalef(sc, sc, 1);
    glLineWidth(5);
    for (int i = 0; i < 8; i++) {
        float side = (i < 4) ? -1.0f : 1.0f;
        float spread = (i % 4) * 0.48f;
        float wave = sinf(T * 2.2f + i * 0.8f) * 0.85f;
        float sx = side * (0.45f + spread * 0.25f);
        float midX = side * (1.0f + spread * 0.55f) + wave * 0.45f;
        float endX = side * (1.9f + spread) + wave;
        float endY = -3.6f - (i % 3) * 0.35f + cosf(T * 1.8f + i) * 0.5f;
        glBegin(GL_LINE_STRIP);
        glColor3f(0.52f, 0.015f, 0.035f); glVertex2f(sx, -0.65f);
        glColor3f(0.95f, 0.035f, 0.07f);  glVertex2f(midX, -1.9f);
        glColor3f(1.0f, 0.10f, 0.12f);    glVertex2f(endX, endY);
        glEnd();
    }
    setC(0.72f, 0.015f, 0.045f); ell(0, 0.65f, 2.05f, 2.35f);
    setC(1.0f, 0.10f, 0.13f);    ell(-0.45f, 1.25f, 1.0f, 1.05f);
    setC(1.0f, 0.96f, 0.78f);    ell(-0.72f, 0.75f, 0.38f, 0.43f); ell(0.72f, 0.75f, 0.38f, 0.43f);
    setC(0.04f, 0.01f, 0.01f);   ell(-0.65f, 0.72f, 0.16f, 0.22f); ell(0.79f, 0.72f, 0.16f, 0.22f);
    glLineWidth(1);
    glPopMatrix();
}

// ------------------------------------------------------------------ diver --
// facing +x. ang = rotation (deg). armUp 0..1 raises the front arm (waving)
void diver(float x, float y, float sc, float ang, float armUp, bool kick) {
    float a = ang * PI / 180.0f;
    dvx = x + cosf(a) * 5.0f * sc;
    dvy = y + sinf(a) * 5.0f * sc;
    dvOn = (y < 37.5f);

    glPushMatrix();
    glTranslatef(x, y, 0);
    glRotatef(ang, 0, 0, 1);
    glScalef(sc, sc, 1);
    float k = kick ? sinf(T * 6) : 0.15f * sinf(T * 2);

    glLineWidth(6); setC(0.08f, 0.10f, 0.18f);
    glBegin(GL_LINES);
    glVertex2f(-2.5f, 0.2f); glVertex2f(-4.9f, 0.2f + k * 1.2f);
    glVertex2f(-2.5f, -0.2f); glVertex2f(-4.9f, -0.5f - k * 1.2f);
    glEnd();
    setC(1.0f, 0.5f, 0.05f);
    tri(-4.8f, 0.2f + k * 1.2f, -6.8f, 1.2f + k * 1.7f, -6.8f, -0.6f + k * 1.0f);
    tri(-4.8f, -0.5f - k * 1.2f, -6.8f, 0.4f - k * 1.0f, -6.8f, -1.6f - k * 1.7f);

    setC(0.85f, 0.75f, 0.15f); ell(-0.5f, 1.2f, 1.8f, 0.65f);          // tank
    setC(0.6f, 0.6f, 0.65f);   ell(1.4f, 1.35f, 0.25f, 0.25f);
    setC(0.10f, 0.12f, 0.22f); ell(0, 0, 3.3f, 1.25f);                 // body
    setC(1.0f, 0.5f, 0.05f);   ell(0.2f, -0.6f, 2.4f, 0.25f);          // stripe

    float hx = lerpf(3.6f, 2.8f, armUp);
    float hy = lerpf(-0.9f + k * 0.2f, 3.0f + sinf(T * 8) * 0.45f, armUp);
    glLineWidth(5); setC(0.10f, 0.12f, 0.22f);
    ln(1.6f, -0.3f, hx, hy);
    setC(0.95f, 0.74f, 0.58f); ell(hx, hy, 0.4f, 0.4f);

    setC(0.08f, 0.10f, 0.16f); ell(3.9f, 0.4f, 1.15f, 1.15f);          // hood
    setC(0.95f, 0.74f, 0.58f); ell(4.3f, 0.35f, 0.75f, 0.8f);          // face
    setC(0.6f, 0.9f, 1.0f, 0.85f); ell(4.6f, 0.6f, 0.55f, 0.42f);      // mask
    glLineWidth(2); setC(0.05f, 0.05f, 0.1f); ellLine(4.6f, 0.6f, 0.55f, 0.42f);
    setC(0, 0, 0); ell(4.75f, 0.6f, 0.12f, 0.12f);
    glLineWidth(1);
    glPopMatrix();
}

// -------------------------------------------------------- scenery helpers --
void rays(float topY, float botY, float a) {
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (int i = 0; i < 8; i++) {
        float x = 6 + i * 13, sway = sinf(T * 0.6f + i) * 3;
        glBegin(GL_TRIANGLES);
        glColor4f(0.6f, 0.9f, 1.0f, a); glVertex2f(x - 1.5f, topY);
        glColor4f(0.4f, 0.8f, 1.0f, 0.0f);
        glVertex2f(x - 8 + sway, botY); glVertex2f(x + 8 + sway, botY);
        glEnd();
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}
void floorShape(float h, float r, float g, float b, float r2, float g2, float b2) {
    glBegin(GL_TRIANGLE_STRIP);
    for (int x = 0; x <= 100; x += 4) {
        glColor3f(r, g, b);   glVertex2f((float)x, h + sinf(x * 0.2f) * 0.9f + sinf(x * 0.07f) * 1.3f);
        glColor3f(r2, g2, b2); glVertex2f((float)x, 0);
    }
    glEnd();
}
void snow(float speed, float a) {
    for (int i = 0; i < 60; i++) {
        float x = fmodf(i * 37.3f + sinf(T + i) * 1.5f, 100.0f);
        float y = fmodf(i * 53.1f - T * (speed + (i % 3)), 70.0f);
        if (y < 0) y += 70;
        setC(0.7f, 0.9f, 1, a); ell(x, y, 0.12f, 0.12f);
    }
}
float waveY(float x) { return 38 + 0.5f * sinf(x * 0.3f + T * 2); }

void boat(float x) {
    float y = waveY(x), tilt = sinf(T * 1.6f) * 3;
    glPushMatrix();
    glTranslatef(x, y, 0);
    glRotatef(tilt, 0, 0, 1);
    setC(0.65f, 0.12f, 0.12f); quad(-9, 2.5f, 9, 2.5f, 6.5f, -1.5f, -6.5f, -1.5f);
    setC(0.95f, 0.95f, 0.95f); quad(-9, 2.5f, 9, 2.5f, 8.7f, 3.2f, -8.7f, 3.2f);
    setC(0.9f, 0.9f, 0.85f);   quad(-3, 3.2f, 3, 3.2f, 2.5f, 7, -3, 7);
    setC(0.5f, 0.8f, 1.0f);    quad(-2.2f, 4.6f, 1.6f, 4.6f, 1.4f, 6.2f, -2.2f, 6.2f);
    setC(0.3f, 0.3f, 0.3f);    ln(5, 3.2f, 5, 10);
    setC(1.0f, 0.8f, 0.1f);    tri(5, 10, 5, 7.6f, 8 + sinf(T * 5) * 0.4f, 8.8f);
    glPopMatrix();
}
void skyAndSea(float sunUp) {
    vgrad(38, 70, lerpf(1.0f, 0.65f, sunUp), lerpf(0.55f, 0.88f, sunUp), lerpf(0.25f, 1.0f, sunUp),
          lerpf(0.12f, 0.2f, sunUp), lerpf(0.12f, 0.55f, sunUp), lerpf(0.38f, 0.95f, sunUp));
    float sy = 35 + sunUp * 22;
    glow(72, sy, 22, 1.0f, 0.8f, 0.35f, 0.55f);
    setC(1.0f, 0.93f, 0.55f); ell(72, sy, 4.5f, 4.5f);
    for (int i = 0; i < 4; i++) {
        float cx = fmodf(i * 33 + T * 1.3f, 140.0f) - 20, cy = 54 + (i % 2) * 7;
        setC(1, 1, 1, 0.8f);
        ell(cx, cy, 5, 1.8f); ell(cx - 3, cy + 1, 3, 1.6f); ell(cx + 3, cy + 1.2f, 3.2f, 1.7f);
    }
    glLineWidth(2); setC(0.1f, 0.1f, 0.15f);
    for (int i = 0; i < 3; i++) {
        float bx = fmodf(10 + i * 18 + T * 4, 130.0f) - 15, by = 60 + i * 2.5f + sinf(T + i);
        float f = sinf(T * 6 + i) * 0.8f;
        glBegin(GL_LINE_STRIP); glVertex2f(bx - 1.6f, by + f); glVertex2f(bx, by); glVertex2f(bx + 1.6f, by + f); glEnd();
    }
    glLineWidth(1);
    glBegin(GL_QUAD_STRIP);
    for (int x = 0; x <= 100; x += 2) {
        glColor3f(0.12f, 0.58f, 0.85f); glVertex2f((float)x, waveY((float)x));
        glColor3f(0.01f, 0.14f, 0.34f); glVertex2f((float)x, 0);
    }
    glEnd();
    for (int i = 0; i < 8; i++) {
        float yy = 37 - i * 1.5f, w = 3 - i * 0.3f;
        setC(1, 0.9f, 0.6f, 0.5f);
        ln(72 - w + sinf(T * 3 + i) * 0.6f, yy, 72 + w, yy);
    }
    glLineWidth(2); setC(1, 1, 1, 0.7f);
    glBegin(GL_LINE_STRIP);
    for (int x = 0; x <= 100; x += 2) glVertex2f((float)x, waveY((float)x));
    glEnd();
    glLineWidth(1);
    rays(38, 5, 0.12f);
}
void chest(float x, float y, float open) {
    glPushMatrix();
    glTranslatef(x, y, 0);
    if (open > 0.05f) glow(0, 6, 14 * open, 1, 0.85f, 0.3f, 0.6f);
    setC(0.45f, 0.25f, 0.1f); quad(-6, 0, 6, 0, 6, 5, -6, 5);
    setC(0.9f, 0.72f, 0.1f);
    quad(-6, 0, -5, 0, -5, 5, -6, 5); quad(5, 0, 6, 0, 6, 5, 5, 5); quad(-1, 0, 1, 0, 1, 5, -1, 5);
    if (open > 0.05f) { setC(1, 0.88f, 0.25f); ell(0, 5, 5.3f, 1.4f * open); }
    glTranslatef(-6, 5, 0);
    glRotatef(open * 110, 0, 0, 1);
    setC(0.55f, 0.3f, 0.12f); quad(0, 0, 12, 0, 12, 2.6f, 0, 2.6f);
    setC(0.9f, 0.72f, 0.1f);  quad(0, 0, 1, 0, 1, 2.6f, 0, 2.6f); quad(11, 0, 12, 0, 12, 2.6f, 11, 2.6f);
    ell(12, 0.3f, 0.5f, 0.6f);
    glPopMatrix();
}

// ================================================================ SCENES ===
float diverHandX = 0, diverHandY = 0;

void scene0(float s) {
    skyAndSea(0.1f + 0.45f * s / DUR[0]);
    for (int i = 0; i < 4; i++) fish(fmodf(school[i].x + T * 4, 130) - 15, 12 + i * 5.0f, 0.6f, school[i].r, school[i].g, school[i].b);
    boat(47);

    float x, y, ang, boatY = waveY(47) + 3.4f;
    if (s < 2.5f) {                      // standing on the boat
        x = 47 + 3.5f; y = boatY + 3.5f; ang = 90;
    } else if (s < 4.2f) {               // jump
        float u = (s - 2.5f) / 1.7f;
        x = 51 + 10 * u; y = boatY + 3.5f + 8 * sinf(PI * u) - (boatY + 3.5f - 38.0f) * u;
        ang = lerpf(90, -70, sm(u));
    } else {                             // dive
        float u = (s - 4.2f) / 4.0f;
        x = 61 + (s - 4.2f) * 2.5f; y = 38 - 18 * sm(u);
        ang = lerpf(-70, -8, sm(u));
    }
    diver(x, y, 0.7f, ang, 0, s > 4.2f);

    float u = s - 4.2f;                  // splash
    if (u > 0 && u < 1.8f) {
        setC(0.85f, 0.97f, 1.0f, 1 - u / 1.8f);
        for (int i = 0; i < 18; i++) {
            float a = PI * (0.12f + 0.76f * i / 17.0f);
            float px = 61 + cosf(a) * (6 + (i % 3) * 2) * u, py = 38 + sinf(a) * (10 + (i % 4) * 2) * u - 11 * u * u;
            ell(px, py, 0.4f, 0.4f);
        }
        glLineWidth(2); setC(1, 1, 1, 0.6f * (1 - u / 1.8f)); ellLine(61, 38, 1 + u * 5, 0.4f + u * 0.8f);
        glLineWidth(1);
        if (u < 0.1f) for (int i = 0; i < 14; i++) spawnBub(61, 37.5f);
    }
}

void scene1(float s) {
    vgrad(0, 70, 0.02f, 0.32f, 0.52f, 0.10f, 0.65f, 0.85f);
    rays(70, 3, 0.16f);
    // far hills
    setC(0.05f, 0.28f, 0.45f); floorShape(14, 0.05f, 0.28f, 0.45f, 0.03f, 0.2f, 0.35f);
    drawSchool(T, 0.35f, 10, 6, 1);
    floorShape(5.5f, 0.78f, 0.66f, 0.4f, 0.5f, 0.38f, 0.2f);
    for (int i = 0; i < 40; i++) { setC(0.9f, 0.8f, 0.5f); ell(fmodf(i * 17.3f, 100), 1.6f + (i % 3) * 0.6f, 0.2f, 0.12f); }
    float wx[7] = {6, 22, 38, 55, 70, 84, 96};
    for (int i = 0; i < 7; i++) weed(wx[i], 4.5f, 9 + (i % 3) * 3, i * 1.3f);
    coral(14, 5, 1.2f, 0.95f, 0.25f, 0.38f);
    coral(30, 5, 0.9f, 1.0f, 0.55f, 0.15f);
    coral(46, 5, 1.3f, 0.75f, 0.3f, 0.85f);
    coral(63, 5, 0.9f, 0.95f, 0.25f, 0.38f);
    coral(78, 5, 1.1f, 1.0f, 0.75f, 0.2f);
    coral(92, 5, 1.0f, 0.3f, 0.85f, 0.7f);
    turtle(78 - s * 3.5f, 44 + sinf(s) * 2, -1);
    drawSchool(T, 1.0f, 26, 0, 1);
    // fish chase (small yellow fish chased by a big orange fish)
    float cx = fmodf(s * 9, 130) - 15;
    fish(cx - 7, 27 + sinf(T * 3) * 0.5f, 1.5f, 0.98f, 0.34f, 0.08f);
    fish(cx, 27.5f + sinf(T * 3.2f) * 1.0f, 0.5f, 1.0f, 0.88f, 0.12f);
    diver(8 + s * 6.8f, 34 + sinf(s * 1.4f) * 3, 0.75f, sinf(s * 1.4f) * 8, 0, true);
}

void scene2(float s) {
    vgrad(0, 70, 0.0f, 0.01f, 0.06f, 0.0f, 0.11f, 0.27f);
    snow(1.5f, 0.35f);
    whale(-25 + s * 9.5f, 49 + sinf(T * 0.6f) * 1.5f, 1.7f, 0.65f);
    jelly(18, 56, 1.1f, 0.0f); jelly(45, 20, 1.4f, 0.5f); jelly(70, 52, 1.0f, 1.0f);
    jelly(88, 30, 1.2f, 0.3f); jelly(30, 10, 0.9f, 0.8f);
    setC(0.02f, 0.05f, 0.1f);
    floorShape(6, 0.03f, 0.06f, 0.12f, 0.01f, 0.02f, 0.05f);
    if (s > 3) angler(112 - (s - 3) * 4.2f, 16 + sinf(T) * 1.5f, 1.4f);

    float x = 14 + s * 5.2f, y = 34 + sinf(s * 0.9f) * 2.5f, sc = 0.75f;
    float ox = x + 3.8f * sc, oy = y + 0.4f * sc;
    float bang = mouseDown ? atan2f(my - oy, mx - ox) : -0.05f;
    beam(ox, oy, bang, 38, 0.2f, 0.5f);
    diver(x, y, sc, 0, 0, true);
}

void scene3(float s) {
    vgrad(0, 70, 0.02f, 0.2f, 0.38f, 0.08f, 0.45f, 0.7f);
    rays(70, 5, 0.1f);
    floorShape(5, 0.45f, 0.35f, 0.2f, 0.25f, 0.18f, 0.1f);
    coral(20, 5, 1.0f, 0.9f, 0.25f, 0.35f); coral(55, 5, 1.2f, 0.7f, 0.3f, 0.8f);
    // cave rock on the right
    setC(0.14f, 0.18f, 0.22f);
    quad(84, 0, 100, 0, 100, 34, 90, 30); tri(84, 0, 90, 30, 80, 12);
    setC(0.04f, 0.03f, 0.05); ell(95, 13, 6, 9);
    setC(0.25f, 0.32f, 0.36f); tri(86, 26, 92, 33, 96, 24);

    float dx = 30 + 6.0f * s, dy = 30 + sinf(s * 6) * 1.0f;
    if (dx > 90) dx = 90;
    float sx, sdir = 1;
    if (s < 10) { sx = fminf(-10 + 9 * s, dx - 17); }
    else { sx = fminf(-10 + 90, 90 - 17) - (s - 10) * 6; sdir = -1; }
    float gap = dx - sx;
    shake = (s < 10 && gap < 24) ? 0.45f : 0;

    // fleeing school
    for (int i = 0; i < 20; i++) {
        float x = fmodf(school[i].x * 1.2f + s * 24, 130.0f) - 15;
        fish(x, school[i].y + sinf(T * 12 + i) * 0.5f, school[i].sz, school[i].r, school[i].g, school[i].b, 1);
    }
    float open = (s < 10) ? clamp01((26 - gap) / 10.0f) * (0.6f + 0.4f * sinf(T * 8)) : 0;
    shark(sx, 30, 2.1f, sdir, open);
    if (dx < 90 || s < 10) diver(dx, dy, 0.75f, 0, 0, true);
    else diver(90 + (s - 9.7f) * 3, dy, 0.75f, 0, 0, true);
    if (s > 1.5f && s < 3.2f) {   // alarm sign
        setC(1, 0.9f, 0.1f); tri(dx + 1, dy + 6, dx + 4, dy + 6, dx + 2.5f, dy + 10);
        setC(0, 0, 0); ln(dx + 2.5f, dy + 6.8f, dx + 2.5f, dy + 8.3f);
    }
    float p = 0.08f + 0.07f * sinf(T * 8);
    setC(1, 0, 0, p); quad(0, 0, 100, 0, 100, 70, 0, 70);   // red alarm
}

void scene4(float s) {
    vgrad(0, 70, 0.07f, 0.03f, 0.14f, 0.05f, 0.14f, 0.26f);
    snow(0.6f, 0.25f);
    // ceiling stalactites
    setC(0.12f, 0.1f, 0.18f);
    for (int i = 0; i < 12; i++) tri(i * 9.0f - 3, 70, i * 9.0f + 4, 70, i * 9.0f + 0.5f, 70 - 6 - (i * 7 % 9));
    floorShape(5, 0.22f, 0.15f, 0.2f, 0.1f, 0.07f, 0.1f);
    // crystals
    float cxs[5] = {12, 28, 40, 86, 94};
    for (int i = 0; i < 5; i++) {
        float h = 4 + (i % 3) * 2, pl = 0.7f + 0.3f * sinf(T * 2 + i);
        glow(cxs[i], 5 + h / 2, 9, i % 2 ? 0.9f : 0.2f, 0.4f, i % 2 ? 0.9f : 1.0f, 0.4f * pl);
        setC(i % 2 ? 0.85f : 0.35f, 0.55f, 1.0f, 0.95f);
        tri(cxs[i] - 1.2f, 5, cxs[i] + 1.2f, 5, cxs[i], 5 + h);
        tri(cxs[i] + 0.6f, 5, cxs[i] + 2.2f, 5, cxs[i] + 1.8f, 5 + h * 0.6f);
    }
    float open = sm((s - 4) / 2.0f);
    chest(60, 5, open);
    if (open > 0.8f) {
        beam(60, 9, PI / 2, 40, 0.28f, 0.4f);
        for (int i = 0; i < 16; i++) {
            float t2 = fmodf(T * 0.8f + i * 0.0625f, 1.0f);
            float px = 60 + (i - 8) * 0.8f * t2, py = 11 + 14 * 4 * t2 * (1 - t2);
            setC(1, 0.85f, 0.15f); ell(px, py, 0.5f, 0.5f);
            setC(1, 1, 0.8f, 0.8f); ell(px - 0.12f, py + 0.12f, 0.15f, 0.15f);
        }
    }
    redOctopus(82, 6.5f, 1.3f, 0.6f + 2.0f * (0.5f + 0.5f * sinf(T * 0.75f)));

    float x, y;
    if (s < 4) { x = -6 + sm(s / 4.0f) * 54; y = 26 - 8 * sm(s / 4.0f) + sinf(T * 1.5f) * 0.8f; }
    else if (s < 9) { x = 48; y = 18 + sinf(T * 1.5f) * 0.8f + 3 * sm((s - 7.0f) / 2.0f); }
    else { x = 48 - (s - 9) * 1.5f; y = 21 + (s - 9) * 3; }
    float hx = x + 3.6f * 0.75f, hy = y - 0.9f * 0.75f;
    diver(x, y, 0.75f, 0, 0, s < 4 || s > 9);

    // pearl
    float px, py;
    if (s < 6) { px = 60; py = 8; }
    else if (s < 8) { float u = sm((s - 6) / 2.0f); px = lerpf(60, hx, u); py = lerpf(10, hy, u) + 6 * sinf(PI * u); }
    else { px = hx; py = hy; }
    if (open > 0.5f) {
        glow(px, py, 7, 1, 0.8f, 1, 0.8f);
        setC(1, 0.95f, 1); ell(px, py, 0.8f, 0.8f);
        setC(1, 1, 1); ell(px - 0.25f, py + 0.25f, 0.25f, 0.25f);
    }
}

void scene5(float s) {
    skyAndSea(0.5f + 0.45f * s / DUR[5]);
    for (int i = 4; i < 9; i++) fish(fmodf(school[i].x + T * 3, 130) - 15, 8 + (i - 4) * 5.5f, 0.6f, school[i].r, school[i].g, school[i].b);
    boat(40);

    // dolphin jump
    float u = (s - 2.0f) / 3.2f;
    if (u > 0 && u < 1) dolphin(15 + u * 30, 38 + 14 * sinf(PI * u), 55 * cosf(PI * u));

    // diver rising, then waving at the surface
    float k = sm(s / 5.0f);
    float x = 58 + k * 2, y = lerpf(9, 34.2f, k);
    float arm = sm((s - 5.0f) / 1.0f);
    diver(x, y, 0.75f, 90, arm, s < 5);
    float hx = lerpf(3.6f, 2.8f, arm), hy = lerpf(-0.9f, 3.0f, arm);
    float px = x - hy * 0.75f, py = y + hx * 0.75f;
    glow(px, py, 6, 1, 0.8f, 1, 0.8f);
    setC(1, 0.95f, 1); ell(px, py, 0.7f, 0.7f);

    // fireworks
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (int k2 = 0; k2 < 7; k2++) {
        float bt = s - (3.0f + k2 * 0.9f);
        if (bt < 0 || bt > 2) continue;
        float fx = 15 + k2 * 12, fy = 52 + (k2 % 3) * 4;
        float hr = 0.5f + 0.5f * sinf(k2 * 1.7f), hg = 0.5f + 0.5f * sinf(k2 * 2.3f + 2), hb = 0.5f + 0.5f * sinf(k2 * 3.1f + 4);
        float a = 1 - bt / 2;
        glPointSize(3.5f);
        glBegin(GL_POINTS);
        for (int i = 0; i < 30; i++) {
            float an = 2 * PI * i / 30, d = bt * 9;
            glColor4f(0.3f + hr * 0.7f, 0.3f + hg * 0.7f, 0.3f + hb * 0.7f, a);
            glVertex2f(fx + cosf(an) * d, fy + sinf(an) * d - bt * bt * 1.2f);
            glVertex2f(fx + cosf(an) * d * 0.6f, fy + sinf(an) * d * 0.6f - bt * bt * 1.2f);
        }
        glEnd();
        glow(fx, fy, 4 + bt * 6, hr, hg, hb, 0.25f * a);
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glPointSize(1);

    if (s > 6.5f) {
        float a = sm((s - 6.5f) / 1.0f);
        glLineWidth(5); setC(0, 0, 0, a * 0.6f); strokeC(50.4f, 49.5f, 0.12f, "THE END");
        glLineWidth(4); setC(1, 1, 1, a);        strokeC(50, 50, 0.12f, "THE END");
        glLineWidth(1);
        setC(1, 1, 1, a); textC(50, 45, "Ocean Dreams  |  C++  OpenGL  GLUT", GLUT_BITMAP_HELVETICA_18);
    }
}

// ================================================================ OVERLAY ==
void overlay(int sc, float s) {
    float f = 1;
    if (s < 0.8f) f = s / 0.8f;
    if (DUR[sc] - s < 0.8f) f = (DUR[sc] - s) / 0.8f;
    if (f < 1) { setC(0, 0, 0, 1 - f); quad(0, 0, 100, 0, 100, 70, 0, 70); }

    // chapter title card
    if (sc == 0 && s < 5.0f) {
        float a = sm(s / 1.0f) * sm((5.0f - s) / 1.0f);
        glLineWidth(6); setC(0, 0.1f, 0.25f, a * 0.7f); strokeC(50.5f, 57.5f, 0.1f, "OCEAN DREAMS");
        glLineWidth(4); setC(1, 1, 1, a);              strokeC(50, 58, 0.1f, "OCEAN DREAMS");
        glLineWidth(1); setC(1, 0.95f, 0.8f, a);
        textC(50, 53, "An Animated Underwater Adventure", GLUT_BITMAP_TIMES_ROMAN_24);
    } else if (s < 3.0f) {
        float a = sm(s / 0.7f) * sm((3.0f - s) / 0.7f);
        char buf[40]; sprintf(buf, "CHAPTER %d", sc + 1);
        setC(1, 0.9f, 0.5f, a); textC(50, 61, buf, GLUT_BITMAP_HELVETICA_18);
        glLineWidth(4); setC(0, 0, 0, a * 0.6f); strokeC(50.4f, 54.6f, 0.06f, CHAPTER[sc]);
        glLineWidth(3); setC(1, 1, 1, a);        strokeC(50, 55, 0.06f, CHAPTER[sc]);
        glLineWidth(1);
    }

    // subtitle bar
    setC(0, 0, 0, 0.5f); quad(0, 0, 100, 0, 100, 6.2f, 0, 6.2f);
    int idx = (int)(s / DUR[sc] * 3.0f); if (idx > 2) idx = 2;
    setC(1, 1, 1); textC(50, 2.3f, SUB[sc][idx], GLUT_BITMAP_HELVETICA_18);

    // progress bar
    float total = START[NSCENE];
    setC(0, 0, 0, 0.5f); quad(0, 6.2f, 100, 6.2f, 100, 6.9f, 0, 6.9f);
    setC(0.3f, 0.85f, 1.0f, 0.95f); float pw = film / total * 100; quad(0, 6.2f, pw, 6.2f, pw, 6.9f, 0, 6.9f);
    setC(1, 1, 1, 0.8f);
    for (int i = 1; i < NSCENE; i++) { float tx = START[i] / total * 100; ln(tx, 6.2f, tx, 6.9f); }

    if (hudOn) {
        setC(0, 0, 0, 0.35f); quad(0, 61.5f, 62, 61.5f, 62, 70, 0, 70);
        setC(1, 1, 1);
        char buf[96];
        sprintf(buf, "OCEAN DREAMS - Chapter %d/6: %s   [%s x%.2f]", sc + 1, CHAPTER[sc], paused ? "PAUSED" : "PLAY", speedMul);
        textL(1, 67.5f, buf);
        textL(1, 65.2f, "1-6 chapter | N/P next/prev | <- -> seek | UP/DOWN speed | SPACE pause");
        textL(1, 63.0f, "Click: bubbles | Hold click: flashlight | Right click: menu | C: screenshot | H: HUD");
    }
    if (msgTimer > 0) { setC(1, 1, 0.5f, clamp01(msgTimer)); textC(50, 9, msg, GLUT_BITMAP_HELVETICA_18); }
}

// click ripple
void ripple() {
    if (ringAge > 1.2f) return;
    glLineWidth(2);
    for (int i = 0; i < 3; i++) {
        float r = ringAge * 8 - i * 1.5f;
        if (r <= 0) continue;
        setC(0.8f, 0.95f, 1, 0.7f * (1 - ringAge / 1.2f)); ellLine(ringX, ringY, r, r);
    }
    glLineWidth(1);
}

// ============================================================= screenshot ==
void put32(unsigned char* p, unsigned v) { p[0] = v & 255; p[1] = (v >> 8) & 255; p[2] = (v >> 16) & 255; p[3] = (v >> 24) & 255; }
void saveShot() {
    int w = glutGet(GLUT_WINDOW_WIDTH), h = glutGet(GLUT_WINDOW_HEIGHT);
    std::vector<unsigned char> px(w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, &px[0]);
    char name[64]; sprintf(name, "ocean_shot_%02d.bmp", ++shotCount);
    FILE* fp = fopen(name, "wb");
    if (!fp) { strcpy(msg, "Could not save screenshot"); msgTimer = 2; return; }
    int row = (w * 3 + 3) & ~3, img = row * h;
    unsigned char hd[54]; memset(hd, 0, 54);
    hd[0] = 'B'; hd[1] = 'M';
    put32(hd + 2, 54 + img); put32(hd + 10, 54); put32(hd + 14, 40);
    put32(hd + 18, w); put32(hd + 22, h); hd[26] = 1; hd[28] = 24; put32(hd + 34, img);
    fwrite(hd, 1, 54, fp);
    std::vector<unsigned char> line(row, 0);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            line[x * 3 + 0] = px[(y * w + x) * 3 + 2];
            line[x * 3 + 1] = px[(y * w + x) * 3 + 1];
            line[x * 3 + 2] = px[(y * w + x) * 3 + 0];
        }
        fwrite(&line[0], 1, row, fp);
    }
    fclose(fp);
    sprintf(msg, "Saved %s", name); msgTimer = 2.5f;
}

// ================================================================ DISPLAY ==
int sceneIndex(float& s) {
    for (int i = 0; i < NSCENE; i++)
        if (film < START[i + 1]) { s = film - START[i]; return i; }
    s = DUR[NSCENE - 1]; return NSCENE - 1;
}

void display() {
    T = film;
    glClear(GL_COLOR_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluOrtho2D(0, 100, 0, 70);
    glMatrixMode(GL_MODELVIEW);  glLoadIdentity();

    float s; int sc = sceneIndex(s);
    dvOn = false; shake = 0;

    glPushMatrix();
    switch (sc) {
        case 0: scene0(s); break;
        case 1: scene1(s); break;
        case 2: scene2(s); break;
        case 3: scene3(s); break;
        case 4: scene4(s); break;
        case 5: scene5(s); break;
    }
    if (shake > 0) { /* applied next frame via translate below */ }
    drawBubs();
    ripple();
    glPopMatrix();

    overlay(sc, s);
    if (wantShot) { wantShot = false; saveShot(); }
    glutSwapBuffers();
}

// ================================================================= UPDATE ==
void update(int) {
    int now = glutGet(GLUT_ELAPSED_TIME);
    float dt = (now - lastMs) / 1000.0f; lastMs = now;
    if (dt > 0.1f) dt = 0.1f;
    if (msgTimer > 0) msgTimer -= dt;
    ringAge += dt;
    if (!paused) {
        film += dt * speedMul;
        if (film >= START[NSCENE]) film = fmodf(film, START[NSCENE]);
        float s; int sc = sceneIndex(s);
        float lim = (sc == 0 || sc == 5) ? 37.5f : 72.0f;
        for (int i = 0; i < 260; i++) {
            if (!bubs[i].on) continue;
            bubs[i].y += bubs[i].vy * dt;
            bubs[i].life -= dt;
            if (bubs[i].y > lim || bubs[i].life <= 0) bubs[i].on = false;
        }
        static float acc = 0;
        acc += dt;
        if (acc > 0.2f) { acc = 0; if (dvOn) spawnBub(dvx, dvy); }
    }
    glutPostRedisplay();
    glutTimerFunc(16, update, 0);
}

// ================================================================== INPUT ==
void seek(float t) {
    float total = START[NSCENE];
    film = fmodf(t, total); if (film < 0) film += total;
}
void gotoScene(int i) { if (i < 0) i = NSCENE - 1; if (i >= NSCENE) i = 0; film = START[i]; }
int curScene() { float s; return sceneIndex(s); }

void keyboard(unsigned char k, int, int) {
    if (k >= '1' && k <= '6') gotoScene(k - '1');
    switch (k) {
        case 'n': case 'N': gotoScene(curScene() + 1); break;
        case 'p': case 'P': gotoScene(curScene() - 1); break;
        case ' ': paused = !paused; break;
        case 'r': case 'R': film = 0; break;
        case 'h': case 'H': hudOn = !hudOn; break;
        case 'c': case 'C': wantShot = true; break;
        case '+': case '=': speedMul *= 1.25f; break;
        case '-': case '_': speedMul /= 1.25f; break;
        case 27: exit(0);
    }
    if (speedMul > 4) speedMul = 4;
    if (speedMul < 0.1f) speedMul = 0.1f;
}
void special(int k, int, int) {
    if (k == GLUT_KEY_LEFT)  seek(film - 2);
    if (k == GLUT_KEY_RIGHT) seek(film + 2);
    if (k == GLUT_KEY_UP)    speedMul *= 1.25f;
    if (k == GLUT_KEY_DOWN)  speedMul /= 1.25f;
    if (speedMul > 4) speedMul = 4;
    if (speedMul < 0.1f) speedMul = 0.1f;
}
void toWorld(int x, int y) { mx = x * 100.0f / winW; my = (winH - y) * 70.0f / winH; }
void mouse(int b, int st, int x, int y) {
    toWorld(x, y);
    if (b == GLUT_LEFT_BUTTON) {
        mouseDown = (st == GLUT_DOWN);
        if (st == GLUT_DOWN) {
            for (int i = 0; i < 14; i++) spawnBub(mx, my, 0.3f + (rand() % 50) / 100.0f);
            ringAge = 0; ringX = mx; ringY = my;
        }
    }
}
void motion(int x, int y) { toWorld(x, y); }
void reshape(int w, int h) { winW = w; winH = h > 0 ? h : 1; glViewport(0, 0, winW, winH); }
void menuCb(int v) { if (v < NSCENE) gotoScene(v); else if (v == 10) paused = !paused; else if (v == 11) wantShot = true; else if (v == 12) exit(0); }

void init() {
    srand((unsigned)time(0));
    glClearColor(0, 0.08f, 0.18f, 1);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_LINE_SMOOTH);
    glHint(GL_LINE_SMOOTH_HINT, GL_NICEST);
    START[0] = 0;
    for (int i = 0; i < NSCENE; i++) START[i + 1] = START[i] + DUR[i];
    for (int i = 0; i < 32; i++) {
        school[i].x = (float)(rand() % 130);
        school[i].y = 12 + (float)(rand() % 40);
        school[i].sp = 0.6f + (rand() % 10) / 10.0f;
        school[i].sz = 0.4f + (rand() % 6) / 10.0f;
        int g = i % 3;
        school[i].r = g == 0 ? 1.0f : (g == 1 ? 0.2f : 0.95f);
        school[i].g = g == 0 ? 0.6f : (g == 1 ? 0.75f : 0.25f);
        school[i].b = g == 0 ? 0.1f : (g == 1 ? 1.0f : 0.5f);
        school[i].ph = (float)i;
    }
    for (int i = 0; i < 260; i++) bubs[i].on = false;
}

int main(int argc, char** argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(winW, winH);
    glutInitWindowPosition(80, 30);
    glutCreateWindow("OCEAN DREAMS - The Diver's Adventure");
    init();
    glutDisplayFunc(display);
    glutReshapeFunc(reshape);
    glutKeyboardFunc(keyboard);
    glutSpecialFunc(special);
    glutMouseFunc(mouse);
    glutMotionFunc(motion);
    glutPassiveMotionFunc(motion);
    glutCreateMenu(menuCb);
    glutAddMenuEntry("1  The Dive Begins", 0);
    glutAddMenuEntry("2  The Coral Kingdom", 1);
    glutAddMenuEntry("3  Into the Deep", 2);
    glutAddMenuEntry("4  Danger! Shark!", 3);
    glutAddMenuEntry("5  The Hidden Treasure", 4);
    glutAddMenuEntry("6  Victory at Sunrise", 5);
    glutAddMenuEntry("Pause / Play", 10);
    glutAddMenuEntry("Save screenshot", 11);
    glutAddMenuEntry("Exit", 12);
    glutAttachMenu(GLUT_RIGHT_BUTTON);
    lastMs = glutGet(GLUT_ELAPSED_TIME);
    glutTimerFunc(16, update, 0);
    glutMainLoop();
    return 0;
}
