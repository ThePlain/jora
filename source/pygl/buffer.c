#include <row.h>

PyTypeObject* pyglBuffer_Type = NULL;

#define PYGL_CLIENT_STORAGE GL_CLIENT_STORAGE_BIT

static const GLbitfield pyglBuffer_StorageBits =
    GL_MAP_READ_BIT | GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT |
    GL_DYNAMIC_STORAGE_BIT | PYGL_CLIENT_STORAGE;

static const GLbitfield pyglBuffer_MappingBits =
    GL_MAP_READ_BIT | GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT |
    GL_MAP_INVALIDATE_RANGE_BIT | GL_MAP_INVALIDATE_BUFFER_BIT | GL_MAP_FLUSH_EXPLICIT_BIT | GL_MAP_UNSYNCHRONIZED_BIT;

static bool pyglBuffer_Indexed(GLenum target) {
    switch (target) {
        case GL_ATOMIC_COUNTER_BUFFER:
        case GL_SHADER_STORAGE_BUFFER:
        case GL_TRANSFORM_FEEDBACK_BUFFER:
        case GL_UNIFORM_BUFFER:
            return true;
    }
    return false;
}

static bool pyglBuffer_Known(GLenum target) {
    switch (target) {
        case GL_ARRAY_BUFFER:
        case GL_ATOMIC_COUNTER_BUFFER:
        case GL_COPY_READ_BUFFER:
        case GL_COPY_WRITE_BUFFER:
        case GL_DISPATCH_INDIRECT_BUFFER:
        case GL_DRAW_INDIRECT_BUFFER:
        case GL_ELEMENT_ARRAY_BUFFER:
        case GL_PIXEL_PACK_BUFFER:
        case GL_PIXEL_UNPACK_BUFFER:
        case GL_QUERY_BUFFER:
        case GL_SHADER_STORAGE_BUFFER:
        case GL_TEXTURE_BUFFER:
        case GL_TRANSFORM_FEEDBACK_BUFFER:
        case GL_UNIFORM_BUFFER:
            return true;
    }
    return false;
}

// Lays the format out: a tuple of Attributes, the name -> index map, the offsets and the stride.
static int pyglBuffer_Layout(pyglBuffer* self, PyObject* format) {
    self->format = PySequence_Tuple(format);
    if (!self->format)
        return -1;
    Py_ssize_t count = PyTuple_Size(self->format);
    if (count <= 0) {
        PyErr_SetString(PyExc_ValueError, "format must be specified");
        return -1;
    }
    self->fields  = PyDict_New();
    self->offsets = PyMem_Calloc((size_t)count, sizeof(Py_ssize_t));
    if (!self->fields || !self->offsets) {
        PyErr_NoMemory();
        return -1;
    }
    Py_ssize_t offset = 0;
    for (Py_ssize_t i = 0; i < count; ++i) {
        PyObject* item = PyTuple_GetItem(self->format, i);
        if (!PyObject_TypeCheck(item, pyglAttribute_Type)) {
            PyErr_SetString(PyExc_TypeError, "format must hold Attributes");
            return -1;
        }
        pyglAttribute* attr  = (pyglAttribute*)item;
        PyObject*      index = PyLong_FromSsize_t(i);
        if (!index)
            return -1;
        int result = PyDict_SetItem(self->fields, attr->name, index);
        Py_DECREF(index);
        if (result < 0)
            return -1;
        self->offsets[i] = offset;
        offset += pyglAttribute_Stride(attr);
    }
    self->stride = offset;
    return 0;
}

