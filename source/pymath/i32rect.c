#include <i32rect.h>
#include <i32vec2.h>

PyTypeObject* pymathI32Rect_Type = NULL;

static int pymathI32Rect_InRange(int64_t value) {
    if (value < INT32_MIN || value > INT32_MAX) {
        PyErr_Format(PyExc_OverflowError, "%lld is out of the int32 range", (long long)value);
        return -1;
    }
    return 0;
}

PyObject* pymathI32Rect_Make(int64_t x, int64_t y, int64_t w, int64_t h) {
    if (pymathI32Rect_InRange(x) < 0 || pymathI32Rect_InRange(y) < 0 || pymathI32Rect_InRange(w) < 0 ||
        pymathI32Rect_InRange(h) < 0)
        return NULL;
    pymathI32Rect* self = (pymathI32Rect*)PyType_GenericAlloc(pymathI32Rect_Type, 0);
    if (!self)
        return NULL;
    self->v[0] = (int32_t)x;
    self->v[1] = (int32_t)y;
    self->v[2] = (int32_t)w;
    self->v[3] = (int32_t)h;
    return (PyObject*)self;
}

static void pymathI32Rect_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

// Ints, or anything with __index__; a float is a TypeError.
static PyObject* pymathI32Rect_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "w", "h", NULL};
    long long x = 0, y = 0, w = 0, h = 0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|LLLL:i32rect", keywords, &x, &y, &w, &h))
        return NULL;
    return pymathI32Rect_Make(x, y, w, h);
}

static PyObject* pymathI32Rect_Repr(PyObject* self) {
    const int32_t* v = ((pymathI32Rect*)self)->v;
    return PyUnicode_FromFormat("i32rect(%d, %d, %d, %d)", (int)v[0], (int)v[1], (int)v[2], (int)v[3]);
}

static Py_ssize_t pymathI32Rect_Length(PyObject* self) {
    return 4;
}

static PyObject* pymathI32Rect_Item(PyObject* self, Py_ssize_t index) {
    if (index < 0 || index >= 4) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyLong_FromLong(((pymathI32Rect*)self)->v[index]);
}

static int pymathI32Rect_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= 4) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    long long number = PyLong_AsLongLong(value);
    if ((number == -1 && PyErr_Occurred()) || pymathI32Rect_InRange(number) < 0)
        return -1;
    ((pymathI32Rect*)self)->v[index] = (int32_t)number;
    return 0;
}

static const Py_ssize_t pymathI32Rect_Shape[1] = {4};
static const Py_ssize_t pymathI32Rect_Stride   = sizeof(int32_t);

static int pymathI32Rect_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    view->obj        = Py_NewRef(self);
    view->buf        = ((pymathI32Rect*)self)->v;
    view->len        = sizeof(((pymathI32Rect*)self)->v);
    view->readonly   = 0;
    view->itemsize   = sizeof(int32_t);
    view->format     = (flags & PyBUF_FORMAT) ? "i" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)pymathI32Rect_Shape : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymathI32Rect_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

static void pymathI32Rect_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

