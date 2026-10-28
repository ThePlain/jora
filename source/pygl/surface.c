#include <surface.h>

PyTypeObject* pyglSurface_Type = NULL;

static bool pyglSurface_Stencil(GLenum sized) {
    return sized == GL_DEPTH24_STENCIL8 || sized == GL_DEPTH32F_STENCIL8;
}

static PyObject* pyglSurface_Depth(PyObject* alias, int size_x, int size_y) {
    PyObject* name = PyUnicode_FromFormat("%U_Depth", alias);
    if (!name)
        return NULL;
    PyObject* kwgs = Py_BuildValue("{sOsisisisisisisisisisisi}",
        "alias", name, "target", GL_TEXTURE_2D, "size_x", size_x, "size_y", size_y,
        "wrap_x", GL_CLAMP_TO_EDGE, "wrap_y", GL_CLAMP_TO_EDGE, "wrap_z", GL_CLAMP_TO_EDGE,
        "filter", GL_NEAREST, "levels", 1, "sized", GL_DEPTH24_STENCIL8,
        "format", GL_DEPTH_STENCIL, "type", GL_UNSIGNED_INT_24_8);
    Py_DECREF(name);
    if (!kwgs)
        return NULL;
    PyObject* args  = PyTuple_New(0);
    PyObject* depth = args ? PyObject_Call((PyObject*)pyglTexture_Type, args, kwgs) : NULL;
    Py_XDECREF(args);
    Py_DECREF(kwgs);
    return depth;
}

PyObject* pyglSurface_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"alias", "size_x", "size_y", "depth", "layers", NULL};
    PyObject* alias  = NULL;
    int       size_x = 0;
    int       size_y = 0;
    PyObject* depth  = Py_None;
    PyObject* layers = Py_None;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|OiiOO:Surface", keywords, &alias, &size_x, &size_y, &depth, &layers))
        return NULL;
    if (pygl_RequireContext() < 0)
        return NULL;
    if (size_x <= 0 || size_y <= 0) {
        PyErr_SetString(PyExc_ValueError, "framebuffer size must be greater than zero");
        return NULL;
    }
    if (depth != Py_None && !PyObject_TypeCheck(depth, pyglTexture_Type)) {
        PyErr_SetString(PyExc_TypeError, "depth must be a Texture or None");
        return NULL;
    }

    allocfunc    alloc = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    pyglSurface* self  = (pyglSurface*)alloc(type, 0);
    if (!self)
        return NULL;
    self->size_x = size_x;
    self->size_y = size_y;
    if (!(self->alias = pygl_Alias(alias, self)))
        goto fail;
    self->layers = layers == Py_None ? PyTuple_New(0) : PySequence_Tuple(layers);
    if (!self->layers)
        goto fail;
    Py_ssize_t count = PyTuple_Size(self->layers);
    for (Py_ssize_t i = 0; i < count; ++i) {
        if (!PyObject_TypeCheck(PyTuple_GetItem(self->layers, i), pyglTexture_Type)) {
            PyErr_SetString(PyExc_TypeError, "layers must be Textures");
            goto fail;
        }
    }
    self->depth = (pyglTexture*)(depth != Py_None ? Py_NewRef(depth) : pyglSurface_Depth(self->alias, size_x, size_y));
    if (!self->depth)
        goto fail;

    glCreateFramebuffers(1, &self->object);
    if (!self->object) {
        PyErr_SetString(PyExc_RuntimeError, "unable to create GPU framebuffer");
        goto fail;
    }
    pygl_Label(GL_FRAMEBUFFER, self->object, "SURFACE:", self->alias);
    glNamedFramebufferTexture(self->object, pyglSurface_Stencil(self->depth->sized) ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT,
                              self->depth->object, 0);
    GLenum buffers[32];
    if (count > 32) {
        PyErr_SetString(PyExc_ValueError, "at most 32 colour layers");
        goto fail;
    }
    for (Py_ssize_t slot = 0; slot < count; ++slot) {
        pyglTexture* layer = (pyglTexture*)PyTuple_GetItem(self->layers, slot);
        glNamedFramebufferTexture(self->object, GL_COLOR_ATTACHMENT0 + (GLenum)slot, layer->object, 0);
        buffers[slot] = GL_COLOR_ATTACHMENT0 + (GLenum)slot;
    }
    if (count)
        glNamedFramebufferDrawBuffers(self->object, (GLsizei)count, buffers);
    else
        glNamedFramebufferDrawBuffer(self->object, GL_NONE);

    GLenum status = glCheckNamedFramebufferStatus(self->object, GL_DRAW_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        PyErr_Format(PyExc_RuntimeError, "framebuffer %R incomplete (status 0x%X)", self->alias, status);
        goto fail;
    }
    return (PyObject*)self;

