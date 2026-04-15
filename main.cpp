// GTA City - C++ (GLFW + Legacy OpenGL)
// Single-file GTA-style 3D demo game
// Compile: g++ -o gta main.cpp -lglfw -lGL -lm -std=c++17

#include <GLFW/glfw3.h>
#include <GL/gl.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <algorithm>

// ==================== MATH ====================
struct Vec3 {
    float x, y, z;
    Vec3(float x=0,float y=0,float z=0):x(x),y(y),z(z){}
    Vec3 operator+(const Vec3&b)const{return{x+b.x,y+b.y,z+b.z};}
    Vec3 operator-(const Vec3&b)const{return{x-b.x,y-b.y,z-b.z};}
    Vec3 operator*(float s)const{return{x*s,y*s,z*s};}
    Vec3& operator+=(const Vec3&b){x+=b.x;y+=b.y;z+=b.z;return*this;}
    float length()const{return sqrtf(x*x+y*y+z*z);}
    Vec3 normalized()const{float l=length();return l>0.0001f?Vec3{x/l,y/l,z/l}:Vec3{0,0,0};}
};

struct Color3 { float r,g,b; };

static void myPerspective(float fovDeg, float aspect, float zNear, float zFar) {
    float f = 1.0f / tanf(fovDeg * M_PI / 360.0f);
    float m[16] = {};
    m[0] = f / aspect;
    m[5] = f;
    m[10] = (zFar + zNear) / (zNear - zFar);
    m[11] = -1.0f;
    m[14] = (2.0f * zFar * zNear) / (zNear - zFar);
    glMultMatrixf(m);
}

static void myLookAt(Vec3 eye, Vec3 center, Vec3 up) {
    Vec3 f = (center - eye).normalized();
    Vec3 s = Vec3{f.y*up.z - f.z*up.y, f.z*up.x - f.x*up.z, f.x*up.y - f.y*up.x}.normalized();
    Vec3 u = {s.y*f.z - s.z*f.y, s.z*f.x - s.x*f.z, s.x*f.y - s.y*f.x};
    float m[16] = {
        s.x, u.x, -f.x, 0,
        s.y, u.y, -f.y, 0,
        s.z, u.z, -f.z, 0,
        0, 0, 0, 1
    };
    glMultMatrixf(m);
    glTranslatef(-eye.x, -eye.y, -eye.z);
}

// ==================== DRAWING HELPERS ====================
static void drawBox(float sx, float sy, float sz) {
    float hx=sx/2, hy=sy/2, hz=sz/2;
    // Simple axis-aligned box with normals
    glBegin(GL_QUADS);
    // Front
    glNormal3f(0,0,1);
    glVertex3f(-hx,-hy,hz); glVertex3f(hx,-hy,hz); glVertex3f(hx,hy,hz); glVertex3f(-hx,hy,hz);
    // Back
    glNormal3f(0,0,-1);
    glVertex3f(hx,-hy,-hz); glVertex3f(-hx,-hy,-hz); glVertex3f(-hx,hy,-hz); glVertex3f(hx,hy,-hz);
    // Left
    glNormal3f(-1,0,0);
    glVertex3f(-hx,-hy,-hz); glVertex3f(-hx,-hy,hz); glVertex3f(-hx,hy,hz); glVertex3f(-hx,hy,-hz);
    // Right
    glNormal3f(1,0,0);
    glVertex3f(hx,-hy,hz); glVertex3f(hx,-hy,-hz); glVertex3f(hx,hy,-hz); glVertex3f(hx,hy,hz);
    // Top
    glNormal3f(0,1,0);
    glVertex3f(-hx,hy,hz); glVertex3f(hx,hy,hz); glVertex3f(hx,hy,-hz); glVertex3f(-hx,hy,-hz);
    // Bottom
    glNormal3f(0,-1,0);
    glVertex3f(-hx,-hy,-hz); glVertex3f(hx,-hy,-hz); glVertex3f(hx,-hy,hz); glVertex3f(-hx,-hy,hz);
    glEnd();
}

