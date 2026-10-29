#include <f32rect.h>
#include <f32vec2.h>

PyTypeObject* pymathF32Rect_Type = NULL;

PyObject* pymathF32Rect_Make(double x, double y, double w, double h) {
    pymathF32Rect* self = (pymathF32Rect*)PyType_GenericAlloc(pymathF32Rect_Type, 0);
    if (!self)
        return NULL;
    self->v[0] = (float)x;
    self->v[1] = (float)y;
    self->v[2] = (float)w;
    self->v[3] = (float)h;
    return (PyObject*)self;
}

static void pymathF32Rect_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

static PyObject* pymathF32Rect_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "w", "h", NULL};
    double x = 0.0, y = 0.0, w = 0.0, h = 0.0;
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dddd:f32rect", keywords, &x, &y, &w, &h))
        return NULL;
    return pymathF32Rect_Make(x, y, w, h);
}

static PyObject* pymathF32Rect_Repr(PyObject* self) {
    const float* v = ((pymathF32Rect*)self)->v;
    char text[128];
    snprintf(text, sizeof(text), "%.3f, %.3f, %.3f, %.3f", (double)v[0], (double)v[1], (double)v[2], (double)v[3]);
    return PyUnicode_FromFormat("f32rect(%s)", text);
}

static Py_ssize_t pymathF32Rect_Length(PyObject* self) {
    return 4;
}

static PyObject* pymathF32Rect_Item(PyObject* self, Py_ssize_t index) {
    if (index < 0 || index >= 4) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyFloat_FromDouble(((pymathF32Rect*)self)->v[index]);
}

static int pymathF32Rect_AssignItem(PyObject* self, Py_ssize_t index, PyObject* value) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= 4) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    double number = PyFloat_AsDouble(value);
    if (number == -1.0 && PyErr_Occurred())
        return -1;
    ((pymathF32Rect*)self)->v[index] = (float)number;
    return 0;
}

static const Py_ssize_t pymathF32Rect_Shape[1] = {4};
static const Py_ssize_t pymathF32Rect_Stride   = sizeof(float);

static int pymathF32Rect_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    view->obj        = Py_NewRef(self);
    view->buf        = ((pymathF32Rect*)self)->v;
    view->len        = sizeof(((pymathF32Rect*)self)->v);
    view->readonly   = 0;
    view->itemsize   = sizeof(float);
    view->format     = (flags & PyBUF_FORMAT) ? "f" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)pymathF32Rect_Shape : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymathF32Rect_Stride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

static void pymathF32Rect_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

static PyObject* pymathF32Rect_Compare(PyObject* self, PyObject* other, int op) {
    if ((op != Py_EQ && op != Py_NE) || !Py_IS_TYPE(other, pymathF32Rect_Type))
        Py_RETURN_NOTIMPLEMENTED;
    const float* a = ((pymathF32Rect*)self)->v;
    const float* b = ((pymathF32Rect*)other)->v;
    bool same = a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

static PyObject* pymathF32Rect_Copy(PyObject* self, PyObject* unused) {
    const float* v = ((pymathF32Rect*)self)->v;
    return pymathF32Rect_Make(v[0], v[1], v[2], v[3]);
}

// xy: the corner, wh: the size, each as an f32vec2 (closure: the first component).
static PyObject* pymathF32Rect_GetPair(PyObject* self, void* closure) {
    const float* r = ((pymathF32Rect*)self)->v + (intptr_t)closure;
    return pymathF32Vec2_Make(r[0], r[1]);
}

// An f32vec2, or a sequence of two numbers.
static int pymathF32Rect_SetPair(PyObject* self, PyObject* value, void* closure) {
    float* r = ((pymathF32Rect*)self)->v + (intptr_t)closure;
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "cannot delete");
        return -1;
    }
    if (Py_IS_TYPE(value, pymathF32Vec2_Type)) {
        const float* v = ((pymathF32Vec2*)value)->v;
        r[0] = v[0];
        r[1] = v[1];
        return 0;
    }
    if (PyUnicode_Check(value) || !PySequence_Check(value) || PySequence_Size(value) != 2) {
        if (!PyErr_Occurred())
            PyErr_SetString(PyExc_TypeError, "expected 2 numbers");
        return -1;
    }
    double pair[2];
    for (Py_ssize_t i = 0; i < 2; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        pair[i] = PyFloat_AsDouble(item);
        Py_DECREF(item);
        if (pair[i] == -1.0 && PyErr_Occurred())
            return -1;
    }
    r[0] = (float)pair[0];
    r[1] = (float)pair[1];
    return 0;
}

static PyMemberDef pymathF32Rect_Members[] = {
    {"x", Py_T_FLOAT, offsetof(pymathF32Rect, v[0]), 0, NULL},
    {"y", Py_T_FLOAT, offsetof(pymathF32Rect, v[1]), 0, NULL},
    {"w", Py_T_FLOAT, offsetof(pymathF32Rect, v[2]), 0, NULL},
    {"h", Py_T_FLOAT, offsetof(pymathF32Rect, v[3]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathF32Rect_GetSet[] = {
    {"xy", pymathF32Rect_GetPair, pymathF32Rect_SetPair, "the corner (x, y)", (void*)0},
    {"wh", pymathF32Rect_GetPair, pymathF32Rect_SetPair, "the size (w, h)",   (void*)2},
    {NULL},
};

// (type, components): copy, deepcopy and pickle make it again from its components.
static PyObject* pymathF32Rect_Reduce(PyObject* self, PyObject* unused) {
    const float* v = ((pymathF32Rect*)self)->v;
    return Py_BuildValue("O(dddd)", (PyObject*)Py_TYPE(self), (double)v[0], (double)v[1], (double)v[2], (double)v[3]);
}

static PyMethodDef pymathF32Rect_Methods[] = {
    {"__reduce__", pymathF32Rect_Reduce, METH_NOARGS, "(type, components): for copy and pickle"},
    {"copy", pymathF32Rect_Copy, METH_NOARGS, "copy()"},
    {NULL},
};

static PyType_Slot pymathF32Rect_Slots[] = {
    {Py_tp_new,           pymathF32Rect_New},
    {Py_tp_repr,          pymathF32Rect_Repr},
    {Py_tp_dealloc,       pymathF32Rect_Free},
    {Py_tp_richcompare,   pymathF32Rect_Compare},
    {Py_tp_members,       pymathF32Rect_Members},
    {Py_tp_getset,        pymathF32Rect_GetSet},
    {Py_tp_methods,       pymathF32Rect_Methods},
    {Py_sq_length,        pymathF32Rect_Length},
    {Py_sq_item,          pymathF32Rect_Item},
    {Py_sq_ass_item,      pymathF32Rect_AssignItem},
    {Py_bf_getbuffer,     pymathF32Rect_GetBuffer},
    {Py_bf_releasebuffer, pymathF32Rect_ReleaseBuffer},
    {Py_tp_doc,           "f32rect(x=0, y=0, w=0, h=0)"},
    {0, NULL},
};

static PyType_Spec pymathF32Rect_Spec = {
    .name      = "jora.math.f32rect",
    .basicsize = sizeof(pymathF32Rect),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathF32Rect_Slots,
};

int pymathF32Rect_Define(PyObject* module) {
    if (!pymathF32Rect_Type)
        pymathF32Rect_Type = (PyTypeObject*)PyType_FromSpec(&pymathF32Rect_Spec);
    if (!pymathF32Rect_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32rect", (PyObject*)pymathF32Rect_Type);
}
