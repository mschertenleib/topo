#include "application.hpp"
#include "unique_handle.hpp"
#include "vec.hpp"

#include <gdal_priv.h>
#include <ogrsf_frmts.h>

#define GLFW_INCLUDE_GLCOREARB
#define GLFW_INCLUDE_GLEXT
#include <GLFW/glfw3.h>

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <numbers>
#include <print>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

#define ENUMERATE_GL_FUNCTIONS(X)                                              \
    X(PFNGLENABLEPROC, glEnable)                                               \
    X(PFNGLDEBUGMESSAGECALLBACKPROC, glDebugMessageCallback)                   \
    X(PFNGLCREATESHADERPROC, glCreateShader)                                   \
    X(PFNGLDELETESHADERPROC, glDeleteShader)                                   \
    X(PFNGLSHADERSOURCEPROC, glShaderSource)                                   \
    X(PFNGLCOMPILESHADERPROC, glCompileShader)                                 \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv)                                     \
    X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog)                           \
    X(PFNGLCREATEPROGRAMPROC, glCreateProgram)                                 \
    X(PFNGLDELETEPROGRAMPROC, glDeleteProgram)                                 \
    X(PFNGLATTACHSHADERPROC, glAttachShader)                                   \
    X(PFNGLLINKPROGRAMPROC, glLinkProgram)                                     \
    X(PFNGLGETPROGRAMIVPROC, glGetProgramiv)                                   \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog)                         \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays)                             \
    X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays)                       \
    X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray)                             \
    X(PFNGLGENBUFFERSPROC, glGenBuffers)                                       \
    X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers)                                 \
    X(PFNGLBINDBUFFERPROC, glBindBuffer)                                       \
    X(PFNGLBUFFERDATAPROC, glBufferData)                                       \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)                     \
    X(PFNGLVERTEXATTRIBIPOINTERPROC, glVertexAttribIPointer)                   \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray)             \
    X(PFNGLVIEWPORTPROC, glViewport)                                           \
    X(PFNGLCLEARCOLORPROC, glClearColor)                                       \
    X(PFNGLCLEARPROC, glClear)                                                 \
    X(PFNGLUSEPROGRAMPROC, glUseProgram)                                       \
    X(PFNGLPROGRAMUNIFORM3FPROC, glProgramUniform3f)                           \
    X(PFNGLUNIFORM3FPROC, glUniform3f)                                         \
    X(PFNGLUNIFORM2IPROC, glUniform2i)                                         \
    X(PFNGLUNIFORM3IPROC, glUniform3i)                                         \
    X(PFNGLUNIFORMMATRIX3FVPROC, glUniformMatrix3fv)                           \
    X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv)                           \
    X(PFNGLDRAWARRAYSPROC, glDrawArrays)                                       \
    X(PFNGLDRAWELEMENTSPROC, glDrawElements)                                   \
    X(PFNGLBLENDFUNCPROC, glBlendFunc)                                         \
    X(PFNGLDEPTHMASKPROC, glDepthMask)                                         \
    X(PFNGLCREATETEXTURESPROC, glCreateTextures)                               \
    X(PFNGLDELETETEXTURESPROC, glDeleteTextures)                               \
    X(PFNGLTEXTURESTORAGE2DPROC, glTextureStorage2D)                           \
    X(PFNGLTEXTURESUBIMAGE2DPROC, glTextureSubImage2D)                         \
    X(PFNGLTEXTUREPARAMETERIPROC, glTextureParameteri)                         \
    X(PFNGLGENERATETEXTUREMIPMAPPROC, glGenerateTextureMipmap)                 \
    X(PFNGLBINDTEXTUREUNITPROC, glBindTextureUnit)                             \
    X(PFNGLPIXELSTOREIPROC, glPixelStorei)                                     \
    X(PFNGLGETINTEGERVPROC, glGetIntegerv)                                     \
    X(PFNGLCLIPCONTROLPROC, glClipControl)                                     \
    X(PFNGLDEPTHFUNCPROC, glDepthFunc)                                         \
    X(PFNGLCLEARDEPTHPROC, glClearDepth)

#define DECLARE_GL_FUNCTION(type, name) type name {nullptr};
ENUMERATE_GL_FUNCTIONS(DECLARE_GL_FUNCTION)
#undef DECLARE_GL_FUNCTION

