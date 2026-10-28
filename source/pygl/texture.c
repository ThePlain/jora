#include <texture.h>

PyTypeObject* pyglTexture_Type = NULL;

#define PYGL_TEXTURE_MAX_ANISOTROPY 0x84FE

static bool pyglTexture_Stencil(GLenum sized) {
    return sized == GL_DEPTH24_STENCIL8 || sized == GL_DEPTH32F_STENCIL8 || sized == GL_STENCIL_INDEX8;
}

static int pyglTexture_Log2(int value) {
    int result = -1;
    while (value > 0) {
        value >>= 1;
        ++result;
    }
    return result;
}

static int pyglTexture_Validate(pyglTexture* self) {
    const char* problem = NULL;
    switch (self->target) {
        case GL_TEXTURE_1D:
            if (self->size_x <= 0) problem = "size_x must be greater than zero";
            break;
        case GL_TEXTURE_2D:
            if (self->size_x <= 0 || self->size_y <= 0) problem = "size_x and size_y must be greater than zero";
            break;
        case GL_TEXTURE_3D:
            if (self->size_x <= 0 || self->size_y <= 0 || self->size_z <= 0) problem = "sizes must be greater than zero";
            break;
        case GL_TEXTURE_1D_ARRAY:
            if (self->size_x <= 0) problem = "size_x must be greater than zero";
            else if (self->layers < 1) problem = "TEXTURE_1D_ARRAY requires at least one layer";
            break;
        case GL_TEXTURE_2D_ARRAY:
            if (self->size_x <= 0 || self->size_y <= 0) problem = "size_x and size_y must be greater than zero";
            else if (self->layers < 1) problem = "TEXTURE_2D_ARRAY requires at least one layer";
            break;
        case GL_TEXTURE_CUBE_MAP:
            if (self->size_x <= 0 || self->size_x != self->size_y) problem = "cube map faces must be square";
            break;
        default:
            PyErr_Format(PyExc_ValueError, "invalid texture target 0x%X", self->target);
            return -1;
    }
    if (problem) {
        PyErr_SetString(PyExc_ValueError, problem);
        return -1;
    }
    return 0;
}

// The magnification filter has no mipmaps.
static GLenum pyglTexture_MagFilter(GLenum filter) {
    switch (filter) {
        case GL_NEAREST:
        case GL_NEAREST_MIPMAP_NEAREST:
        case GL_NEAREST_MIPMAP_LINEAR:
            return GL_NEAREST;
    }
    return GL_LINEAR;
}

