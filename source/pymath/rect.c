#include <rect.h>
#include <vec2.h>

PyTypeObject* pymathRect_Type = NULL;

#define pymathRect_Twin NULL

PYMATH_FLOATS(pymathRect, 4)

static PyObject* pymathRect_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "w", "h", NULL};
    double v[4] = {0.0, 0.0, 0.0, 0.0};
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dddd:f32rect", keywords, &v[0], &v[1], &v[2], &v[3]))
        return NULL;
    return pymath_Make(type, 4, v);
}

static PyObject* pymathRect_Repr(PyObject* self) {
    return pymath_Repr(self, 4, 3);
}

// xy: the corner, wh: the size, each as an f32vec2 (closure: the first component).
static PyObject* pymathRect_GetPair(PyObject* self, void* closure) {
    const float* r = pymath_Values(self) + (intptr_t)closure;
    double       v[2] = {r[0], r[1]};
    return pymath_Make(pymathVec2_Type, 2, v);
}

static int pymathRect_SetPair(PyObject* self, PyObject* value, void* closure) {
    return pymath_Assign(value, pymathVec2_Type, 2, pymath_Values(self) + (intptr_t)closure);
}

static PyMemberDef pymathRect_Members[] = {
    {"x", Py_T_FLOAT, offsetof(pymathRect, v[0]), 0, NULL},
    {"y", Py_T_FLOAT, offsetof(pymathRect, v[1]), 0, NULL},
    {"w", Py_T_FLOAT, offsetof(pymathRect, v[2]), 0, NULL},
    {"h", Py_T_FLOAT, offsetof(pymathRect, v[3]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathRect_GetSet[] = {
    {"xy", pymathRect_GetPair, pymathRect_SetPair, "the corner (x, y)", (void*)0},
    {"wh", pymathRect_GetPair, pymathRect_SetPair, "the size (w, h)",   (void*)2},
    {NULL},
};

static PyMethodDef pymathRect_Methods[] = {
    {"copy", pymathRect_Copy, METH_NOARGS, "copy()"},
    {NULL},
};

static PyType_Slot pymathRect_Slots[] = {
    {Py_tp_new,     pymathRect_New},
    {Py_tp_repr,    pymathRect_Repr},
    {Py_tp_members, pymathRect_Members},
    {Py_tp_getset,  pymathRect_GetSet},
    {Py_tp_methods, pymathRect_Methods},
    {Py_tp_doc,     "f32rect(x=0, y=0, w=0, h=0)"},
    PYMATH_FLOATS_SLOTS(pymathRect),
    {0, NULL},
};

static PyType_Spec pymathRect_Spec = {
    .name      = "jora.math.f32rect",
    .basicsize = sizeof(pymathRect),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathRect_Slots,
};

int pymathRect_Define(PyObject* module) {
    if (!pymathRect_Type)
        pymathRect_Type = (PyTypeObject*)PyType_FromSpec(&pymathRect_Spec);
    if (!pymathRect_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32rect", (PyObject*)pymathRect_Type);
}
