#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <learnopengl/camera.h>
#include <iostream>
#include <vector>
#include <random>
#include <chrono>
#include <cmath>
using glm::vec2;
using glm::vec3;
using glm::vec4;
using glm::mat4;
static int SCR_WIDTH = 1280;
static int SCR_HEIGHT = 720;
Camera camera(vec3(0.0f, 1.0f, 8.0f));
static float lastX = SCR_WIDTH / 2.0f;
static float lastY = SCR_HEIGHT / 2.0f;
static bool firstMouse = true;
static float deltaTime = 0.0f;
static float lastFrame = 0.0f;
static void framebuffer_size_callback(GLFWwindow* window, int width, int height);
static void mouse_callback(GLFWwindow* window, double xposIn, double yposIn);
static void processInput(GLFWwindow* window);
static GLuint compileShader(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::string log(len, '\0');
        glGetShaderInfoLog(s, len, nullptr, log.data());
        std::cerr << "Shader compile error:\n" << log << "\n";
        glDeleteShader(s);
        return 0;
    }
    return s;
}
static GLuint createProgram(const char* vsSrc, const char* fsSrc) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) return 0;

    GLuint p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    glLinkProgram(p);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        std::string log(len, '\0');
        glGetProgramInfoLog(p, len, nullptr, log.data());
        std::cerr << "Program link error:\n" << log << "\n";
        glDeleteProgram(p);
        return 0;
    }
    return p;
}
static void setMat4(GLuint prog, const char* name, const mat4& m) {
    glUniformMatrix4fv(glGetUniformLocation(prog, name), 1, GL_FALSE, glm::value_ptr(m));
}
static void setVec3(GLuint prog, const char* name, const vec3& v) {
    glUniform3fv(glGetUniformLocation(prog, name), 1, glm::value_ptr(v));
}
static void setFloat(GLuint prog, const char* name, float v) {
    glUniform1f(glGetUniformLocation(prog, name), v);
}
static void setInt(GLuint prog, const char* name, int v) {
    glUniform1i(glGetUniformLocation(prog, name), v);
}
struct Mesh {
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLuint EBO = 0;
    GLsizei indexCount = 0;
};
static Mesh createSphere(int stacks, int slices) {
    std::vector<float> vertices;
    std::vector<unsigned int> indices;

    vertices.reserve((stacks + 1) * (slices + 1) * 6);

    for (int i = 0; i <= stacks; i++) {
        float v = (float)i / (float)stacks;
        float phi = v * glm::pi<float>();

        for (int j = 0; j <= slices; j++) {
            float u = (float)j / (float)slices;
            float theta = u * glm::two_pi<float>();
            float x = std::sin(phi) * std::cos(theta);
            float y = std::cos(phi);
            float z = std::sin(phi) * std::sin(theta);
            // position
            vertices.push_back(x);
            vertices.push_back(y);
            vertices.push_back(z);
            // normal (unit sphere)
            vertices.push_back(x);
            vertices.push_back(y);
            vertices.push_back(z);
        }
    }

    for (int i = 0; i < stacks; i++) {
        for (int j = 0; j < slices; j++) {
            int row1 = i * (slices + 1);
            int row2 = (i + 1) * (slices + 1);
            unsigned int a = row1 + j;
            unsigned int b = row2 + j;
            unsigned int c = row2 + j + 1;
            unsigned int d = row1 + j + 1;
            // two triangles
            indices.push_back(a); indices.push_back(b); indices.push_back(d);
            indices.push_back(b); indices.push_back(c); indices.push_back(d);
        }
    }
    Mesh m;
    glGenVertexArrays(1, &m.VAO);
    glGenBuffers(1, &m.VBO);
    glGenBuffers(1, &m.EBO);
    glBindVertexArray(m.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m.VBO);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertices.size() * sizeof(float)), vertices.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m.EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(indices.size() * sizeof(unsigned int)), indices.data(), GL_STATIC_DRAW);
    // position
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    // normal
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    m.indexCount = (GLsizei)indices.size();
    return m;
}
struct LineLoop {
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLsizei count = 0;
};
static LineLoop createCircle(int segments, float radius) {
    std::vector<vec3> pts;
    pts.reserve(segments);
    for (int i = 0; i < segments; i++) {
        float t = (float)i / (float)segments;
        float a = t * glm::two_pi<float>();
        pts.push_back(vec3(std::cos(a) * radius, 0.0f, std::sin(a) * radius));
    }
    LineLoop l;
    glGenVertexArrays(1, &l.VAO);
    glGenBuffers(1, &l.VBO);
    glBindVertexArray(l.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, l.VBO);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(pts.size() * sizeof(vec3)), pts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(vec3), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
    l.count = (GLsizei)pts.size();
    return l;
}
struct Points {
    GLuint VAO = 0;
    GLuint VBO = 0;
    GLsizei count = 0;
};
static Points createStars(int count, float radiusMin, float radiusMax) {
    std::vector<vec3> pts;
    pts.reserve(count);
    std::mt19937 rng((unsigned)std::chrono::high_resolution_clock::now().time_since_epoch().count());
    std::uniform_real_distribution<float> u01(0.0f, 1.0f);
    std::uniform_real_distribution<float> rdist(radiusMin, radiusMax);

    for (int i = 0; i < count; i++) {
        float z = u01(rng) * 2.0f - 1.0f;
        float a = u01(rng) * glm::two_pi<float>();
        float t = std::sqrt(std::max(0.0f, 1.0f - z * z));
        vec3 dir(t * std::cos(a), z, t * std::sin(a));
        float r = rdist(rng);
        pts.push_back(dir * r);
    }
    Points p;
    glGenVertexArrays(1, &p.VAO);
    glGenBuffers(1, &p.VBO);
    glBindVertexArray(p.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, p.VBO);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(pts.size() * sizeof(vec3)), pts.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(vec3), (void*)0);
    glEnableVertexAttribArray(0);
    glBindVertexArray(0);
    p.count = (GLsizei)pts.size();
    return p;
}
#pragma region  Shader
static const char* kPlanetVS = R"GLSL(
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
out vec3 FragPos;
out vec3 Normal;
void main() {
    vec4 wp = model * vec4(aPos, 1.0);
    FragPos = wp.xyz;
    Normal = mat3(transpose(inverse(model))) * aNormal;
    gl_Position = projection * view * wp;
}
)GLSL";
static const char* kPlanetFS = R"GLSL(
#version 330 core
in vec3 FragPos;
in vec3 Normal;
out vec4 FragColor;
uniform vec3 lightPos; 
uniform vec3 viewPos;
uniform vec3 baseColor;  
uniform int  objectId;
uniform int  eclipseMode;
uniform vec3 sunPos;
uniform vec3 earthPos;
uniform vec3 moonPos;
uniform float earthRadius;
uniform float moonRadius;
uniform float timeSec;
float shadowByOccluder(vec3 light, vec3 occluderCenter, float occluderRadius, vec3 point) {
    vec3 dir = normalize(point - light);
    float tC = dot(occluderCenter - light, dir);
    float tP = dot(point - light, dir);
    // occluder must be between light and point
    if (tC <= 0.0 || tC >= tP) return 0.0;
    vec3 closest = light + dir * tC;
    float d = length(occluderCenter - closest);
    float s = 1.0 - smoothstep(occluderRadius * 0.85, occluderRadius * 1.05, d);
    return clamp(s, 0.0, 1.0);
}