PyObject* pyglTexture_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"alias", "target", "size_x", "size_y", "size_z", "wrap_x", "wrap_y", "wrap_z", "filter",
                               "layers", "levels", "format", "sized", "type", "bindless", NULL};
    PyObject* alias    = NULL;
    int       target   = GL_TEXTURE_2D;
    int       size_x   = 0, size_y = 0, size_z = 0;
    int       wrap_x   = GL_REPEAT, wrap_y = GL_REPEAT, wrap_z = GL_REPEAT;
    int       filter   = GL_LINEAR;
    int       layers   = 0;
    int       levels   = 0;
    int       format   = GL_RGBA;
    int       sized    = GL_RGBA8;
    int       ttype    = GL_UNSIGNED_BYTE;
    int       bindless = 0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|Oiiiiiiiiiiiiip:Texture", keywords, &alias, &target, &size_x, &size_y, &size_z,
                                     &wrap_x, &wrap_y, &wrap_z, &filter, &layers, &levels, &format, &sized, &ttype, &bindless))
        return NULL;
    if (pygl_RequireContext() < 0)
        return NULL;

    allocfunc    alloc = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    pyglTexture* self  = (pyglTexture*)alloc(type, 0);
    if (!self)
        return NULL;
    self->target   = (GLenum)target;
    self->size_x   = size_x;
    self->size_y   = size_y;
    self->size_z   = size_z;
    self->wrap_x   = (GLenum)wrap_x;
    self->wrap_y   = (GLenum)wrap_y;
    self->wrap_z   = (GLenum)wrap_z;
    self->filter   = (GLenum)filter;
    self->layers   = layers;
    self->levels   = levels;
    self->format   = (GLenum)format;
    self->sized    = (GLenum)sized;
    self->type     = (GLenum)ttype;
    self->bindless = bindless != 0;
    if (!(self->alias = pygl_Alias(alias, self)) || !(self->entries = PyDict_New()) || pyglTexture_Validate(self) < 0)
        goto fail;

    glCreateTextures(self->target, 1, &self->object);
    if (!self->object) {
        PyErr_SetString(PyExc_RuntimeError, "unable to create GPU texture");
        goto fail;
    }
    if (self->levels <= 0) {
        int side = size_x > size_y ? size_x : size_y;
        if (self->target == GL_TEXTURE_3D && size_z > side)
            side = size_z;
        self->levels = pyglTexture_Log2(side) + 1;
    }

    switch (self->target) {
        case GL_TEXTURE_1D:       glTextureStorage1D(self->object, self->levels, self->sized, size_x); break;
        case GL_TEXTURE_2D:       glTextureStorage2D(self->object, self->levels, self->sized, size_x, size_y); break;
        case GL_TEXTURE_3D:       glTextureStorage3D(self->object, self->levels, self->sized, size_x, size_y, size_z); break;
        case GL_TEXTURE_CUBE_MAP: glTextureStorage2D(self->object, self->levels, self->sized, size_x, size_y); break;
        case GL_TEXTURE_1D_ARRAY: glTextureStorage2D(self->object, self->levels, self->sized, size_x, layers); break;
        case GL_TEXTURE_2D_ARRAY: glTextureStorage3D(self->object, self->levels, self->sized, size_x, size_y, layers); break;
    }
    GLenum error = glGetError();
    if (error != GL_NO_ERROR) {
        PyErr_Format(PyExc_RuntimeError, "texture %R storage failed (GL error 0x%X)", self->alias, error);
        goto fail;
    }

    glTextureParameteri(self->object, GL_TEXTURE_MIN_FILTER, (GLint)self->filter);
    glTextureParameteri(self->object, GL_TEXTURE_MAG_FILTER, (GLint)pyglTexture_MagFilter(self->filter));
    glTextureParameteri(self->object, GL_TEXTURE_WRAP_R, (GLint)self->wrap_z);
    glTextureParameteri(self->object, GL_TEXTURE_WRAP_S, (GLint)self->wrap_x);
    glTextureParameteri(self->object, GL_TEXTURE_WRAP_T, (GLint)self->wrap_y);
    if (GLAD_GL_ARB_texture_filter_anisotropic || GLAD_GL_EXT_texture_filter_anisotropic)
        glTextureParameterf(self->object, PYGL_TEXTURE_MAX_ANISOTROPY, 16.0f);
    if (self->levels > 1)
        glGenerateTextureMipmap(self->object);

    PyObject* name = pygl_GpuName((PyObject*)self, self->alias);
    if (!name)
        goto fail;
    pygl_Label(GL_TEXTURE, self->object, "", name);
    Py_DECREF(name);

    // No handle for stencil formats: the Intel Arc driver (32.0.101.5768) crashes on them.
    if (GLAD_GL_ARB_bindless_texture && !pyglTexture_Stencil(self->sized)) {
        self->handle = glGetTextureHandleARB(self->object);
        if (self->bindless && self->handle) {
            glMakeTextureHandleResidentARB(self->handle);
            self->resident = true;
        }
    }
    return (PyObject*)self;

fail:
    Py_DECREF(self);
    return NULL;
}

void pyglTexture_Del(PyObject* self) {
    pyglTexture* texture = (pyglTexture*)self;
    if (pygl_Loaded) {
        if (texture->resident)
            glMakeTextureHandleNonResidentARB(texture->handle);
        if (texture->object)
            glDeleteTextures(1, &texture->object);
    }
    texture->resident = false;
    texture->handle   = 0;
    texture->object   = 0;
    Py_CLEAR(texture->alias);
    Py_CLEAR(texture->entries);
    pygl_Free(self);
}

