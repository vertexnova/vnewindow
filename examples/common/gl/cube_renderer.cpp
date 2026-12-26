/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   December 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "common/gl/cube_renderer.h"

#include "common/gl/gl_api.h"
#include "common/logging_guard.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace vne::xwin::examples {

namespace {

#if defined(__EMSCRIPTEN__)
constexpr const char* kShaderHeader = "#version 300 es\nprecision mediump float;\n";
#else
constexpr const char* kShaderHeader = "#version 330 core\n";
#endif

constexpr const char* kVertexShader = R"(
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_color;
uniform mat4 u_transform;
out vec3 v_color;
void main() {
    v_color = a_color;
    gl_Position = u_transform * vec4(a_position, 1.0);
}
)";

constexpr const char* kFragmentShader = R"(
in vec3 v_color;
out vec4 frag_color;
void main() {
    frag_color = vec4(v_color, 1.0);
}
)";

struct Vertex {
    float position[3];
    float color[3];
};

/** Column-major, as OpenGL reads it. */
using Matrix = std::array<float, 16>;

constexpr Matrix kIdentity = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

Matrix multiply(const Matrix& a, const Matrix& b) {
    Matrix out{};
    for (std::size_t column = 0; column < 4U; ++column) {
        for (std::size_t row = 0; row < 4U; ++row) {
            for (std::size_t i = 0; i < 4U; ++i) {
                out[column * 4U + row] += a[i * 4U + row] * b[column * 4U + i];
            }
        }
    }
    return out;
}

Matrix perspective(float vertical_fov, float aspect, float near_plane, float far_plane) {
    const float f = 1.0F / std::tan(vertical_fov / 2.0F);
    Matrix out{};
    out[0] = f / aspect;
    out[5] = f;
    out[10] = (far_plane + near_plane) / (near_plane - far_plane);
    out[11] = -1.0F;
    out[14] = 2.0F * far_plane * near_plane / (near_plane - far_plane);
    return out;
}

/** Moves the cube away from the camera after turning it by yaw, then pitch. */
Matrix view(float yaw, float pitch, float distance) {
    Matrix turn_y = kIdentity;
    turn_y[0] = std::cos(yaw);
    turn_y[2] = -std::sin(yaw);
    turn_y[8] = std::sin(yaw);
    turn_y[10] = std::cos(yaw);

    Matrix turn_x = kIdentity;
    turn_x[5] = std::cos(pitch);
    turn_x[6] = std::sin(pitch);
    turn_x[9] = -std::sin(pitch);
    turn_x[10] = std::cos(pitch);

    Matrix move = kIdentity;
    move[14] = -distance;
    return multiply(move, multiply(turn_x, turn_y));
}

std::vector<Vertex> cubeVertices() {
    // One face per row: its color and its four corners, counter-clockwise seen from outside.
    struct Face {
        float color[3];
        float corners[4][3];
    };
    constexpr Face kFaces[] = {
        {{0.90F, 0.30F, 0.25F}, {{-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}}},      // front
        {{0.25F, 0.70F, 0.35F}, {{1, -1, -1}, {-1, -1, -1}, {-1, 1, -1}, {1, 1, -1}}},  // back
        {{0.25F, 0.50F, 0.90F}, {{-1, -1, -1}, {-1, -1, 1}, {-1, 1, 1}, {-1, 1, -1}}},  // left
        {{0.95F, 0.75F, 0.20F}, {{1, -1, 1}, {1, -1, -1}, {1, 1, -1}, {1, 1, 1}}},      // right
        {{0.80F, 0.80F, 0.85F}, {{-1, 1, 1}, {1, 1, 1}, {1, 1, -1}, {-1, 1, -1}}},      // top
        {{0.55F, 0.30F, 0.75F}, {{-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1}}},  // bottom
    };
    constexpr float kHalfSize = 0.7F;

    std::vector<Vertex> vertices;
    for (const Face& face : kFaces) {
        for (const int corner : {0, 1, 2, 0, 2, 3}) {
            const float* p = face.corners[corner];
            vertices.push_back({{p[0] * kHalfSize, p[1] * kHalfSize, p[2] * kHalfSize},
                                {face.color[0], face.color[1], face.color[2]}});
        }
    }
    return vertices;
}

GLuint compile(GLenum type, const char* body) {
    const GLuint shader = glCreateShader(type);
    const char* sources[] = {kShaderHeader, body};
    glShaderSource(shader, 2, sources, nullptr);
    glCompileShader(shader);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok == 0) {
        std::string log(1024, '\0');
        glGetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
        VNE_LOG_ERROR << "[CubeRenderer] shader: " << log.c_str();
        glDeleteShader(shader);
        return 0U;
    }
    return shader;
}

void setUpVertexArray(GLuint array, GLuint buffer) {
    glBindVertexArray(array);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1,
                          3,
                          GL_FLOAT,
                          GL_FALSE,
                          sizeof(Vertex),
                          reinterpret_cast<const void*>(offsetof(Vertex, color)));
}

}  // namespace

