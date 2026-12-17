#include "renderer.hpp"
#include "refinement.hpp"
#include "orbit.hpp"

#include <GL/gl.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <utility>

namespace mb {
namespace {

// OpenGL 1.1 is exported by opengl32.dll. Later entry points belong to the
// current driver and pixel format, which can differ between displays.
template<typename Function>
Function extension(const char* name, bool required = true) {
    const PROC proc = wglGetProcAddress(name);
    const auto address = reinterpret_cast<std::intptr_t>(proc);
    if (address >= -1 && address <= 3) {
        if (required) throw std::runtime_error(std::string("Missing OpenGL function: ") + name);
        return nullptr;
    }
    Function typed;
    static_assert(sizeof typed == sizeof proc);
    std::memcpy(&typed, &proc, sizeof typed);
    return typed;
}

struct Context {
    HWND window = nullptr;
    HDC dc = nullptr;
    HGLRC context = nullptr;

    void makeCurrent() const {
        if (wglGetCurrentContext() != context && !wglMakeCurrent(dc, context))
            throw std::runtime_error("Cannot activate the OpenGL context.");
    }

    Context() = default;
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    // Delegation ensures the destructor runs if any setup step fails.
    explicit Context(HWND hwnd) : Context() {
        window = hwnd;
        dc = GetDC(window);
        if (!dc) throw std::runtime_error("Cannot access the display.");

        PIXELFORMATDESCRIPTOR format{};
        format.nSize = sizeof format;
        format.nVersion = 1;
        format.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        format.iPixelType = PFD_TYPE_RGBA;
        format.cColorBits = 24;
        const int index = ChoosePixelFormat(dc, &format);
        if (!index || !SetPixelFormat(dc, index, &format))
            throw std::runtime_error("Cannot set the OpenGL pixel format.");

        context = wglCreateContext(dc);
        if (!context) throw std::runtime_error("Cannot create an OpenGL context.");
        makeCurrent();

        // Bootstrap a core context with the traditional WGL API. Some drivers
        // already expose a suitable compatibility profile on the first context.
        using CreateContext = HGLRC (WINAPI*)(HDC, HGLRC, const int*);
        if (auto create = extension<CreateContext>("wglCreateContextAttribsARB", false)) {
            constexpr int major = 0x2091, minor = 0x2092, profile = 0x9126, core = 1;
            const int attributes[] = {major, 4, minor, 0, profile, core, 0};
            if (HGLRC modern = create(dc, nullptr, attributes)) {
                wglMakeCurrent(nullptr, nullptr);
                wglDeleteContext(context);
                context = modern;
                makeCurrent();
            }
        }
        GLint version = 0;
        glGetIntegerv(0x821B /* GL_MAJOR_VERSION */, &version);
        if (version < 4)
            throw std::runtime_error("Mandelbrot requires OpenGL 4.0 or later. "
                                     "Install the latest driver for your graphics card.");

        // The app paces the journey. Avoid waiting for each monitor's refresh in turn.
        using SwapInterval = BOOL (WINAPI*)(int);
        if (auto interval = extension<SwapInterval>("wglSwapIntervalEXT", false)) interval(0);
    }