struct GL_deleter
{
    void (*destroy)(GLuint);
    void operator()(GLuint handle)
    {
        destroy(handle);
    }
};

struct GL_array_deleter
{
    void (*destroy)(GLsizei, const GLuint *);
    void operator()(GLuint handle)
    {
        destroy(1, &handle);
    }
};

struct mat3f
{
    float m[9];
};

struct mat4f
{
    float m[16];
};

struct Camera
{
    vec3d position; // Absolute LV95 meters
    vec3i origin;   // Absolute LV95 meters
    vec3f offset;   // LV95 meters relative to origin
    mat3f world_to_camera_rotation;
    mat4f perspective_projection;
    float yaw;
    float pitch;
    float sensitivity;
    float speed;
    double last_mouse_x;
    double last_mouse_y;
};

void glfw_error_callback(int error, const char *description)
{
    std::cerr << "GLFW error " << error << ": " << description << '\n';
}

void load_gl_functions()
{
#define LOAD_GL_FUNCTION(type, name)                                           \
    name = reinterpret_cast<type>(glfwGetProcAddress(#name));                  \
    assert(name != nullptr);

    ENUMERATE_GL_FUNCTIONS(LOAD_GL_FUNCTION)

#undef LOAD_GL_FUNCTION
}

void APIENTRY gl_debug_callback([[maybe_unused]] GLenum source,
                                GLenum type,
                                [[maybe_unused]] GLuint id,
                                GLenum severity,
                                [[maybe_unused]] GLsizei length,
                                const GLchar *message,
                                [[maybe_unused]] const void *user_param)
{
    if (type == GL_DEBUG_TYPE_OTHER ||
        severity == GL_DEBUG_SEVERITY_NOTIFICATION)
    {
        return;
    }
    std::cerr << message << '\n';
}

[[nodiscard]] vec2i tile_origin_1km(const vec2d &p) noexcept
{
    return static_cast<vec2i>(floor(p / 1000.0)) * 1000;
}

[[nodiscard]] vec2i tile_origin_buildings(const vec2d &p) noexcept
{
    constexpr vec2i size {4375, 3000};
    constexpr vec2i origin {2536875, 1152000};
    return origin + static_cast<vec2i>(floor((p - static_cast<vec2d>(origin)) /
                                             static_cast<vec2d>(size))) *
                        size;
}

[[nodiscard]] std::string read_file(const std::filesystem::path &path)
{
    if (!std::filesystem::exists(path))
    {
        throw std::runtime_error(
            std::format("File \"{}\" does not exist", path.string()));
    }

    if (!std::filesystem::is_regular_file(path))
    {
        throw std::runtime_error(
            std::format("File \"{}\" is not a regular file", path.string()));
    }

    const auto file_size = std::filesystem::file_size(path);

    std::ifstream file(path);
    if (!file)
    {
        throw std::runtime_error(
            std::format("Failed to open file \"{}\"", path.string()));
    }

    std::string result;
    result.resize_and_overwrite(
        file_size,
        [&file](char *buf, std::size_t buf_size)
        {
            file.read(buf, static_cast<std::streamsize>(buf_size));
            return file.gcount();
        });

    return result;
}

[[nodiscard]] auto load_height_field(const char *file_path)
{
    if (!std::filesystem::exists(file_path))
    {
        throw std::runtime_error(
            std::format("File \"{}\" does not exist", file_path));
    }

    const GDALDatasetUniquePtr dataset {
        GDALDataset::Open(file_path, GDAL_OF_RASTER | GDAL_OF_READONLY)};
    if (!dataset)
    {
        throw std::runtime_error(
            std::format("Could not open height field \"{}\"", file_path));
    }

    auto *const band = dataset->GetRasterBand(1);
    if (!band)
    {
        throw std::runtime_error(std::format(
            "Missing elevation band in height field \"{}\"", file_path));
    }

    const auto size_x = static_cast<std::uint32_t>(dataset->GetRasterXSize());
    const auto size_y = static_cast<std::uint32_t>(dataset->GetRasterYSize());
    std::vector<vec3f> vertices(size_x * size_y);

    // Read elevations into the z components
    if (band->RasterIO(GF_Read,
                       0,
                       0,
                       static_cast<int>(size_x),
                       static_cast<int>(size_y),
                       &vertices.front().z,
                       static_cast<int>(size_x),
                       static_cast<int>(size_y),
                       GDT_Float32,
                       sizeof(vec3f),
                       static_cast<GSpacing>(size_x) * sizeof(vec3f),
                       nullptr) != CE_None)
    {
        throw std::runtime_error(
            std::format("Failed to read height values from height field \"{}\"",
                        file_path));
    }

    double gt[6] {};
    if (dataset->GetGeoTransform(gt) != CE_None)
    {
        throw std::runtime_error(std::format(
            "Failed to retrieve geotransform from height field \"{}\"",
            file_path));
    }

    const auto scale = static_cast<float>(band->GetScale());
    const auto offset = static_cast<float>(band->GetOffset());
    float min_z {std::numeric_limits<float>::max()};
    for (auto &vertex : vertices)
    {
        vertex.z = vertex.z * scale + offset;
        if (vertex.z < min_z)
            min_z = vertex.z;
    }

    const auto dx = static_cast<float>(gt[1]);
    const auto dy = static_cast<float>(-gt[5]);

    for (std::uint32_t y {0}; y < size_y; ++y)
    {
        const auto py = (static_cast<float>(size_y - y) - 0.5f) * dy;

        for (std::uint32_t x {0}; x < size_x; ++x)
        {
            auto &vertex = vertices[y * size_x + x];
            vertex.x = (static_cast<float>(x) + 0.5f) * dx;
            vertex.y = py;
        }
    }

    std::vector<std::uint32_t> indices;
    indices.reserve((size_x - 1) * (size_y - 1) * 6);
    for (std::uint32_t y {0}; y < size_y - 1; ++y)
    {
        for (std::uint32_t x {0}; x < size_x - 1; ++x)
        {
            const auto tl = y * size_x + x;
            const auto tr = y * size_x + x + 1;
            const auto bl = (y + 1) * size_x + x;
            const auto br = (y + 1) * size_x + x + 1;

            indices.push_back(tl);
            indices.push_back(bl);
            indices.push_back(tr);

            indices.push_back(tr);
            indices.push_back(bl);
            indices.push_back(br);
        }
    }

    GLuint vao_gl {};
    glGenVertexArrays(1, &vao_gl);
    Unique_handle vao(vao_gl, GL_array_deleter {glDeleteVertexArrays});
    glBindVertexArray(vao.get());

    GLuint vbo_gl {};
    glGenBuffers(1, &vbo_gl);
    Unique_handle vbo(vbo_gl, GL_array_deleter {glDeleteBuffers});
    glBindBuffer(GL_ARRAY_BUFFER, vbo.get());
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizei>(vertices.size() * sizeof(vertices[0])),
                 vertices.data(),
                 GL_STATIC_DRAW);

    GLuint ibo_gl {};
    glGenBuffers(1, &ibo_gl);
    Unique_handle ibo(ibo_gl, GL_array_deleter {glDeleteBuffers});
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo.get());
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizei>(indices.size() * sizeof(indices[0])),
                 indices.data(),
                 GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(vec3f), 0);

    glBindVertexArray(0);

    return std::tuple {
        std::move(vao), std::move(vbo), std::move(ibo), indices.size(), min_z};
}

