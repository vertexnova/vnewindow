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

#include "common/example_log.h"
#include "common/gl/gl_api.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace vne::xwin::examples {

namespace {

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

constexpr std::size_t kFaceCount = 6U;
constexpr std::size_t kVerticesPerFace = 6U;  // two triangles
constexpr GLsizei kCubeVertexCount = static_cast<GLsizei>(kFaceCount * kVerticesPerFace);
constexpr GLsizei kRectVertexCount = 6;
constexpr float kCubeHalfSize = 0.7F;
constexpr float kFieldOfView = 0.8F;  // radians, across the narrower side
constexpr float kNearPlane = 0.1F;
constexpr float kFarPlane = 100.0F;
constexpr float kMinMarkerThickness = 2.0F;
constexpr float kMarkerArmPerThickness = 5.0F;
constexpr std::size_t kShaderLogCapacity = 1024U;

struct Vertex {
    std::array<float, 3> position;
    std::array<float, 3> color;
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

/**
 * @param fov The field of view across the narrower side, in radians. A tall pane keeps the cube as
 *            wide as a wide pane keeps it high, so it fits in a portrait pane too.
 */
Matrix perspective(float fov, float aspect, float near_plane, float far_plane) {
    const float focal = 1.0F / std::tan(fov / 2.0F);
    const float narrow_scale = std::min(aspect, 1.0F);
    Matrix out{};
    out[0] = focal * narrow_scale / aspect;
    out[5] = focal * narrow_scale;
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
        std::array<float, 3> color;
        std::array<std::array<float, 3>, 4> corners;
    };
    constexpr std::array<Face, kFaceCount> kFaces{{
        {{0.90F, 0.30F, 0.25F}, {{{-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}}}},      // front
        {{0.25F, 0.70F, 0.35F}, {{{1, -1, -1}, {-1, -1, -1}, {-1, 1, -1}, {1, 1, -1}}}},  // back
        {{0.25F, 0.50F, 0.90F}, {{{-1, -1, -1}, {-1, -1, 1}, {-1, 1, 1}, {-1, 1, -1}}}},  // left
        {{0.95F, 0.75F, 0.20F}, {{{1, -1, 1}, {1, -1, -1}, {1, 1, -1}, {1, 1, 1}}}},      // right
        {{0.80F, 0.80F, 0.85F}, {{{-1, 1, 1}, {1, 1, 1}, {1, 1, -1}, {-1, 1, -1}}}},      // top
        {{0.55F, 0.30F, 0.75F}, {{{-1, -1, -1}, {1, -1, -1}, {1, -1, 1}, {-1, -1, 1}}}},  // bottom
    }};
    constexpr std::array<std::size_t, kVerticesPerFace> kTriangleCorners{0U, 1U, 2U, 0U, 2U, 3U};

