#include <queue.h>

PyTypeObject* pyglQueue_Type = NULL;

static PyObject* pyglQueue_ArraysFormat  = NULL;
static PyObject* pyglQueue_ElementFormat = NULL;

static PyObject* pyglQueue_Format(const char* const* names, const int* types, Py_ssize_t count) {
    PyObject* format = PyTuple_New(count);
    if (!format)
        return NULL;
    for (Py_ssize_t i = 0; i < count; ++i) {
        PyObject* attr = PyObject_CallFunction((PyObject*)pyglAttribute_Type, "sii", names[i], types[i], 1);
        if (!attr) {
            Py_DECREF(format);
            return NULL;
        }
        PyTuple_SetItem(format, i, attr);
    }
    return format;
}

static int pyglQueue_Formats(void) {
    static const char* const arrays[]   = {"count", "instances", "vertex_basis", "instance_basis"};
    static const int         arrays_t[] = {GL_UNSIGNED_INT, GL_UNSIGNED_INT, GL_INT, GL_UNSIGNED_INT};
    static const char* const element[]  = {"count", "instances", "index_basis", "vertex_basis", "instance_basis"};
    static const int element_t[]        = {GL_UNSIGNED_INT, GL_UNSIGNED_INT, GL_UNSIGNED_INT, GL_INT, GL_UNSIGNED_INT};
    if (!pyglQueue_ArraysFormat && !(pyglQueue_ArraysFormat = pyglQueue_Format(arrays, arrays_t, 4)))
        return -1;
    if (!pyglQueue_ElementFormat && !(pyglQueue_ElementFormat = pyglQueue_Format(element, element_t, 5)))
        return -1;
    return 0;
}

static PyObject* pyglQueue_Buffer(PyObject* alias, const char* suffix, GLenum target, PyObject* format, Py_ssize_t capacity) {
    PyObject* name = PyUnicode_FromFormat("%U_%s", alias, suffix);
    if (!name)
        return NULL;
    PyObject* buffer = NULL;
    PyObject* kwgs   = Py_BuildValue("{sOsIsOsIsnsO}",
        "alias", name,
        "target", (unsigned)target,
        "format", format,
        "flags", (unsigned)(GL_MAP_PERSISTENT_BIT | GL_MAP_WRITE_BIT | GL_MAP_COHERENT_BIT),
        "capacity", capacity,
        "mapped", Py_True);
    Py_DECREF(name);
    if (kwgs) {
        PyObject* args = PyTuple_New(0);
        if (args)
            buffer = PyObject_Call((PyObject*)pyglBuffer_Type, args, kwgs);
        Py_XDECREF(args);
        Py_DECREF(kwgs);
    }
    return buffer;
}

PyObject* pyglQueue_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"alias", "geometry", "format", "capacity", "instances", NULL};
    PyObject*  alias     = NULL;
    PyObject*  geometry  = NULL;
    PyObject*  format    = Py_None;
    Py_ssize_t capacity  = 0;
    Py_ssize_t instances = 0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|OOOnn:Queue", keywords, &alias, &geometry, &format, &capacity, &instances))
        return NULL;
    if (pygl_RequireContext() < 0 || pyglQueue_Formats() < 0)
        return NULL;
    if (!geometry || !PyObject_TypeCheck(geometry, pyglGeometry_Type)) {
        PyErr_SetString(PyExc_ValueError, "queue requires a geometry");
        return NULL;
    }
    if (capacity <= 0 || instances < 0) {
        PyErr_SetString(PyExc_ValueError, "queue requires a capacity");
        return NULL;
    }

    allocfunc  alloc = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    pyglQueue* self  = (pyglQueue*)alloc(type, 0);
    if (!self)
        return NULL;
    pyglGeometry* geo = (pyglGeometry*)geometry;
    bool elements     = geo->indices != Py_None;
    self->geometry    = (pyglGeometry*)Py_NewRef(geometry);
    self->capacity    = capacity;
    self->room        = instances ? instances : capacity;
    self->instance    = Py_NewRef(Py_None);
    if (!(self->alias = pygl_Alias(alias, self)))
        goto fail;
    self->format = format == Py_None ? PyTuple_New(0) : PySequence_Tuple(format);
    if (!self->format)
        goto fail;

    glCreateVertexArrays(1, &self->handle);
    if (!self->handle) {
        PyErr_SetString(PyExc_RuntimeError, "unable to create GPU arrays");
        goto fail;
    }
    pygl_Label(GL_VERTEX_ARRAY, self->handle, "ARRAYS:", self->alias);

    self->command = (pyglBuffer*)pyglQueue_Buffer(self->alias, "Command", GL_DRAW_INDIRECT_BUFFER,
        elements ? pyglQueue_ElementFormat : pyglQueue_ArraysFormat, self->capacity);
    if (!self->command)
        goto fail;
    if (PyTuple_Size(self->format)) {
        PyObject* instance = pyglQueue_Buffer(self->alias, "Instances", GL_SHADER_STORAGE_BUFFER, self->format, self->room);
        if (!instance)
            goto fail;
        Py_DECREF(self->instance);
        self->instance = instance;
    }

    pyglBuffer* vertices = geo->vertices;
    glVertexArrayVertexBuffer(self->handle, 0, vertices->object, 0, (GLsizei)vertices->stride);
    Py_ssize_t count = PyTuple_Size(vertices->format);
    for (Py_ssize_t location = 0; location < count; ++location) {
        PyObject* attr   = PyTuple_GetItem(vertices->format, location);
        PyObject* result = PyObject_CallMethod(attr, "enable", "IIIIn", self->handle, 0u, 0u, (unsigned)location, vertices->offsets[location]);
        if (!result)
            goto fail;
        Py_DECREF(result);
    }
    if (elements)
        glVertexArrayElementBuffer(self->handle, ((pyglBuffer*)geo->indices)->object);
    return (PyObject*)self;

