#include <vec4.h>
#include <ivec4.h>

PyTypeObject* pymathVec4_Type = NULL;

#define pymathVec4_Twin pymathIVec4_Type

PYMATH_FLOATS(pymathVec4, 4)
PYMATH_FLOATS_ARITHMETIC(pymathVec4, 4)

static PyObject* pymathVec4_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "z", "w", NULL};
    double v[4] = {0.0, 0.0, 0.0, 0.0};
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dddd:f32vec4", keywords, &v[0], &v[1], &v[2], &v[3]))
        return NULL;
    return pymath_Make(type, 4, v);
}

static PyObject* pymathVec4_Repr(PyObject* self) {
    return pymath_Repr(self, 4, 3);
}

static PyMemberDef pymathVec4_Members[] = {
    {"x", Py_T_FLOAT, offsetof(pymathVec4, v[0]), 0, NULL},
    {"y", Py_T_FLOAT, offsetof(pymathVec4, v[1]), 0, NULL},
    {"z", Py_T_FLOAT, offsetof(pymathVec4, v[2]), 0, NULL},
    {"w", Py_T_FLOAT, offsetof(pymathVec4, v[3]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathVec4_GetSet[] = {
    {"length", pymathVec4_GetLength, NULL, "the Euclidean length", NULL},
    {NULL},
};

static PyMethodDef pymathVec4_Methods[] = {
    {"lerp", (PyCFunction)(void (*)(void))pymathVec4_Lerp, METH_FASTCALL | METH_STATIC, "lerp(a, b, t): a + (b - a) * t"},
    {"copy", pymathVec4_Copy, METH_NOARGS,                "copy()"},
    {"normalized", pymathVec4_Normalized, METH_NOARGS, "normalized(): of length 1; ValueError for zero"},
    {"dot",  (PyCFunction)(void (*)(void))pymathVec4_Dot, METH_FASTCALL | METH_STATIC, "dot(a, b)"},
    PYMATH_FLOATS_EXTREMES(pymathVec4),
    {NULL},
};

static PyType_Slot pymathVec4_Slots[] = {
    {Py_tp_new,     pymathVec4_New},
    {Py_tp_repr,    pymathVec4_Repr},
    {Py_tp_members, pymathVec4_Members},
    {Py_tp_methods, pymathVec4_Methods},
    {Py_tp_getset,  pymathVec4_GetSet},
    {Py_tp_doc,     "f32vec4(x=0, y=0, z=0, w=0)"},
    PYMATH_FLOATS_SLOTS(pymathVec4),
    PYMATH_FLOATS_ARITHMETIC_SLOTS(pymathVec4),
    {0, NULL},
};

static PyType_Spec pymathVec4_Spec = {
    .name      = "jora.math.f32vec4",
    .basicsize = sizeof(pymathVec4),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathVec4_Slots,
};

int pymathVec4_Define(PyObject* module) {
    if (!pymathVec4_Type)
        pymathVec4_Type = (PyTypeObject*)PyType_FromSpec(&pymathVec4_Spec);
    if (!pymathVec4_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32vec4", (PyObject*)pymathVec4_Type);
}
