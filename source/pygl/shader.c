#include <shader.h>

PyTypeObject* pyglShader_Type = NULL;

static bool pyglShader_Known(GLenum target) {
    switch (target) {
        case GL_COMPUTE_SHADER:
        case GL_VERTEX_SHADER:
        case GL_TESS_CONTROL_SHADER:
        case GL_TESS_EVALUATION_SHADER:
        case GL_GEOMETRY_SHADER:
        case GL_FRAGMENT_SHADER:
            return true;
    }
    return false;
}

static void pyglShader_Release(pyglShader* self) {
    if (pygl_Loaded && self->object)
        glDeleteProgram(self->object);
    self->object = 0;
}

PyObject* pyglShader_Upload(PyObject* self, PyObject* unused) {
    pyglShader* shader = (pyglShader*)self;
    if (pygl_RequireContext() < 0)
        return NULL;
    if (shader->object)
        Py_RETURN_NONE;

    Py_ssize_t  length = 0;
    const char* source = PyUnicode_AsUTF8AndSize(shader->source, &length);
    if (!source)
        return NULL;
    if (!length) {
        PyErr_SetString(PyExc_ValueError, "source code is empty");
        return NULL;
    }

    GLuint object = 0;
    Py_BEGIN_ALLOW_THREADS                                  // compiles and links
    object = glCreateShaderProgramv(shader->target, 1, &source);
    Py_END_ALLOW_THREADS
    shader->object = object;
    if (!shader->object) {
        PyErr_SetString(PyExc_RuntimeError, "unable to create GPU program");
        return NULL;
    }
    GLint linked = 0;
    glGetProgramiv(shader->object, GL_LINK_STATUS, &linked);
    if (!linked) {
        GLint size = 0;
        glGetProgramiv(shader->object, GL_INFO_LOG_LENGTH, &size);
        char* log = PyMem_Malloc(size > 0 ? (size_t)size : 1);
        if (!log) {
            pyglShader_Release(shader);
            return PyErr_NoMemory();
        }
        log[0] = '\0';
        if (size > 0)
            glGetProgramInfoLog(shader->object, size, NULL, log);
        PyErr_Format(PyExc_RuntimeError, "%U: %s", shader->alias, log);
        PyMem_Free(log);
        pyglShader_Release(shader);
        return NULL;
    }
    pygl_Label(GL_PROGRAM, shader->object, "", shader->alias);
    Py_RETURN_NONE;
}

PyObject* pyglShader_Unload(PyObject* self, PyObject* unused) {
    pyglShader_Release((pyglShader*)self);
    Py_RETURN_NONE;
}

PyObject* pyglShader_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"alias", "target", "source", NULL};
    PyObject* alias  = NULL;
    int       target = GL_COMPUTE_SHADER;
    PyObject* source = NULL;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|OiU:Shader", keywords, &alias, &target, &source))
        return NULL;
    if (pygl_RequireContext() < 0)
        return NULL;
    if (!pyglShader_Known((GLenum)target)) {
        PyErr_Format(PyExc_ValueError, "invalid shader target 0x%X", target);
        return NULL;
    }

    allocfunc   alloc = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    pyglShader* self  = (pyglShader*)alloc(type, 0);
    if (!self)
        return NULL;
    self->target = (GLenum)target;
    self->source = source ? Py_NewRef(source) : PyUnicode_FromString("");
    if (!self->source || !(self->alias = pygl_Alias(alias, self)))
        goto fail;
    PyObject* done = pyglShader_Upload((PyObject*)self, NULL);
    if (!done)
        goto fail;
    Py_DECREF(done);
    return (PyObject*)self;

fail:
    Py_DECREF(self);
    return NULL;
}

void pyglShader_Del(PyObject* self) {
    pyglShader_Release((pyglShader*)self);
    Py_CLEAR(((pyglShader*)self)->alias);
    Py_CLEAR(((pyglShader*)self)->source);
    pygl_Free(self);
}

static PyObject* pyglShader_Repr(PyObject* self) {
    return PyUnicode_FromFormat("Shader(object=%u, alias=%R)", ((pyglShader*)self)->object, ((pyglShader*)self)->alias);
}

static PyMemberDef pyglShader_Members[] = {
    {"alias",  Py_T_OBJECT_EX, offsetof(pyglShader, alias),  Py_READONLY, NULL},
    {"source", Py_T_OBJECT_EX, offsetof(pyglShader, source), Py_READONLY, NULL},
    {"target", Py_T_UINT,      offsetof(pyglShader, target), Py_READONLY, NULL},
    {"object", Py_T_UINT,      offsetof(pyglShader, object), Py_READONLY, NULL},
    {NULL},
};

static PyMethodDef pyglShader_Methods[] = {
    {"upload", pyglShader_Upload, METH_NOARGS, "upload(): compile and link, raises with the log"},
    {"unload", pyglShader_Unload, METH_NOARGS, "unload(): delete the program"},
    {NULL},
};

static PyType_Slot pyglShader_Slots[] = {
    {Py_tp_new,     pyglShader_New},
    {Py_tp_dealloc, pyglShader_Del},
    {Py_tp_repr,    pyglShader_Repr},
    {Py_tp_members, pyglShader_Members},
    {Py_tp_methods, pyglShader_Methods},
    {Py_tp_doc,     "Shader(alias='', target=COMPUTE, source='')"},
    {0, NULL},
};

static PyType_Spec pyglShader_Spec = {
    .name      = "jora.gl.Shader",
    .basicsize = sizeof(pyglShader),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pyglShader_Slots,
};

static const pyglConstant pyglShader_Constants[] = {
    {"COMPUTE",         GL_COMPUTE_SHADER},
    {"VERTEX",          GL_VERTEX_SHADER},
    {"TESS_CONTROL",    GL_TESS_CONTROL_SHADER},
    {"TESS_EVALUATION", GL_TESS_EVALUATION_SHADER},
    {"GEOMETRY",        GL_GEOMETRY_SHADER},
    {"FRAGMENT",        GL_FRAGMENT_SHADER},
    {NULL},
};

int pyglShader_Define(PyObject* module) {
    if (!pyglShader_Type) {
        pyglShader_Type = (PyTypeObject*)PyType_FromSpec(&pyglShader_Spec);
        if (!pyglShader_Type || pygl_SetConstants((PyObject*)pyglShader_Type, pyglShader_Constants) < 0)
            return -1;
    }
    return PyModule_AddObjectRef(module, "Shader", (PyObject*)pyglShader_Type);
}
