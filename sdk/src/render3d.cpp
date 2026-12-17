#include "gizlet/render3d.hpp"

#include "rlgl.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace gizlet {
namespace {

constexpr int kStreamCapacity = 2048;
constexpr int kAttrPosition = 0;
constexpr int kAttrNormal = 2;
constexpr int kAttrColor = 3;

std::string shader_prefix(bool es, bool for_fragment)
{
    std::string prefix = es ? "#version 300 es\n" : "#version 330\n";
    if (es && for_fragment) {
        prefix += "precision mediump float;\n";
    }
    return prefix;
}

const char *kVertexBody = R"(
in vec3 vertexPosition;
in vec3 vertexNormal;
in vec4 vertexColor;
uniform mat4 matModel;
uniform mat4 matView;
uniform mat4 matProjection;
uniform mat4 matNormal;
uniform vec4 colDiffuse;
uniform vec3 lightDir;
uniform float lighting;
uniform vec2 fogRange;
out vec4 fragColor;
out float fragFog;
void main()
{
    vec4 world = matModel * vec4(vertexPosition, 1.0);
    vec3 normal = normalize((matNormal * vec4(vertexNormal, 0.0)).xyz);
    float diffuse = abs(dot(normal, normalize(lightDir)));
    float shade = mix(1.0, 0.32 + 0.78 * diffuse, lighting);
    vec4 view = matView * world;
    gl_Position = matProjection * view;
    fragFog = clamp((-view.z - fogRange.x) / max(fogRange.y - fogRange.x, 0.001), 0.0, 1.0);
    fragColor = vec4(vertexColor.rgb * colDiffuse.rgb * shade, vertexColor.a * colDiffuse.a);
}
)";

const char *kFragmentBody = R"(
in vec4 fragColor;
in float fragFog;
uniform vec4 fogColor;
out vec4 finalColor;
void main()
{
    finalColor = vec4(mix(fragColor.rgb, fogColor.rgb, fragFog), fragColor.a);
}
)";

unsigned char to_byte(float value)
{
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    return static_cast<unsigned char>(clamped * 255.0f + 0.5f);
}

} // namespace

Mesh3d::~Mesh3d()
{
    reset();
}

Mesh3d::Mesh3d(Mesh3d &&other) noexcept
    : mesh_(other.mesh_), valid_(other.valid_)
{
    other.mesh_ = {};
    other.valid_ = false;
}

Mesh3d &Mesh3d::operator=(Mesh3d &&other) noexcept
{
    if (this != &other) {
        reset();
        mesh_ = other.mesh_;
        valid_ = other.valid_;
        other.mesh_ = {};
        other.valid_ = false;
    }
    return *this;
}

void Mesh3d::reset()
{
    if (valid_) {
        UnloadMesh(mesh_);
    }
    mesh_ = {};
    valid_ = false;
}

struct Render3d::Impl {
    bool ready{};
    Shader shader{};
    Material material{};
    int loc_light_dir{-1};
    int loc_lighting{-1};
    int loc_fog_range{-1};
    int loc_fog_color{-1};
    Camera3D camera{};
    bool in_3d{};
    bool in_target{};
    int draw_calls{};
    Blend blend{Blend::Alpha};
    bool fog_enabled{};
    float fog_color[4]{0.0f, 0.0f, 0.0f, 1.0f};
    float fog_range[2]{0.0f, 0.0f};
    float light_dir[3]{0.35f, 0.85f, 0.4f};
    Mesh stream_mesh{};
    bool stream_ready{};
    std::vector<float> positions;
    std::vector<float> normals;
    std::vector<unsigned char> colors;

    void apply_fog()
    {
        if (!ready) {
            return;
        }
        if (fog_enabled) {
            fog_range[0] = fog_range_start_;
            fog_range[1] = fog_range_end_;
        } else {
            fog_range[0] = 1.0e9f;
            fog_range[1] = 1.0e9f + 1.0e6f;
        }
        SetShaderValue(shader, loc_fog_color, fog_color, SHADER_UNIFORM_VEC4);
        SetShaderValue(shader, loc_fog_range, fog_range, SHADER_UNIFORM_VEC2);
    }

    void set_lighting(float value)
    {
        if (ready) {
            SetShaderValue(shader, loc_lighting, &value, SHADER_UNIFORM_FLOAT);
        }
    }

    void apply_light(const Vec3 &direction)
    {
        const Vec3 unit = normalized(direction);
        light_dir[0] = unit.x != 0.0f || unit.y != 0.0f || unit.z != 0.0f ? unit.x : 0.35f;
        light_dir[1] = unit.x != 0.0f || unit.y != 0.0f || unit.z != 0.0f ? unit.y : 0.85f;
        light_dir[2] = unit.x != 0.0f || unit.y != 0.0f || unit.z != 0.0f ? unit.z : 0.4f;
        SetShaderValue(shader, loc_light_dir, light_dir, SHADER_UNIFORM_VEC3);
    }

