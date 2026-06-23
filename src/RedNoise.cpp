#include <CanvasTriangle.h>
#include <DrawingWindow.h>
#include <Utils.h>
#include <fstream>
#include <vector>
#include <glm/glm.hpp>
#include <CanvasPoint.h>
#include <Colour.h>
#include <math.h>
#include <CanvasTriangle.h>
#include <TextureMap.h>
#include <ModelTriangle.h>
#include <RayTriangleIntersection.h>
#include <TexturePoint.h>

//original WIDTH = 320, HEIGHT = 240
#define WIDTH 640
#define HEIGHT 480
float depthBuffer[HEIGHT][WIDTH];
glm::vec3 cameraPosition(0.0, 0.0, 4.0);
float focalLength = 2;
glm::mat3 cameraOrientation(1, 0, 0,
0, 1, 0,
0, 0, 1);
glm::vec3 up(0, 1, 0);
int orbit = -1;
glm::vec3 lightPosition(0, 0.7, 0);
int render = 0;
glm::vec3 cameraTarget(0.0, 0.0, 0.0);
float currentFOV = 60.0f;
float animationTime = 0.0f;
int totalFrames = 225;
int currentFrame = 0;
std::vector<glm::vec3> dollyPositions;
std::vector<float> fovValues;
std::vector<float> orbitAngles;
bool animationActive = false;
const float animationDuration = 8.0f;
const float fps = 15.0f;


std::vector<float> interpolateSingleFloats(float from, float to, float numberOfValues) {
	std::vector<float> valueList;
	float gap = (to - from) / (numberOfValues -1);
	float count = from;
	for (int i = 0; i < numberOfValues; i++) {
	valueList.push_back(count);
	count += gap;
	}
	return valueList;
}



std::vector<glm::vec3> interpolateThreeElementValues(glm::vec3 to, glm::vec3 from, float numberOfValues) {
    std::vector<glm::vec3> count;
    glm::vec3 gap, current;
    for(int i = 0; i < 3; i++) {
    gap[i] = (to[i] - from[i]) / (numberOfValues - 1);
    }
    current = from;
    for(int i = 0; i < numberOfValues; i++) {
        count.push_back(current);
        current += gap;
    }
    return count;
}

void drawColumn(std::vector<glm::vec3> column, int x, DrawingWindow &window) {
for (int y = 0; y < HEIGHT; y++) {
    uint32_t colour = (255 << 24) + (int(column[y].x) << 16) + (int(column[y].y) << 8) + int(column[y].z);
    window.setPixelColour(x, y, colour);
    }
}

void drawLine(struct CanvasPoint to,struct CanvasPoint from, struct Colour colour, DrawingWindow &window) {
    float xDiff = to.x - from.x;
    float yDiff = to.y - from.y;
    float noOfSteps = std::max(abs(xDiff), abs(yDiff));
    float xStepSize = xDiff/noOfSteps;
    float yStepSize = yDiff/noOfSteps;
    for(float i = 0; i <= noOfSteps; i++) {
        float x = from.x + (xStepSize * i);
        float y = from.y + (yStepSize * i);
        uint32_t colours = 0xffffff;
        window.setPixelColour(int(x), int(y), colours);
    }


}


void drawTriangle(struct CanvasPoint v0, struct CanvasPoint v1, struct CanvasPoint v2, DrawingWindow &window) {
    struct Colour colour = {1, 1, 1};
    drawLine(v0, v1, colour, window);
    drawLine(v0, v2, colour, window);
    drawLine(v1, v2, colour, window);

}


float interpolateZ(CanvasPoint a, CanvasPoint b, int y) {
    float aDepth = (a.depth > 1e-6f) ? 1/a.depth : 1e6f;
    float bDepth = (b.depth > 1e-6f) ? 1/b.depth : 1e6f;
    float dy = b.y - a.y;
    float proportion = (y - a.y) / dy;
    if (proportion < 0) proportion = 0;
    if (proportion > 1) proportion = 1;
    float inverse = aDepth + proportion * (bDepth - aDepth);
    return 1/inverse;
}

int interpolateX(CanvasPoint top, CanvasPoint bottom, int y) {
    float dy = bottom.y - top.y;
    float proportion = (float)(y - top.y) / dy;
    if (proportion < 0) proportion = 0;
    if (proportion > 1) proportion = 1;
    float x = top.x + (bottom.x - top.x) * proportion;
    return (int)x;
}

void rasterizeTop(struct CanvasPoint top, struct CanvasPoint mid, struct CanvasPoint v3, DrawingWindow &window, uint32_t colours) {
    int left;
    int right;
    float leftDepth;
    float rightDepth;
    if (top.y > mid.y) std::swap(top, mid);
    int yTop = (int)ceil(top.y);
    int yBot = (int)floor(mid.y);
    yTop = std::max(0, yTop);
    yBot = std::min(HEIGHT - 1, yBot);
    for(int y = yTop; y <= yBot; y++) {
        leftDepth = interpolateZ(top, mid, y);
        rightDepth = interpolateZ(top, v3, y);
        left = (int)floorf(interpolateX(top, mid, y));
        right = (int)ceilf(interpolateX(top, v3, y));
        if (left > right) std::swap(left, right);
        for(int x = left; x <= right; x++) {
            float proportion = (float)(x - left) / (right - left);
            float leftInvZ  = 1.0f / leftDepth;
            float rightInvZ = 1.0f / rightDepth;
            float invZ = leftInvZ + proportion * (rightInvZ - leftInvZ);
            float pixelDepth = 1.0f / invZ;
            if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT && depthBuffer[y] != nullptr) {
                if (pixelDepth < depthBuffer[y][x]) {
                    window.setPixelColour(x, y, colours);
                    depthBuffer[y][x] = pixelDepth;
                }
            }
        }
    }
}