static PyObject* pyglTexture_Repr(PyObject* self) {
    pyglTexture* texture = (pyglTexture*)self;
    PyObject*    name    = PyType_GetName(Py_TYPE(self));
    if (!name)
        return NULL;
    PyObject* result = PyUnicode_FromFormat("%U(object=%u, handle=%llu, alias=%R)", name, texture->object,
                                            (unsigned long long)texture->handle, texture->alias);
    Py_DECREF(name);
    return result;
}

PyObject* pyglTexture_Update(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"level", "x", "y", "z", "w", "h", "d", "format", "type", "data", NULL};
    PyObject* given[10];
    int       numbers[9];
    if (jora_Arguments("update", args, nargs, kwnames, keywords, 10, given) < 0)
        return NULL;
    for (int i = 0; i < 9; ++i)
        if (jora_Int(given[i], &numbers[i]) < 0)
            return NULL;
    int       level = numbers[0], x = numbers[1], y = numbers[2], z = numbers[3], w = numbers[4], h = numbers[5], d = numbers[6];
    int       format = numbers[7], ttype = numbers[8];
    PyObject* data = given[9];
    if (pygl_RequireContext() < 0)
        return NULL;
    pyglTexture* texture = (pyglTexture*)self;
    Py_buffer    view;
    if (PyObject_GetBuffer(data, &view, PyBUF_SIMPLE) < 0)
        return NULL;
    Py_BEGIN_ALLOW_THREADS                                  // the view holds the data
    switch (texture->target) {
        case GL_TEXTURE_1D:       glTextureSubImage1D(texture->object, level, x, w, format, ttype, view.buf); break;
        case GL_TEXTURE_2D:       glTextureSubImage2D(texture->object, level, x, y, w, h, format, ttype, view.buf); break;
        case GL_TEXTURE_3D:       glTextureSubImage3D(texture->object, level, x, y, z, w, h, d, format, ttype, view.buf); break;
        case GL_TEXTURE_1D_ARRAY: glTextureSubImage2D(texture->object, level, x, y, w, h, format, ttype, view.buf); break;
        case GL_TEXTURE_2D_ARRAY: glTextureSubImage3D(texture->object, level, x, y, z, w, h, d, format, ttype, view.buf); break;
        case GL_TEXTURE_CUBE_MAP: glTextureSubImage3D(texture->object, level, x, y, z, w, h, d, format, ttype, view.buf); break;
    }
    Py_END_ALLOW_THREADS
    PyBuffer_Release(&view);
    Py_RETURN_NONE;
}

static PyObject* pyglTexture_Attach(PyObject* self, PyObject* binding) {
    unsigned long unit = PyLong_AsUnsignedLong(binding);
    if ((unit == (unsigned long)-1 && PyErr_Occurred()) || pygl_RequireContext() < 0)
        return NULL;
    glBindTextureUnit((GLuint)unit, ((pyglTexture*)self)->object);
    Py_RETURN_NONE;
}

static PyObject* pyglTexture_Detach(PyObject* self, PyObject* binding) {
    unsigned long unit = PyLong_AsUnsignedLong(binding);
    if ((unit == (unsigned long)-1 && PyErr_Occurred()) || pygl_RequireContext() < 0)
        return NULL;
    glBindTextureUnit((GLuint)unit, 0);
    Py_RETURN_NONE;
}

static PyObject* pyglTexture_GetGpuName(PyObject* self, void* closure) {
    return pygl_GpuName(self, ((pyglTexture*)self)->alias);
}

// Named entries: Atlas tiles, Font glyphs.

PyObject* pyglTexture_HasEntry(PyObject* self, PyObject* name) {
    int found = PyDict_Contains(((pyglTexture*)self)->entries, name);
    return found < 0 ? NULL : PyBool_FromLong(found);
}

PyObject* pyglTexture_GetEntry(PyObject* self, PyObject* name) {
    PyObject* item = pygl_DictGet(((pyglTexture*)self)->entries, name);
    if (!item && !PyErr_Occurred())
        Py_RETURN_NONE;
    return item;
}