std::unique_ptr<CubeRenderer> CubeRenderer::create() {
    const GLuint vertex_shader = compile(GL_VERTEX_SHADER, kVertexShader);
    const GLuint fragment_shader = compile(GL_FRAGMENT_SHADER, kFragmentShader);
    std::unique_ptr<CubeRenderer> renderer(new CubeRenderer());

    renderer->program_ = glCreateProgram();
    glAttachShader(renderer->program_, vertex_shader);
    glAttachShader(renderer->program_, fragment_shader);
    glLinkProgram(renderer->program_);
    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    GLint ok = 0;
    glGetProgramiv(renderer->program_, GL_LINK_STATUS, &ok);
    if (ok == 0) {
        VNE_LOG_ERROR << "[CubeRenderer] the shader program did not link";
        return nullptr;
    }
    renderer->transform_location_ = glGetUniformLocation(renderer->program_, "u_transform");

    glGenVertexArrays(1, &renderer->cube_array_);
    glGenBuffers(1, &renderer->cube_buffer_);
    setUpVertexArray(renderer->cube_array_, renderer->cube_buffer_);
    const std::vector<Vertex> cube = cubeVertices();
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(cube.size() * sizeof(Vertex)), cube.data(), GL_STATIC_DRAW);

    glGenVertexArrays(1, &renderer->rect_array_);
    glGenBuffers(1, &renderer->rect_buffer_);
    setUpVertexArray(renderer->rect_array_, renderer->rect_buffer_);
    glBindVertexArray(0);
    return renderer;
}

CubeRenderer::~CubeRenderer() {
    glDeleteBuffers(1, &cube_buffer_);
    glDeleteBuffers(1, &rect_buffer_);
    glDeleteVertexArrays(1, &cube_array_);
    glDeleteVertexArrays(1, &rect_array_);
    glDeleteProgram(program_);
}

void CubeRenderer::draw(vne::xwin::WindowSize framebuffer, const CubeFrame& frame) {
    draw(framebuffer, PaneArea{0U, 0U, framebuffer.width, framebuffer.height}, frame);
}

void CubeRenderer::draw(vne::xwin::WindowSize framebuffer, const PaneArea& area, const CubeFrame& frame) {
    if (area.width == 0U || area.height == 0U || area.y + area.height > framebuffer.height) {
        return;
    }
    const vne::xwin::WindowSize pane{area.width, area.height};
    const float width = static_cast<float>(area.width);
    const float height = static_cast<float>(area.height);

    // GL counts from the bottom. The scissor keeps the clear inside the area.
    const auto left = static_cast<GLint>(area.x);
    const auto bottom = static_cast<GLint>(framebuffer.height - area.y - area.height);
    glViewport(left, bottom, static_cast<GLsizei>(area.width), static_cast<GLsizei>(area.height));
    glScissor(left, bottom, static_cast<GLsizei>(area.width), static_cast<GLsizei>(area.height));
    glEnable(GL_SCISSOR_TEST);
    // Premultiplied, which is what compositors expect of a transparent window.
    glClearColor(frame.clear_red * frame.clear_alpha,
                 frame.clear_green * frame.clear_alpha,
                 frame.clear_blue * frame.clear_alpha,
                 frame.clear_alpha);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glUseProgram(program_);
    glEnable(GL_DEPTH_TEST);
    const Matrix transform =
        multiply(perspective(0.8F, width / height, 0.1F, 100.0F), view(frame.yaw, frame.pitch, frame.distance));
    glUniformMatrix4fv(transform_location_, 1, GL_FALSE, transform.data());
    glBindVertexArray(cube_array_);
    glDrawArrays(GL_TRIANGLES, 0, 36);

    // Flat rectangles on top, in pixels.
    glDisable(GL_DEPTH_TEST);
    glUniformMatrix4fv(transform_location_, 1, GL_FALSE, kIdentity.data());
    if (const float border = frame.border_pixels; border > 0.0F) {
        drawRect(pane, 0.0F, 0.0F, width, border);
        drawRect(pane, 0.0F, height - border, width, border);
        drawRect(pane, 0.0F, 0.0F, border, height);
        drawRect(pane, width - border, 0.0F, border, height);
    }
    if (frame.marker) {
        const float thickness = std::max(2.0F, frame.border_pixels / 2.0F);
        const float arm = thickness * 5.0F;
        drawRect(pane, frame.marker->x - arm, frame.marker->y - thickness / 2.0F, arm * 2.0F, thickness);
        drawRect(pane, frame.marker->x - thickness / 2.0F, frame.marker->y - arm, thickness, arm * 2.0F);
    }
    glBindVertexArray(0);
    glDisable(GL_SCISSOR_TEST);
}

void CubeRenderer::clear(vne::xwin::WindowSize framebuffer) {
    glViewport(0, 0, static_cast<GLsizei>(framebuffer.width), static_cast<GLsizei>(framebuffer.height));
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT);
}

void CubeRenderer::drawRect(vne::xwin::WindowSize framebuffer, float x, float y, float width, float height) {
    const float left = x / static_cast<float>(framebuffer.width) * 2.0F - 1.0F;
    const float right = (x + width) / static_cast<float>(framebuffer.width) * 2.0F - 1.0F;
    const float top = 1.0F - y / static_cast<float>(framebuffer.height) * 2.0F;
    const float bottom = 1.0F - (y + height) / static_cast<float>(framebuffer.height) * 2.0F;

    const Vertex corner[4] = {{{left, bottom, 0.0F}, {1.0F, 1.0F, 1.0F}},
                              {{right, bottom, 0.0F}, {1.0F, 1.0F, 1.0F}},
                              {{right, top, 0.0F}, {1.0F, 1.0F, 1.0F}},
                              {{left, top, 0.0F}, {1.0F, 1.0F, 1.0F}}};
    const Vertex triangles[6] = {corner[0], corner[1], corner[2], corner[0], corner[2], corner[3]};

    glBindVertexArray(rect_array_);
    glBindBuffer(GL_ARRAY_BUFFER, rect_buffer_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(triangles), triangles, GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, 6);
}

}  // namespace vne::xwin::examples