void rasterizeBottom(struct CanvasPoint mid, struct CanvasPoint v3, struct CanvasPoint bot, DrawingWindow &window, uint32_t colours) {
    int left;
    int right;
    float leftDepth;
    float rightDepth;
    int yMid = (int)ceil(mid.y);
    int yBot = (int)floor(bot.y);
    yMid = std::max(0, yMid);
    yBot = std::min(HEIGHT - 1, yBot);
    if (mid.y != bot.y) {
        for (int y = yMid; y <= yBot; y++) {
            leftDepth = interpolateZ(mid, bot, y);
            rightDepth = interpolateZ(v3, bot, y);
            left = (int)floorf(interpolateX(mid, bot, y));
            right = (int)ceilf(interpolateX(v3, bot, y));
            if (left > right) std::swap(left, right);
            for(int x = left; x <= right; x++) {
                float proportion = (float)(x - left) / (right - left);
                float leftInvZ  = 1.0f / leftDepth;
                float rightInvZ = 1.0f / rightDepth;
                float invZ = leftInvZ + proportion * (rightInvZ - leftInvZ);
                float pixelDepth = 1.0f / invZ;
                if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT && depthBuffer[y] != nullptr) {
                    if (pixelDepth < depthBuffer[y][x]) {
                        window.setPixelColour(x, y, colours);
                        depthBuffer[y][x] = pixelDepth;
                    }
                }
            }
        }
    }
}

void rasterizeBoth(struct CanvasPoint mid, struct CanvasPoint bot, struct CanvasPoint top, struct CanvasPoint v3, DrawingWindow &window, uint32_t colours) {
    rasterizeTop(top, mid, v3, window, colours);
    rasterizeBottom(mid, v3, bot, window, colours);
}

void rasterizeTopTextured(struct CanvasPoint top, struct CanvasPoint mid, struct CanvasPoint v3, DrawingWindow &window, TextureMap& texture) {
    int left;
    int right;
    float leftDepth;
    float rightDepth;
    TexturePoint leftT, rightT;
    if (top.y > mid.y) std::swap(top, mid);
    int yTop = (int)ceil(top.y);
    int yBot = (int)ceil(mid.y);
    yTop = std::max(0, yTop);
    yBot = std::min(HEIGHT - 1, yBot);
    for(int y = yTop; y < yBot; y++) {
        leftDepth = interpolateZ(top, mid, y);
        rightDepth = interpolateZ(top, v3, y);
        left = (int)floorf(interpolateX(top, mid, y));
        right = (int)ceilf(interpolateX(top, v3, y));
        float tLeft = (y - top.y) / (mid.y - top.y);
        float tRight = (y - top.y) / (v3.y - top.y);
        leftT.x = top.texturePoint.x + tLeft * (mid.texturePoint.x - top.texturePoint.x);
        leftT.y = top.texturePoint.y + tLeft * (mid.texturePoint.y - top.texturePoint.y);
        rightT.x = top.texturePoint.x + tRight * (v3.texturePoint.x - top.texturePoint.x);
        rightT.y = top.texturePoint.y + tRight * (v3.texturePoint.y - top.texturePoint.y);
        if (left > right) {
            std::swap(left, right);
            std::swap(leftDepth, rightDepth);
            std::swap(leftT, rightT);
        }
        for(int x = left; x <= right; x++) {
            float proportion = (right == left) ? 0.0f : (float)(x - left) / (right - left);
            float leftInvZ  = 1.0f / leftDepth;
            float rightInvZ = 1.0f / rightDepth;
            float invZ = leftInvZ + proportion * (rightInvZ - leftInvZ);
            float pixelDepth = 1.0f / invZ;
            if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT && depthBuffer[y] != nullptr) {
                if (pixelDepth < depthBuffer[y][x]) {
                    float u = leftT.x + proportion * (rightT.x - leftT.x);
                    float v = leftT.y + proportion * (rightT.y - leftT.y);
                    int texX = std::round(u * (texture.width - 1));
                    int texY = std::round(v * (texture.height - 1));
                    texX = std::max(0, std::min((int)texture.width - 1, texX));
                    texY = std::max(0, std::min((int)texture.height - 1, texY));
                    uint32_t colour = texture.pixels[texY * texture.width + texX];
                    window.setPixelColour(x, y, colour);
                    depthBuffer[y][x] = pixelDepth;
                }
            }
        }
    }
}