[[nodiscard]] auto load_orthophoto(const char *file_path)
{
    if (!std::filesystem::exists(file_path))
    {
        throw std::runtime_error(
            std::format("File \"{}\" does not exist", file_path));
    }

    const GDALDatasetUniquePtr dataset(
        GDALDataset::Open(file_path, GDAL_OF_RASTER | GDAL_OF_READONLY));
    if (!dataset)
    {
        throw std::runtime_error("Could not open orthophoto");
    }

    const auto width = dataset->GetRasterXSize();
    const auto height = dataset->GetRasterYSize();

    // FIXME: the texture coordinate mapping could be either:
    // - simplified: if we know the geometry and orthophoto coincide
    // exactly,
    //   the whole uv transformation simplifies and we don't need the
    //   geotransform
    // - made correct for more diverse files: currently, the origin shift of
    // the
    //   geometry and orthophoto are assumed to coincide, and we would
    //   probably need to consider scaling too

    // Affine geographic transformation and its inverse
    double gt[6] {};
    double inv_gt[6] {};
    if (dataset->GetGeoTransform(gt) != CE_None ||
        !GDALInvGeoTransform(gt, inv_gt))
    {
        throw std::runtime_error("Invalid orthophoto geotransform");
    }

    // Local XY -> normalized texture coordinates
    const vec3f uv_row0 {static_cast<float>(inv_gt[1] / width),
                         static_cast<float>(inv_gt[2] / width),
                         0.0f};
    const vec3f uv_row1 {static_cast<float>(inv_gt[4] / height),
                         static_cast<float>(inv_gt[5] / height),
                         1.0f};

    // Identify the RGB bands
    int bands[3] {};
    for (int i {1}; i <= dataset->GetRasterCount(); ++i)
    {
        switch (dataset->GetRasterBand(i)->GetColorInterpretation())
        {
        case GCI_RedBand: bands[0] = i; break;
        case GCI_GreenBand: bands[1] = i; break;
        case GCI_BlueBand: bands[2] = i; break;
        default: break;
        }
    }
    if (!bands[0] || !bands[1] || !bands[2])
    {
        throw std::runtime_error("Expected an RGB orthophoto");
    }

    GLint max_texture_size {};
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &max_texture_size);
    if (width > max_texture_size || height > max_texture_size)
    {
        throw std::runtime_error("Orthophoto exceeds maximum texture size");
    }

    std::vector<std::uint8_t> pixels(
        static_cast<std::size_t>(width * height * 3));
    if (dataset->RasterIO(GF_Read,
                          0,
                          0,
                          width,
                          height,
                          pixels.data(),
                          width,
                          height,
                          GDT_Byte,
                          3,
                          bands,
                          3,
                          static_cast<GSpacing>(width) * 3,
                          1,
                          nullptr) != CE_None)
    {
        throw std::runtime_error("Could not read orthophoto");
    }

    GLuint texture_gl {};
    glCreateTextures(GL_TEXTURE_2D, 1, &texture_gl);
    Unique_handle texture(texture_gl, GL_array_deleter {glDeleteTextures});

    const auto levels = static_cast<GLsizei>(
        std::bit_width(static_cast<unsigned int>(std::max(width, height))));

    glTextureStorage2D(texture.get(), levels, GL_RGB8, width, height);

    GLint unpack_alignment {};
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpack_alignment);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    glTextureSubImage2D(texture.get(),
                        0,
                        0,
                        0,
                        width,
                        height,
                        GL_RGB,
                        GL_UNSIGNED_BYTE,
                        pixels.data());

    glPixelStorei(GL_UNPACK_ALIGNMENT, unpack_alignment);

    glGenerateTextureMipmap(texture.get());

    glTextureParameteri(
        texture.get(), GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTextureParameteri(texture.get(), GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(texture.get(), GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(texture.get(), GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    return std::tuple {std::move(texture), uv_row0, uv_row1};
}

[[nodiscard]] auto load_buildings_layer(GDALDataset &dataset,
                                        const char *name,
                                        std::vector<vec3f> &vertices,
                                        const vec2d &bounds_min,
                                        const vec2d &bounds_max)
{
    auto *const layer = dataset.GetLayerByName(name);
    if (!layer)
    {
        throw std::runtime_error(
            std::format("Missing buildings layer \"{}\"", name));
    }

    std::uint32_t multipolygon_count {0};
    std::uint32_t polygon_count {0};
    std::uint32_t tin_count {0};
    std::uint32_t triangle_count {0};

    layer->SetSpatialFilterRect(
        bounds_min.x, bounds_min.y, bounds_max.x, bounds_max.y);

    for (const auto &feature : *layer)
    {
        const auto *const geometry = feature->GetGeometryRef();
        if (!geometry || geometry->IsEmpty())
        {
            continue;
        }

        switch (wkbFlatten(geometry->getGeometryType()))
        {
        case wkbMultiPolygon:
        {
            ++multipolygon_count;
            for (const OGRPolygon *const polygon : *geometry->toMultiPolygon())
            {
                ++polygon_count;

                const auto *const ring = polygon->getExteriorRing();
                // A polygon with an exterior ring of 4 points and without
                // interior holes is just a triangle (the starting point of
                // the ring is also included at the end)
                if (ring->getNumPoints() != 4 ||
                    polygon->getNumInteriorRings() != 0)
                {
                    throw std::runtime_error("Unexpected polygon");
                }
                for (int i {0}; i < 3; ++i)
                {
                    vertices.emplace_back(
                        static_cast<float>(ring->getX(i) - bounds_min.x),
                        static_cast<float>(ring->getY(i) - bounds_min.y),
                        static_cast<float>(ring->getZ(i)));
                }
            }
            break;
        }
        case wkbTIN:
        {
            ++tin_count;
            for (const OGRTriangle *const triangle :
                 *geometry->toTriangulatedSurface())
            {
                ++triangle_count;

                const auto *const ring = triangle->getExteriorRing();
                for (int i {0}; i < 3; ++i)
                {
                    vertices.emplace_back(
                        static_cast<float>(ring->getX(i) - bounds_min.x),
                        static_cast<float>(ring->getY(i) - bounds_min.y),
                        static_cast<float>(ring->getZ(i)));
                }
            }
            break;
        }
        default: throw std::runtime_error("Unexpected geometry type");
        }
    }

    layer->SetSpatialFilter(nullptr);

    std::cout << std::format("Buildings layer \"{}\":\n", name)
              << std::format("  {} multipolygons, {} polygons\n",
                             multipolygon_count,
                             polygon_count)
              << std::format(
                     "  {} TINs, {} triangles\n", tin_count, triangle_count);
}

[[nodiscard]] auto load_buildings(const char *file_path,
                                  const vec2d &bounds_min,
                                  const vec2d &bounds_max)
{
    if (!std::filesystem::exists(file_path))
    {
        throw std::runtime_error(
            std::format("File \"{}\" does not exist", file_path));
    }

    const GDALDatasetUniquePtr dataset(
        GDALDataset::Open(file_path, GDAL_OF_VECTOR | GDAL_OF_READONLY));
    if (!dataset)
    {
        throw std::runtime_error("Failed to open geodatabase");
    }

    std::vector<vec3f> vertices;
#if 1
    load_buildings_layer(*dataset, "Wall", vertices, bounds_min, bounds_max);
    load_buildings_layer(*dataset, "Roof", vertices, bounds_min, bounds_max);
#else
    load_buildings_layer(
        *dataset, "Roof_solid", vertices, bounds_min, bounds_max);
    load_buildings_layer(
        *dataset, "Building_solid", vertices, bounds_min, bounds_max);
#endif

    std::cout << std::format("Total triangles: {}\n", vertices.size() / 3);

    GLuint vao_gl {};
    glGenVertexArrays(1, &vao_gl);
    Unique_handle vao(vao_gl, GL_array_deleter {glDeleteVertexArrays});
    glBindVertexArray(vao.get());

    GLuint vbo_gl {};
    glGenBuffers(1, &vbo_gl);
    Unique_handle vbo(vbo_gl, GL_array_deleter {glDeleteBuffers});
    glBindBuffer(GL_ARRAY_BUFFER, vbo.get());
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizei>(vertices.size() * sizeof(vec3f)),
                 vertices.data(),
                 GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(vec3f), 0);

    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    return std::tuple {std::move(vao), std::move(vbo), vertices.size()};
}

[[nodiscard]] auto create_shader(GLenum type, const char *source)
{
    Unique_handle shader(glCreateShader(type), GL_deleter {glDeleteShader});

    glShaderSource(shader.get(), 1, &source, nullptr);
    glCompileShader(shader.get());

    int success {};
    glGetShaderiv(shader.get(), GL_COMPILE_STATUS, &success);
    if (!success)
    {
        int buf_length {};
        glGetShaderiv(shader.get(), GL_INFO_LOG_LENGTH, &buf_length);
        std::string message(static_cast<std::size_t>(buf_length), '\0');
        glGetShaderInfoLog(shader.get(), buf_length, nullptr, message.data());
        throw std::runtime_error(
            std::format("Shader compilation failed:\n{}\n", message));
    }

    return shader;
}

[[nodiscard]] auto create_program(GLuint vertex_shader, GLuint fragment_shader)
{
    Unique_handle program(glCreateProgram(), GL_deleter {glDeleteProgram});

    glAttachShader(program.get(), vertex_shader);
    glAttachShader(program.get(), fragment_shader);
    glLinkProgram(program.get());

    int success {};
    glGetProgramiv(program.get(), GL_LINK_STATUS, &success);
    if (!success)
    {
        int buf_length {};
        glGetProgramiv(program.get(), GL_INFO_LOG_LENGTH, &buf_length);
        std::string message(static_cast<std::size_t>(buf_length), '\0');
        glGetProgramInfoLog(program.get(), buf_length, nullptr, message.data());
        throw std::runtime_error(
            std::format("Program linking failed:\n{}\n", message));
    }

    return program;
}

[[nodiscard]] auto
create_program(const std::filesystem::path &vertex_shader_path,
               const std::filesystem::path &fragment_shader_path)
{
    const auto vertex_shader_code = read_file(vertex_shader_path);
    const auto vertex_shader =
        create_shader(GL_VERTEX_SHADER, vertex_shader_code.c_str());

    const auto fragment_shader_code = read_file(fragment_shader_path);
    const auto fragment_shader =
        create_shader(GL_FRAGMENT_SHADER, fragment_shader_code.c_str());

    return create_program(vertex_shader.get(), fragment_shader.get());
}

[[nodiscard]] vec3f camera_forward(float yaw, float pitch) noexcept
{
    const auto cos_pitch = std::cos(pitch);
    return normalize(vec3f {
        cos_pitch * std::cos(yaw), cos_pitch * std::sin(yaw), std::sin(pitch)});
}

[[nodiscard]] mat3f make_view_rotation(const vec3f &forward) noexcept
{
    // FIXME: this is correct as long as we disallow looking straight down
    // or straight up, but we should be doing this differently: whenever we
    // need to recompute the view, we should do so based on the old one (and
    // not just the forward vector), such that we avoid any problems with
    // the singularities. That would then have to be more tightly coupled to
    // the pitch/yaw representation from the control inputs. Or we might
    // want to use quaternions?

    constexpr vec3f world_up {0.0f, 0.0f, 1.0f};
    const auto right = normalize(cross(forward, world_up));
    const auto up = cross(right, forward);

    mat3f result {};

    result.m[0] = right.x;
    result.m[1] = up.x;
    result.m[2] = -forward.x;

    result.m[3] = right.y;
    result.m[4] = up.y;
    result.m[5] = -forward.y;

    result.m[6] = right.z;
    result.m[7] = up.z;
    result.m[8] = -forward.z;

    return result;
}

[[nodiscard]] mat4f make_perspective_matrix(float vertical_fov,
                                            float aspect_ratio,
                                            float near_plane) noexcept
{
    const auto f = 1.0f / std::tan(vertical_fov * 0.5f);

    mat4f result {};

    result.m[0] = f / aspect_ratio;
    result.m[1] = 0.0f;
    result.m[2] = 0.0f;
    result.m[3] = 0.0f;

    result.m[4] = 0.0f;
    result.m[5] = f;
    result.m[6] = 0.0f;
    result.m[7] = 0.0f;

    result.m[8] = 0.0f;
    result.m[9] = 0.0f;
    result.m[10] = 0.0f;
    result.m[11] = -1.0f;

    result.m[12] = 0.0f;
    result.m[13] = 0.0f;
    result.m[14] = near_plane;
    result.m[15] = 0.0f;

    return result;
}

void update_camera(GLFWwindow *window, float delta_t, Camera &camera)
{
    // FIXME: this must be completely changed

    double mouse_x {};
    double mouse_y {};
    glfwGetCursorPos(window, &mouse_x, &mouse_y);

    const auto dx = static_cast<float>(mouse_x - camera.last_mouse_x);
    const auto dy = static_cast<float>(mouse_y - camera.last_mouse_y);

    camera.last_mouse_x = mouse_x;
    camera.last_mouse_y = mouse_y;

    camera.yaw -= dx * camera.sensitivity;
    camera.pitch -= dy * camera.sensitivity;
    camera.pitch = std::clamp(camera.pitch,
                              -0.49f * std::numbers::pi_v<float>,
                              0.49f * std::numbers::pi_v<float>);

    const auto forward =
        static_cast<vec3d>(camera_forward(camera.yaw, camera.pitch));
    const auto forward_xy = normalize(vec3d {forward.x, forward.y, 0.0});
    const vec3d right {forward_xy.y, -forward_xy.x, 0.0};

    const auto delta = static_cast<double>(camera.speed * delta_t);

    // FIXME: to have a uniformly correct speed, movement controls should
    // first orient the velocity vector, then only update position as the
    // last step.

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
    {
        camera.position += forward_xy * delta;
    }
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
    {
        camera.position -= forward_xy * delta;
    }
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
    {
        camera.position += right * delta;
    }
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
    {
        camera.position -= right * delta;
    }
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS)
    {
        camera.position.z += delta;
    }
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS)
    {
        camera.position.z -= delta;
    }
}

} // namespace

