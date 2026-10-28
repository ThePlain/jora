#include <segment.h>

PyTypeObject* pyglSegment_Type = NULL;

PyObject* pyglSegment_Make(PyTypeObject* type, Py_ssize_t vertex_count, Py_ssize_t vertex_base, Py_ssize_t index_count, Py_ssize_t index_base) {
    allocfunc    alloc   = (allocfunc)PyType_GetSlot(type, Py_tp_alloc);
    pyglSegment* segment = (pyglSegment*)alloc(type, 0);
    if (!segment)
        return NULL;
    segment->vertex_count = vertex_count;
    segment->vertex_base  = vertex_base;
    segment->index_count  = index_count;
    segment->index_base   = index_base;
    return (PyObject*)segment;
}

static PyObject* pyglSegment_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"vertex_count", "vertex_base", "index_count", "index_base", NULL};
    Py_ssize_t vertex_count = 0, vertex_base = 0, index_count = 0, index_base = 0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "nnnn:Segment", keywords, &vertex_count, &vertex_base, &index_count, &index_base))
        return NULL;
    if (vertex_count < 0 || vertex_base < 0 || index_count < 0 || index_base < 0) {
        PyErr_SetString(PyExc_ValueError, "segment counts and bases are never negative");
        return NULL;
    }
    return pyglSegment_Make(type, vertex_count, vertex_base, index_count, index_base);
}

static PyObject* pyglSegment_Repr(PyObject* self) {
    pyglSegment* s = (pyglSegment*)self;
    return PyUnicode_FromFormat("Segment(vertex_count=%zd, vertex_base=%zd, index_count=%zd, index_base=%zd)",
        s->vertex_count, s->vertex_base, s->index_count, s->index_base);
}

static PyObject* pyglSegment_Compare(PyObject* self, PyObject* other, int op) {
    if ((op != Py_EQ && op != Py_NE) || !PyObject_TypeCheck(other, pyglSegment_Type))
        Py_RETURN_NOTIMPLEMENTED;
    pyglSegment* a    = (pyglSegment*)self;
    pyglSegment* b    = (pyglSegment*)other;
    int          same = a->vertex_count == b->vertex_count && a->vertex_base == b->vertex_base &&
                        a->index_count  == b->index_count  && a->index_base  == b->index_base;
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

// Unpacks like the four-tuple it replaces.
static Py_ssize_t pyglSegment_Length(PyObject* self) {
    return 4;
}

static PyObject* pyglSegment_Item(PyObject* self, Py_ssize_t index) {
    pyglSegment* s = (pyglSegment*)self;
    switch (index) {
        case 0: return PyLong_FromSsize_t(s->vertex_count);
        case 1: return PyLong_FromSsize_t(s->vertex_base);
        case 2: return PyLong_FromSsize_t(s->index_count);
        case 3: return PyLong_FromSsize_t(s->index_base);
    }
    PyErr_SetString(PyExc_IndexError, "segment index out of range");
    return NULL;
}

static PyMemberDef pyglSegment_Members[] = {
    {"vertex_count", Py_T_PYSSIZET, offsetof(pyglSegment, vertex_count), Py_READONLY, NULL},
    {"vertex_base",  Py_T_PYSSIZET, offsetof(pyglSegment, vertex_base),  Py_READONLY, NULL},
    {"index_count",  Py_T_PYSSIZET, offsetof(pyglSegment, index_count),  Py_READONLY, NULL},
    {"index_base",   Py_T_PYSSIZET, offsetof(pyglSegment, index_base),   Py_READONLY, NULL},
    {NULL},
};

static PyType_Slot pyglSegment_Slots[] = {
    {Py_tp_new,         pyglSegment_New},
    {Py_tp_dealloc,     pygl_Free},
    {Py_tp_repr,        pyglSegment_Repr},
    {Py_tp_richcompare, pyglSegment_Compare},
    {Py_tp_members,     pyglSegment_Members},
    {Py_sq_length,      pyglSegment_Length},
    {Py_sq_item,        pyglSegment_Item},
    {Py_tp_doc,         "Segment(vertex_count, vertex_base, index_count, index_base)"},
    {0, NULL},
};

static PyType_Spec pyglSegment_Spec = {
    .name      = "jora.gl.Segment",
    .basicsize = sizeof(pyglSegment),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pyglSegment_Slots,
};

int pyglSegment_Define(PyObject* module) {
    if (!pyglSegment_Type)
        pyglSegment_Type = (PyTypeObject*)PyType_FromSpec(&pyglSegment_Spec);
    if (!pyglSegment_Type)
        return -1;
    return PyModule_AddObjectRef(module, "Segment", (PyObject*)pyglSegment_Type);
}