static void setColor(float r, float g, float b) {
    float diff[] = {r, g, b, 1.0f};
    float amb[] = {r*0.3f, g*0.3f, b*0.3f, 1.0f};
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, diff);
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, amb);
    glColor3f(r, g, b);
}

// ==================== STRUCTURES ====================
struct AABB { float x, z, hw, hd; float height; }; // center x,z, half-width, half-depth

struct Building {
    float x, z, w, d, h;
    Color3 color;
    AABB aabb() const { return {x, z, w/2, d/2, h}; }
};

struct Car {
    Vec3 pos;
    float angle; // yaw in radians
    float speed;
    Color3 color;
    bool occupied;
};

struct NPC {
    Vec3 pos;
    float angle;
    float walkTimer;
    float dirChangeTimer;
    Color3 shirtColor;
    float legAnim;
};

struct Player {
    Vec3 pos;
    float yaw, pitch;
    float vy; // vertical velocity
    bool onGround;
    float health;
    int inCar; // -1 = on foot
    float legAnim;
    bool isMoving;
};

// ==================== GLOBALS ====================
static int winW = 1280, winH = 720;
static float mouseX = 640, mouseY = 360;
static bool firstMouse = true;
static float camYaw = 0, camPitch = 20.0f;
static float camDist = 8.0f;
static bool keys[512] = {};
static bool ePressed = false, ePrev = false;

static Player player;
static std::vector<Building> buildings;
static std::vector<Car> cars;
static std::vector<NPC> npcs;
static float gameTime = 0; // for day/night

// City layout constants
static const float ROAD_W = 10.0f;
static const float BLOCK_SIZE = 40.0f;
static const float SIDEWALK_W = 2.0f;
static const int GRID = 4; // 4x4 grid = 3x3 blocks
static const float CITY_SIZE = GRID * (BLOCK_SIZE + ROAD_W);

// ==================== CITY GENERATION ====================
static void generateCity() {
    srand(42);
    buildings.clear();
    cars.clear();
    npcs.clear();

    float startX = -(CITY_SIZE / 2);
    float startZ = -(CITY_SIZE / 2);

    // Buildings in each block
    for (int bx = 0; bx < GRID; bx++) {
        for (int bz = 0; bz < GRID; bz++) {
            float blockCX = startX + bx * (BLOCK_SIZE + ROAD_W) + BLOCK_SIZE / 2;
            float blockCZ = startZ + bz * (BLOCK_SIZE + ROAD_W) + BLOCK_SIZE / 2;

            // Place 2-4 buildings per block
            int nb = 2 + rand() % 3;
            for (int i = 0; i < nb; i++) {
                Building b;
                b.w = 6.0f + (rand() % 10);
                b.d = 6.0f + (rand() % 10);
                b.h = 8.0f + (rand() % 30);
                b.x = blockCX + (rand() % 20 - 10);
                b.z = blockCZ + (rand() % 20 - 10);
                b.color = {0.4f + (rand()%60)/100.0f, 0.4f + (rand()%60)/100.0f, 0.4f + (rand()%60)/100.0f};
                buildings.push_back(b);
            }
        }
    }

    // Cars along roads
    Color3 carColors[] = {{0.8f,0.1f,0.1f},{0.1f,0.1f,0.8f},{0.9f,0.9f,0.1f},{0.1f,0.7f,0.1f},{0.9f,0.5f,0.0f},{1,1,1},{0.2f,0.2f,0.2f}};
    for (int i = 0; i < 7; i++) {
        Car c;
        float roadIdx = (float)(1 + rand() % (GRID-1));
        float along = startX + (rand() % (int)CITY_SIZE);
        if (i % 2 == 0) {
            c.pos = {along, 0.4f, startZ + roadIdx * (BLOCK_SIZE + ROAD_W) - ROAD_W/2};
            c.angle = 0;
        } else {
            c.pos = {startX + roadIdx * (BLOCK_SIZE + ROAD_W) - ROAD_W/2, 0.4f, along};
            c.angle = M_PI/2;
        }
        c.speed = 0;
        c.color = carColors[i % 7];
        c.occupied = false;
        cars.push_back(c);
    }

    // NPCs
    Color3 shirtColors[] = {{0.8f,0.2f,0.2f},{0.2f,0.2f,0.8f},{0.2f,0.8f,0.2f},{0.8f,0.8f,0.2f},{0.8f,0.4f,0.8f},{0.2f,0.8f,0.8f},{0.9f,0.5f,0.1f},{0.6f,0.1f,0.6f},{0.9f,0.9f,0.9f},{0.3f,0.3f,0.3f}};
    for (int i = 0; i < 10; i++) {
        NPC n;
        n.pos = {startX + (float)(rand() % (int)CITY_SIZE), 0, startZ + (float)(rand() % (int)CITY_SIZE)};
        n.angle = (rand() % 360) * M_PI / 180.0f;
        n.walkTimer = 0;
        n.dirChangeTimer = 2.0f + (rand() % 50) / 10.0f;
        n.shirtColor = shirtColors[i % 10];
        n.legAnim = (float)(rand() % 100) / 10.0f;
        npcs.push_back(n);
    }

    // Player start
    player.pos = {0, 0, 0};
    player.yaw = 0;
    player.pitch = 0;
    player.vy = 0;
    player.onGround = true;
    player.health = 100.0f;
    player.inCar = -1;
    player.legAnim = 0;
    player.isMoving = false;
}

