#include "application.hpp"
#include "unique_handle.hpp"
#include "vec.hpp"

#include <pdal/Dimension.hpp>
#include <pdal/filters/StreamCallbackFilter.hpp>
#include <pdal/io/CopcReader.hpp>
#include <pdal/io/LasReader.hpp>
#include <pdal/Options.hpp>
#include <pdal/PointRef.hpp>
#include <pdal/PointTable.hpp>
#include <pdal/StageFactory.hpp>

#define GLFW_INCLUDE_GLCOREARB
#define GLFW_INCLUDE_GLEXT
#include <GLFW/glfw3.h>

#include <cassert>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <numbers>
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
    X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation)                       \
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
    X(PFNGLPROGRAMUNIFORM3FPROC, glProgramUniform3f)                           \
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

struct mat4f
{
    float m[16];
};

struct Camera
{
    vec3f position;
    float yaw;
    float pitch;
    float sensitivity;
    float speed;
    double last_mouse_x;
    double last_mouse_y;
};

struct Vertex
{
    vec3f position;
    std::uint16_t intensity;
    std::uint8_t classification;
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

[[nodiscard]] std::string read_file(const std::filesystem::path &path)
{
    if (!std::filesystem::exists(path))
    {
        throw std::runtime_error(
            std::format("File \"{}\" does not exist", path.string()));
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

[[nodiscard]] std::vector<Vertex>
read_vertex_buffer_file(const std::filesystem::path &path)
{
    if (!std::filesystem::exists(path))
    {
        throw std::runtime_error(
            std::format("File \"{}\" does not exist", path.string()));
    }

    const auto file_size = std::filesystem::file_size(path);

    std::ifstream file(path, std::ios::binary);
    if (!file)
    {
        throw std::runtime_error(
            std::format("Failed to open file \"{}\"", path.string()));
    }

    assert(file_size % sizeof(Vertex) == 0);
    std::vector<Vertex> vertices(file_size / sizeof(Vertex));

    file.read(reinterpret_cast<char *>(vertices.data()),
              static_cast<std::streamsize>(file_size));

    return vertices;
}

void write_vertex_buffer_file(const std::filesystem::path &path,
                              const std::vector<Vertex> &vertices)
{
    std::ofstream file(path, std::ios::binary);
    if (!file)
    {
        throw std::runtime_error(std::format(
            "Failed to open file \"{}\" for writing", path.string()));
    }

    const auto size = vertices.size() * sizeof(Vertex);

    file.write(reinterpret_cast<const char *>(vertices.data()),
               static_cast<std::streamsize>(size));
}

[[nodiscard]] std::vector<Vertex> read_point_cloud(const char *file_path)
{
    const auto driver = pdal::StageFactory::inferReaderDriver(file_path);
    if (driver.empty())
    {
        throw std::runtime_error("Could not infer reader");
    }

    pdal::StageFactory factory;
    auto *const reader = factory.createStage(driver);
    if (reader == nullptr)
    {
        throw std::runtime_error("Could not create reader");
    }

    pdal::Options options;
    options.add("filename", file_path);
    reader->setOptions(options);

    const auto info = reader->preview();
    if (!info.valid() || !info.m_bounds.valid())
    {
        throw std::runtime_error("Could not retrieve file information");
    }

    const auto origin_x = info.m_bounds.minx;
    const auto origin_y = info.m_bounds.miny;
    const auto origin_z = info.m_bounds.minz;

    std::vector<Vertex> vertices;
    vertices.reserve(static_cast<std::size_t>(info.m_pointCount));

    pdal::StreamCallbackFilter callback;
    callback.setInput(*reader);
    callback.setCallback(
        [&](pdal::PointRef &point) -> bool
        {
            Vertex v {};

            v.position.x = static_cast<float>(
                point.getFieldAs<double>(pdal::Dimension::Id::X) - origin_x);
            v.position.y = static_cast<float>(
                point.getFieldAs<double>(pdal::Dimension::Id::Y) - origin_y);
            v.position.z = static_cast<float>(
                point.getFieldAs<double>(pdal::Dimension::Id::Z) - origin_z);
            v.intensity =
                point.getFieldAs<std::uint16_t>(pdal::Dimension::Id::Intensity);
            v.classification = point.getFieldAs<std::uint8_t>(
                pdal::Dimension::Id::Classification);

            vertices.push_back(v);

            return true;
        });

    // Process in batches
    pdal::FixedPointTable table(65536);
    callback.prepare(table);
    callback.execute(table);

    return vertices;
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

[[nodiscard]] auto create_vertex_buffer(std::span<const Vertex> vertices)
{
    GLuint vao_gl {};
    glGenVertexArrays(1, &vao_gl);
    Unique_handle vao(vao_gl, GL_array_deleter {glDeleteVertexArrays});
    glBindVertexArray(vao.get());

    GLuint vbo_gl {};
    glGenBuffers(1, &vbo_gl);
    Unique_handle vbo(vbo_gl, GL_array_deleter {glDeleteBuffers});
    glBindBuffer(GL_ARRAY_BUFFER, vbo.get());
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizei>(vertices.size_bytes()),
                 vertices.data(),
                 GL_STATIC_DRAW);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        0,
        3,
        GL_FLOAT,
        GL_FALSE,
        sizeof(Vertex),
        reinterpret_cast<const void *>(offsetof(Vertex, position)));

    glEnableVertexAttribArray(1);
    glVertexAttribIPointer(
        1,
        1,
        GL_UNSIGNED_SHORT,
        sizeof(Vertex),
        reinterpret_cast<const void *>(offsetof(Vertex, intensity)));

    glEnableVertexAttribArray(2);
    glVertexAttribIPointer(
        2,
        1,
        GL_UNSIGNED_BYTE,
        sizeof(Vertex),
        reinterpret_cast<const void *>(offsetof(Vertex, classification)));

    return std::tuple {std::move(vao), std::move(vbo)};
}

[[nodiscard]] vec3f camera_forward(float yaw, float pitch) noexcept
{
    const auto cos_pitch = std::cos(pitch);
    return normalize(vec3f {
        cos_pitch * std::cos(yaw), cos_pitch * std::sin(yaw), std::sin(pitch)});
}

[[nodiscard]] mat4f make_view_matrix(const vec3f &position,
                                     const vec3f &forward) noexcept
{
    assert(std::abs(norm(forward) - 1.0f) < 1e-5f);

    constexpr vec3f world_up {0.0f, 0.0f, 1.0f};
    const auto right = normalize(cross(forward, world_up));
    const auto up = cross(right, forward);

    mat4f result {};

    result.m[0] = right.x;
    result.m[1] = up.x;
    result.m[2] = -forward.x;
    result.m[3] = 0.0f;

    result.m[4] = right.y;
    result.m[5] = up.y;
    result.m[6] = -forward.y;
    result.m[7] = 0.0f;

    result.m[8] = right.z;
    result.m[9] = up.z;
    result.m[10] = -forward.z;
    result.m[11] = 0.0f;

    result.m[12] = -dot(right, position);
    result.m[13] = -dot(up, position);
    result.m[14] = dot(forward, position);
    result.m[15] = 1.0f;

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

    const auto forward = camera_forward(camera.yaw, camera.pitch);
    const auto forward_xy = normalize(vec3f {forward.x, forward.y, 0.0f});
    const vec3f right {forward_xy.y, -forward_xy.x, 0.0f};

    const auto delta = camera.speed * delta_t;

    // FIXME: to have a uniformly correct speed, movement controls should first
    // orient the velocity vector, then only update position as the last step.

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

    constexpr std::array point_cloud_files {
        "swisssurface3d_2025_2538-1152_2056_5728.copc.laz",
        "swisssurface3d_2025_2537-1152_2056_5728.copc.laz",
        "swisssurface3d_2024_2513-1160_2056_5728.copc.laz",
        "swisssurface3d_2021_2594-1114_2056_5728.las"};
    constexpr auto point_cloud_file = point_cloud_files[0];

    const auto program =
        create_program("shaders/point.vert", "shaders/point.frag");
    const auto loc_view = glGetUniformLocation(program.get(), "u_view");
    const auto loc_projection =
        glGetUniformLocation(program.get(), "u_projection");

    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);

    glEnable(GL_PROGRAM_POINT_SIZE);

    glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_GREATER);
    glClearDepth(0.0);