    ~Context() {
        // Nothing is shared. Deleting the context also releases all its GL
        // objects, including partially constructed resources after an error.
        if (context) {
            if (wglGetCurrentContext() == context) wglMakeCurrent(nullptr, nullptr);
            wglDeleteContext(context);
        }
        if (dc) ReleaseDC(window, dc);
    }
};

constexpr GLenum vertexShader = 0x8B31, fragmentShader = 0x8B30;
constexpr GLenum compileStatus = 0x8B81, linkStatus = 0x8B82;
constexpr GLenum framebuffer = 0x8D40, framebufferComplete = 0x8CD5;
constexpr GLenum colourAttachment = 0x8CE0, srgb8Alpha8 = 0x8C43, clampToEdge = 0x812F;
constexpr GLenum timeElapsed = 0x88BF, queryResult = 0x8866, resultAvailable = 0x8867;

struct GL {
#define GL_PROC(result, name, ...) \
    result (APIENTRY* name)(__VA_ARGS__) = extension<decltype(name)>("gl" #name)
    GL_PROC(GLuint, CreateShader, GLenum);
    GL_PROC(void, ShaderSource, GLuint, GLsizei, const char* const*, const GLint*);
    GL_PROC(void, CompileShader, GLuint);
    GL_PROC(void, GetShaderiv, GLuint, GLenum, GLint*);
    GL_PROC(void, GetShaderInfoLog, GLuint, GLsizei, GLsizei*, char*);
    GL_PROC(void, DeleteShader, GLuint);
    GL_PROC(GLuint, CreateProgram, void);
    GL_PROC(void, AttachShader, GLuint, GLuint);
    GL_PROC(void, LinkProgram, GLuint);
    GL_PROC(void, GetProgramiv, GLuint, GLenum, GLint*);
    GL_PROC(void, GetProgramInfoLog, GLuint, GLsizei, GLsizei*, char*);
    GL_PROC(void, UseProgram, GLuint);
    GL_PROC(void, ActiveTexture, GLenum);
    GL_PROC(void, GenVertexArrays, GLsizei, GLuint*);
    GL_PROC(void, BindVertexArray, GLuint);
    GL_PROC(GLint, GetUniformLocation, GLuint, const char*);
    GL_PROC(void, Uniform1i, GLint, GLint);
    GL_PROC(void, Uniform1f, GLint, GLfloat);
    GL_PROC(void, Uniform1d, GLint, GLdouble);
    GL_PROC(void, Uniform2d, GLint, GLdouble, GLdouble);
    GL_PROC(void, Uniform2f, GLint, GLfloat, GLfloat);
    GL_PROC(void, Uniform3fv, GLint, GLsizei, const GLfloat*);
    GL_PROC(void, GenFramebuffers, GLsizei, GLuint*);
    GL_PROC(void, BindFramebuffer, GLenum, GLuint);
    GL_PROC(void, FramebufferTexture2D, GLenum, GLenum, GLenum, GLuint, GLint);
    GL_PROC(GLenum, CheckFramebufferStatus, GLenum);
    GL_PROC(void, GenQueries, GLsizei, GLuint*);
    GL_PROC(void, BeginQuery, GLenum, GLuint);
    GL_PROC(void, EndQuery, GLenum);
    GL_PROC(void, GetQueryObjectiv, GLuint, GLenum, GLint*);
    GL_PROC(void, GetQueryObjectui64v, GLuint, GLenum, std::uint64_t*);
#undef GL_PROC

    GLuint compile(GLenum kind, int resource) const {
        const HRSRC file = FindResourceW(nullptr, MAKEINTRESOURCEW(resource), RT_RCDATA);
        const HGLOBAL data = file ? LoadResource(nullptr, file) : nullptr;
        const auto source = data ? static_cast<const char*>(LockResource(data)) : nullptr;
        if (!source) throw std::runtime_error("Missing embedded OpenGL shader.");
        const GLint length = static_cast<GLint>(SizeofResource(nullptr, file));
        const GLuint shader = CreateShader(kind);
        ShaderSource(shader, 1, &source, &length);
        CompileShader(shader);
        GLint ok = 0;
        GetShaderiv(shader, compileStatus, &ok);
        if (!ok) {
            char log[2048]{};
            GetShaderInfoLog(shader, sizeof log, nullptr, log);
            throw std::runtime_error(std::string("OpenGL shader compilation failed.\n") + log);
        }
        return shader;
    }

    GLuint program(GLuint vertex, int resource) const {
        const GLuint fragment = compile(fragmentShader, resource);
        const GLuint id = CreateProgram();
        AttachShader(id, vertex);
        AttachShader(id, fragment);
        LinkProgram(id);
        DeleteShader(fragment);
        GLint ok = 0;
        GetProgramiv(id, linkStatus, &ok);
        if (!ok) {
            char log[2048]{};
            GetProgramInfoLog(id, sizeof log, nullptr, log);
            throw std::runtime_error(std::string("OpenGL program linking failed.\n") + log);
        }
        return id;
    }
};

struct Frame {
    GLuint texture = 0, target = 0;
    int width = 0, height = 0;
    View view{};
    int palette = -1, quality = -1;

    void resize(const GL& gl, int w, int h) {
        if (width == w && height == h) return;
        if (!texture) {
            glGenTextures(1, &texture);
            gl.GenFramebuffers(1, &target);
        }
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, srgb8Alpha8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, clampToEdge);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, clampToEdge);
        gl.BindFramebuffer(framebuffer, target);
        gl.FramebufferTexture2D(framebuffer, colourAttachment, GL_TEXTURE_2D, texture, 0);
        if (gl.CheckFramebufferStatus(framebuffer) != framebufferComplete || glGetError())
            throw std::runtime_error("Cannot allocate the Mandelbrot image on this display.");
        width = w;
        height = h;
        palette = -1;
    }
};

} // namespace

struct Renderer::Impl {
    Context context;
    GL gl;
    std::wstring device;
    GLuint orbit, present;
    Frame front, back, outgoing, stillFrame;
    View lastOutgoing{};
    View previous{};
    Extent output{};
    DetailBudget budget;
    GLuint timer = 0;
    int timedPixels = 0;
    int nextRow = 0;
    bool complete = false;