// ==================== COLLISION ====================
static bool aabbCollide(float px, float pz, float pr, const AABB& b) {
    float dx = std::max(0.0f, std::max(b.x - b.hw - px, px - (b.x + b.hw)));
    float dz = std::max(0.0f, std::max(b.z - b.hd - pz, pz - (b.z + b.hd)));
    return (dx * dx + dz * dz) < (pr * pr);
}

static bool canMove(float px, float pz, float radius) {
    for (auto& b : buildings) {
        AABB a = b.aabb();
        if (aabbCollide(px, pz, radius, a)) return false;
    }
    return true;
}

// ==================== CALLBACKS ====================
static void framebufferSizeCB(GLFWwindow*, int w, int h) {
    winW = w; winH = h;
    glViewport(0, 0, w, h);
}

static void cursorPosCB(GLFWwindow*, double xp, double yp) {
    if (firstMouse) { mouseX = xp; mouseY = yp; firstMouse = false; return; }
    float dx = (float)(xp - mouseX);
    float dy = (float)(yp - mouseY);
    mouseX = xp; mouseY = yp;
    camYaw += dx * 0.3f;
    camPitch += dy * 0.3f;
    if (camPitch > 80) camPitch = 80;
    if (camPitch < -10) camPitch = -10;
}

static void scrollCB(GLFWwindow*, double, double yoff) {
    camDist -= (float)yoff;
    if (camDist < 3) camDist = 3;
    if (camDist > 20) camDist = 20;
}

static void keyCB(GLFWwindow* w, int key, int, int action, int) {
    if (key >= 0 && key < 512) {
        if (action == GLFW_PRESS) keys[key] = true;
        if (action == GLFW_RELEASE) keys[key] = false;
    }
    if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
        glfwSetWindowShouldClose(w, GLFW_TRUE);
}