PyObject* pyglBuffer_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"alias", "target", "format", "flags", "capacity", "mapped", NULL};
    PyObject*  alias    = NULL;
    int        target   = GL_ARRAY_BUFFER;
    PyObject*  format   = NULL;
    long long  flags    = GL_MAP_WRITE_BIT;
    Py_ssize_t capacity = 0;
    int        mapped   = 0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|OiOLnp:Buffer", keywords, &alias, &target, &format, &flags, &capacity, &mapped))
        return NULL;
    if (pygl_RequireContext() < 0)
        return NULL;
    if (!pyglBuffer_Known((GLenum)target)) {
        PyErr_Format(PyExc_ValueError, "invalid buffer target 0x%X", target);
        return NULL;
    }
    if (flags < 0 || (flags & ~(long long)(pyglBuffer_StorageBits | pyglBuffer_MappingBits))) {
        PyErr_Format(PyExc_ValueError, "invalid buffer flags 0x%llX", flags);
        return NULL;
    }
    if (capacity <= 0) {
        PyErr_SetString(PyExc_ValueError, "capacity must be greater than zero");
        return NULL;
    }
    if (!format || format == Py_None) {
        PyErr_SetString(PyExc_ValueError, "format must be specified");
        return NULL;
    }

    allocfunc   alloc = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    pyglBuffer* self  = (pyglBuffer*)alloc(type, 0);
    if (!self)
        return NULL;
    self->target   = (GLenum)target;
    self->flags    = (GLbitfield)flags;
    self->capacity = capacity;
    self->mapped   = mapped != 0;
    if (!(self->alias = pygl_Alias(alias, self)) || pyglBuffer_Layout(self, format) < 0)
        goto fail;
    if (self->stride > PY_SSIZE_T_MAX / capacity) {
        PyErr_SetString(PyExc_OverflowError, "buffer too large");
        goto fail;
    }
    self->length = self->stride * capacity;

    glCreateBuffers(1, &self->object);
    if (!self->object) {
        PyErr_SetString(PyExc_RuntimeError, "unable to create GPU buffer");
        goto fail;
    }
    glNamedBufferStorage(self->object, self->length, NULL, self->flags & pyglBuffer_StorageBits);
    pygl_Label(GL_BUFFER, self->object, "BUFFER:", self->alias);

    if (self->mapped) {
        self->memory = glMapNamedBufferRange(self->object, 0, self->length, self->flags & pyglBuffer_MappingBits);
        if (!self->memory) {
            PyErr_Format(PyExc_RuntimeError, "unable to map buffer %R (GL error 0x%X)", self->alias, glGetError());
            goto fail;
        }
    }
    return (PyObject*)self;

fail:
    Py_DECREF(self);
    return NULL;
}

void pyglBuffer_Del(PyObject* self) {
    pyglBuffer* buffer = (pyglBuffer*)self;
    if (pygl_Loaded && buffer->object) {
        if (buffer->memory && !(buffer->flags & GL_MAP_PERSISTENT_BIT))
            glUnmapNamedBuffer(buffer->object);
        glDeleteBuffers(1, &buffer->object);
    }
    buffer->memory = NULL;
    buffer->object = 0;
    PyMem_Free(buffer->offsets);
    Py_CLEAR(buffer->alias);
    Py_CLEAR(buffer->format);
    Py_CLEAR(buffer->fields);
    pygl_Free(self);
}

static PyObject* pyglBuffer_Repr(PyObject* self) {
    pyglBuffer* buffer = (pyglBuffer*)self;
    return PyUnicode_FromFormat("Buffer(object=%u, alias=%R, capacity=%zd, stride=%zd)",
        buffer->object, buffer->alias, buffer->capacity, buffer->stride);
}

int pyglBuffer_Write(pyglBuffer* self, Py_ssize_t offset, PyObject* data) {
    Py_buffer view;
    if (PyObject_GetBuffer(data, &view, PyBUF_SIMPLE) < 0)
        return -1;
    int result = -1;
    if (offset < 0 || view.len > self->length - offset) {
        PyErr_Format(PyExc_ValueError, "%zd bytes at %zd overflow buffer %R of %zd bytes", view.len, offset, self->alias, self->length);
    } else if (!(self->flags & GL_DYNAMIC_STORAGE_BIT)) {
        PyErr_Format(PyExc_RuntimeError, "buffer %R has no DYNAMIC storage", self->alias);
    } else {
        if (view.len) {
            Py_BEGIN_ALLOW_THREADS                          // the view holds the data
            glNamedBufferSubData(self->object, offset, view.len, view.buf);
            Py_END_ALLOW_THREADS
        }
        result = 0;
    }
    PyBuffer_Release(&view);
    return result;
}

PyObject* pyglBuffer_Update(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    Py_ssize_t offset = 0;
    if (jora_Positional("update", nargs, 2, 2) < 0 || jora_Ssize(args[0], &offset) < 0)
        return NULL;
    if (pygl_RequireContext() < 0 || pyglBuffer_Write((pyglBuffer*)self, offset, args[1]) < 0)
        return NULL;
    Py_RETURN_NONE;
}

int pyglBuffer_Bind(pyglBuffer* self, Py_ssize_t point, GLuint object) {
    if (pyglBuffer_Indexed(self->target)) {
        if (point < 0) {
            PyErr_Format(PyExc_ValueError, "buffer %R binds at a point", self->alias);
            return -1;
        }
        glBindBufferBase(self->target, (GLuint)point, object);
    } else {
        if (point != -1) {
            PyErr_Format(PyExc_ValueError, "buffer %R has no binding points", self->alias);
            return -1;
        }
        glBindBuffer(self->target, object);
    }
    return 0;
}

PyObject* pyglBuffer_Attach(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    Py_ssize_t point = -1;
    if (jora_Positional("attach", nargs, 0, 1) < 0 || (nargs && jora_Ssize(args[0], &point) < 0))
        return NULL;
    if (pygl_RequireContext() < 0 || pyglBuffer_Bind((pyglBuffer*)self, point, ((pyglBuffer*)self)->object) < 0)
        return NULL;
    Py_RETURN_NONE;
}