PyObject* pyglTexture_SetEntry(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("set", nargs, 2, 2) < 0 || PyDict_SetItem(((pyglTexture*)self)->entries, args[0], args[1]) < 0)
        return NULL;
    Py_RETURN_NONE;
}

PyObject* pyglTexture_DelEntry(PyObject* self, PyObject* name) {
    if (PyDict_DelItem(((pyglTexture*)self)->entries, name) < 0)
        return NULL;
    Py_RETURN_NONE;
}

static PyMemberDef pyglTexture_Members[] = {
    {"alias",    Py_T_OBJECT_EX, offsetof(pyglTexture, alias),    Py_READONLY, NULL},
    {"target",   Py_T_UINT,      offsetof(pyglTexture, target),   Py_READONLY, NULL},
    {"size_x",   Py_T_INT,       offsetof(pyglTexture, size_x),   Py_READONLY, NULL},
    {"size_y",   Py_T_INT,       offsetof(pyglTexture, size_y),   Py_READONLY, NULL},
    {"size_z",   Py_T_INT,       offsetof(pyglTexture, size_z),   Py_READONLY, NULL},
    {"wrap_x",   Py_T_UINT,      offsetof(pyglTexture, wrap_x),   Py_READONLY, NULL},
    {"wrap_y",   Py_T_UINT,      offsetof(pyglTexture, wrap_y),   Py_READONLY, NULL},
    {"wrap_z",   Py_T_UINT,      offsetof(pyglTexture, wrap_z),   Py_READONLY, NULL},
    {"filter",   Py_T_UINT,      offsetof(pyglTexture, filter),   Py_READONLY, NULL},
    {"layers",   Py_T_INT,       offsetof(pyglTexture, layers),   Py_READONLY, NULL},
    {"levels",   Py_T_INT,       offsetof(pyglTexture, levels),   Py_READONLY, NULL},
    {"format",   Py_T_UINT,      offsetof(pyglTexture, format),   Py_READONLY, NULL},
    {"sized",    Py_T_UINT,      offsetof(pyglTexture, sized),    Py_READONLY, NULL},
    {"type",     Py_T_UINT,      offsetof(pyglTexture, type),     Py_READONLY, NULL},
    {"bindless", Py_T_BOOL,      offsetof(pyglTexture, bindless), Py_READONLY, NULL},
    {"resident", Py_T_BOOL,      offsetof(pyglTexture, resident), Py_READONLY, NULL},
    {"object",   Py_T_UINT,      offsetof(pyglTexture, object),   Py_READONLY, NULL},
    {"handle",   Py_T_ULONGLONG, offsetof(pyglTexture, handle),   Py_READONLY, NULL},
    {NULL},
};

static PyGetSetDef pyglTexture_GetSet[] = {
    {"gpu_name", pyglTexture_GetGpuName, NULL, "the GL debug label", NULL},
    {NULL},
};

static PyMethodDef pyglTexture_Methods[] = {
    {"update", (PyCFunction)(void (*)(void))pyglTexture_Update, METH_FASTCALL | METH_KEYWORDS,
        "update(level, x, y, z, w, h, d, format, type, data): upload a box of bytes-like data"},
    {"attach", pyglTexture_Attach, METH_O, "attach(binding): bind to a texture unit"},
    {"detach", pyglTexture_Detach, METH_O, "detach(binding)"},
    {NULL},
};

static PyType_Slot pyglTexture_Slots[] = {
    {Py_tp_new,     pyglTexture_New},
    {Py_tp_dealloc, pyglTexture_Del},
    {Py_tp_repr,    pyglTexture_Repr},
    {Py_tp_members, pyglTexture_Members},
    {Py_tp_getset,  pyglTexture_GetSet},
    {Py_tp_methods, pyglTexture_Methods},
    {Py_tp_doc,     "Texture" PYGL_TEXTURE_DOC},
    {0, NULL},
};