void rasterizeBottomTextured(struct CanvasPoint mid, struct CanvasPoint v3, struct CanvasPoint bot, DrawingWindow &window, TextureMap& texture) {
    int left;
    int right;
    float leftDepth;
    float rightDepth;
    TexturePoint leftT, rightT;
    int yMid = (int)ceil(mid.y);
    int yBot = (int)floor(bot.y);
    yMid = std::max(0, yMid);
    yBot = std::min(HEIGHT - 1, yBot);
    if (mid.y != bot.y) {
        for (int y = yMid; y <= yBot; y++) {
            leftDepth = interpolateZ(mid, bot, y);
            rightDepth = interpolateZ(v3, bot, y);
            left = (int)floorf(interpolateX(mid, bot, y));
            right = (int)ceilf(interpolateX(v3, bot, y));
            float tLeft = (y - mid.y) / (bot.y - mid.y);
            float tRight = (y - v3.y) / (bot.y - v3.y);
            leftT.x = mid.texturePoint.x + tLeft * (bot.texturePoint.x - mid.texturePoint.x);
            leftT.y = mid.texturePoint.y + tLeft * (bot.texturePoint.y - mid.texturePoint.y);
            rightT.x = v3.texturePoint.x + tRight * (bot.texturePoint.x - v3.texturePoint.x);
            rightT.y = v3.texturePoint.y + tRight * (bot.texturePoint.y - v3.texturePoint.y);
            if (left > right) {
                std::swap(left, right);
                std::swap(leftDepth, rightDepth);
                std::swap(leftT, rightT);
            }
            for(int x = left; x <= right; x++) {
                float proportion = (right == left) ? 0.0f : (float)(x - left) / (right - left);
                float leftInvZ  = 1.0f / leftDepth;
                float rightInvZ = 1.0f / rightDepth;
                float invZ = leftInvZ + proportion * (rightInvZ - leftInvZ);
                float pixelDepth = 1.0f / invZ;
                if (x >= 0 && x < WIDTH && y >= 0 && y < HEIGHT && depthBuffer[y] != nullptr) {
                    if (pixelDepth < depthBuffer[y][x]) {
                        float u = leftT.x + proportion * (rightT.x - leftT.x);
                        float v = leftT.y + proportion * (rightT.y - leftT.y);
                        int texX = std::round(u * (texture.width - 1));
                        int texY = std::round(v * (texture.height - 1));
                        texX = std::max(0, std::min((int)texture.width - 1, texX));
                        texY = std::max(0, std::min((int)texture.height - 1, texY));
                        uint32_t colour = texture.pixels[texY * texture.width + texX];
                        window.setPixelColour(x, y, colour);
                        depthBuffer[y][x] = pixelDepth;
                    }
                }
            }
        }
    }
}

void rasterizeBothTexture(DrawingWindow &window, struct CanvasPoint mid, struct CanvasPoint bot, struct CanvasPoint top, struct CanvasPoint v3, TextureMap& cobbles) {
    rasterizeTopTextured(top, mid, v3, window, cobbles);
    rasterizeBottomTextured(mid, v3, bot, window, cobbles);
}




void fillTriangle(DrawingWindow &window, struct CanvasPoint top, struct CanvasPoint mid, struct CanvasPoint bot, struct Colour colour) {
    uint32_t colours = (255 << 24) + (int(colour.red) << 16) + (int(colour.green) << 8) + int(colour.blue);
    std::vector<CanvasPoint> vertices {top, mid, bot};
    std::sort(vertices.begin(), vertices.end(),
        [](const CanvasPoint &a, const CanvasPoint &b) {return a.y < b.y;});
    top = vertices[0];
    mid = vertices[1];
    bot = vertices[2];
    struct CanvasPoint v3;
    v3.y = mid.y;
    float proportion = (mid.y - top.y) / (bot.y - top.y);
    v3.x = top.x + (proportion * (bot.x - top.x));
    float topInvZ = 1.0f / top.depth;
    float botInvZ = 1.0f / bot.depth;
    float v3InvZ = topInvZ + proportion * (botInvZ - topInvZ);
    v3.depth = 1.0f / v3InvZ;
    rasterizeBoth(mid, bot, top, v3, window, colours);
}

struct CanvasPoint projectVertexOntoCanvasPoint(glm::vec3 cameraPosition, float focalLength, glm::vec3 vertexPosition) {
    struct CanvasPoint vertex;
    float scalingFactor = WIDTH/2;
    glm::vec3 newPos = cameraOrientation * (vertexPosition - cameraPosition);
    if (newPos.z >= 0) {
        vertex.x = -1;
        vertex.y = -1; //CANT SEE!!!
        vertex.depth = -1;
        return vertex;
        }
    vertex.x =  WIDTH/2 + (focalLength * (newPos.x / -newPos.z) * scalingFactor);
    vertex.y =  HEIGHT/2 + (focalLength * (newPos.y / newPos.z) * scalingFactor);
    vertex.depth = -newPos[2];
    return vertex;
}

glm::mat3 lookAt() {
    glm::vec3 forward = glm::normalize(cameraTarget - cameraPosition);
    glm::vec3 right = glm::normalize(glm::cross(up, forward));
    glm::vec3 cameraUp = glm::cross(right, forward);
    glm::mat3 orientMatrix(
    right.x, -cameraUp.x, -forward.x,
    right.y, -cameraUp.y, -forward.y, //dont change, weird (keep x)
    right.z, -cameraUp.z, -forward.z);
    return orientMatrix;
}


void orbitWorld() {
    float angle = glm::radians(2.0f);
    glm::mat3 yRotate(
        cos(angle), 0, -sin(angle),
        0, 1, 0,
        sin(angle), 0, cos(angle)
    );
    cameraPosition = yRotate * cameraPosition;
}

void textureTriangle(DrawingWindow& window, CanvasPoint top, CanvasPoint mid, CanvasPoint bot, TextureMap& cobbles) {
    std::vector<CanvasPoint> vertices {top, mid, bot};
    std::sort(vertices.begin(), vertices.end(),
        [](const CanvasPoint &a, const CanvasPoint &b) {return a.y < b.y;});
    top = vertices[0];
    mid = vertices[1];
    bot = vertices[2];
    struct CanvasPoint v3;
    v3.y = mid.y;
    float proportion = (mid.y - top.y) / (bot.y - top.y);
    v3.x = top.x + (proportion * (bot.x - top.x));
    float topInvZ = 1.0f / top.depth;
    float botInvZ = 1.0f / bot.depth;
    float v3InvZ = topInvZ + proportion * (botInvZ - topInvZ);
    v3.depth = 1.0f / v3InvZ;
    v3.texturePoint.x = top.texturePoint.x + (proportion * (bot.texturePoint.x - top.texturePoint.x));
    v3.texturePoint.y = top.texturePoint.y + (proportion * (bot.texturePoint.y - top.texturePoint.y));
    rasterizeBothTexture(window, mid, bot, top, v3, cobbles);
}