void run_application()
{
    glfwSetErrorCallback(&glfw_error_callback);

    const Unique_handle glfw_context(glfwInit(), [] { glfwTerminate(); });
    if (!glfw_context.has_value())
    {
        throw std::runtime_error("Failed to initialize GLFW");
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_API);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
    glfwWindowHint(GLFW_CONTEXT_DEBUG, GLFW_TRUE);
    glfwWindowHint(GLFW_SAMPLES, 0);

    const Unique_handle window(
        glfwCreateWindow(1280, 720, "Topo", nullptr, nullptr),
        [](GLFWwindow *w) { glfwDestroyWindow(w); });
    if (!window.has_value())
    {
        throw std::runtime_error("Failed to create GLFW window");
    }

    glfwMakeContextCurrent(window.get());
    glfwSwapInterval(1);

    load_gl_functions();

    glEnable(GL_DEBUG_OUTPUT);
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
    glDebugMessageCallback(&gl_debug_callback, nullptr);

#define TILE           0
#define TERRAIN_HEIGHT 1

    const auto query_point = std::array {vec2d {2538000.0, 1152000.0},
                                         vec2d {2513000.0, 1160000.0},
                                         vec2d {2549000.0, 1131000.0},
                                         vec2d {2594000.0, 1114000.0}}[TILE];
    const auto origin_1km = tile_origin_1km(query_point);
    const auto origin_buildings = tile_origin_buildings(query_point);

    std::println("Query point [{:.1f}, {:.1f}]", query_point.x, query_point.y);
    std::println("  1km tile      [{}, {}]", origin_1km.x, origin_1km.y);
    std::println(
        "  building tile [{}, {}]", origin_buildings.x, origin_buildings.y);

    const std::filesystem::path folder("../../geo_data");
    const std::vector paths(
        std::from_range,
        std::filesystem::directory_iterator(folder) |
            std::views::transform(&std::filesystem::directory_entry::path));

    const auto find_file = [&paths](const char *name, const vec2i &tile)
    {
        const auto it = std::ranges::find_if(
            paths,
            [name, &tile](const std::filesystem::path &path)
            {
                const auto path_str = path.string();
                return path_str.contains(name) &&
                       path_str.contains(std::format(
                           "{:4}-{:4}", tile.x / 1000, tile.y / 1000));
            });

        if (it == std::ranges::end(paths))
        {
            throw std::runtime_error(std::format(
                "Failed to find {} tile [{}, {}]", name, tile.x, tile.y));
        }
        return *it;
    };

    const auto orthophoto_file = find_file("swissimage", origin_1km);
#ifdef TERRAIN_HEIGHT
    const auto height_file = find_file("swissalti3d", origin_1km);
#else
    const auto height_file = find_file("swissurface3d-raster", origin_1km);
#endif

    const auto program =
        create_program("shaders/shader.vert", "shaders/shader.frag");

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_GREATER);
    glClearDepth(0.0);

    GDALAllRegister();

    const auto [vao, vbo, ibo, num_indices, min_z] =
        load_height_field(height_file.string().c_str());

    const auto [orthophoto, uv_row0, uv_row1] =
        load_orthophoto(orthophoto_file.string().c_str());

    glBindTextureUnit(0, orthophoto.get());
    glProgramUniform3f(program.get(), 5, uv_row0.x, uv_row0.y, uv_row0.z);
    glProgramUniform3f(program.get(), 6, uv_row1.x, uv_row1.y, uv_row1.z);

    const auto bounds_min = static_cast<vec2d>(origin_1km);
    const auto bounds_max = bounds_min + vec2d {1000.0, 1000.0};
    const auto [buildings_vao, buildings_vbo, buildings_vertex_count] =
        load_buildings((folder / "SWISSBUILDINGS3D_3_0.gdb").string().c_str(),
                       bounds_min,
                       bounds_max);
    const auto buildings_program =
        create_program("shaders/buildings.vert", "shaders/buildings.frag");

    if (glfwRawMouseMotionSupported())
    {
        glfwSetInputMode(window.get(), GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    }
    bool camera_active {false};
    double mouse_x {};
    double mouse_y {};
    glfwGetCursorPos(window.get(), &mouse_x, &mouse_y);
    Camera camera {.position = {query_point.x,
                                query_point.y,
                                static_cast<double>(min_z) + 200.0},
                   .origin = {},
                   .offset = {},
                   .world_to_camera_rotation = {},
                   .perspective_projection = {},
                   .yaw = std::numbers::pi_v<float> * 0.25f,
                   .pitch = 0.0f,
                   .sensitivity = 0.005f,
                   .speed = 32.0f,
                   .last_mouse_x = mouse_x,
                   .last_mouse_y = mouse_y};

    int num_frames {0};
    double last_time {glfwGetTime()};
    double last_frame_time {glfwGetTime()};
    bool e_pressed {false};
    bool q_pressed {false};

    while (!glfwWindowShouldClose(window.get()))
    {
        glfwPollEvents();

        if (glfwGetKey(window.get(), GLFW_KEY_ESCAPE) == GLFW_PRESS &&
            camera_active)
        {
            camera_active = false;
            glfwSetInputMode(window.get(), GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        }
        else if (glfwGetMouseButton(window.get(), GLFW_MOUSE_BUTTON_LEFT) ==
                     GLFW_PRESS &&
                 !camera_active)
        {
            camera_active = true;
            glfwSetInputMode(window.get(), GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        }

        if (glfwGetKey(window.get(), GLFW_KEY_E) == GLFW_PRESS)
        {
            if (!e_pressed)
            {
                e_pressed = true;
                camera.speed *= 2.0f;
            }
        }
        else
        {
            e_pressed = false;
        }

        if (glfwGetKey(window.get(), GLFW_KEY_Q) == GLFW_PRESS)
        {
            if (!q_pressed)
            {
                q_pressed = true;
                camera.speed *= 0.5f;
            }
        }
        else
        {
            q_pressed = false;
        }

        const auto frame_time = glfwGetTime();
        const auto delta_t = static_cast<float>(frame_time - last_frame_time);
        if (camera_active)
        {
            update_camera(window.get(), delta_t, camera);
        }
        last_frame_time = frame_time;

        int width {};
        int height {};
        glfwGetFramebufferSize(window.get(), &width, &height);
        glViewport(0, 0, width, height);

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(program.get());

        const auto camera_origin = floor(camera.position);
        camera.origin = static_cast<vec3i>(camera_origin);
        camera.offset = static_cast<vec3f>(camera.position - camera_origin);
        camera.world_to_camera_rotation =
            make_view_rotation(camera_forward(camera.yaw, camera.pitch));
        camera.perspective_projection = make_perspective_matrix(
            90.0f / 180.0f * std::numbers::pi_v<float>,
            static_cast<float>(width) / static_cast<float>(height),
            0.01f);

        glUniform3i(0, camera.origin.x, camera.origin.y, camera.origin.z);
        glUniform3f(1, camera.offset.x, camera.offset.y, camera.offset.z);
        glUniformMatrix3fv(2, 1, GL_FALSE, camera.world_to_camera_rotation.m);
        glUniformMatrix4fv(3, 1, GL_FALSE, camera.perspective_projection.m);

        glUniform2i(4, origin_1km.x, origin_1km.y);

        glBindVertexArray(vao.get());
        glDrawElements(GL_TRIANGLES,
                       static_cast<GLsizei>(num_indices),
                       GL_UNSIGNED_INT,
                       nullptr);

#if 1
        glUseProgram(buildings_program.get());

        glUniform3i(0, camera.origin.x, camera.origin.y, camera.origin.z);
        glUniform3f(1, camera.offset.x, camera.offset.y, camera.offset.z);
        glUniformMatrix3fv(2, 1, GL_FALSE, camera.world_to_camera_rotation.m);
        glUniformMatrix4fv(3, 1, GL_FALSE, camera.perspective_projection.m);

        glUniform2i(4, origin_1km.x, origin_1km.y);

        glBindVertexArray(buildings_vao.get());
        glDrawArrays(
            GL_TRIANGLES, 0, static_cast<GLsizei>(buildings_vertex_count));
#endif

        glfwSwapBuffers(window.get());

        ++num_frames;
        const double current_time {glfwGetTime()};
        if (const auto elapsed = current_time - last_time; elapsed >= 1.0)
        {
            std::cout << std::format("{:7.2f} fps\r",
                                     static_cast<double>(num_frames) / elapsed)
                      << std::flush;
            num_frames = 0;
            last_time = current_time;
        }
    }
}