    void apply_blend()
    {
        switch (blend) {
        case Blend::Opaque:
            rlDisableColorBlend();
            break;
        case Blend::Alpha:
            rlEnableColorBlend();
            rlSetBlendMode(RL_BLEND_ALPHA);
            break;
        case Blend::Additive:
            rlEnableColorBlend();
            rlSetBlendMode(RL_BLEND_ADDITIVE);
            break;
        }
    }

    void begin_pass(const Camera3D &view_camera, const Vec3 &light_direction)
    {
        if (!ready) {
            return;
        }
        camera = view_camera;
        draw_calls = 0;
        if (!in_3d) {
            BeginMode3D(camera);
            in_3d = true;
        }
        apply_light(light_direction);
        set_lighting(1.0f);
        apply_fog();
        apply_blend();
    }

    float fog_range_start_{};
    float fog_range_end_{};
};

Render3d::Render3d()
    : impl_(std::make_unique<Impl>())
{
}

Render3d::~Render3d()
{
    shutdown();
}

bool Render3d::init()
{
    if (impl_ == nullptr) {
        return false;
    }
    shutdown();
    impl_ = std::make_unique<Impl>();
    const bool es = rlGetVersion() == RL_OPENGL_ES_30;
    const std::string vertex_shader =
        shader_prefix(es, false) + std::string{kVertexBody};
    const std::string fragment_shader =
        shader_prefix(es, true) + std::string{kFragmentBody};
    impl_->shader = LoadShaderFromMemory(vertex_shader.c_str(), fragment_shader.c_str());
    if (impl_->shader.id == 0 || impl_->shader.locs == nullptr) {
        std::fprintf(stderr, "gizlet: 3D shader load failed\n");
        shutdown();
        return false;
    }
    const int required_locs[] = {
        SHADER_LOC_VERTEX_POSITION,
        SHADER_LOC_VERTEX_NORMAL,
        SHADER_LOC_VERTEX_COLOR,
        SHADER_LOC_MATRIX_MODEL,
        SHADER_LOC_MATRIX_VIEW,
        SHADER_LOC_MATRIX_PROJECTION,
        SHADER_LOC_MATRIX_NORMAL,
        SHADER_LOC_COLOR_DIFFUSE,
    };
    for (const int index : required_locs) {
        if (impl_->shader.locs[index] == -1) {
            std::fprintf(stderr, "gizlet: 3D shader missing location %d\n", index);
            shutdown();
            return false;
        }
    }
    impl_->loc_light_dir = GetShaderLocation(impl_->shader, "lightDir");
    impl_->loc_lighting = GetShaderLocation(impl_->shader, "lighting");
    impl_->loc_fog_range = GetShaderLocation(impl_->shader, "fogRange");
    impl_->loc_fog_color = GetShaderLocation(impl_->shader, "fogColor");
    if (impl_->loc_light_dir < 0 || impl_->loc_lighting < 0 || impl_->loc_fog_range < 0 ||
        impl_->loc_fog_color < 0) {
        std::fprintf(stderr, "gizlet: 3D shader missing custom uniform\n");
        shutdown();
        return false;
    }
    impl_->material = LoadMaterialDefault();
    impl_->material.shader = impl_->shader;
    // 固定着色器不使用纹理采样，清空默认纹理避免无用的纹理绑定。
    impl_->material.maps[MATERIAL_MAP_DIFFUSE].texture = Texture2D{};
    if (impl_->material.maps == nullptr) {
        shutdown();
        return false;
    }
    impl_->ready = true;

    // 流式三角形缓冲：先按容量上传，绘制时用 UpdateMeshBuffer 更新实际数据并调整计数。
    impl_->stream_mesh = {};
    impl_->stream_mesh.vertexCount = kStreamCapacity;
    impl_->stream_mesh.triangleCount = kStreamCapacity / 3;
    impl_->stream_mesh.vertices =
        static_cast<float *>(MemAlloc(static_cast<unsigned int>(kStreamCapacity * 3 * sizeof(float))));
    impl_->stream_mesh.normals =
        static_cast<float *>(MemAlloc(static_cast<unsigned int>(kStreamCapacity * 3 * sizeof(float))));
    impl_->stream_mesh.colors = static_cast<unsigned char *>(
        MemAlloc(static_cast<unsigned int>(kStreamCapacity * 4 * sizeof(unsigned char))));
    if (impl_->stream_mesh.vertices == nullptr || impl_->stream_mesh.normals == nullptr ||
        impl_->stream_mesh.colors == nullptr) {
        std::fprintf(stderr, "gizlet: 3D stream mesh allocation failed\n");
        shutdown();
        return false;
    }
    UploadMesh(&impl_->stream_mesh, true);
    impl_->stream_ready = true;
    impl_->apply_fog();
    impl_->set_lighting(1.0f);
    impl_->apply_light(Vec3{0.35f, 0.85f, 0.4f});
    return true;
}