void drawRasterisedScene(DrawingWindow &window, glm::vec3 cameraPosition, float focalLength, std::vector<ModelTriangle> triangles, TextureMap& cobbles) {
    window.clearPixels();
    for (int y = 0; y < HEIGHT; y++) {
        for (int x = 0; x < WIDTH; x++) {
            depthBuffer[y][x] = 999;
        }
    }
    struct CanvasPoint currentPixelX;
    struct CanvasPoint currentPixelY;
    struct CanvasPoint currentPixelZ;
    for (int i = 0; i < triangles.size(); i++) {
        currentPixelX = projectVertexOntoCanvasPoint(cameraPosition, focalLength, triangles[i].vertices[0]);
        currentPixelY = projectVertexOntoCanvasPoint(cameraPosition, focalLength, triangles[i].vertices[1]);
        currentPixelZ = projectVertexOntoCanvasPoint(cameraPosition, focalLength, triangles[i].vertices[2]);
        if (triangles[i].texturePoints[0].x != 0) {
            currentPixelX.texturePoint = triangles[i].texturePoints[0];
            currentPixelY.texturePoint = triangles[i].texturePoints[1];
            currentPixelZ.texturePoint = triangles[i].texturePoints[2];
            if (render == 0) {
                    textureTriangle(window, currentPixelX, currentPixelY, currentPixelZ, cobbles);
                } else {
                    drawTriangle(currentPixelX, currentPixelY, currentPixelZ, window);
                }
        }
        struct Colour colour = triangles[i].colour;
        if (render == 0) {fillTriangle(window, currentPixelX, currentPixelY, currentPixelZ, colour);}
        else {drawTriangle(currentPixelX, currentPixelY, currentPixelZ, window);}
    }

    if (orbit > 0) {
        orbitWorld();
        cameraOrientation = lookAt();
    }
}

struct RayTriangleIntersection getClosestIntersection(glm::vec3 rayDirection,  std::vector<ModelTriangle> triangles, glm::vec3 origin, int currentTriangle) {
    float t;
    float u;
    float v;
    struct RayTriangleIntersection intersection;
    intersection.distanceFromCamera = 999;
    intersection.triangleIndex = -1;
    for(size_t i = 0; i < triangles.size(); i++) {
        if (i == currentTriangle) continue;

        glm::vec3 e0 = triangles[i].vertices[1] - triangles[i].vertices[0];
        glm::vec3 e1 = triangles[i].vertices[2] - triangles[i].vertices[0];
        glm::vec3 SPVector = origin - triangles[i].vertices[0];
        glm::mat3 DEMatrix(-rayDirection, e0, e1);
        glm::vec3 possibleSolution = glm::inverse(DEMatrix) * SPVector;
        t = possibleSolution[0];
        u = possibleSolution[1];
        v = possibleSolution[2];
        float check = 0.0001f;
        if (t < intersection.distanceFromCamera && t >= check) {
            if (u >= 0 && u <= 1 && v >= 0 && v <= 1 && u + v <= 1){
                intersection.distanceFromCamera = t;
                intersection.intersectionPoint = triangles[i].vertices[0] + (u * e0) + (v * e1);
                intersection.intersectedTriangle = triangles[i];
                intersection.triangleIndex = i;
                float w = 1 - u - v;
                intersection.barycentric = glm::vec3(w, u, v);
            }
        }
    }
    return intersection;
}

glm::vec3 getRayDirection(int x, int y) {
    float sf = 2;
    float dx = (x + 0.5) / WIDTH * 2 - 1;
    float dy = 1 - ((y + 0.5) / HEIGHT * 2 - 1) - 1;
    float ratio = float(WIDTH) / float(HEIGHT);
    glm::vec3 localDirection(-dx * ratio, dy, -sf);
    glm::mat3 orientMatrix = lookAt();
    glm::vec3 worldDirection = orientMatrix * localDirection;
    return glm::normalize(worldDirection);
}

float calculateBrightness(glm::vec3 lightPosition, glm::vec3 surface, float brightness) {
    float lightDistance = glm::length(lightPosition - surface);
    float intensity = 10 / (M_PI * lightDistance * lightDistance);
    intensity = glm::clamp(intensity, 0.0f, 1.0f);
    return intensity;
}

float calculateIncidentAngle(glm::vec3 normal, glm::vec3 lightPosition, glm::vec3 surface) {
    glm::vec3 lightDirection = glm::normalize(lightPosition - surface);
    float dot = glm::dot(lightDirection, normal);
    return glm::clamp(dot, 0.0f, 1.0f);
}

float calculateSpecular(glm::vec3 normal, glm::vec3 lightPosition, glm::vec3 surface) {
    glm::vec3 incident = glm::normalize(lightPosition - surface);
    glm::vec3 reflection = incident - 2.0f * normal * glm::dot(incident, normal);
    glm::vec3 view = glm::normalize(cameraPosition - surface);
    float specular = glm::max(glm::dot(reflection, view), 0.0f);
    return pow(specular,  256);
}