static PyType_Spec pyglTexture_Spec = {
    .name      = "jora.gl.Texture",
    .basicsize = sizeof(pyglTexture),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE,
    .slots     = pyglTexture_Slots,
};

static const pyglConstant pyglTexture_Constants[] = {
    {"TEXTURE_1D",               GL_TEXTURE_1D},
    {"TEXTURE_2D",               GL_TEXTURE_2D},
    {"TEXTURE_3D",               GL_TEXTURE_3D},
    {"TEXTURE_1D_ARRAY",         GL_TEXTURE_1D_ARRAY},
    {"TEXTURE_2D_ARRAY",         GL_TEXTURE_2D_ARRAY},
    {"TEXTURE_CUBE_MAP",         GL_TEXTURE_CUBE_MAP},
    {"NEAREST",                  GL_NEAREST},
    {"LINEAR",                   GL_LINEAR},
    {"NEAREST_MIPMAP_NEAREST",   GL_NEAREST_MIPMAP_NEAREST},
    {"LINEAR_MIPMAP_NEAREST",    GL_LINEAR_MIPMAP_NEAREST},
    {"NEAREST_MIPMAP_LINEAR",    GL_NEAREST_MIPMAP_LINEAR},
    {"LINEAR_MIPMAP_LINEAR",     GL_LINEAR_MIPMAP_LINEAR},
    {"CLAMP",                    GL_CLAMP_TO_EDGE},
    {"REPEAT",                   GL_REPEAT},
    {"RED",                      GL_RED},
    {"RG",                       GL_RG},
    {"RGB",                      GL_RGB},
    {"BGR",                      GL_BGR},
    {"RGBA",                     GL_RGBA},
    {"DEPTH_COMPONENT",          GL_DEPTH_COMPONENT},
    {"STENCIL_INDEX",            GL_STENCIL_INDEX},
    {"BYTE",                     GL_BYTE},
    {"UNSIGNED_BYTE",            GL_UNSIGNED_BYTE},
    {"SHORT",                    GL_SHORT},
    {"UNSIGNED_SHORT",           GL_UNSIGNED_SHORT},
    {"INT",                      GL_INT},
    {"UNSIGNED_INT",             GL_UNSIGNED_INT},
    {"FLOAT",                    GL_FLOAT},
    {"DOUBLE",                   GL_DOUBLE},
    {"UNSIGNED_BYTE_332",        GL_UNSIGNED_BYTE_3_3_2},
    {"UNSIGNED_BYTE_233_REV",    GL_UNSIGNED_BYTE_2_3_3_REV},
    {"UNSIGNED_SHORT_565",       GL_UNSIGNED_SHORT_5_6_5},
    {"UNSIGNED_SHORT_565_REV",   GL_UNSIGNED_SHORT_5_6_5_REV},
    {"UNSIGNED_SHORT_4444",      GL_UNSIGNED_SHORT_4_4_4_4},
    {"UNSIGNED_SHORT_4444_REV",  GL_UNSIGNED_SHORT_4_4_4_4_REV},
    {"UNSIGNED_SHORT_5551",      GL_UNSIGNED_SHORT_5_5_5_1},
    {"UNSIGNED_SHORT_1555_REV",  GL_UNSIGNED_SHORT_1_5_5_5_REV},
    {"UNSIGNED_INT_8888",        GL_UNSIGNED_INT_8_8_8_8},
    {"UNSIGNED_INT_8888_REV",    GL_UNSIGNED_INT_8_8_8_8_REV},
    {"UNSIGNED_INT_1010102",     GL_UNSIGNED_INT_10_10_10_2},
    {"UNSIGNED_INT_2101010_REV", GL_UNSIGNED_INT_2_10_10_10_REV},
    {"R8",                       GL_R8},
    {"R8_SNORM",                 GL_R8_SNORM},
    {"R16",                      GL_R16},
    {"R16_SNORM",                GL_R16_SNORM},
    {"RG8",                      GL_RG8},
    {"RG8_SNORM",                GL_RG8_SNORM},
    {"RG16",                     GL_RG16},
    {"RG16_SNORM",               GL_RG16_SNORM},
    {"R3_G3_B2",                 GL_R3_G3_B2},
    {"RGB4",                     GL_RGB4},
    {"RGB5",                     GL_RGB5},
    {"RGB8",                     GL_RGB8},
    {"RGB8_SNORM",               GL_RGB8_SNORM},
    {"RGB10",                    GL_RGB10},
    {"RGB12",                    GL_RGB12},
    {"RGB16_SNORM",              GL_RGB16_SNORM},
    {"RGBA2",                    GL_RGBA2},
    {"RGBA4",                    GL_RGBA4},
    {"RGB5_A1",                  GL_RGB5_A1},
    {"RGBA8",                    GL_RGBA8},
    {"RGBA8_SNORM",              GL_RGBA8_SNORM},
    {"RGB10_A2",                 GL_RGB10_A2},
    {"RGB10_A2UI",               GL_RGB10_A2UI},
    {"RGBA12",                   GL_RGBA12},
    {"RGBA16",                   GL_RGBA16},
    {"SRGB8",                    GL_SRGB8},
    {"SRGB8_ALPHA8",             GL_SRGB8_ALPHA8},
    {"R16F",                     GL_R16F},
    {"RG16F",                    GL_RG16F},
    {"RGB16F",                   GL_RGB16F},
    {"RGBA16F",                  GL_RGBA16F},
    {"R32F",                     GL_R32F},
    {"RG32F",                    GL_RG32F},
    {"RGB32F",                   GL_RGB32F},
    {"RGBA32F",                  GL_RGBA32F},
    {"R11F_G11F_B10F",           GL_R11F_G11F_B10F},
    {"RGB9_E5",                  GL_RGB9_E5},
    {"R8I",                      GL_R8I},
    {"R8UI",                     GL_R8UI},
    {"R16I",                     GL_R16I},
    {"R16UI",                    GL_R16UI},
    {"R32I",                     GL_R32I},
    {"R32UI",                    GL_R32UI},
    {"RG8I",                     GL_RG8I},
    {"RG8UI",                    GL_RG8UI},
    {"RG16I",                    GL_RG16I},
    {"RG16UI",                   GL_RG16UI},
    {"RG32I",                    GL_RG32I},
    {"RG32UI",                   GL_RG32UI},
    {"RGB8I",                    GL_RGB8I},
    {"RGB8UI",                   GL_RGB8UI},
    {"RGB16I",                   GL_RGB16I},
    {"RGB16UI",                  GL_RGB16UI},
    {"RGB32I",                   GL_RGB32I},
    {"RGB32UI",                  GL_RGB32UI},
    {"RGBA8I",                   GL_RGBA8I},
    {"RGBA8UI",                  GL_RGBA8UI},
    {"RGBA16I",                  GL_RGBA16I},
    {"RGBA16UI",                 GL_RGBA16UI},
    {"RGBA32I",                  GL_RGBA32I},
    {"RGBA32UI",                 GL_RGBA32UI},
    {"DEPTH_COMPONENT32F",       GL_DEPTH_COMPONENT32F},
    {"DEPTH_COMPONENT24",        GL_DEPTH_COMPONENT24},
    {"DEPTH_COMPONENT16",        GL_DEPTH_COMPONENT16},
    {"DEPTH32F_STENCIL8",        GL_DEPTH32F_STENCIL8},
    {"DEPTH24_STENCIL8",         GL_DEPTH24_STENCIL8},
    {"STENCIL_INDEX8",           GL_STENCIL_INDEX8},
    {NULL},
};

int pyglTexture_Define(PyObject* module) {
    if (!pyglTexture_Type) {
        pyglTexture_Type = (PyTypeObject*)PyType_FromSpec(&pyglTexture_Spec);
        if (!pyglTexture_Type || pygl_SetConstants((PyObject*)pyglTexture_Type, pyglTexture_Constants) < 0)
            return -1;
    }
    return PyModule_AddObjectRef(module, "Texture", (PyObject*)pyglTexture_Type);
}