// ==================== DRAWING ====================
static void drawHumanoid(Vec3 pos, float angle, Color3 shirt, float legPhase, bool isPlayer) {
    glPushMatrix();
    glTranslatef(pos.x, pos.y, pos.z);
    glRotatef(angle * 180.0f / M_PI, 0, 1, 0);

    // Legs
    float legSwing = sinf(legPhase) * 30.0f;
    setColor(0.2f, 0.2f, 0.6f); // jeans
    glPushMatrix();
    glTranslatef(-0.2f, 0.45f, 0);
    glRotatef(legSwing, 1, 0, 0);
    glTranslatef(0, -0.2f, 0);
    drawBox(0.25f, 0.5f, 0.25f);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.2f, 0.45f, 0);
    glRotatef(-legSwing, 1, 0, 0);
    glTranslatef(0, -0.2f, 0);
    drawBox(0.25f, 0.5f, 0.25f);
    glPopMatrix();

    // Torso
    setColor(shirt.r, shirt.g, shirt.b);
    glPushMatrix();
    glTranslatef(0, 1.0f, 0);
    drawBox(0.5f, 0.6f, 0.3f);
    glPopMatrix();

    // Head
    setColor(0.9f, 0.75f, 0.6f); // skin
    glPushMatrix();
    glTranslatef(0, 1.5f, 0);
    drawBox(0.3f, 0.3f, 0.3f);
    glPopMatrix();

    // Arms
    float armSwing = sinf(legPhase) * 25.0f;
    setColor(shirt.r, shirt.g, shirt.b);
    glPushMatrix();
    glTranslatef(-0.4f, 1.0f, 0);
    glRotatef(-armSwing, 1, 0, 0);
    glTranslatef(0, -0.2f, 0);
    drawBox(0.15f, 0.5f, 0.15f);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.4f, 1.0f, 0);
    glRotatef(armSwing, 1, 0, 0);
    glTranslatef(0, -0.2f, 0);
    drawBox(0.15f, 0.5f, 0.15f);
    glPopMatrix();

    glPopMatrix();
}

static void drawCarModel(Car& c) {
    glPushMatrix();
    glTranslatef(c.pos.x, c.pos.y, c.pos.z);
    glRotatef(c.angle * 180.0f / M_PI, 0, 1, 0);

    // Body
    setColor(c.color.r, c.color.g, c.color.b);
    glPushMatrix();
    glTranslatef(0, 0.4f, 0);
    drawBox(2.0f, 0.6f, 4.0f);
    glPopMatrix();

    // Roof/cabin
    setColor(c.color.r * 0.8f, c.color.g * 0.8f, c.color.b * 0.8f);
    glPushMatrix();
    glTranslatef(0, 0.9f, -0.3f);
    drawBox(1.6f, 0.5f, 2.0f);
    glPopMatrix();

    // Wheels (4)
    setColor(0.15f, 0.15f, 0.15f);
    float wx[] = {-0.9f, 0.9f, -0.9f, 0.9f};
    float wz[] = {-1.3f, -1.3f, 1.3f, 1.3f};
    for (int i = 0; i < 4; i++) {
        glPushMatrix();
        glTranslatef(wx[i], 0.15f, wz[i]);
        drawBox(0.2f, 0.4f, 0.4f);
        glPopMatrix();
    }

    glPopMatrix();
}

static void drawGround() {
    // Grass
    setColor(0.2f, 0.55f, 0.15f);
    glPushMatrix();
    glTranslatef(0, -0.05f, 0);
    drawBox(300, 0.1f, 300);
    glPopMatrix();

    float start = -(CITY_SIZE / 2);

    // Roads (horizontal and vertical)
    setColor(0.25f, 0.25f, 0.25f);
    for (int i = 0; i < GRID; i++) {
        float pos = start + i * (BLOCK_SIZE + ROAD_W) + BLOCK_SIZE;
        // horizontal road
        glPushMatrix();
        glTranslatef(0, 0.01f, pos + ROAD_W/2);
        drawBox(CITY_SIZE + 20, 0.02f, ROAD_W);
        glPopMatrix();
        // vertical road
        glPushMatrix();
        glTranslatef(pos + ROAD_W/2, 0.01f, 0);
        drawBox(ROAD_W, 0.02f, CITY_SIZE + 20);
        glPopMatrix();
    }

    // Sidewalks
    setColor(0.6f, 0.6f, 0.55f);
    for (int i = 0; i < GRID; i++) {
        float pos = start + i * (BLOCK_SIZE + ROAD_W) + BLOCK_SIZE;
        // horizontal sidewalks
        glPushMatrix();
        glTranslatef(0, 0.03f, pos - SIDEWALK_W/2);
        drawBox(CITY_SIZE + 20, 0.06f, SIDEWALK_W);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(0, 0.03f, pos + ROAD_W + SIDEWALK_W/2);
        drawBox(CITY_SIZE + 20, 0.06f, SIDEWALK_W);
        glPopMatrix();
        // vertical sidewalks
        glPushMatrix();
        glTranslatef(pos - SIDEWALK_W/2, 0.03f, 0);
        drawBox(SIDEWALK_W, 0.06f, CITY_SIZE + 20);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(pos + ROAD_W + SIDEWALK_W/2, 0.03f, 0);
        drawBox(SIDEWALK_W, 0.06f, CITY_SIZE + 20);
        glPopMatrix();
    }
}