void drawRayTrace(DrawingWindow &window, glm::vec3 cameraPosition, float focalLength, std::vector<ModelTriangle> triangles) {
    float brightness = 1;
    float intensity;
    float angle;
    float specular;
    float ambience = 0.2;
    for(int y = 0; y < HEIGHT; y++) {
        for(int x = 0; x < WIDTH; x++) {
        glm::vec3 rayDirection = getRayDirection(x, y);
        struct RayTriangleIntersection pixel = getClosestIntersection(rayDirection, triangles, cameraPosition, -1);

        if (pixel.triangleIndex != -1) {
        glm::vec3 surface = pixel.intersectionPoint;
        glm::vec3 lightDirection = glm::normalize(lightPosition - surface);
        glm::vec3 b = pixel.barycentric;
        glm::vec3 n0 = pixel.intersectedTriangle.vertexNormal[0];
        glm::vec3 n1 = pixel.intersectedTriangle.vertexNormal[1];
        glm::vec3 n2 = pixel.intersectedTriangle.vertexNormal[2];
        glm::vec3 normal = b.x * n0 + b.y * n1 + b.z * n2;
        normal = glm::normalize(normal);
        float lift = 0.01f;
        glm::vec3 origin = surface + lift * normal;
        struct RayTriangleIntersection shadowRay = getClosestIntersection(lightDirection, triangles, origin, pixel.triangleIndex);
        float lightDistance = glm::length(lightPosition - surface);
        intensity = calculateBrightness(lightPosition, surface, brightness);
        angle = calculateIncidentAngle(normal, lightPosition, surface);
        specular = calculateSpecular(normal, lightPosition, surface);
        intensity = (intensity * angle) + ambience;
        struct Colour colour = pixel.intersectedTriangle.colour;
        uint32_t colours;
        if (shadowRay.triangleIndex == -1 || shadowRay.distanceFromCamera > lightDistance) {
            colour.red = glm::clamp(colour.red * intensity + 255.0f * specular, 0.0f, 255.0f);
            colour.green = glm::clamp(colour.green * intensity + 255.0f * specular, 0.0f, 255.0f);
            colour.blue = glm::clamp(colour.blue * intensity + 255.0f * specular, 0.0f, 255.0f);
            colours = (255 << 24) + (int(colour.red) << 16) + (int(colour.green) << 8) + int(colour.blue);
            window.setPixelColour(x, y, colours);
        }
        else {
            colour.red = glm::clamp(colour.red * ambience, 0.0f, 255.0f);
            colour.green = glm::clamp(colour.green * ambience, 0.0f, 255.0f);
            colour.blue = glm::clamp(colour.blue * ambience, 0.0f, 255.0f);
            colours = (255 << 24) + (int(colour.red) <<16) + (int(colour.green) << 8) + int(colour.blue);
            window.setPixelColour(x, y, colours);
        }
            }
        }
    }

    if (orbit > 0) {
        orbitWorld();
        cameraOrientation = lookAt();
    }
}


void updateCameraAnimation() {
    animationTime += 1.0f / fps;
    float dollyDuration = animationDuration / 2.0f;
    if (animationTime < dollyDuration) {
        float k = animationTime / dollyDuration;
        k = k * k * (3.0f - 2.0f * k);
        float startZ = 4.0f;
        float endZ = 6.0f;
        cameraPosition = glm::vec3(0, 0, glm::mix(startZ, endZ, k));
        cameraTarget = glm::vec3(0, 0, 0);
        currentFOV = glm::mix(60.0f, 30.0f, k);
        return;
    }
    if (animationTime < animationDuration) {
        float k = (animationTime - dollyDuration) / dollyDuration;
        k = k * k * (3.0f - 2.0f * k);
        float startZ = 6.0f;
        float endZ = 4.0f;
        cameraPosition = glm::vec3(0, 0, glm::mix(startZ, endZ, k));
        cameraTarget = glm::vec3(0, 0, 0);
        currentFOV = glm::mix(30.0f, 60.0f, k);
        return;
    }

    float orbitPeriod = 6.0f;
    float orbitRadius = 4.0f;
    float orbitTime = animationTime - animationDuration;
    float angle = orbitTime * (2.0f * M_PI / orbitPeriod);
    cameraPosition = glm::vec3(
        orbitRadius * sin(angle),
        0.0f,
        orbitRadius * cos(angle)
    );
    cameraTarget = glm::vec3(0, 0, 0);
    currentFOV   = 60.0f;
}

void draw(DrawingWindow &window, glm::vec3 cameraPosition, float focalLength, std::vector<ModelTriangle> triangles, TextureMap& cobbles) {
    window.clearPixels();
    if(render == 2) {
        drawRayTrace(window, cameraPosition, focalLength, triangles);
        }
    else {
        drawRasterisedScene(window, cameraPosition, focalLength, triangles, cobbles);
    }
}


struct Colour pickColour(std::string tokenColour, std::vector<Colour> colours) {
    for (int i = 0; i < colours.size(); i++) {
    if (colours[i].name == tokenColour) {
    struct Colour placeholder = colours[i];
    return placeholder;
        }
    }
    return colours[0];
}


void changeRender() {
    render = (render + 1) % 3;
}