    explicit Impl(HWND window) : context(window) {
        const auto gpu = reinterpret_cast<const char*>(glGetString(GL_RENDERER));
        if (gpu) device.assign(gpu, gpu + std::strlen(gpu));
        const GLuint vertex = gl.compile(vertexShader, 201);
        orbit = gl.program(vertex, 202);
        present = gl.program(vertex, 203);
        gl.DeleteShader(vertex);

        GLuint vao;
        gl.GenVertexArrays(1, &vao);
        gl.BindVertexArray(vao);
        gl.GenQueries(1, &timer);
        glDisable(GL_DITHER); // The orbit shader applies stationary dithering.
    }

    void renderStrip(const Frame& frame, int first, int rows) const {
        const auto& view = frame.view;
        gl.BindFramebuffer(framebuffer, frame.target);
        glViewport(0, 0, frame.width, frame.height);
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, first, frame.width, rows);
        gl.UseProgram(orbit);
        gl.Uniform2d(gl.GetUniformLocation(orbit, "uCentre"), view.real, view.imaginary);
        const auto ref = referenceOrbit(view);
        gl.Uniform1i(gl.GetUniformLocation(orbit, "uStart"), ref.step);
        if (ref.step) {
            gl.Uniform2d(gl.GetUniformLocation(orbit, "uFixed"), ref.fixed.real(), ref.fixed.imag());
            gl.Uniform2d(gl.GetUniformLocation(orbit, "uLinear"), ref.linear.real(), ref.linear.imag());
            gl.Uniform2d(gl.GetUniformLocation(orbit, "uQuadratic"), ref.quadratic.real(), ref.quadratic.imag());
        }
        gl.Uniform1i(gl.GetUniformLocation(orbit, "uGarden"), frame.palette == gardenPalette);
        gl.Uniform1d(gl.GetUniformLocation(orbit, "uPixelSpan"), view.span / frame.width);
        gl.Uniform2f(gl.GetUniformLocation(orbit, "uResolution"),
                     static_cast<float>(frame.width), static_cast<float>(frame.height));
        gl.Uniform1i(gl.GetUniformLocation(orbit, "uIterations"), iterationLimit(frame.quality, view.span));
        gl.Uniform1i(gl.GetUniformLocation(orbit, "uSamples"), qualities[frame.quality].samples);
        const auto& stops = palettes[frame.palette].stops;
        gl.Uniform3fv(gl.GetUniformLocation(orbit, "uPaletteStops[0]"), 6, stops.data());
        gl.Uniform1f(gl.GetUniformLocation(orbit, "uPhase"), static_cast<float>(view.phase));
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glDisable(GL_SCISSOR_TEST);
    }

    std::vector<unsigned char> still(int width, int height, const View& view, const Settings& settings) {
        if (width < 1 || height < 1) throw std::runtime_error("The preview is empty.");
        context.makeCurrent();
        stillFrame.resize(gl, width, height);
        stillFrame.view = view;
        stillFrame.quality = settings.quality;
        stillFrame.palette = settings.palette;
        const int rows = std::max(1, DetailBudget::initialPixels / width);
        for (int y = 0; y < height; y += rows)
            renderStrip(stillFrame, y, std::min(rows, height - y));
        gl.BindFramebuffer(framebuffer, 0);
        glBindTexture(GL_TEXTURE_2D, stillFrame.texture);
        std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 4);
        glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        glBindTexture(GL_TEXTURE_2D, front.texture);
        if (glGetError()) throw std::runtime_error("Could not read the Mandelbrot image.");
        return pixels;
    }

    void updateBudget() {
        if (!timedPixels) return;
        GLint ready = 0;
        gl.GetQueryObjectiv(timer, resultAvailable, &ready);
        if (!ready) return; // Never wait for the GPU on the window thread.
        std::uint64_t ns = 0;
        gl.GetQueryObjectui64v(timer, queryResult, &ns);
        budget.observe(timedPixels, ns);
        timedPixels = 0;
    }

    // Freeze the camera, dimensions and palette for a whole detail image.
    // While moving, choose a size we can finish before the view gets stale.
    void refine(const View& view, const Settings& settings) {
        updateBudget();
        const bool sameRegion = view.region == previous.region;
        const bool paused = sameRegion && previous.span == view.span && previous.phase == view.phase;
        if (back.palette != settings.palette || back.quality != settings.quality ||
            back.view.region != view.region || back.view.span < view.span ||
            back.view.span > 1.25 * view.span ||
            (paused && (back.width != output.width || back.height != output.height ||
                        back.view.span != view.span))) nextRow = 0;
        if (!nextRow) {
            const int frames = refinementFrames(sameRegion ? previous.span : 0, view.span);
            const auto size = paused ? output :
                fitImage(output.width, output.height, budget.pixels * frames);
            back.resize(gl, size.width, size.height);
            back.view = view;
            back.palette = settings.palette;
            back.quality = settings.quality;
        }
        const int rows = std::min(back.height - nextRow, budget.rows(back.width));
        if (!timedPixels) gl.BeginQuery(timeElapsed, timer);
        renderStrip(back, nextRow, rows);
        if (!timedPixels) {
            gl.EndQuery(timeElapsed);
            timedPixels = back.width * rows;
        }
        nextRow += rows;
        if (nextRow == back.height) {
            std::swap(front, back);
            nextRow = 0;
        }
    }

    void transform(const Frame& source, const View& view, const char* size, const char* offset) {
        const float scale = static_cast<float>(view.span / source.view.span);
        const double sourceAspect = double(source.width) / source.height;
        const float aspect = static_cast<float>(output.height * sourceAspect / output.width);
        // Subtract world coordinates on the CPU before converting to texture units.
        gl.Uniform2f(gl.GetUniformLocation(present, size), scale, scale * aspect);
        gl.Uniform2f(gl.GetUniformLocation(present, offset),
            static_cast<float>((view.real - source.view.real) / source.view.span),
            static_cast<float>((view.imaginary - source.view.imaginary) * sourceAspect / source.view.span));
    }

    void draw(int width, int height, const View& view, const Settings& settings) {
        if (width < 1 || height < 1) return;
        context.makeCurrent();
        if (output.width != width || output.height != height) {
            nextRow = 0;
            // A differently shaped window needs a fresh view immediately.
            if (double(width) * output.height != double(height) * output.width)
                front.palette = -1;
            outgoing.palette = -1;
            output = {width, height};
        }

        // Retain the final visible image of the outgoing shot. A repeat
        // starts at a wider span even though its region number is unchanged.
        if (view.opacity >= 1.0 || outgoing.palette != settings.palette)
            outgoing.palette = -1;
        if (view.opacity < 1.0 && front.palette == settings.palette &&
            (view.region != previous.region || view.span > previous.span)) {
            std::swap(front, outgoing);
            lastOutgoing = previous;
            front.palette = -1;
            nextRow = 0;
        }

        auto exact = [&] {
            return front.width == width && front.height == height && front.palette == settings.palette
                && front.quality == settings.quality && front.view.region == view.region
                && front.view.real == view.real && front.view.imaginary == view.imaginary
                && front.view.span == view.span && front.view.phase == view.phase;
        };
        if (!exact()) refine(view, settings);
        previous = view;

        // Also cover time jumps or abrupt GPU slowdowns between measurements.
        if (front.palette != settings.palette || front.view.region != view.region ||
            front.view.span < view.span || front.view.span > 1.35 * view.span) {
            const auto size = fitImage(width, height, DetailBudget::initialPixels);
            front.resize(gl, size.width, size.height);
            front.view = view;
            front.palette = settings.palette;
            front.quality = 0;
            renderStrip(front, 0, front.height);
        }
        complete = exact();

        gl.BindFramebuffer(framebuffer, 0);
        glViewport(0, 0, width, height);
        gl.UseProgram(present);
        glBindTexture(GL_TEXTURE_2D, front.texture);
        gl.Uniform1i(gl.GetUniformLocation(present, "uImage"), 0);
        gl.Uniform2f(gl.GetUniformLocation(present, "uResolution"),
                     static_cast<float>(width), static_cast<float>(height));
        transform(front, view, "uScale", "uOffset");
        const bool dissolve = outgoing.palette != -1;
        if (dissolve) {
            gl.ActiveTexture(0x84C1); // GL_TEXTURE1
            glBindTexture(GL_TEXTURE_2D, outgoing.texture);
            gl.Uniform1i(gl.GetUniformLocation(present, "uOutgoing"), 1);
            transform(outgoing, lastOutgoing, "uOldScale", "uOldOffset");
            gl.ActiveTexture(0x84C0); // GL_TEXTURE0
        }
        gl.Uniform1f(gl.GetUniformLocation(present, "uOpacity"),
                     dissolve ? static_cast<float>(view.opacity) : 1.0f);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (glGetError() || !SwapBuffers(context.dc))
            throw std::runtime_error("OpenGL could not display the Mandelbrot image.");
    }
};

Renderer::Renderer(HWND window) : impl_(std::make_unique<Impl>(window)) {}
Renderer::~Renderer() = default;

void Renderer::draw(int width, int height, const View& view, const Settings& settings) {
    impl_->draw(width, height, view, settings);
}

std::vector<unsigned char> Renderer::still(int width, int height, const View& view, const Settings& settings) {
    return impl_->still(width, height, view, settings);
}

bool Renderer::settled() const { return impl_->complete; }
std::wstring Renderer::name() const { return impl_->device; }

} // namespace mb