PyObject* pyglBuffer_Detach(PyObject* self, PyObject* const* args, Py_ssize_t nargs) {
    Py_ssize_t point = -1;
    if (jora_Positional("detach", nargs, 0, 1) < 0 || (nargs && jora_Ssize(args[0], &point) < 0))
        return NULL;
    if (pygl_RequireContext() < 0 || pyglBuffer_Bind((pyglBuffer*)self, point, 0) < 0)
        return NULL;
    Py_RETURN_NONE;
}

static PyObject* pyglBuffer_Offset(PyObject* self, PyObject* name) {
    pyglBuffer* buffer = (pyglBuffer*)self;
    PyObject*   index  = pygl_DictGet(buffer->fields, name);
    if (!index) {
        if (!PyErr_Occurred())
            PyErr_SetObject(PyExc_KeyError, name);
        return NULL;
    }
    Py_ssize_t i = PyLong_AsSsize_t(index);
    Py_DECREF(index);
    return PyLong_FromSsize_t(buffer->offsets[i]);
}

static int pyglBuffer_RequireMemory(pyglBuffer* self) {
    if (!self->memory) {
        PyErr_Format(PyExc_RuntimeError, "buffer %R is not mapped", self->alias);
        return -1;
    }
    if (!(self->flags & GL_MAP_PERSISTENT_BIT)) {
        PyErr_Format(PyExc_RuntimeError, "buffer %R is not persistent", self->alias);
        return -1;
    }
    return 0;
}

static Py_ssize_t pyglBuffer_Length(PyObject* self) {
    return ((pyglBuffer*)self)->capacity;
}

static PyObject* pyglBuffer_Item(PyObject* self, Py_ssize_t index) {
    pyglBuffer* buffer = (pyglBuffer*)self;
    if (pyglBuffer_RequireMemory(buffer) < 0)
        return NULL;
    if (index < 0 || index >= buffer->capacity) {
        PyErr_SetString(PyExc_IndexError, "record index out of range");
        return NULL;
    }
    allocfunc alloc = (allocfunc)PyType_GetSlot(pyglRow_Type, Py_tp_alloc);
    pyglRow*  row   = (pyglRow*)alloc(pyglRow_Type, 0);
    if (!row)
        return NULL;
    row->buffer = (pyglBuffer*)Py_NewRef(self);
    row->index  = index;
    return (PyObject*)row;
}

// buffer[i] = bytes-like of one record (another Row included).
static int pyglBuffer_SetItem(PyObject* self, Py_ssize_t index, PyObject* value) {
    pyglBuffer* buffer = (pyglBuffer*)self;
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "records cannot be deleted");
        return -1;
    }
    if (pyglBuffer_RequireMemory(buffer) < 0)
        return -1;
    if (index < 0 || index >= buffer->capacity) {
        PyErr_SetString(PyExc_IndexError, "record index out of range");
        return -1;
    }
    Py_buffer view;
    if (PyObject_GetBuffer(value, &view, PyBUF_SIMPLE) < 0)
        return -1;
    int result = -1;
    if (view.len != buffer->stride)
        PyErr_Format(PyExc_ValueError, "a record takes %zd bytes, got %zd", buffer->stride, view.len);
    else {
        memmove(buffer->memory + index * buffer->stride, view.buf, (size_t)view.len);
        result = 0;
    }
    PyBuffer_Release(&view);
    return result;
}

static int pyglBuffer_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    pyglBuffer* buffer = (pyglBuffer*)self;
    if (!buffer->memory) {
        PyErr_Format(PyExc_BufferError, "buffer %R is not mapped", buffer->alias);
        view->obj = NULL;
        return -1;
    }
    return PyBuffer_FillInfo(view, self, buffer->memory, buffer->length, !(buffer->flags & GL_MAP_WRITE_BIT), flags);
}

static void pyglBuffer_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

static PyMemberDef pyglBuffer_Members[] = {
    {"alias",    Py_T_OBJECT_EX, offsetof(pyglBuffer, alias),    Py_READONLY, NULL},
    {"format",   Py_T_OBJECT_EX, offsetof(pyglBuffer, format),   Py_READONLY, NULL},
    {"target",   Py_T_UINT,      offsetof(pyglBuffer, target),   Py_READONLY, NULL},
    {"flags",    Py_T_UINT,      offsetof(pyglBuffer, flags),    Py_READONLY, NULL},
    {"capacity", Py_T_PYSSIZET,  offsetof(pyglBuffer, capacity), Py_READONLY, NULL},
    {"stride",   Py_T_PYSSIZET,  offsetof(pyglBuffer, stride),   Py_READONLY, NULL},
    {"length",   Py_T_PYSSIZET,  offsetof(pyglBuffer, length),   Py_READONLY, NULL},
    {"object",   Py_T_UINT,      offsetof(pyglBuffer, object),   Py_READONLY, NULL},
    {"mapped",   Py_T_BOOL,      offsetof(pyglBuffer, mapped),   Py_READONLY, NULL},
    {NULL},
};