void setupCameraAnimation() {
    dollyPositions.clear();
    fovValues.clear();
    orbitAngles.clear();
    int dollyFrames = totalFrames / 2;
    glm::vec3 startPos = glm::vec3(0, 0, 4.0);
    glm::vec3 endPos   = glm::vec3(0, 0, 6.0);
    dollyPositions = interpolateThreeElementValues(endPos, startPos, dollyFrames);
    fovValues = interpolateSingleFloats(60.0f, 30.0f, dollyFrames);
    int orbitFrames = totalFrames - dollyFrames;
    float orbitStart = 0.0f;
    float orbitEnd = glm::radians(360.0f);
    orbitAngles = interpolateSingleFloats(orbitStart, orbitEnd, orbitFrames);
    currentFrame = 0;
    animationActive = true;
}

void handleEvent(SDL_Event event, DrawingWindow &window) {
	if (event.type == SDL_KEYDOWN) {
	    if (event.key.keysym.sym == SDLK_m) {
            setupCameraAnimation();
            }
		if (event.key.keysym.sym == SDLK_LEFT) {
		    glm::vec3 left(-0.5, 0.0, 0.0);
		    cameraPosition = cameraPosition + left;
		    cameraTarget += left;
		}
		else if (event.key.keysym.sym == SDLK_RIGHT) {
		    glm::vec3 right(0.5, 0.0, 0.0);
		    cameraPosition += right;
		    cameraTarget += right;
		}
		else if (event.key.keysym.sym == SDLK_UP)  {
		    glm::vec3 up(0.0, 0.5, 0.0);
		    cameraPosition = cameraPosition + up;
		    cameraTarget += up;
	    }
		else if (event.key.keysym.sym == SDLK_DOWN) {
		    glm::vec3 down(0.0, -0.5, 0.0);
            cameraPosition = cameraPosition + down;
            cameraTarget += down;
		}
		else if (event.key.keysym.sym == SDLK_f) {
            glm::vec3 forward(0.0, 0, -0.5);
            cameraPosition = cameraPosition + forward;
            cameraTarget += forward;
        }
        else if (event.key.keysym.sym == SDLK_b) {
            glm::vec3 back(0.0, 0, 0.5);
            cameraPosition = cameraPosition + back;
            cameraTarget += back;
        }
        if (render != 2) {
             if (event.key.keysym.sym == SDLK_q) {
                glm::vec3 newPos = cameraPosition;
                float angle = glm::radians(5.0);
                glm::mat3 xRotate(1, 0, 0,
                0, cos(angle), sin(angle),
                0, -sin(angle), cos(angle)
                );
                newPos = xRotate * newPos;
                cameraPosition = newPos + glm::vec3(0,0,0);
            }
            else if (event.key.keysym.sym == SDLK_e) {
                glm::vec3 newPos = cameraPosition;
                float angle = glm::radians(-5.0);
                glm::mat3 xRotate(1, 0, 0,
                0, cos(angle), sin(angle),
                0, -sin(angle), cos(angle)
                );
                newPos = xRotate * newPos;
                cameraPosition = newPos + glm::vec3(0,0,0);
            }
            else if (event.key.keysym.sym == SDLK_d) {
                glm::vec3 newPos = cameraPosition;
                float angle = glm::radians(5.0);
                glm::mat3 yRotate(cos(angle), 0, -sin(angle),
                0, 1, 0,
                sin(angle), 0, cos(angle)
                );
                newPos = yRotate * newPos;
                cameraPosition = newPos + glm::vec3(0,0,0);
            }
            else if (event.key.keysym.sym == SDLK_a) {
                glm::vec3 newPos = cameraPosition;
                float angle = glm::radians(-5.0);
                glm::mat3 yRotate(cos(angle), 0, -sin(angle),
                0, 1, 0,
                sin(angle), 0, cos(angle)
                );
                newPos = yRotate * newPos;
                cameraPosition = newPos + glm::vec3(0,0,0);
            }
            else if (event.key.keysym.sym == SDLK_z) {
                float angle = glm::radians(5.0);
                glm::mat3 xRotate(1, 0, 0,
                    0, cos(angle), sin(angle),
                    0, -sin(angle), cos(angle)
                    );
                cameraOrientation = xRotate * cameraOrientation;
            }
            else if (event.key.keysym.sym == SDLK_c) {
            float angle = glm::radians(-5.0);
            glm::mat3 xRotate(1, 0, 0,
                0, cos(angle), sin(angle),
                0, -sin(angle), cos(angle)
                );
            cameraOrientation = xRotate * cameraOrientation;
            }
            else if (event.key.keysym.sym == SDLK_s) {
            float angle = glm::radians(5.0);
            glm::mat3 yRotate(cos(angle), 0, -sin(angle),
                0, 1, 0,
                sin(angle), 0, cos(angle)
                );
            cameraOrientation = yRotate * cameraOrientation;
            }
            else if (event.key.keysym.sym == SDLK_x) {
                float angle = glm::radians(-5.0);
                glm::mat3 yRotate(cos(angle), 0, -sin(angle),
                    0, 1, 0,
                    sin(angle), 0, cos(angle)
                    );
                cameraOrientation = yRotate * cameraOrientation;
                }
            }
        else {
            if (event.key.keysym.sym == SDLK_q) {
                float angle = glm::radians(5.0);
                glm::mat3 xRotate(1, 0, 0,
                0, cos(angle), sin(angle),
                0, -sin(angle), cos(angle)
                );
                glm::vec3 direction = cameraTarget - cameraPosition;
                direction = xRotate * direction;
                cameraTarget = cameraPosition + direction;
            }
            else if (event.key.keysym.sym == SDLK_e) {
                float angle = glm::radians(-5.0);
                glm::mat3 xRotate(1, 0, 0,
                0, cos(angle), sin(angle),
                0, -sin(angle), cos(angle)
                );
                glm::vec3 direction = cameraTarget - cameraPosition;
                direction = xRotate * direction;
                cameraTarget = cameraPosition + direction;
            }
            else if (event.key.keysym.sym == SDLK_d) {
                float angle = glm::radians(5.0);
                glm::mat3 yRotate(cos(angle), 0, -sin(angle),
                0, 1, 0,
                sin(angle), 0, cos(angle)
                );
                glm::vec3 direction = cameraTarget - cameraPosition;
                direction = yRotate * direction;
                cameraTarget = cameraPosition + direction;
            }
            else if (event.key.keysym.sym == SDLK_a) {
                float angle = glm::radians(-5.0);
                glm::mat3 yRotate(cos(angle), 0, -sin(angle),
                0, 1, 0,
                sin(angle), 0, cos(angle)
                );
                glm::vec3 direction = cameraTarget - cameraPosition;
                direction = yRotate * direction;
                cameraTarget = cameraPosition + direction;
            }
            else if (event.key.keysym.sym == SDLK_z) {
                float angle = glm::radians(5.0);
                 glm::mat3 xRotate(
                     1, 0, 0,
                     0, cos(angle), sin(angle),
                     0, -sin(angle), cos(angle)
                 );
                 glm::vec3 direction = cameraTarget - cameraPosition;
                 direction = xRotate * direction;
                 cameraTarget = cameraPosition + direction;
            }
            else if (event.key.keysym.sym == SDLK_c) {
            float angle = glm::radians(-5.0);
            glm::mat3 xRotate(1, 0, 0,
                0, cos(angle), sin(angle),
                0, -sin(angle), cos(angle)
                );
            glm::vec3 direction = cameraTarget - cameraPosition;
            direction = xRotate * direction;
            cameraTarget = cameraPosition + direction;
            }
            else if (event.key.keysym.sym == SDLK_s) {
            float angle = glm::radians(5.0);
            glm::mat3 yRotate(cos(angle), 0, -sin(angle),
                0, 1, 0,
                sin(angle), 0, cos(angle)
                );
            glm::vec3 direction = cameraTarget - cameraPosition;
            direction = yRotate * direction;
            cameraTarget = cameraPosition + direction;
            }
            else if (event.key.keysym.sym == SDLK_x) {
                float angle = glm::radians(-5.0);
                glm::mat3 yRotate(cos(angle), 0, -sin(angle),
                    0, 1, 0,
                    sin(angle), 0, cos(angle)
                    );
                glm::vec3 direction = cameraTarget - cameraPosition;
                direction = yRotate * direction;
                cameraTarget = cameraPosition + direction;
                }

        }
        if (event.key.keysym.sym == SDLK_o) {
            orbit *= -1;
        }
        else if (event.key.keysym.sym == SDLK_p) {
            changeRender();
        }
		else if (event.key.keysym.sym == SDLK_u) {
		struct CanvasPoint v0 = {float(rand()%WIDTH), float(rand()%HEIGHT)};
        struct CanvasPoint v1 = {float(rand()%WIDTH), float(rand()%HEIGHT)};
        struct CanvasPoint v2 = {float(rand()%WIDTH), float(rand()%HEIGHT)};
		drawTriangle(v0, v1, v2, window);}
		else if (event.key.keysym.sym == SDLK_f) {
		struct CanvasPoint top = {float(rand()%WIDTH), float(rand()%HEIGHT)};
        struct CanvasPoint mid = {float(rand()%WIDTH), float(rand()%HEIGHT)};
        struct CanvasPoint bot = {float(rand()%WIDTH), float(rand()%HEIGHT)};
        struct Colour colour = {rand()%256, rand()%256, rand()%256};
		fillTriangle(window, top, mid, bot, colour);}
	} else if (event.type == SDL_MOUSEBUTTONDOWN) {
		window.savePPM("output.ppm");
		window.saveBMP("output.bmp");
	}
}