fail:
    Py_DECREF(self);
    return NULL;
}

void pyglQueue_Del(PyObject* self) {
    pyglQueue* queue = (pyglQueue*)self;
    if (pygl_Loaded && queue->handle)
        glDeleteVertexArrays(1, &queue->handle);
    queue->handle = 0;
    Py_CLEAR(queue->alias);
    Py_CLEAR(queue->geometry);
    Py_CLEAR(queue->format);
    Py_CLEAR(queue->command);
    Py_CLEAR(queue->instance);
    pygl_Free(self);
}

static PyObject* pyglQueue_Repr(PyObject* self) {
    pyglQueue* queue = (pyglQueue*)self;
    return PyUnicode_FromFormat("Queue(alias=%R, commands=%zd/%zd, instances=%zd/%zd)",
        queue->alias, queue->commands, queue->capacity, queue->instances, queue->room);
}

// One indirect command drawing a segment `instances` times; returns its first instance row.
PyObject* pyglQueue_Draw(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"segment", "instances", NULL};
    PyObject*  given[2];
    Py_ssize_t instances = 1;
    if (kwnames || nargs != 1) {
        if (jora_Arguments("draw", args, nargs, kwnames, keywords, 1, given) < 0 || (given[1] && jora_Ssize(given[1], &instances) < 0))
            return NULL;
    } else {
        given[0] = args[0];
    }
    PyObject* name = given[0];
    pyglQueue*   queue = (pyglQueue*)self;
    pyglSegment* part  = pyglGeometry_Segment(queue->geometry, name);
    if (!part) {
        if (!PyErr_Occurred())
            PyErr_Format(PyExc_RuntimeError, "missing segment %R in geometry!", name);
        return NULL;
    }
    Py_ssize_t count  = part->index_count ? part->index_count : part->vertex_count;
    Py_ssize_t vertex = part->vertex_base;
    Py_ssize_t index  = part->index_base;
    Py_DECREF(part);

    if (instances < 0) {
        PyErr_SetString(PyExc_ValueError, "instances is never negative");
        return NULL;
    }
    if (queue->commands >= queue->capacity) {
        PyErr_SetString(PyExc_OverflowError, "command buffer overflow");
        return NULL;
    }
    if (instances > queue->room - queue->instances) {
        PyErr_SetString(PyExc_OverflowError, "instance buffer overflow");
        return NULL;
    }

    Py_ssize_t first = queue->instances;
    uint8_t*   at    = queue->command->memory + queue->commands * queue->command->stride;
    if (queue->geometry->indices != Py_None) {
        pyglElementCommand command = {(GLuint)count, (GLuint)instances, (GLuint)index, (GLint)vertex, (GLuint)first};
        memcpy(at, &command, sizeof(command));
    } else {
        pyglArraysCommand command = {(GLuint)count, (GLuint)instances, (GLint)vertex, (GLuint)first};
        memcpy(at, &command, sizeof(command));
    }
    queue->commands  += 1;
    queue->instances += instances;
    return PyLong_FromSsize_t(first);
}

PyObject* pyglQueue_Execute(PyObject* self, PyObject* unused) {
    pyglQueue* queue = (pyglQueue*)self;
    if (pygl_RequireContext() < 0)
        return NULL;
    if (!queue->commands)
        Py_RETURN_NONE;
    if (queue->geometry->indices != Py_None)
        glMultiDrawElementsIndirect(queue->geometry->primitive, queue->geometry->type, NULL, (GLsizei)queue->commands, (GLsizei)queue->command->stride);
    else
        glMultiDrawArraysIndirect(queue->geometry->primitive, NULL, (GLsizei)queue->commands, (GLsizei)queue->command->stride);
    Py_RETURN_NONE;
}

