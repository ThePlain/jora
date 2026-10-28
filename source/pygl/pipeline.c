#include <pipeline.h>

PyTypeObject* pyglPipeline_Type = NULL;

static GLbitfield pyglPipeline_StageBit(GLenum target) {
    switch (target) {
        case GL_COMPUTE_SHADER:         return GL_COMPUTE_SHADER_BIT;
        case GL_VERTEX_SHADER:          return GL_VERTEX_SHADER_BIT;
        case GL_TESS_CONTROL_SHADER:    return GL_TESS_CONTROL_SHADER_BIT;
        case GL_TESS_EVALUATION_SHADER: return GL_TESS_EVALUATION_SHADER_BIT;
        case GL_GEOMETRY_SHADER:        return GL_GEOMETRY_SHADER_BIT;
        case GL_FRAGMENT_SHADER:        return GL_FRAGMENT_SHADER_BIT;
    }
    return 0;
}

PyObject* pyglPipeline_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"alias", NULL};
    PyObject* alias = NULL;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|O:Pipeline", keywords, &alias))
        return NULL;
    if (pygl_RequireContext() < 0)
        return NULL;

    allocfunc     alloc = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    pyglPipeline* self  = (pyglPipeline*)alloc(type, 0);
    if (!self)
        return NULL;
    if (!(self->alias = pygl_Alias(alias, self)) || !(self->stages = PyDict_New()))
        goto fail;
    glCreateProgramPipelines(1, &self->object);
    if (!self->object) {
        PyErr_SetString(PyExc_RuntimeError, "unable to create GPU pipeline");
        goto fail;
    }
    PyObject* name = pygl_GpuName((PyObject*)self, self->alias);
    if (!name)
        goto fail;
    pygl_Label(GL_PROGRAM_PIPELINE, self->object, "", name);
    Py_DECREF(name);
    return (PyObject*)self;

fail:
    Py_DECREF(self);
    return NULL;
}

void pyglPipeline_Del(PyObject* self) {
    pyglPipeline* pipeline = (pyglPipeline*)self;
    if (pygl_Loaded && pipeline->object)
        glDeleteProgramPipelines(1, &pipeline->object);
    pipeline->object = 0;
    Py_CLEAR(pipeline->alias);
    Py_CLEAR(pipeline->stages);
    pygl_Free(self);
}

static PyObject* pyglPipeline_Repr(PyObject* self) {
    return PyUnicode_FromFormat("Pipeline(object=%u, alias=%R)", ((pyglPipeline*)self)->object, ((pyglPipeline*)self)->alias);
}

static pyglShader* pyglPipeline_Shader(PyObject* shader) {
    if (!PyObject_TypeCheck(shader, pyglShader_Type)) {
        PyErr_SetString(PyExc_TypeError, "expected a Shader");
        return NULL;
    }
    if (pygl_RequireContext() < 0)
        return NULL;
    return (pyglShader*)shader;
}

PyObject* pyglPipeline_AttachShader(PyObject* self, PyObject* shader) {
    pyglPipeline* pipeline = (pyglPipeline*)self;
    pyglShader*   stage    = pyglPipeline_Shader(shader);
    if (!stage)
        return NULL;
    if (!pipeline->object || !stage->object)
        Py_RETURN_NONE;
    glUseProgramStages(pipeline->object, pyglPipeline_StageBit(stage->target), stage->object);
    PyObject* key = PyLong_FromUnsignedLong(stage->target);
    if (!key)
        return NULL;
    int result = PyDict_SetItem(pipeline->stages, key, shader);
    Py_DECREF(key);
    if (result < 0)
        return NULL;
    Py_RETURN_NONE;
}