    std::vector<Vertex> vertices;

    const std::filesystem::path cached_vertices_file {
        std::string {point_cloud_file} + ".bin"};
    if (std::filesystem::exists(cached_vertices_file))
    {
        std::cout << std::format("Reading cached vertex buffer \"{}\"\n",
                                 cached_vertices_file.string());
        vertices = read_vertex_buffer_file(cached_vertices_file);
    }
    else
    {
        const auto copc_file =
            "../../geo_data/" + std::string {point_cloud_file};
        std::cout << std::format("Reading point cloud file \"{}\"\n",
                                 copc_file);
        vertices = read_point_cloud(copc_file.c_str());

        std::cout << std::format("Writing cached vertex buffer to \"{}\"\n",
                                 cached_vertices_file.string());
        write_vertex_buffer_file(cached_vertices_file, vertices);
    }

    std::cout << "Loaded " << vertices.size() << " points, "
              << (vertices.size() * sizeof(Vertex)) / 1'000'000 << " MB\n";

    const auto [vao, vbo] = create_vertex_buffer(vertices);

    if (glfwRawMouseMotionSupported())
    {
        glfwSetInputMode(window.get(), GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
    }
    bool camera_active {false};
    double mouse_x {};
    double mouse_y {};
    glfwGetCursorPos(window.get(), &mouse_x, &mouse_y);
    Camera camera {.position = {0.0f, 0.0f, 30.0f},
                   .yaw = 0.0f,
                   .pitch = 0.0f,
                   .sensitivity = 0.005f,
                   .speed = 8.0f,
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

        const auto view_matrix = make_view_matrix(
            camera.position, camera_forward(camera.yaw, camera.pitch));
        const auto projection_matrix = make_perspective_matrix(
            90.0f / 180.0f * std::numbers::pi_v<float>,
            static_cast<float>(width) / static_cast<float>(height),
            0.01f);

        glUniformMatrix4fv(loc_view, 1, GL_FALSE, view_matrix.m);
        glUniformMatrix4fv(loc_projection, 1, GL_FALSE, projection_matrix.m);

        glBindVertexArray(vao.get());
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(vertices.size()));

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