static PyObject* pyglQueue_Reset(PyObject* self, PyObject* unused) {
    ((pyglQueue*)self)->commands  = 0;
    ((pyglQueue*)self)->instances = 0;
    Py_RETURN_NONE;
}

static PyObject* pyglQueue_Bind(pyglQueue* queue, PyObject* const* args, Py_ssize_t nargs, const char* name, bool attach) {
    Py_ssize_t point = 0;
    if (jora_Positional(name, nargs, 0, 1) < 0 || (nargs && jora_Ssize(args[0], &point) < 0))
        return NULL;
    if (pygl_RequireContext() < 0)
        return NULL;
    glBindVertexArray(attach ? queue->handle : 0);
    if (pyglBuffer_Bind(queue->command, -1, attach ? queue->command->object : 0) < 0)
        return NULL;
    if (queue->instance != Py_None) {
        pyglBuffer* instance = (pyglBuffer*)queue->instance;
        if (pyglBuffer_Bind(instance, point, attach ? instance->object : 0) < 0)
            return NULL;
    }
    Py_RETURN_NONE;
}

static PyObject* pyglQueue_Attach(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    return pyglQueue_Bind((pyglQueue*)self, args, nargs, "attach", true);
}

static PyObject* pyglQueue_Detach(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    return pyglQueue_Bind((pyglQueue*)self, args, nargs, "detach", false);
}

static PyMemberDef pyglQueue_Members[] = {
    {"alias",     Py_T_OBJECT_EX, offsetof(pyglQueue, alias),     Py_READONLY, NULL},
    {"geometry",  Py_T_OBJECT_EX, offsetof(pyglQueue, geometry),  Py_READONLY, NULL},
    {"format",    Py_T_OBJECT_EX, offsetof(pyglQueue, format),    Py_READONLY, NULL},
    {"command",   Py_T_OBJECT_EX, offsetof(pyglQueue, command),   Py_READONLY, NULL},
    {"instance",  Py_T_OBJECT_EX, offsetof(pyglQueue, instance),  Py_READONLY, NULL},
    {"capacity",  Py_T_PYSSIZET,  offsetof(pyglQueue, capacity),  Py_READONLY, NULL},
    {"room",      Py_T_PYSSIZET,  offsetof(pyglQueue, room),      Py_READONLY, NULL},
    {"commands",  Py_T_PYSSIZET,  offsetof(pyglQueue, commands),  Py_READONLY, NULL},
    {"instances", Py_T_PYSSIZET,  offsetof(pyglQueue, instances), Py_READONLY, NULL},
    {"handle",    Py_T_UINT,      offsetof(pyglQueue, handle),    Py_READONLY, NULL},
    {NULL},
};

static PyMethodDef pyglQueue_Methods[] = {
    {"draw",    (PyCFunction)(void (*)(void))pyglQueue_Draw, METH_FASTCALL | METH_KEYWORDS, "draw(segment, instances=1) -> first instance row"},
    {"execute", pyglQueue_Execute, METH_NOARGS,  "execute(): one multi-draw of every command"},
    {"reset",   pyglQueue_Reset,   METH_NOARGS,  "reset(): forget the commands and instances"},
    {"attach",  (PyCFunction)(void (*)(void))pyglQueue_Attach,  METH_FASTCALL, "attach(point=0): arrays, commands, instance SSBO at point"},
    {"detach",  (PyCFunction)(void (*)(void))pyglQueue_Detach,  METH_FASTCALL, "detach(point=0)"},
    {NULL},
};

static PyType_Slot pyglQueue_Slots[] = {
    {Py_tp_new,     pyglQueue_New},
    {Py_tp_dealloc, pyglQueue_Del},
    {Py_tp_repr,    pyglQueue_Repr},
    {Py_tp_members, pyglQueue_Members},
    {Py_tp_methods, pyglQueue_Methods},
    {Py_tp_doc,     "Queue(alias='', geometry=None, format=None, capacity=0, instances=0)"},
    {0, NULL},
};

static PyType_Spec pyglQueue_Spec = {
    .name      = "jora.gl.Queue",
    .basicsize = sizeof(pyglQueue),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pyglQueue_Slots,
};

int pyglQueue_Define(PyObject* module) {
    if (!pyglQueue_Type)
        pyglQueue_Type = (PyTypeObject*)PyType_FromSpec(&pyglQueue_Spec);
    if (!pyglQueue_Type)
        return -1;
    return PyModule_AddObjectRef(module, "Queue", (PyObject*)pyglQueue_Type);
}