static PyObject* pymathI32Rect_Compare(PyObject* self, PyObject* other, int op) {
    if ((op != Py_EQ && op != Py_NE) || !Py_IS_TYPE(other, pymathI32Rect_Type))
        Py_RETURN_NOTIMPLEMENTED;
    const int32_t* a = ((pymathI32Rect*)self)->v;
    const int32_t* b = ((pymathI32Rect*)other)->v;
    bool same = a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

static PyObject* pymathI32Rect_Copy(PyObject* self, PyObject* unused) {
    const int32_t* v = ((pymathI32Rect*)self)->v;
    return pymathI32Rect_Make(v[0], v[1], v[2], v[3]);
}

// xy: the corner, wh: the size, each as an i32vec2 (closure: the first component).
static PyObject* pymathI32Rect_GetPair(PyObject* self, void* closure) {
    const int32_t* r = ((pymathI32Rect*)self)->v + (intptr_t)closure;
    return pymathI32Vec2_Make(r[0], r[1]);
}

// An i32vec2, or a sequence of two ints.
static int pymathI32Rect_SetPair(PyObject* self, PyObject* value, void* closure) {
    int32_t* r = ((pymathI32Rect*)self)->v + (intptr_t)closure;
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "cannot delete");
        return -1;
    }
    if (Py_IS_TYPE(value, pymathI32Vec2_Type)) {
        const int32_t* v = ((pymathI32Vec2*)value)->v;
        r[0] = v[0];
        r[1] = v[1];
        return 0;
    }
    if (PyUnicode_Check(value) || !PySequence_Check(value) || PySequence_Size(value) != 2) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "expected 2 ints");
        return -1;
    }
    long long pair[2];
    for (Py_ssize_t i = 0; i < 2; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        pair[i] = PyLong_AsLongLong(item);
        Py_DECREF(item);
        if ((pair[i] == -1 && PyErr_Occurred()) || pymathI32Rect_InRange(pair[i]) < 0)
            return -1;
    }
    r[0] = (int32_t)pair[0];
    r[1] = (int32_t)pair[1];
    return 0;
}

static PyMemberDef pymathI32Rect_Members[] = {
    {"x", Py_T_INT, offsetof(pymathI32Rect, v[0]), 0, NULL},
    {"y", Py_T_INT, offsetof(pymathI32Rect, v[1]), 0, NULL},
    {"w", Py_T_INT, offsetof(pymathI32Rect, v[2]), 0, NULL},
    {"h", Py_T_INT, offsetof(pymathI32Rect, v[3]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathI32Rect_GetSet[] = {
    {"xy", pymathI32Rect_GetPair, pymathI32Rect_SetPair, "the corner (x, y)", (void*)0},
    {"wh", pymathI32Rect_GetPair, pymathI32Rect_SetPair, "the size (w, h)",   (void*)2},
    {NULL},
};

// (type, components): copy, deepcopy and pickle make it again from its components.
static PyObject* pymathI32Rect_Reduce(PyObject* self, PyObject* unused) {
    const int32_t* v = ((pymathI32Rect*)self)->v;
    return Py_BuildValue("O(iiii)", (PyObject*)Py_TYPE(self), (int)v[0], (int)v[1], (int)v[2], (int)v[3]);
}

static PyMethodDef pymathI32Rect_Methods[] = {
    {"__reduce__", pymathI32Rect_Reduce, METH_NOARGS, "(type, components): for copy and pickle"},
    {"copy", pymathI32Rect_Copy, METH_NOARGS, "copy()"},
    {NULL},
};

static PyType_Slot pymathI32Rect_Slots[] = {
    {Py_tp_new,           pymathI32Rect_New},
    {Py_tp_repr,          pymathI32Rect_Repr},
    {Py_tp_dealloc,       pymathI32Rect_Free},
    {Py_tp_richcompare,   pymathI32Rect_Compare},
    {Py_tp_members,       pymathI32Rect_Members},
    {Py_tp_getset,        pymathI32Rect_GetSet},
    {Py_tp_methods,       pymathI32Rect_Methods},
    {Py_sq_length,        pymathI32Rect_Length},
    {Py_sq_item,          pymathI32Rect_Item},
    {Py_sq_ass_item,      pymathI32Rect_AssignItem},
    {Py_bf_getbuffer,     pymathI32Rect_GetBuffer},
    {Py_bf_releasebuffer, pymathI32Rect_ReleaseBuffer},
    {Py_tp_doc,           "i32rect(x=0, y=0, w=0, h=0)"},
    {0, NULL},
};

static PyType_Spec pymathI32Rect_Spec = {
    .name      = "jora.math.i32rect",
    .basicsize = sizeof(pymathI32Rect),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathI32Rect_Slots,
};

int pymathI32Rect_Define(PyObject* module) {
    if (!pymathI32Rect_Type)
        pymathI32Rect_Type = (PyTypeObject*)PyType_FromSpec(&pymathI32Rect_Spec);
    if (!pymathI32Rect_Type)
        return -1;
    return PyModule_AddObjectRef(module, "i32rect", (PyObject*)pymathI32Rect_Type);
}
