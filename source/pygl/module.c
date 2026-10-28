#include <attribute.h>

// GL objects belong to the thread their context is current on; pygl takes no locks of its own.
// Under free threading the module runs without the GIL: share a GL object across threads only
// with your own synchronisation, as with the context itself.

// load(loader=None): GL through `loader`, a capsule of a GLADloadproc named "jora.loader" (as
// jora.glfw.LOADER), else glad's own lookup.
static PyObject* pygl_Load(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("load", nargs, 0, 1) < 0)
        return NULL;
    int loaded = 0;
    if (nargs && args[0] != Py_None) {
        GLADloadproc loader = (GLADloadproc)PyCapsule_GetPointer(args[0], "jora.loader");
        if (!loader)
            return NULL;
        loaded = gladLoadGLLoader(loader);
    } else {
        loaded = gladLoadGL();
    }
    if (!loaded) {
        PyErr_SetString(PyExc_RuntimeError, "unable to load GL: is a context current?");
        return NULL;
    }
    if (!GLAD_GL_VERSION_4_5) {
        PyErr_Format(PyExc_RuntimeError, "GL 4.5 required, the context is %d.%d", GLVersion.major, GLVersion.minor);
        return NULL;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    pygl_Loaded = true;
    return Py_BuildValue("(ii)", GLVersion.major, GLVersion.minor);
}

static PyObject* pygl_IsLoaded(PyObject* module, PyObject* unused) {
    return PyBool_FromLong(pygl_Loaded);
}

// Forget the context (before it is destroyed): later deallocations touch no GL.
static PyObject* pygl_Unload(PyObject* module, PyObject* unused) {
    pygl_Loaded = false;
    Py_RETURN_NONE;
}

static PyObject* pygl_Error(PyObject* module, PyObject* unused) {
    if (pygl_RequireContext() < 0)
        return NULL;
    return PyLong_FromUnsignedLong(glGetError());
}

static PyObject* pygl_Viewport(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    int v[4];
    if (jora_Positional("viewport", nargs, 4, 4) < 0)
        return NULL;
    for (int i = 0; i < 4; ++i)
        if (jora_Int(args[i], &v[i]) < 0)
            return NULL;
    if (pygl_RequireContext() < 0)
        return NULL;
    glViewport(v[0], v[1], v[2], v[3]);
    Py_RETURN_NONE;
}