void Render3d::shutdown()
{
    if (impl_ == nullptr) {
        return;
    }
    if (impl_->in_3d) {
        EndMode3D();
        impl_->in_3d = false;
    }
    if (impl_->in_target) {
        EndTextureMode();
        impl_->in_target = false;
    }
    if (impl_->stream_ready) {
        UnloadMesh(impl_->stream_mesh);
        impl_->stream_ready = false;
    }
    impl_->stream_mesh = {};
    if (impl_->material.maps != nullptr) {
        MemFree(impl_->material.maps);
        impl_->material.maps = nullptr;
    }
    if (impl_->shader.id != 0 && impl_->shader.id != rlGetShaderIdDefault()) {
        UnloadShader(impl_->shader);
    }
    impl_->shader = {};
    impl_->ready = false;
    impl_ = std::make_unique<Impl>();
}

bool Render3d::ready() const
{
    return impl_ != nullptr && impl_->ready;
}

RenderTargetPtr Render3d::create_target(int width, int height, bool linear)
{
    return create_render_target(width, height, linear);
}

void Render3d::begin(const Camera3D &camera, Vec3 light_direction)
{
    if (impl_ == nullptr || !impl_->ready) {
        return;
    }
    if (impl_->in_3d) {
        EndMode3D();
        impl_->in_3d = false;
    }
    impl_->begin_pass(camera, light_direction);
}

void Render3d::begin_target(const RenderTarget *target, const Camera3D &camera,
                            Vec3 light_direction)
{
    if (impl_ == nullptr || !impl_->ready) {
        return;
    }
    if (impl_->in_3d) {
        EndMode3D();
        impl_->in_3d = false;
    }
    if (target == nullptr) {
        begin(camera, light_direction);
        return;
    }
    if (!target->valid()) {
        return;
    }
    BeginTextureMode(target->handle);
    impl_->in_target = true;
    impl_->begin_pass(camera, light_direction);
}

void Render3d::end()
{
    if (impl_ == nullptr || !impl_->ready) {
        return;
    }
    if (impl_->in_3d) {
        EndMode3D();
        impl_->in_3d = false;
    }
    if (impl_->in_target) {
        EndTextureMode();
        impl_->in_target = false;
    }
    rlEnableColorBlend();
    rlSetBlendMode(RL_BLEND_ALPHA);
}

void Render3d::clear(Color color)
{
    ClearBackground(color);
}

void Render3d::set_fog(Color color, float start, float end)
{
    if (impl_ == nullptr) {
        return;
    }
    impl_->fog_color[0] = static_cast<float>(color.r) / 255.0f;
    impl_->fog_color[1] = static_cast<float>(color.g) / 255.0f;
    impl_->fog_color[2] = static_cast<float>(color.b) / 255.0f;
    impl_->fog_color[3] = 1.0f;
    impl_->fog_range_start_ = start;
    impl_->fog_range_end_ = end;
    impl_->fog_enabled = end > start;
    impl_->apply_fog();
}

void Render3d::set_blend(Blend blend)
{
    if (impl_ == nullptr) {
        return;
    }
    impl_->blend = blend;
    if (impl_->in_3d) {
        impl_->apply_blend();
    }
}