std::vector<ModelTriangle> parseOBJ(std::vector<Colour> colours, std::string filename, TextureMap& cobbles) {
    std::vector<ModelTriangle> triangles;
    char delimiter = ' ';
    std::vector<std::string> vectorLine;
    std::vector<glm::vec3> vertex;
    std::string character;
    std::ifstream myFile(filename);
    struct Colour currentColour;
    std::vector<TexturePoint> texturePoints;
    while(getline(myFile, character)) {
        vectorLine = split(character, delimiter);
        if (vectorLine[0] == "v") {
            glm::vec3 v(std::stof(vectorLine[1]) * 0.35, std::stof(vectorLine[2]) * 0.35, std::stof(vectorLine[3]) * 0.35);
            vertex.push_back(v);
        }
        if (vectorLine[0] == "usemtl") {
            if (vectorLine[1] == "cobbles") {
                currentColour = Colour("cobbles", 0, 0, 0);

            }
            else {currentColour = pickColour(vectorLine[1], colours);}
        }
        if (vectorLine[0] == "f") {
            auto parseIndex = [](const std::string &s) {
                return std::stoi(s.substr(0, s.find('/'))) - 1;
            };
            auto parseTextureIndex = [](const std::string &s) {
                size_t slashPos = s.find('/');
                if (slashPos != std::string::npos && slashPos + 1 < s.length() && s[slashPos + 1] != '/') {
                    size_t secondSlash = s.find('/', slashPos + 1);
                    std::string texIdxStr = s.substr(slashPos + 1,
                        secondSlash == std::string::npos ? std::string::npos : secondSlash - slashPos - 1);
                    return std::stoi(texIdxStr) - 1;
                }
                return -1;
            };
            int v1 = parseIndex(vectorLine[1]);
            int v2 = parseIndex(vectorLine[2]);
            int v3 = parseIndex(vectorLine[3]);
            int t1 = parseTextureIndex(vectorLine[1]);
            int t2 = parseTextureIndex(vectorLine[2]);
            int t3 = parseTextureIndex(vectorLine[3]);
            ModelTriangle triangle;
            triangle.vertices[0] = vertex[v1];
            triangle.vertices[1] = vertex[v2];
            triangle.vertices[2] = vertex[v3];
            glm::vec3 n1 = triangle.vertices[1] - triangle.vertices[0];
            glm::vec3 n2 = triangle.vertices[2] - triangle.vertices[0];
            triangle.normal = glm::normalize(glm::cross(n1, n2));
            triangle.colour = currentColour;

            if (t1 >= 0 && t1 < texturePoints.size()) {
                triangle.texturePoints[0] = texturePoints[t1];
                triangle.texturePoints[1] = texturePoints[t2];
                triangle.texturePoints[2] = texturePoints[t3];
            }
            triangles.push_back(triangle);
        }
        if (vectorLine[0] == "vt") {
            TexturePoint texture;
            texture.x = std::stof(vectorLine[1]);
            texture.y = std::stof(vectorLine[2]);
            texturePoints.push_back(texture);
        }
    }

    std::vector<glm::vec3> accumulatedNormals(vertex.size(), glm::vec3(0.0f));
    std::vector<int> normalCounts(vertex.size(), 0);
    for (auto &tri : triangles) {
        glm::vec3 n = tri.normal;
        for (int i = 0; i < 3; i++) {
            glm::vec3 v = tri.vertices[i];
            int count = -1;
            for (int j = 0; j < vertex.size(); j++) {
                if (vertex[j] == v) {
                    count = j;
                    break;
                }
            }
            if (count >= 0) {
                accumulatedNormals[count] += n;
                normalCounts[count] += 1;
            }
        }
    }
    for (int i = 0; i < vertex.size(); i++) {
        if (normalCounts[i] > 0) {
            accumulatedNormals[i] = glm::normalize(accumulatedNormals[i]);
        }
    }
    for (auto &tri : triangles) {
        for (int i = 0; i < 3; i++) {
            glm::vec3 v = tri.vertices[i];
            int count = -1;
            for (int j = 0; j < vertex.size(); j++) {
                if (vertex[j] == v) {
                    count = j;
                    break;
                }
            }
            if (count >= 0) {
                tri.vertexNormal[i] = accumulatedNormals[count];
            }
        }
    }
    return triangles;
}


