#include <geometry.h>

PyTypeObject* pyglGeometry_Type = NULL;

static Py_ssize_t pyglGeometry_IndexSize(GLenum type) {
    switch (type) {
        case GL_UNSIGNED_BYTE:  return 1;
        case GL_UNSIGNED_SHORT: return 2;
        case GL_UNSIGNED_INT:   return 4;
    }
    return 0;
}

static bool pyglGeometry_Known(GLenum primitive) {
    switch (primitive) {
        case GL_POINTS:
        case GL_LINE_STRIP:
        case GL_LINE_LOOP:
        case GL_LINES:
        case GL_TRIANGLE_STRIP:
        case GL_TRIANGLE_FAN:
        case GL_TRIANGLES:
        case GL_LINES_ADJACENCY:
        case GL_LINE_STRIP_ADJACENCY:
        case GL_TRIANGLES_ADJACENCY:
        case GL_TRIANGLE_STRIP_ADJACENCY:
        case GL_PATCHES:
            return true;
    }
    return false;
}

PyObject* pyglGeometry_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"alias", "vertices", "indices", "primitive", "type", NULL};
    PyObject* alias     = NULL;
    PyObject* vertices  = NULL;
    PyObject* indices   = Py_None;
    int       primitive = GL_TRIANGLES;
    int       itype     = GL_UNSIGNED_INT;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|OOOii:Geometry", keywords, &alias, &vertices, &indices, &primitive, &itype))
        return NULL;
    if (!vertices || !PyObject_TypeCheck(vertices, pyglBuffer_Type)) {
        PyErr_SetString(PyExc_ValueError, "vertex buffer must be specified");
        return NULL;
    }
    if (indices != Py_None && !PyObject_TypeCheck(indices, pyglBuffer_Type)) {
        PyErr_SetString(PyExc_TypeError, "indices must be a Buffer or None");
        return NULL;
    }
    if (!pyglGeometry_Known((GLenum)primitive)) {
        PyErr_Format(PyExc_ValueError, "invalid primitive 0x%X", primitive);
        return NULL;
    }
    if (!pyglGeometry_IndexSize((GLenum)itype)) {
        PyErr_Format(PyExc_ValueError, "invalid index type 0x%X", itype);
        return NULL;
    }
    if (indices != Py_None && ((pyglBuffer*)indices)->stride != pyglGeometry_IndexSize((GLenum)itype)) {
        PyErr_Format(PyExc_ValueError, "index records of %zd bytes do not match index type 0x%X", ((pyglBuffer*)indices)->stride, itype);
        return NULL;
    }

    allocfunc     alloc = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    pyglGeometry* self  = (pyglGeometry*)alloc(type, 0);
    if (!self)
        return NULL;
    self->vertices      = (pyglBuffer*)Py_NewRef(vertices);
    self->indices       = Py_NewRef(indices);
    self->primitive     = (GLenum)primitive;
    self->type          = (GLenum)itype;
    self->vertices_size = self->vertices->capacity;
    self->indices_size  = indices != Py_None ? ((pyglBuffer*)indices)->capacity : 0;
    if (!(self->alias = pygl_Alias(alias, self)) || !(self->segments = PyDict_New())) {
        Py_DECREF(self);
        return NULL;
    }
    return (PyObject*)self;
}

void pyglGeometry_Del(PyObject* self) {
    pyglGeometry* geometry = (pyglGeometry*)self;
    Py_CLEAR(geometry->alias);
    Py_CLEAR(geometry->vertices);
    Py_CLEAR(geometry->indices);
    Py_CLEAR(geometry->segments);
    pygl_Free(self);
}

static PyObject* pyglGeometry_Repr(PyObject* self) {
    return PyUnicode_FromFormat("Geometry(alias=%R)", ((pyglGeometry*)self)->alias);
}

// A new reference to the named Segment, NULL with no error when there is none.
pyglSegment* pyglGeometry_Segment(pyglGeometry* self, PyObject* name) {
    PyObject* item = pygl_DictGet(self->segments, name);
    if (item && !PyObject_TypeCheck(item, pyglSegment_Type)) {
        PyErr_Format(PyExc_TypeError, "segment %R of %R is not a Segment", name, self->alias);
        Py_CLEAR(item);
    }
    return (pyglSegment*)item;
}