static PyMethodDef pyglBuffer_Methods[] = {
    {"update", (PyCFunction)(void (*)(void))pyglBuffer_Update, METH_FASTCALL, "update(offset, data): upload bytes-like data (DYNAMIC storage)"},
    {"attach", (PyCFunction)(void (*)(void))pyglBuffer_Attach, METH_FASTCALL, "attach(point=-1)"},
    {"detach", (PyCFunction)(void (*)(void))pyglBuffer_Detach, METH_FASTCALL, "detach(point=-1)"},
    {"offset", pyglBuffer_Offset, METH_O,       "offset(name): byte offset of a field in a record"},
    {NULL},
};

static PyType_Slot pyglBuffer_Slots[] = {
    {Py_tp_new,            pyglBuffer_New},
    {Py_tp_dealloc,        pyglBuffer_Del},
    {Py_tp_repr,           pyglBuffer_Repr},
    {Py_tp_members,        pyglBuffer_Members},
    {Py_tp_methods,        pyglBuffer_Methods},
    {Py_sq_length,         pyglBuffer_Length},
    {Py_sq_item,           pyglBuffer_Item},
    {Py_sq_ass_item,       pyglBuffer_SetItem},
    {Py_bf_getbuffer,      pyglBuffer_GetBuffer},
    {Py_bf_releasebuffer,  pyglBuffer_ReleaseBuffer},
    {Py_tp_doc,            "Buffer(alias='', target=ARRAY, format=None, flags=WRITE, capacity=0, mapped=False)"},
    {0, NULL},
};

static PyType_Spec pyglBuffer_Spec = {
    .name      = "jora.gl.Buffer",
    .basicsize = sizeof(pyglBuffer),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pyglBuffer_Slots,
};

static const pyglConstant pyglBuffer_Constants[] = {
    {"READ",               GL_MAP_READ_BIT},
    {"WRITE",              GL_MAP_WRITE_BIT},
    {"PERSISTENT",         GL_MAP_PERSISTENT_BIT},
    {"COHERENT",           GL_MAP_COHERENT_BIT},
    {"INVALIDATE_RANGE",   GL_MAP_INVALIDATE_RANGE_BIT},
    {"INVALIDATE_BUFFER",  GL_MAP_INVALIDATE_BUFFER_BIT},
    {"FLUSH_EXPLICIT",     GL_MAP_FLUSH_EXPLICIT_BIT},
    {"UNSYNCHRONIZED",     GL_MAP_UNSYNCHRONIZED_BIT},
    {"DYNAMIC",            GL_DYNAMIC_STORAGE_BIT},
    {"CLIENT",             PYGL_CLIENT_STORAGE},
    {"ARRAY",              GL_ARRAY_BUFFER},
    {"ATOMIC_COUNTER",     GL_ATOMIC_COUNTER_BUFFER},
    {"COPY_READ",          GL_COPY_READ_BUFFER},
    {"COPY_WRITE",         GL_COPY_WRITE_BUFFER},
    {"DISPATCH_INDIRECT",  GL_DISPATCH_INDIRECT_BUFFER},
    {"DRAW_INDIRECT",      GL_DRAW_INDIRECT_BUFFER},
    {"ELEMENT_ARRAY",      GL_ELEMENT_ARRAY_BUFFER},
    {"PIXEL_PACK",         GL_PIXEL_PACK_BUFFER},
    {"PIXEL_UNPACK",       GL_PIXEL_UNPACK_BUFFER},
    {"QUERY",              GL_QUERY_BUFFER},
    {"SHADER_STORAGE",     GL_SHADER_STORAGE_BUFFER},
    {"TEXTURE",            GL_TEXTURE_BUFFER},
    {"TRANSFORM_FEEDBACK", GL_TRANSFORM_FEEDBACK_BUFFER},
    {"UNIFORM",            GL_UNIFORM_BUFFER},
    {NULL},
};

int pyglBuffer_Define(PyObject* module) {
    if (!pyglBuffer_Type) {
        pyglBuffer_Type = (PyTypeObject*)PyType_FromSpec(&pyglBuffer_Spec);
        if (!pyglBuffer_Type || pygl_SetConstants((PyObject*)pyglBuffer_Type, pyglBuffer_Constants) < 0)
            return -1;
    }
    return PyModule_AddObjectRef(module, "Buffer", (PyObject*)pyglBuffer_Type);
}