static void drawBuildings() {
    for (auto& b : buildings) {
        setColor(b.color.r, b.color.g, b.color.b);
        glPushMatrix();
        glTranslatef(b.x, b.h / 2, b.z);
        drawBox(b.w, b.h, b.d);
        glPopMatrix();

        // Windows (simple darker rectangles as small boxes on face)
        setColor(0.3f, 0.5f, 0.7f);
        int floors = (int)(b.h / 3.5f);
        for (int f = 0; f < floors; f++) {
            float wy = 2.0f + f * 3.5f;
            if (wy > b.h - 1) break;
            for (float wx = -b.w/2 + 1.5f; wx < b.w/2 - 0.5f; wx += 3.0f) {
                glPushMatrix();
                glTranslatef(b.x + wx, wy, b.z + b.d/2 + 0.01f);
                drawBox(1.0f, 1.2f, 0.02f);
                glPopMatrix();
                glPushMatrix();
                glTranslatef(b.x + wx, wy, b.z - b.d/2 - 0.01f);
                drawBox(1.0f, 1.2f, 0.02f);
                glPopMatrix();
            }
        }
    }
}

// ==================== HUD (2D overlay) ====================
static void drawQuad2D(float x, float y, float w, float h) {
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x+w, y); glVertex2f(x+w, y+h); glVertex2f(x, y+h);
    glEnd();
}