static PyObject* pyglGeometry_HasSegment(PyObject* self, PyObject* name) {
    int found = PyDict_Contains(((pyglGeometry*)self)->segments, name);
    return found < 0 ? NULL : PyBool_FromLong(found);
}

static PyObject* pyglGeometry_GetSegment(PyObject* self, PyObject* name) {
    PyObject* item = (PyObject*)pyglGeometry_Segment((pyglGeometry*)self, name);
    if (!item && !PyErr_Occurred())
        Py_RETURN_NONE;
    return item;
}

static int pyglGeometry_Measure(PyObject* data, Py_ssize_t stride, const char* what, Py_ssize_t* count) {
    *count = 0;
    if (data == Py_None)
        return 0;
    Py_buffer view;
    if (PyObject_GetBuffer(data, &view, PyBUF_SIMPLE) < 0)
        return -1;
    Py_ssize_t length = view.len;
    PyBuffer_Release(&view);
    if (length % stride) {
        PyErr_Format(PyExc_ValueError, "inconsistent %s data stride, misaligned %zd bytes", what, length % stride);
        return -1;
    }
    *count = length / stride;
    return 0;
}

// Lays a new segment after the used part of the buffers, or rewrites an existing one in place
// (then it must fit in what the segment has, and nothing more is counted as used).
PyObject* pyglGeometry_AddSegment(PyObject* self, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames) {
    static const char* const keywords[] = {"name", "vertices", "indices", NULL};
    PyObject* given[3];
    if (jora_Arguments("add_segment", args, nargs, kwnames, keywords, 1, given) < 0)
        return NULL;
    PyObject* name     = given[0];
    PyObject* vertices = given[1] ? given[1] : Py_None;
    PyObject* indices  = given[2] ? given[2] : Py_None;
    if (!PyUnicode_Check(name)) {
        PyErr_SetString(PyExc_TypeError, "add_segment() argument 1 must be str");
        return NULL;
    }
    if (pygl_RequireContext() < 0)
        return NULL;
    pyglGeometry* geometry = (pyglGeometry*)self;
    pyglBuffer*   ibuffer  = geometry->indices != Py_None ? (pyglBuffer*)geometry->indices : NULL;
    if (!ibuffer)
        indices = Py_None;

    pyglSegment* segment = pyglGeometry_Segment(geometry, name);
    if (!segment && PyErr_Occurred())
        return NULL;

    Py_ssize_t vertex_count = 0, index_count = 0;
    if (pyglGeometry_Measure(vertices, geometry->vertices->stride, "vertex", &vertex_count) < 0 ||
        (ibuffer && pyglGeometry_Measure(indices, ibuffer->stride, "index", &index_count) < 0)) {
        Py_XDECREF((PyObject*)segment);
        return NULL;
    }
    Py_ssize_t vertex_base  = segment ? segment->vertex_base  : geometry->vertices_used;
    Py_ssize_t vertex_space = segment ? segment->vertex_count : geometry->vertices_size - geometry->vertices_used;
    Py_ssize_t index_base   = segment ? segment->index_base   : geometry->indices_used;
    Py_ssize_t index_space  = segment ? segment->index_count  : geometry->indices_size - geometry->indices_used;
    bool       existing     = segment != NULL;
    Py_XDECREF((PyObject*)segment);

    if (vertex_count > vertex_space) {
        PyErr_Format(PyExc_OverflowError, "vertex buffer overflow, expected %zd received %zd", vertex_space, vertex_count);
        return NULL;
    }
    if (index_count > index_space) {
        PyErr_Format(PyExc_OverflowError, "index buffer overflow, expected %zd received %zd", index_space, index_count);
        return NULL;
    }

    if (vertices != Py_None && pyglBuffer_Write(geometry->vertices, vertex_base * geometry->vertices->stride, vertices) < 0)
        return NULL;
    if (indices != Py_None && pyglBuffer_Write(ibuffer, index_base * ibuffer->stride, indices) < 0)
        return NULL;

    if (!existing) {
        PyObject* made = pyglSegment_Make(pyglSegment_Type, vertex_count, vertex_base, index_count, index_base);
        if (!made || PyDict_SetItem(geometry->segments, name, made) < 0) {
            Py_XDECREF(made);
            return NULL;
        }
        Py_DECREF(made);
        geometry->vertices_used += vertex_count;
        geometry->indices_used  += index_count;
    }
    Py_RETURN_NONE;
}