static PyObject* pygl_ClearColor(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    float c[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    if (jora_Positional("clear_color", nargs, 1, 4) < 0)
        return NULL;
    if (nargs == 1) {                                   // one colour: a buffer of 4 float32 (a jora.math.f32vec4)
        Py_buffer view;
        if (PyObject_GetBuffer(args[0], &view, PyBUF_FORMAT | PyBUF_C_CONTIGUOUS) < 0)
            return NULL;
        int ok = view.len == sizeof(c) && view.format && strcmp(view.format, "f") == 0;
        if (ok)
            memcpy(c, view.buf, sizeof(c));
        PyBuffer_Release(&view);
        if (!ok) {
            PyErr_SetString(PyExc_TypeError, "clear_color(): one argument must be 4 float32 (an f32vec4)");
            return NULL;
        }
    } else if (nargs == 2) {
        PyErr_SetString(PyExc_TypeError, "clear_color(): an f32vec4, or r, g, b and an optional a");
        return NULL;
    }
    for (Py_ssize_t i = 0; nargs > 2 && i < nargs; ++i)
        if (jora_Float(args[i], &c[i]) < 0)
            return NULL;
    if (pygl_RequireContext() < 0)
        return NULL;
    glClearColor(c[0], c[1], c[2], c[3]);
    Py_RETURN_NONE;
}

// One GLenum or GLbitfield in, one GL call.
#define PYGL_UNARY(Name, call)                                          \
    static PyObject* Name(PyObject* module, PyObject* argument) {       \
        unsigned int value = 0;                                          \
        if (jora_UInt(argument, &value) < 0 || pygl_RequireContext() < 0) \
            return NULL;                                                 \
        call(value);                                                     \
        Py_RETURN_NONE;                                                  \
    }

PYGL_UNARY(pygl_Clear,         glClear)
PYGL_UNARY(pygl_Enable,        glEnable)
PYGL_UNARY(pygl_Disable,       glDisable)
PYGL_UNARY(pygl_DepthFunc,     glDepthFunc)
PYGL_UNARY(pygl_MemoryBarrier, glMemoryBarrier)
PYGL_UNARY(pygl_LogicOp,       glLogicOp)

// `count` GLenums in: 0 and the values, or -1 with an exception set.
static int pygl_Enums(const char* name, PyObject* const* args, Py_ssize_t nargs, Py_ssize_t count, unsigned int* v) {
    if (jora_Positional(name, nargs, count, count) < 0)
        return -1;
    for (Py_ssize_t i = 0; i < count; ++i)
        if (jora_UInt(args[i], &v[i]) < 0)
            return -1;
    return pygl_RequireContext();
}

static PyObject* pygl_BlendFunc(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    unsigned int v[2];
    if (pygl_Enums("blend_func", args, nargs, 2, v) < 0)
        return NULL;
    glBlendFunc(v[0], v[1]);
    Py_RETURN_NONE;
}

static PyObject* pygl_PolygonMode(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    unsigned int v[2];
    if (pygl_Enums("polygon_mode", args, nargs, 2, v) < 0)
        return NULL;
    glPolygonMode(v[0], v[1]);
    Py_RETURN_NONE;
}

static PyObject* pygl_StencilOp(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    unsigned int v[3];
    if (pygl_Enums("stencil_op", args, nargs, 3, v) < 0)
        return NULL;
    glStencilOp(v[0], v[1], v[2]);
    Py_RETURN_NONE;
}

static PyObject* pygl_StencilFunc(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    unsigned int func = 0, mask = 0;
    int ref = 0;
    if (jora_Positional("stencil_func", nargs, 3, 3) < 0 || jora_UInt(args[0], &func) < 0 ||
        jora_Int(args[1], &ref) < 0 || jora_UInt(args[2], &mask) < 0 || pygl_RequireContext() < 0)
        return NULL;
    glStencilFunc(func, ref, mask);
    Py_RETURN_NONE;
}

static PyObject* pygl_PolygonOffset(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    float factor = 0.0f, units = 0.0f;
    if (jora_Positional("polygon_offset", nargs, 2, 2) < 0 || jora_Float(args[0], &factor) < 0 ||
        jora_Float(args[1], &units) < 0 || pygl_RequireContext() < 0)
        return NULL;
    glPolygonOffset(factor, units);
    Py_RETURN_NONE;
}

static PyObject* pygl_Finish(PyObject* module, PyObject* unused) {
    if (pygl_RequireContext() < 0)
        return NULL;
    Py_BEGIN_ALLOW_THREADS
    glFinish();
    Py_END_ALLOW_THREADS
    Py_RETURN_NONE;
}

static Py_ssize_t pygl_PixelSize(GLenum format, GLenum type) {
    Py_ssize_t components = 0, size = 0;
    switch (format) {
        case GL_RED: case GL_GREEN: case GL_BLUE: case GL_DEPTH_COMPONENT: case GL_STENCIL_INDEX:
        case GL_RED_INTEGER:  components = 1; break;
        case GL_RG:  case GL_RG_INTEGER: components = 2; break;
        case GL_RGB: case GL_BGR: case GL_RGB_INTEGER: components = 3; break;
        case GL_RGBA: case GL_BGRA: case GL_RGBA_INTEGER: components = 4; break;
        case GL_DEPTH_STENCIL: return type == GL_UNSIGNED_INT_24_8 ? 4 : type == GL_FLOAT_32_UNSIGNED_INT_24_8_REV ? 8 : 0;
    }
    switch (type) {
        case GL_BYTE: case GL_UNSIGNED_BYTE: size = 1; break;
        case GL_SHORT: case GL_UNSIGNED_SHORT: case GL_HALF_FLOAT: size = 2; break;
        case GL_INT: case GL_UNSIGNED_INT: case GL_FLOAT: size = 4; break;
    }
    return components * size;
}

// The pixels of the read framebuffer as bytes, rows bottom up, packed.
static PyObject* pygl_ReadPixels(PyObject* module, PyObject* const* args, Py_ssize_t nargs) {
    int x = 0, y = 0, w = 0, h = 0;
    unsigned int format = GL_RGBA, type = GL_UNSIGNED_BYTE;
    if (jora_Positional("read_pixels", nargs, 4, 6) < 0 || jora_Int(args[0], &x) < 0 || jora_Int(args[1], &y) < 0 ||
        jora_Int(args[2], &w) < 0 || jora_Int(args[3], &h) < 0 || (nargs > 4 && jora_UInt(args[4], &format) < 0) ||
        (nargs > 5 && jora_UInt(args[5], &type) < 0) || pygl_RequireContext() < 0)
        return NULL;
    Py_ssize_t pixel = pygl_PixelSize(format, type);
    if (!pixel || w < 0 || h < 0) {
        PyErr_SetString(PyExc_ValueError, "unsupported pixel format or size");
        return NULL;
    }
    PyObject* data = PyBytes_FromStringAndSize(NULL, pixel * w * h);
    if (!data)
        return NULL;
    char* pixels = PyBytes_AsString(data);
    Py_BEGIN_ALLOW_THREADS                                  // waits for the GPU
    glReadPixels(x, y, w, h, format, type, pixels);
    Py_END_ALLOW_THREADS
    return data;
}

static PyMethodDef pygl_Methods[] = {
    {"load",           (PyCFunction)(void (*)(void))pygl_Load, METH_FASTCALL, "load(loader=None) -> (major, minor): load GL from the current context (4.5 core)"},
    {"loaded",         pygl_IsLoaded,      METH_NOARGS,  "loaded() -> bool"},
    {"unload",         pygl_Unload,        METH_NOARGS,  "unload(): forget the context before destroying it"},
    {"error",          pygl_Error,         METH_NOARGS,  "error() -> glGetError()"},
    {"viewport",       (PyCFunction)(void (*)(void))pygl_Viewport,      METH_FASTCALL, "viewport(x, y, w, h)"},
    {"clear_color",    (PyCFunction)(void (*)(void))pygl_ClearColor,    METH_FASTCALL, "clear_color(color) or clear_color(r, g, b, a=1)"},
    {"clear",          pygl_Clear,         METH_O, "clear(mask)"},
    {"enable",         pygl_Enable,        METH_O, "enable(cap)"},
    {"disable",        pygl_Disable,       METH_O, "disable(cap)"},
    {"depth_func",     pygl_DepthFunc,     METH_O, "depth_func(func)"},
    {"memory_barrier", pygl_MemoryBarrier, METH_O, "memory_barrier(bits)"},
    {"blend_func",     (PyCFunction)(void (*)(void))pygl_BlendFunc,     METH_FASTCALL, "blend_func(src, dst)"},
    {"polygon_mode",   (PyCFunction)(void (*)(void))pygl_PolygonMode,   METH_FASTCALL, "polygon_mode(face, mode)"},
    {"polygon_offset", (PyCFunction)(void (*)(void))pygl_PolygonOffset, METH_FASTCALL, "polygon_offset(factor, units)"},
    {"logic_op",       pygl_LogicOp,       METH_O, "logic_op(op)"},
    {"stencil_func",   (PyCFunction)(void (*)(void))pygl_StencilFunc,   METH_FASTCALL, "stencil_func(func, ref, mask)"},
    {"stencil_op",     (PyCFunction)(void (*)(void))pygl_StencilOp,     METH_FASTCALL, "stencil_op(fail, zfail, zpass)"},
    {"finish",         pygl_Finish,        METH_NOARGS,  "finish()"},
    {"read_pixels",    (PyCFunction)(void (*)(void))pygl_ReadPixels,    METH_FASTCALL, "read_pixels(x, y, w, h, format=RGBA, type=UNSIGNED_BYTE) -> bytes"},
    {NULL},
};

static const pyglConstant pygl_Constants[] = {
    {"FLOAT16",                         pyglAttrType_Float16},
    {"FLOAT32",                         pyglAttrType_Float32},
    {"FLOAT64",                         pyglAttrType_Float64},
    {"INT8",                            pyglAttrType_Int8},
    {"UINT8",                           pyglAttrType_UInt8},
    {"INT16",                           pyglAttrType_Int16},
    {"UINT16",                          pyglAttrType_UInt16},
    {"INT32",                           pyglAttrType_Int32},
    {"UINT32",                          pyglAttrType_UInt32},
    {"UINT64",                          pyglAttrType_UInt64},
    {"NO_ERROR",                        GL_NO_ERROR},
    {"DEPTH_TEST",                      GL_DEPTH_TEST},
    {"STENCIL_TEST",                    GL_STENCIL_TEST},
    {"CULL_FACE",                       GL_CULL_FACE},
    {"BLEND",                           GL_BLEND},
    {"SCISSOR_TEST",                    GL_SCISSOR_TEST},
    {"COLOR_BUFFER_BIT",                GL_COLOR_BUFFER_BIT},
    {"DEPTH_BUFFER_BIT",                GL_DEPTH_BUFFER_BIT},
    {"STENCIL_BUFFER_BIT",              GL_STENCIL_BUFFER_BIT},
    {"NEVER",                           GL_NEVER},
    {"LESS",                            GL_LESS},
    {"EQUAL",                           GL_EQUAL},
    {"LEQUAL",                          GL_LEQUAL},
    {"GREATER",                         GL_GREATER},
    {"NOTEQUAL",                        GL_NOTEQUAL},
    {"GEQUAL",                          GL_GEQUAL},
    {"ALWAYS",                          GL_ALWAYS},
    {"RED",                             GL_RED},
    {"RG",                              GL_RG},
    {"RGB",                             GL_RGB},
    {"RGBA",                            GL_RGBA},
    {"BGRA",                            GL_BGRA},
    {"DEPTH_COMPONENT",                 GL_DEPTH_COMPONENT},
    {"UNSIGNED_BYTE",                   GL_UNSIGNED_BYTE},
    {"UNSIGNED_INT",                    GL_UNSIGNED_INT},
    {"FLOAT",                           GL_FLOAT},
    {"SHADER_STORAGE_BARRIER_BIT",      GL_SHADER_STORAGE_BARRIER_BIT},
    {"CLIENT_MAPPED_BUFFER_BARRIER_BIT", GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT},
    {"ALL_BARRIER_BITS",                (long long)GL_ALL_BARRIER_BITS},
    {"ZERO",                            GL_ZERO},
    {"ONE",                             GL_ONE},
    {"SRC_COLOR",                       GL_SRC_COLOR},
    {"ONE_MINUS_SRC_COLOR",             GL_ONE_MINUS_SRC_COLOR},
    {"DST_COLOR",                       GL_DST_COLOR},
    {"ONE_MINUS_DST_COLOR",             GL_ONE_MINUS_DST_COLOR},
    {"SRC_ALPHA",                       GL_SRC_ALPHA},
    {"ONE_MINUS_SRC_ALPHA",             GL_ONE_MINUS_SRC_ALPHA},
    {"DST_ALPHA",                       GL_DST_ALPHA},
    {"ONE_MINUS_DST_ALPHA",             GL_ONE_MINUS_DST_ALPHA},
    {"FRONT",                           GL_FRONT},
    {"BACK",                            GL_BACK},
    {"FRONT_AND_BACK",                  GL_FRONT_AND_BACK},
    {"POINT",                           GL_POINT},
    {"LINE",                            GL_LINE},
    {"FILL",                            GL_FILL},
    {"POLYGON_OFFSET_POINT",            GL_POLYGON_OFFSET_POINT},
    {"POLYGON_OFFSET_LINE",             GL_POLYGON_OFFSET_LINE},
    {"POLYGON_OFFSET_FILL",             GL_POLYGON_OFFSET_FILL},
    {"COLOR_LOGIC_OP",                  GL_COLOR_LOGIC_OP},
    {"COPY",                            GL_COPY},
    {"INVERT",                          GL_INVERT},
    {"XOR",                             GL_XOR},
    {"KEEP",                            GL_KEEP},
    {"REPLACE",                         GL_REPLACE},
    {"INCR",                            GL_INCR},
    {"DECR",                            GL_DECR},
    {NULL},
};

static int pygl_Exec(PyObject* module) {
    if (pyglAttribute_Define(module) < 0 ||
        pyglBuffer_Define(module) < 0 ||
        pyglRow_Define(module) < 0 ||
        pyglSegment_Define(module) < 0 ||
        pyglGeometry_Define(module) < 0 ||
        pyglQueue_Define(module) < 0 ||
        pyglShader_Define(module) < 0 ||
        pyglPipeline_Define(module) < 0 ||
        pyglTexture_Define(module) < 0 ||
        pyglAtlas_Define(module) < 0 ||
        pyglFont_Define(module) < 0 ||
        pyglSurface_Define(module) < 0)
        return -1;
    return pygl_SetConstants(module, pygl_Constants);
}

static PyModuleDef_Slot pygl_Slots[] = {
    {Py_mod_exec, pygl_Exec},
    {Py_mod_multiple_interpreters, Py_MOD_MULTIPLE_INTERPRETERS_NOT_SUPPORTED},
#ifdef Py_mod_gil
    {Py_mod_gil, Py_MOD_GIL_NOT_USED},
#endif
    {0, NULL},
};

static PyModuleDef pygl_Module = {
    PyModuleDef_HEAD_INIT,
    .m_name    = "jora.gl",
    .m_doc     = "OpenGL 4.5 DSA rendering layer: buffers, geometry, MDI queues, pipelines, textures, surfaces.",
    .m_size    = 0,
    .m_methods = pygl_Methods,
    .m_slots   = pygl_Slots,
};

PyMODINIT_FUNC PyInit_gl(void) {
    return PyModuleDef_Init(&pygl_Module);
}