static void drawHUD() {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix(); glLoadIdentity();
    glOrtho(0, winW, winH, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix(); glLoadIdentity();
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    // Health bar background
    glColor3f(0.3f, 0.0f, 0.0f);
    drawQuad2D(10, 10, 204, 24);
    // Health bar
    float hp = std::max(0.0f, player.health);
    glColor3f(0.1f, 0.8f, 0.1f);
    drawQuad2D(12, 12, hp * 2.0f, 20);

    // Speed indicator when in car
    if (player.inCar >= 0) {
        float spd = fabsf(cars[player.inCar].speed);
        glColor3f(0.1f, 0.1f, 0.3f);
        drawQuad2D(10, 40, 204, 20);
        glColor3f(0.2f, 0.5f, 1.0f);
        drawQuad2D(12, 42, std::min(spd * 8.0f, 200.0f), 16);
    }

    // Minimap (bottom-right)
    float mmSize = 160;
    float mmX = winW - mmSize - 10;
    float mmY = winH - mmSize - 10;

    // Minimap background
    glColor3f(0.15f, 0.35f, 0.1f);
    drawQuad2D(mmX, mmY, mmSize, mmSize);

    float scale = mmSize / CITY_SIZE;
    float offX = mmX + mmSize/2;
    float offY = mmY + mmSize/2;

    // Roads on minimap
    float start = -(CITY_SIZE / 2);
    glColor3f(0.4f, 0.4f, 0.4f);
    for (int i = 0; i < GRID; i++) {
        float pos = start + i * (BLOCK_SIZE + ROAD_W) + BLOCK_SIZE;
        float mp = pos * scale;
        drawQuad2D(offX - mmSize/2, offY + mp, mmSize, ROAD_W * scale);
        drawQuad2D(offX + mp, offY - mmSize/2, ROAD_W * scale, mmSize);
    }

    // Buildings on minimap
    for (auto& b : buildings) {
        glColor3f(b.color.r * 0.7f, b.color.g * 0.7f, b.color.b * 0.7f);
        drawQuad2D(offX + (b.x - b.w/2) * scale, offY + (b.z - b.d/2) * scale, b.w * scale, b.d * scale);
    }

    // Cars on minimap
    for (auto& c : cars) {
        glColor3f(c.color.r, c.color.g, c.color.b);
        drawQuad2D(offX + c.pos.x * scale - 2, offY + c.pos.z * scale - 2, 4, 4);
    }

    // Player on minimap
    Vec3 pp = player.inCar >= 0 ? cars[player.inCar].pos : player.pos;
    glColor3f(1.0f, 1.0f, 0.0f);
    drawQuad2D(offX + pp.x * scale - 3, offY + pp.z * scale - 3, 6, 6);

    // Minimap border
    glColor3f(0.8f, 0.8f, 0.8f);
    glBegin(GL_LINE_LOOP);
    glVertex2f(mmX, mmY); glVertex2f(mmX+mmSize, mmY);
    glVertex2f(mmX+mmSize, mmY+mmSize); glVertex2f(mmX, mmY+mmSize);
    glEnd();

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
}

// ==================== UPDATE ====================
static void update(float dt) {
    gameTime += dt * 0.02f; // slow cycle

    bool eNow = keys[GLFW_KEY_E];
    bool eTap = eNow && !ePrev;
    ePrev = eNow;

    if (player.inCar >= 0) {
        // === DRIVING ===
        Car& c = cars[player.inCar];
        float accel = 0;
        float steer = 0;
        if (keys[GLFW_KEY_W]) accel += 15.0f;
        if (keys[GLFW_KEY_S]) accel -= 10.0f;
        if (keys[GLFW_KEY_A]) steer += 2.5f;
        if (keys[GLFW_KEY_D]) steer -= 2.5f;

        c.speed += accel * dt;
        c.speed *= (1.0f - 1.5f * dt); // friction
        if (fabsf(c.speed) < 0.01f) c.speed = 0;
        if (c.speed > 25) c.speed = 25;
        if (c.speed < -10) c.speed = -10;

        if (fabsf(c.speed) > 0.5f)
            c.angle += steer * dt * (c.speed > 0 ? 1 : -1);

        float nx = c.pos.x + sinf(c.angle) * c.speed * dt;
        float nz = c.pos.z + cosf(c.angle) * c.speed * dt;
        if (canMove(nx, nz, 1.5f)) {
            c.pos.x = nx;
            c.pos.z = nz;
        } else {
            c.speed *= -0.3f;
        }

        player.pos = c.pos;

        // Exit car
        if (eTap) {
            c.occupied = false;
            player.inCar = -1;
            player.pos = c.pos + Vec3{cosf(c.angle) * 2.5f, 0, -sinf(c.angle) * 2.5f};
            player.pos.y = 0;
        }
    } else {
        // === ON FOOT ===
        float speed = keys[GLFW_KEY_LEFT_SHIFT] ? 8.0f : 4.0f;
        float yawRad = camYaw * M_PI / 180.0f;
        Vec3 forward = {sinf(yawRad), 0, cosf(yawRad)};
        Vec3 right = {cosf(yawRad), 0, -sinf(yawRad)};
        Vec3 move = {0, 0, 0};

        if (keys[GLFW_KEY_W]) move += forward;
        if (keys[GLFW_KEY_S]) move = move - forward;
        if (keys[GLFW_KEY_A]) move += right;
        if (keys[GLFW_KEY_D]) move = move - right;

        player.isMoving = (move.length() > 0.01f);
        if (player.isMoving) {
            move = move.normalized() * speed;
            player.yaw = atan2f(move.x, move.z);
            float nx = player.pos.x + move.x * dt;
            float nz = player.pos.z + move.z * dt;
            if (canMove(nx, nz, 0.4f)) {
                player.pos.x = nx;
                player.pos.z = nz;
            }
            player.legAnim += dt * speed * 1.5f;
        }

        // Jump
        if (keys[GLFW_KEY_SPACE] && player.onGround) {
            player.vy = 6.0f;
            player.onGround = false;
        }
        player.vy -= 15.0f * dt; // gravity
        player.pos.y += player.vy * dt;
        if (player.pos.y <= 0) {
            player.pos.y = 0;
            player.vy = 0;
            player.onGround = true;
        }

        // Enter car
        if (eTap) {
            for (int i = 0; i < (int)cars.size(); i++) {
                Vec3 d = player.pos - cars[i].pos;
                if (d.length() < 4.0f && !cars[i].occupied) {
                    player.inCar = i;
                    cars[i].occupied = true;
                    break;
                }
            }
        }
    }

    // Update NPCs
    for (auto& n : npcs) {
        n.dirChangeTimer -= dt;
        if (n.dirChangeTimer <= 0) {
            n.angle = ((float)(rand() % 360)) * M_PI / 180.0f;
            n.dirChangeTimer = 2.0f + (rand() % 50) / 10.0f;
        }
        float npcSpeed = 2.0f;
        float nx = n.pos.x + sinf(n.angle) * npcSpeed * dt;
        float nz = n.pos.z + cosf(n.angle) * npcSpeed * dt;
        // Keep in city bounds and avoid buildings
        float bound = CITY_SIZE / 2 - 5;
        if (nx > -bound && nx < bound && nz > -bound && nz < bound && canMove(nx, nz, 0.4f)) {
            n.pos.x = nx;
            n.pos.z = nz;
        } else {
            n.angle += M_PI; // turn around
        }
        n.legAnim += dt * npcSpeed * 1.5f;
    }
}

// ==================== MAIN ====================
int main() {
    if (!glfwInit()) return 1;

    GLFWwindow* window = glfwCreateWindow(winW, winH, "GTA City - C++", nullptr, nullptr);
    if (!window) { glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebufferSizeCB);
    glfwSetCursorPosCallback(window, cursorPosCB);
    glfwSetScrollCallback(window, scrollCB);
    glfwSetKeyCallback(window, keyCB);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);

    generateCity();

    double lastTime = glfwGetTime();

    while (!glfwWindowShouldClose(window)) {
        double now = glfwGetTime();
        float dt = (float)(now - lastTime);
        lastTime = now;
        if (dt > 0.05f) dt = 0.05f; // cap

        glfwPollEvents();
        update(dt);

        // Day/night cycle
        float dayPhase = sinf(gameTime) * 0.5f + 0.5f; // 0=night, 1=day
        float skyR = 0.05f + dayPhase * 0.4f;
        float skyG = 0.05f + dayPhase * 0.55f;
        float skyB = 0.15f + dayPhase * 0.65f;
        glClearColor(skyR, skyG, skyB, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // Lighting
        float lightAmb[] = {0.15f + dayPhase * 0.2f, 0.15f + dayPhase * 0.2f, 0.15f + dayPhase * 0.15f, 1};
        float lightDiff[] = {0.3f + dayPhase * 0.7f, 0.3f + dayPhase * 0.65f, 0.25f + dayPhase * 0.55f, 1};
        float lightPos[] = {50.0f, 80.0f + dayPhase * 40.0f, 30.0f, 1.0f};
        glLightfv(GL_LIGHT0, GL_AMBIENT, lightAmb);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, lightDiff);
        glLightfv(GL_LIGHT0, GL_POSITION, lightPos);

        // Camera
        Vec3 target = player.inCar >= 0 ? cars[player.inCar].pos + Vec3{0, 1.5f, 0} : player.pos + Vec3{0, 1.2f, 0};
        float cYawRad = camYaw * M_PI / 180.0f;
        float cPitchRad = camPitch * M_PI / 180.0f;
        Vec3 camOff = {
            -sinf(cYawRad) * cosf(cPitchRad) * camDist,
            sinf(cPitchRad) * camDist,
            -cosf(cYawRad) * cosf(cPitchRad) * camDist
        };
        Vec3 eye = target + camOff;

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        myPerspective(60.0f, (float)winW / (float)winH, 0.1f, 500.0f);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        myLookAt(eye, target, {0, 1, 0});

        // Draw world
        drawGround();
        drawBuildings();

        for (auto& c : cars) drawCarModel(c);

        for (auto& n : npcs)
            drawHumanoid(n.pos, n.angle, n.shirtColor, n.legAnim, false);

        // Draw player (only when on foot)
        if (player.inCar < 0)
            drawHumanoid(player.pos, player.yaw, {0.8f, 0.3f, 0.1f}, player.isMoving ? player.legAnim : 0, true);

        drawHUD();

        glfwSwapBuffers(window);
    }

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