static PyMemberDef pyglGeometry_Members[] = {
    {"alias",         Py_T_OBJECT_EX, offsetof(pyglGeometry, alias),         Py_READONLY, NULL},
    {"vertices",      Py_T_OBJECT_EX, offsetof(pyglGeometry, vertices),      Py_READONLY, NULL},
    {"indices",       Py_T_OBJECT_EX, offsetof(pyglGeometry, indices),       Py_READONLY, NULL},
    {"primitive",     Py_T_UINT,      offsetof(pyglGeometry, primitive),     Py_READONLY, NULL},
    {"type",          Py_T_UINT,      offsetof(pyglGeometry, type),          Py_READONLY, NULL},
    {"segments",      Py_T_OBJECT_EX, offsetof(pyglGeometry, segments),      Py_READONLY, NULL},
    {"vertices_size", Py_T_PYSSIZET,  offsetof(pyglGeometry, vertices_size), Py_READONLY, NULL},
    {"vertices_used", Py_T_PYSSIZET,  offsetof(pyglGeometry, vertices_used), Py_READONLY, NULL},
    {"indices_size",  Py_T_PYSSIZET,  offsetof(pyglGeometry, indices_size),  Py_READONLY, NULL},
    {"indices_used",  Py_T_PYSSIZET,  offsetof(pyglGeometry, indices_used),  Py_READONLY, NULL},
    {NULL},
};

static PyMethodDef pyglGeometry_Methods[] = {
    {"has_segment", pyglGeometry_HasSegment, METH_O, "has_segment(name)"},
    {"get_segment", pyglGeometry_GetSegment, METH_O, "get_segment(name) -> Segment | None"},
    {"add_segment", (PyCFunction)(void (*)(void))pyglGeometry_AddSegment, METH_FASTCALL | METH_KEYWORDS,
        "add_segment(name, vertices=None, indices=None): bytes-like data, whole records"},
    {NULL},
};

static PyType_Slot pyglGeometry_Slots[] = {
    {Py_tp_new,     pyglGeometry_New},
    {Py_tp_dealloc, pyglGeometry_Del},
    {Py_tp_repr,    pyglGeometry_Repr},
    {Py_tp_members, pyglGeometry_Members},
    {Py_tp_methods, pyglGeometry_Methods},
    {Py_tp_doc,     "Geometry(alias='', vertices=None, indices=None, primitive=TRIANGLES, type=UINT)"},
    {0, NULL},
};

static PyType_Spec pyglGeometry_Spec = {
    .name      = "jora.gl.Geometry",
    .basicsize = sizeof(pyglGeometry),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pyglGeometry_Slots,
};

static const pyglConstant pyglGeometry_Constants[] = {
    {"UBYTE",                    GL_UNSIGNED_BYTE},
    {"USHORT",                   GL_UNSIGNED_SHORT},
    {"UINT",                     GL_UNSIGNED_INT},
    {"POINTS",                   GL_POINTS},
    {"LINE_STRIP",               GL_LINE_STRIP},
    {"LINE_LOOP",                GL_LINE_LOOP},
    {"LINES",                    GL_LINES},
    {"TRIANGLE_STRIP",           GL_TRIANGLE_STRIP},
    {"TRIANGLE_FAN",             GL_TRIANGLE_FAN},
    {"TRIANGLES",                GL_TRIANGLES},
    {"LINES_ADJACENCY",          GL_LINES_ADJACENCY},
    {"LINE_STRIP_ADJACENCY",     GL_LINE_STRIP_ADJACENCY},
    {"TRIANGLES_ADJACENCY",      GL_TRIANGLES_ADJACENCY},
    {"TRIANGLE_STRIP_ADJACENCY", GL_TRIANGLE_STRIP_ADJACENCY},
    {"PATCHES",                  GL_PATCHES},
    {NULL},
};

int pyglGeometry_Define(PyObject* module) {
    if (!pyglGeometry_Type) {
        pyglGeometry_Type = (PyTypeObject*)PyType_FromSpec(&pyglGeometry_Spec);
        if (!pyglGeometry_Type ||
            pygl_SetConstants((PyObject*)pyglGeometry_Type, pyglGeometry_Constants) < 0 ||
            PyObject_SetAttrString((PyObject*)pyglGeometry_Type, "Segment", (PyObject*)pyglSegment_Type) < 0)
            return -1;
    }
    return PyModule_AddObjectRef(module, "Geometry", (PyObject*)pyglGeometry_Type);
}