fail:
    Py_DECREF(self);
    return NULL;
}

void pyglSurface_Del(PyObject* self) {
    pyglSurface* surface = (pyglSurface*)self;
    if (pygl_Loaded && surface->object)
        glDeleteFramebuffers(1, &surface->object);
    surface->object = 0;
    Py_CLEAR(surface->alias);
    Py_CLEAR(surface->depth);
    Py_CLEAR(surface->layers);
    pygl_Free(self);
}

static PyObject* pyglSurface_Repr(PyObject* self) {
    return PyUnicode_FromFormat("Surface(object=%u, alias=%R)", ((pyglSurface*)self)->object, ((pyglSurface*)self)->alias);
}

static PyObject* pyglSurface_Bind(PyObject* const* args, Py_ssize_t nargs, const char* name, GLuint object) {
    int target = GL_DRAW_FRAMEBUFFER;
    if (jora_Positional(name, nargs, 0, 1) < 0 || (nargs && jora_Int(args[0], &target) < 0) || pygl_RequireContext() < 0)
        return NULL;
    if (target != GL_DRAW_FRAMEBUFFER && target != GL_READ_FRAMEBUFFER && target != GL_FRAMEBUFFER) {
        PyErr_Format(PyExc_ValueError, "invalid framebuffer target 0x%X", target);
        return NULL;
    }
    glBindFramebuffer((GLenum)target, object);
    Py_RETURN_NONE;
}

static PyObject* pyglSurface_Attach(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    return pyglSurface_Bind(args, nargs, "attach", ((pyglSurface*)self)->object);
}

static PyObject* pyglSurface_Detach(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    return pyglSurface_Bind(args, nargs, "detach", 0);
}

static PyMemberDef pyglSurface_Members[] = {
    {"alias",  Py_T_OBJECT_EX, offsetof(pyglSurface, alias),  Py_READONLY, NULL},
    {"depth",  Py_T_OBJECT_EX, offsetof(pyglSurface, depth),  Py_READONLY, NULL},
    {"layers", Py_T_OBJECT_EX, offsetof(pyglSurface, layers), Py_READONLY, NULL},
    {"size_x", Py_T_INT,       offsetof(pyglSurface, size_x), Py_READONLY, NULL},
    {"size_y", Py_T_INT,       offsetof(pyglSurface, size_y), Py_READONLY, NULL},
    {"object", Py_T_UINT,      offsetof(pyglSurface, object), Py_READONLY, NULL},
    {NULL},
};

static PyMethodDef pyglSurface_Methods[] = {
    {"attach", (PyCFunction)(void (*)(void))pyglSurface_Attach, METH_FASTCALL, "attach(target=DRAW)"},
    {"detach", (PyCFunction)(void (*)(void))pyglSurface_Detach, METH_FASTCALL, "detach(target=DRAW): back to the default framebuffer"},
    {NULL},
};

static PyType_Slot pyglSurface_Slots[] = {
    {Py_tp_new,     pyglSurface_New},
    {Py_tp_dealloc, pyglSurface_Del},
    {Py_tp_repr,    pyglSurface_Repr},
    {Py_tp_members, pyglSurface_Members},
    {Py_tp_methods, pyglSurface_Methods},
    {Py_tp_doc,     "Surface(alias='', size_x=0, size_y=0, depth=None, layers=None)"},
    {0, NULL},
};

static PyType_Spec pyglSurface_Spec = {
    .name      = "jora.gl.Surface",
    .basicsize = sizeof(pyglSurface),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pyglSurface_Slots,
};

static const pyglConstant pyglSurface_Constants[] = {
    {"DRAW",        GL_DRAW_FRAMEBUFFER},
    {"READ",        GL_READ_FRAMEBUFFER},
    {"FRAMEBUFFER", GL_FRAMEBUFFER},
    {NULL},
};

int pyglSurface_Define(PyObject* module) {
    if (!pyglSurface_Type) {
        pyglSurface_Type = (PyTypeObject*)PyType_FromSpec(&pyglSurface_Spec);
        if (!pyglSurface_Type || pygl_SetConstants((PyObject*)pyglSurface_Type, pyglSurface_Constants) < 0)
            return -1;
    }
    return PyModule_AddObjectRef(module, "Surface", (PyObject*)pyglSurface_Type);
}