PyObject* pyglPipeline_DetachShader(PyObject* self, PyObject* shader) {
    pyglPipeline* pipeline = (pyglPipeline*)self;
    pyglShader*   stage    = pyglPipeline_Shader(shader);
    if (!stage)
        return NULL;
    if (!pipeline->object || !stage->object)
        Py_RETURN_NONE;
    glUseProgramStages(pipeline->object, pyglPipeline_StageBit(stage->target), 0);
    PyObject* key = PyLong_FromUnsignedLong(stage->target);
    if (!key)
        return NULL;
    int found = PyDict_Contains(pipeline->stages, key);
    int result = found > 0 ? PyDict_DelItem(pipeline->stages, key) : found;
    Py_DECREF(key);
    if (result < 0)
        return NULL;
    Py_RETURN_NONE;
}

static PyObject* pyglPipeline_Reset(PyObject* self, PyObject* unused) {
    pyglPipeline* pipeline = (pyglPipeline*)self;
    if (pygl_RequireContext() < 0)
        return NULL;
    if (pipeline->object)
        glUseProgramStages(pipeline->object, GL_ALL_SHADER_BITS, 0);
    PyDict_Clear(pipeline->stages);
    Py_RETURN_NONE;
}

static PyObject* pyglPipeline_Attach(PyObject* self, PyObject* unused) {
    if (pygl_RequireContext() < 0)
        return NULL;
    glBindProgramPipeline(((pyglPipeline*)self)->object);
    Py_RETURN_NONE;
}

static PyObject* pyglPipeline_Detach(PyObject* self, PyObject* unused) {
    if (pygl_RequireContext() < 0)
        return NULL;
    glBindProgramPipeline(0);
    Py_RETURN_NONE;
}

static PyObject* pyglPipeline_GetGpuName(PyObject* self, void* closure) {
    return pygl_GpuName(self, ((pyglPipeline*)self)->alias);
}

static PyMemberDef pyglPipeline_Members[] = {
    {"alias",  Py_T_OBJECT_EX, offsetof(pyglPipeline, alias),  Py_READONLY, NULL},
    {"stages", Py_T_OBJECT_EX, offsetof(pyglPipeline, stages), Py_READONLY, NULL},
    {"object", Py_T_UINT,      offsetof(pyglPipeline, object), Py_READONLY, NULL},
    {NULL},
};

static PyGetSetDef pyglPipeline_GetSet[] = {
    {"gpu_name", pyglPipeline_GetGpuName, NULL, "the GL debug label", NULL},
    {NULL},
};

static PyMethodDef pyglPipeline_Methods[] = {
    {"attach_shader", pyglPipeline_AttachShader, METH_O,      "attach_shader(shader): use it for its stage"},
    {"detach_shader", pyglPipeline_DetachShader, METH_O,      "detach_shader(shader): clear its stage"},
    {"reset",         pyglPipeline_Reset,        METH_NOARGS, "reset(): clear every stage"},
    {"attach",        pyglPipeline_Attach,       METH_NOARGS, "attach(): bind the pipeline"},
    {"detach",        pyglPipeline_Detach,       METH_NOARGS, "detach(): unbind"},
    {NULL},
};

static PyType_Slot pyglPipeline_Slots[] = {
    {Py_tp_new,     pyglPipeline_New},
    {Py_tp_dealloc, pyglPipeline_Del},
    {Py_tp_repr,    pyglPipeline_Repr},
    {Py_tp_members, pyglPipeline_Members},
    {Py_tp_getset,  pyglPipeline_GetSet},
    {Py_tp_methods, pyglPipeline_Methods},
    {Py_tp_doc,     "Pipeline(alias='')"},
    {0, NULL},
};

static PyType_Spec pyglPipeline_Spec = {
    .name      = "jora.gl.Pipeline",
    .basicsize = sizeof(pyglPipeline),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pyglPipeline_Slots,
};

int pyglPipeline_Define(PyObject* module) {
    if (!pyglPipeline_Type)
        pyglPipeline_Type = (PyTypeObject*)PyType_FromSpec(&pyglPipeline_Spec);
    if (!pyglPipeline_Type)
        return -1;
    return PyModule_AddObjectRef(module, "Pipeline", (PyObject*)pyglPipeline_Type);
}