    std::vector<Vertex> vertices;
    vertices.reserve(kFaceCount * kVerticesPerFace);
    for (const Face& face : kFaces) {
        for (const std::size_t corner : kTriangleCorners) {
            const std::array<float, 3>& point = face.corners[corner];
            vertices.push_back(
                {{point[0] * kCubeHalfSize, point[1] * kCubeHalfSize, point[2] * kCubeHalfSize}, face.color});
        }
    }
    return vertices;
}

/** @return The shader, or 0 with the compiler's log written out. */
GLuint compile(GLenum type, const char* body) {
    const GLuint shader = glCreateShader(type);
    const std::array<const char*, 2> sources{kGlslHeader, body};
    glShaderSource(shader, static_cast<GLsizei>(sources.size()), sources.data(), nullptr);
    glCompileShader(shader);

    GLint status = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &status);
    if (status == GL_FALSE) {
        std::string log(kShaderLogCapacity, '\0');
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
    if (vertex_shader == 0U || fragment_shader == 0U) {
        glDeleteShader(vertex_shader);
        glDeleteShader(fragment_shader);
        return nullptr;
    }

    std::unique_ptr<CubeRenderer> renderer(new CubeRenderer());
    renderer->program_ = glCreateProgram();
    glAttachShader(renderer->program_, vertex_shader);
    glAttachShader(renderer->program_, fragment_shader);
    glLinkProgram(renderer->program_);
    glDeleteShader(vertex_shader);
    glDeleteShader(fragment_shader);

    GLint status = GL_FALSE;
    glGetProgramiv(renderer->program_, GL_LINK_STATUS, &status);
    if (status == GL_FALSE) {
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
    if (cube_buffer_ != 0U) {
        glDeleteBuffers(1, &cube_buffer_);
    }
    if (rect_buffer_ != 0U) {
        glDeleteBuffers(1, &rect_buffer_);
    }
    if (cube_array_ != 0U) {
        glDeleteVertexArrays(1, &cube_array_);
    }
    if (rect_array_ != 0U) {
        glDeleteVertexArrays(1, &rect_array_);
    }
    if (program_ != 0U) {
        glDeleteProgram(program_);
    }
}

void CubeRenderer::abandonGlObjects() noexcept {
    program_ = 0U;
    cube_array_ = 0U;
    cube_buffer_ = 0U;
    rect_array_ = 0U;
    rect_buffer_ = 0U;
}

void CubeRenderer::draw(WindowSize framebuffer, const CubeFrame& frame) {
    draw(framebuffer, PaneArea{0U, 0U, framebuffer.width, framebuffer.height}, frame);
}

void CubeRenderer::draw(WindowSize framebuffer, const PaneArea& area, const CubeFrame& frame) {
    if (area.width == 0U || area.height == 0U || area.x + area.width > framebuffer.width
        || area.y + area.height > framebuffer.height) {
        return;
    }
    const WindowSize pane{area.width, area.height};
    const auto width = static_cast<float>(area.width);
    const auto height = static_cast<float>(area.height);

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
    const Matrix transform = multiply(perspective(kFieldOfView, width / height, kNearPlane, kFarPlane),
                                      view(frame.yaw, frame.pitch, frame.distance));
    glUniformMatrix4fv(transform_location_, 1, GL_FALSE, transform.data());
    glBindVertexArray(cube_array_);
    glDrawArrays(GL_TRIANGLES, 0, kCubeVertexCount);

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
        const float thickness = std::max(kMinMarkerThickness, frame.border_pixels / 2.0F);
        const float arm = thickness * kMarkerArmPerThickness;
        drawRect(pane, frame.marker->x - arm, frame.marker->y - thickness / 2.0F, arm * 2.0F, thickness);
        drawRect(pane, frame.marker->x - thickness / 2.0F, frame.marker->y - arm, thickness, arm * 2.0F);
    }
    glBindVertexArray(0);
    glDisable(GL_SCISSOR_TEST);
}

void CubeRenderer::finish() {
    glFinish();
}

void CubeRenderer::clear(WindowSize framebuffer) {
    glViewport(0, 0, static_cast<GLsizei>(framebuffer.width), static_cast<GLsizei>(framebuffer.height));
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT);
}

void CubeRenderer::drawRect(WindowSize framebuffer, float x, float y, float width, float height) {
    const float left = x / static_cast<float>(framebuffer.width) * 2.0F - 1.0F;
    const float right = (x + width) / static_cast<float>(framebuffer.width) * 2.0F - 1.0F;
    const float top = 1.0F - y / static_cast<float>(framebuffer.height) * 2.0F;
    const float bottom = 1.0F - (y + height) / static_cast<float>(framebuffer.height) * 2.0F;

    constexpr std::array<float, 3> kWhite{1.0F, 1.0F, 1.0F};
    const std::array<Vertex, 4> corners{{{{left, bottom, 0.0F}, kWhite},
                                         {{right, bottom, 0.0F}, kWhite},
                                         {{right, top, 0.0F}, kWhite},
                                         {{left, top, 0.0F}, kWhite}}};
    const std::array<Vertex, kRectVertexCount> triangles{corners[0],
                                                         corners[1],
                                                         corners[2],
                                                         corners[0],
                                                         corners[2],
                                                         corners[3]};

    glBindVertexArray(rect_array_);
    glBindBuffer(GL_ARRAY_BUFFER, rect_buffer_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(sizeof(Vertex) * triangles.size()),
                 triangles.data(),
                 GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, kRectVertexCount);
}

}  // namespace vne::xwin::examples