std::vector<Colour> parseMTL(std::string filename) {
    std::vector<Colour> colours;
    std::vector<std::string> colourName;
    std::vector<std::string> colourType;

    std::ifstream myFile(filename);
    char delimiter = ' ';
    std::string character;

    while (getline(myFile, character)) {

        colourName = split(character, delimiter);
        if (colourName[0] == "newmtl") {
            getline(myFile, character);
            colourType = split(character, delimiter);
            struct Colour colour;
            colour.red = (std::stof(colourType[1]) * 255) ;
            colour.green = (std::stof(colourType[2]) * 255) ;
            colour.blue = (std::stof(colourType[3]) * 255);
            colour.name = colourName[1];
            colours.push_back(colour);
        }
    }
    return colours;
}



std::vector<ModelTriangle> translateModel(std::vector<ModelTriangle>& triangles) {
for (int i = 0; i < triangles.size(); i++) {
    for (int j = 0; j < 3; j++) {
        triangles[i].vertices[j].x += -0.5;
        triangles[i].vertices[j].y += -1.1;
        triangles[i].vertices[j].z += 0.25;
    }
    glm::vec3 n1 = triangles[i].vertices[1] - triangles[i].vertices[0];
    glm::vec3 n2 = triangles[i].vertices[2] - triangles[i].vertices[0];
    triangles[i].normal = glm::normalize(glm::cross(n1, n2));
    }
    return triangles;
}

int main(int argc, char *argv[]) {

	DrawingWindow window = DrawingWindow(WIDTH, HEIGHT, false);
	SDL_Event event;

    TextureMap cobbles("./libs/sdw/texture.ppm");
    std::vector<Colour> colours = parseMTL("./libs/sdw/textured-cornell-box.mtl");
    std::vector<ModelTriangle> triangles = parseOBJ(colours, "./libs/sdw/textured-cornell-box.obj", cobbles);
    std::vector<ModelTriangle> sphereTriangles = parseOBJ(colours, "./libs/sdw/sphere.obj", cobbles);
    sphereTriangles = translateModel(sphereTriangles);
    for (size_t i = 0; i < sphereTriangles.size(); i++) {
        sphereTriangles[i].colour = {255, 0, 0};
    }

    triangles.insert(triangles.end(), sphereTriangles.begin(), sphereTriangles.end());
    int frameNumber = 0;
	while (true) {
		// We MUST poll for events - otherwise the window will freeze !
		if (window.pollForInputEvents(event)) handleEvent(event, window);
		if (animationActive) {
                updateCameraAnimation();
                std::string filename = "frame_" + std::to_string(frameNumber++) + ".ppm";
                window.savePPM(filename);
            }
		draw(window, cameraPosition, focalLength, triangles, cobbles);
		// Need to render the frame at the end, or nothing actually gets shown on the screen !
        window.renderFrame();
	}
}