bool Render3d::upload_mesh(std::span<const Vertex3d> vertices, Mesh3d &mesh)
{
    if (impl_ == nullptr || !impl_->ready || vertices.empty() || vertices.size() % 3 != 0) {
        return false;
    }
    mesh.reset();
    Mesh generated{};
    generated.vertexCount = static_cast<int>(vertices.size());
    generated.triangleCount = static_cast<int>(vertices.size() / 3);
    generated.vertices = static_cast<float *>(
        MemAlloc(static_cast<unsigned int>(vertices.size() * 3 * sizeof(float))));
    generated.normals = static_cast<float *>(
        MemAlloc(static_cast<unsigned int>(vertices.size() * 3 * sizeof(float))));
    generated.colors = static_cast<unsigned char *>(
        MemAlloc(static_cast<unsigned int>(vertices.size() * 4 * sizeof(unsigned char))));
    if (generated.vertices == nullptr || generated.normals == nullptr ||
        generated.colors == nullptr) {
        if (generated.vertices != nullptr) {
            MemFree(generated.vertices);
        }
        if (generated.normals != nullptr) {
            MemFree(generated.normals);
        }
        if (generated.colors != nullptr) {
            MemFree(generated.colors);
        }
        return false;
    }
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const Vertex3d &vertex = vertices[i];
        generated.vertices[i * 3 + 0] = vertex.x;
        generated.vertices[i * 3 + 1] = vertex.y;
        generated.vertices[i * 3 + 2] = vertex.z;
        generated.normals[i * 3 + 0] = vertex.nx;
        generated.normals[i * 3 + 1] = vertex.ny;
        generated.normals[i * 3 + 2] = vertex.nz;
        generated.colors[i * 4 + 0] = to_byte(vertex.r);
        generated.colors[i * 4 + 1] = to_byte(vertex.g);
        generated.colors[i * 4 + 2] = to_byte(vertex.b);
        generated.colors[i * 4 + 3] = 255;
    }
    UploadMesh(&generated, false);
    mesh.mesh_ = generated;
    mesh.valid_ = true;
    return true;
}

void Render3d::free_mesh(Mesh3d *mesh)
{
    if (mesh != nullptr) {
        mesh->reset();
    }
}

void Render3d::draw_mesh(const Mesh3d &mesh, const Mat4 &model, Color tint)
{
    draw_mesh(mesh, model.to_raylib(), tint);
}

void Render3d::draw_mesh(const Mesh3d &mesh, const Matrix &model, Color tint)
{
    if (impl_ == nullptr || !impl_->ready || !mesh.valid_ || !impl_->in_3d) {
        return;
    }
    impl_->set_lighting(1.0f);
    impl_->material.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    DrawMesh(mesh.mesh_, impl_->material, model);
    ++impl_->draw_calls;
}

void Render3d::draw_triangles(std::span<const Vertex3d> vertices, const Mat4 &model, Color tint,
                              bool lit)
{
    if (impl_ == nullptr || !impl_->ready || !impl_->stream_ready || !impl_->in_3d ||
        vertices.size() < 3) {
        return;
    }
    const std::size_t count =
        std::min<std::size_t>(vertices.size(), kStreamCapacity) / 3 * 3;
    if (count == 0) {
        return;
    }
    impl_->positions.resize(count * 3);
    impl_->normals.resize(count * 3);
    impl_->colors.resize(count * 4);
    for (std::size_t i = 0; i < count; ++i) {
        const Vertex3d &vertex = vertices[i];
        impl_->positions[i * 3 + 0] = vertex.x;
        impl_->positions[i * 3 + 1] = vertex.y;
        impl_->positions[i * 3 + 2] = vertex.z;
        impl_->normals[i * 3 + 0] = vertex.nx;
        impl_->normals[i * 3 + 1] = vertex.ny;
        impl_->normals[i * 3 + 2] = vertex.nz;
        impl_->colors[i * 4 + 0] = to_byte(vertex.r);
        impl_->colors[i * 4 + 1] = to_byte(vertex.g);
        impl_->colors[i * 4 + 2] = to_byte(vertex.b);
        impl_->colors[i * 4 + 3] = 255;
    }
    UpdateMeshBuffer(impl_->stream_mesh, kAttrPosition, impl_->positions.data(),
                     static_cast<int>(impl_->positions.size() * sizeof(float)), 0);
    UpdateMeshBuffer(impl_->stream_mesh, kAttrNormal, impl_->normals.data(),
                     static_cast<int>(impl_->normals.size() * sizeof(float)), 0);
    UpdateMeshBuffer(impl_->stream_mesh, kAttrColor, impl_->colors.data(),
                     static_cast<int>(impl_->colors.size() * sizeof(unsigned char)), 0);
    impl_->stream_mesh.vertexCount = static_cast<int>(count);
    impl_->stream_mesh.triangleCount = static_cast<int>(count / 3);
    impl_->set_lighting(lit ? 1.0f : 0.0f);
    impl_->material.maps[MATERIAL_MAP_DIFFUSE].color = tint;
    DrawMesh(impl_->stream_mesh, impl_->material, model.to_raylib());
    ++impl_->draw_calls;
}

int Render3d::draw_calls() const
{
    return impl_ != nullptr ? impl_->draw_calls : 0;
}

Camera3D Render3d::make_camera(Vector3 position, Vector3 target, float fov_y)
{
    Camera3D camera{};
    camera.position = position;
    camera.target = target;
    camera.up = Vector3{0.0f, 1.0f, 0.0f};
    camera.fovy = fov_y;
    camera.projection = CAMERA_PERSPECTIVE;
    return camera;
}

} // namespace gizlet