void main() {
    if (objectId == 0) {
        float pulse = 0.85 + 0.15 * sin(timeSec * 2.0);
        FragColor = vec4(baseColor * pulse, 1.0);
        return;
    }

    vec3 N = normalize(Normal);
    vec3 L = normalize(lightPos - FragPos);
    vec3 V = normalize(viewPos - FragPos);
    vec3 H = normalize(L + V);
    float diff = max(dot(N, L), 0.0);
    float spec = pow(max(dot(N, H), 0.0), 64.0);
    vec3 ambient = 0.10 * baseColor;
    vec3 diffuse = diff * baseColor;
    vec3 specular = spec * vec3(0.35);
    vec3 color = ambient + diffuse + specular;
    float shadow = 0.0;
    if (eclipseMode == 1 && objectId == 1) {
        shadow = shadowByOccluder(sunPos, moonPos, moonRadius, FragPos);
    } else if (eclipseMode == 2 && objectId == 2) {
        shadow = shadowByOccluder(sunPos, earthPos, earthRadius, FragPos);
    }
    if (shadow > 0.0) {
        color *= (1.0 - 0.85 * shadow);
        if (eclipseMode == 1) color = mix(color, vec3(0.05, 0.05, 0.08), shadow * 0.45);
        if (eclipseMode == 2) color = mix(color, vec3(0.12, 0.04, 0.04), shadow * 0.55);
    }
    FragColor = vec4(color, 1.0);
}
)GLSL";
static const char* kLineVS = R"GLSL(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
void main() {
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
)GLSL";
static const char* kLineFS = R"GLSL(
#version 330 core
out vec4 FragColor;
uniform vec3 color;
void main() {
    FragColor = vec4(color, 1.0);
}
)GLSL";
static const char* kStarVS = R"GLSL(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 view;
uniform mat4 projection;
void main() {
    gl_Position = projection * view * vec4(aPos, 1.0);
    gl_PointSize = 2.0;
}
)GLSL";
static const char* kStarFS = R"GLSL(
#version 330 core
out vec4 FragColor;
void main() {
    FragColor = vec4(1.0);
}
)GLSL";
#pragma endregion
enum class SimMode {
    NORMAL = 0,
    FAST_TO_SOLAR = 1,
    FAST_TO_LUNAR = 2,
    PAUSED_SOLAR = 3,
    PAUSED_LUNAR = 4
};
static bool isPressedOnce(GLFWwindow* w, int key, bool& latch) {
    if (glfwGetKey(w, key) == GLFW_PRESS) {
        if (!latch) {
            latch = true;
            return true;
        }
    }
    else {
        latch = false;
    }
    return false;
}
int main() {
    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH, SCR_HEIGHT, "Solar System", nullptr, nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cerr << "Failed to init GLAD\n";
        glfwTerminate();
        return -1;
    }
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_PROGRAM_POINT_SIZE);
    GLuint planetProg = createProgram(kPlanetVS, kPlanetFS);
    GLuint lineProg = createProgram(kLineVS, kLineFS);
    GLuint starProg = createProgram(kStarVS, kStarFS);
    if (!planetProg || !lineProg || !starProg) {
        glfwTerminate();
        return -1;
    }
    Mesh sphere = createSphere(48, 48);
    LineLoop earthOrbitLine = createCircle(256, 4.0f);
    LineLoop moonOrbitLine = createCircle(256, 1.2f);
    Points stars = createStars(1200, 25.0f, 55.0f);
    const float sunRadius = 1.25f;
    const float earthRadius = 0.55f;
    const float moonRadius = 0.20f;
    const float earthOrbitR = 4.0f;
    const float moonOrbitR = 1.2f;
    const float earthOrbitSpeed = 0.65f;
    const float moonOrbitSpeed = 2.50f;
    const float earthSpinSpeed = 3.00f;
    SimMode mode = SimMode::NORMAL;
    float simTime = 0.0f;
    bool latchG = false, latchH = false, latchJ = false;
    while (!glfwWindowShouldClose(window)) {
        float currentFrame = (float)glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;
        processInput(window);
        if (isPressedOnce(window, GLFW_KEY_G, latchG)) {
            mode = SimMode::FAST_TO_SOLAR;
        }
        if (isPressedOnce(window, GLFW_KEY_H, latchH)) {
            mode = SimMode::FAST_TO_LUNAR;
        }
        if (isPressedOnce(window, GLFW_KEY_J, latchJ)) {
            mode = SimMode::NORMAL;
        }
        float speedMul = 0.5f;
        if (mode == SimMode::FAST_TO_SOLAR || mode == SimMode::FAST_TO_LUNAR) {
            speedMul = 18.0f;
        }
        if (mode == SimMode::PAUSED_SOLAR || mode == SimMode::PAUSED_LUNAR) {
            speedMul = 0.0f;
        }
        simTime += deltaTime * speedMul;
        float earthAng = simTime * earthOrbitSpeed;
        float moonAng = simTime * moonOrbitSpeed;
        vec3 sunPos(0.0f);
        vec3 earthPos(
            std::cos(earthAng) * earthOrbitR,
            0.0f,
            std::sin(earthAng) * earthOrbitR
        );
        vec3 moonPos = earthPos + vec3(
            std::cos(moonAng) * moonOrbitR,
            0.0f,
            std::sin(moonAng) * moonOrbitR
        );
        auto alignmentAngle = [](const vec3& a, const vec3& b) -> float {
            vec3 na = glm::normalize(a);
            vec3 nb = glm::normalize(b);
            float d = glm::clamp(glm::dot(na, nb), -1.0f, 1.0f);
            return std::acos(d);
            };
        float align = alignmentAngle(earthPos, moonPos);
        float eps = 0.020f;
        if (mode == SimMode::FAST_TO_SOLAR) {
            if (align < eps && glm::length(moonPos) < glm::length(earthPos)) {
                mode = SimMode::PAUSED_SOLAR;
            }
        }
        else if (mode == SimMode::FAST_TO_LUNAR) {
            if (align < eps && glm::length(moonPos) > glm::length(earthPos)) {
                mode = SimMode::PAUSED_LUNAR;
            }
        }
        int eclipseMode = 0;
        if (mode == SimMode::PAUSED_SOLAR) eclipseMode = 1;
        if (mode == SimMode::PAUSED_LUNAR) eclipseMode = 2;
        glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);
        glClearColor(0.02f, 0.02f, 0.04f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        mat4 projection = glm::perspective(glm::radians(45.0f), (float)SCR_WIDTH / (float)SCR_HEIGHT, 0.1f, 200.0f);
        mat4 view = camera.GetViewMatrix();
        // Stars (background)
        glUseProgram(starProg);
        setMat4(starProg, "projection", projection);
        setMat4(starProg, "view", view);
        glDepthMask(GL_FALSE);
        glBindVertexArray(stars.VAO);
        glDrawArrays(GL_POINTS, 0, stars.count);
        glBindVertexArray(0);
        glDepthMask(GL_TRUE);
        // Orbits
        glUseProgram(lineProg);
        setMat4(lineProg, "projection", projection);
        setMat4(lineProg, "view", view);
        // Earth orbit around sun
        setVec3(lineProg, "color", vec3(0.2f, 0.6f, 1.0f));
        setMat4(lineProg, "model", mat4(1.0f));
        glBindVertexArray(earthOrbitLine.VAO);
        glDrawArrays(GL_LINE_LOOP, 0, earthOrbitLine.count);
        setVec3(lineProg, "color", vec3(0.85f, 0.85f, 0.85f));
        mat4 moonOrbitModel = glm::translate(mat4(1.0f), earthPos);
        setMat4(lineProg, "model", moonOrbitModel);
        glBindVertexArray(moonOrbitLine.VAO);
        glDrawArrays(GL_LINE_LOOP, 0, moonOrbitLine.count);
        glBindVertexArray(0);
        glUseProgram(planetProg);
        setMat4(planetProg, "projection", projection);
        setMat4(planetProg, "view", view);
        setVec3(planetProg, "lightPos", sunPos);
        setVec3(planetProg, "viewPos", camera.Position);
        setInt(planetProg, "eclipseMode", eclipseMode);
        setVec3(planetProg, "sunPos", sunPos);
        setVec3(planetProg, "earthPos", earthPos);
        setVec3(planetProg, "moonPos", moonPos);
        setFloat(planetProg, "earthRadius", earthRadius);
        setFloat(planetProg, "moonRadius", moonRadius);
        setFloat(planetProg, "timeSec", currentFrame);
        glBindVertexArray(sphere.VAO);

        // Sun
        {
            mat4 model = glm::scale(mat4(1.0f), vec3(sunRadius));
            setMat4(planetProg, "model", model);
            setVec3(planetProg, "baseColor", vec3(1.0f, 0.78f, 0.18f));
            setInt(planetProg, "objectId", 0);
            glDrawElements(GL_TRIANGLES, sphere.indexCount, GL_UNSIGNED_INT, 0);
        }

        // Earth 
        {
            mat4 model = mat4(1.0f);
            model = glm::translate(model, earthPos);
            model = glm::rotate(model, simTime * earthSpinSpeed, vec3(0.0f, 1.0f, 0.0f));
            model = glm::scale(model, vec3(earthRadius));
            setMat4(planetProg, "model", model);
            setVec3(planetProg, "baseColor", vec3(0.10f, 0.45f, 0.95f));
            setInt(planetProg, "objectId", 1);
            glDrawElements(GL_TRIANGLES, sphere.indexCount, GL_UNSIGNED_INT, 0);
        }

        // Moon
        {
            mat4 model = mat4(1.0f);
            model = glm::translate(model, moonPos);
            model = glm::scale(model, vec3(moonRadius));
            setMat4(planetProg, "model", model);
            setVec3(planetProg, "baseColor", vec3(0.75f, 0.75f, 0.78f));
            setInt(planetProg, "objectId", 2);
            glDrawElements(GL_TRIANGLES, sphere.indexCount, GL_UNSIGNED_INT, 0);
        }

        glBindVertexArray(0);

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // cleanup
    glDeleteProgram(planetProg);
    glDeleteProgram(lineProg);
    glDeleteProgram(starProg);
    glDeleteVertexArrays(1, &sphere.VAO);
    glDeleteBuffers(1, &sphere.VBO);
    glDeleteBuffers(1, &sphere.EBO);
    glDeleteVertexArrays(1, &earthOrbitLine.VAO);
    glDeleteBuffers(1, &earthOrbitLine.VBO);
    glDeleteVertexArrays(1, &moonOrbitLine.VAO);
    glDeleteBuffers(1, &moonOrbitLine.VBO);
    glDeleteVertexArrays(1, &stars.VAO);
    glDeleteBuffers(1, &stars.VBO);

    glfwTerminate();
    return 0;
}
static void processInput(GLFWwindow* window) {
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        camera.ProcessKeyboard(FORWARD, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        camera.ProcessKeyboard(BACKWARD, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        camera.ProcessKeyboard(LEFT, deltaTime);
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        camera.ProcessKeyboard(RIGHT, deltaTime);
}
static void mouse_callback(GLFWwindow* window, double xposIn, double yposIn) {
    float xpos = (float)xposIn;
    float ypos = (float)yposIn;

    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }
    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;
    lastX = xpos;
    lastY = ypos;
    camera.ProcessMouseMovement(xoffset, yoffset);
}
static void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    SCR_WIDTH = width;
    SCR_HEIGHT = height;
    glViewport(0, 0, width, height);
}