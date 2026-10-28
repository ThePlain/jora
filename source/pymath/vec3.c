#include <vec3.h>
#include <ivec3.h>

PyTypeObject* pymathVec3_Type = NULL;

#define pymathVec3_Twin pymathIVec3_Type

PYMATH_FLOATS(pymathVec3, 3)
PYMATH_FLOATS_ARITHMETIC(pymathVec3, 3)

static PyObject* pymathVec3_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", "z", NULL};
    double v[3] = {0.0, 0.0, 0.0};
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|ddd:f32vec3", keywords, &v[0], &v[1], &v[2]))
        return NULL;
    return pymath_Make(type, 3, v);
}

static PyObject* pymathVec3_Repr(PyObject* self) {
    return pymath_Repr(self, 3, 3);
}

// a x b: right-handed formula (in a left-handed space it points the left-hand way).
static PyObject* pymathVec3_Cross(PyObject* unused, PyObject* const* args, Py_ssize_t nargs) {
    if (jora_Positional("cross", nargs, 2, 2) < 0 || jora_Instance("cross", 1, args[0], pymathVec3_Type) < 0 ||
        jora_Instance("cross", 2, args[1], pymathVec3_Type) < 0)
        return NULL;
    const float* a = pymath_Values(args[0]);
    const float* b = pymath_Values(args[1]);
    double out[3] = {
        (double)a[1] * b[2] - (double)a[2] * b[1],
        (double)a[2] * b[0] - (double)a[0] * b[2],
        (double)a[0] * b[1] - (double)a[1] * b[0],
    };
    return pymath_Make(pymathVec3_Type, 3, out);
}

static PyMemberDef pymathVec3_Members[] = {
    {"x", Py_T_FLOAT, offsetof(pymathVec3, v[0]), 0, NULL},
    {"y", Py_T_FLOAT, offsetof(pymathVec3, v[1]), 0, NULL},
    {"z", Py_T_FLOAT, offsetof(pymathVec3, v[2]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathVec3_GetSet[] = {
    {"length", pymathVec3_GetLength, NULL, "the Euclidean length", NULL},
    {NULL},
};

static PyMethodDef pymathVec3_Methods[] = {
    {"lerp", (PyCFunction)(void (*)(void))pymathVec3_Lerp, METH_FASTCALL | METH_STATIC, "lerp(a, b, t): a + (b - a) * t"},
    {"copy", pymathVec3_Copy, METH_NOARGS,                "copy()"},
    {"normalized", pymathVec3_Normalized, METH_NOARGS, "normalized(): of length 1; ValueError for zero"},
    {"dot",  (PyCFunction)(void (*)(void))pymathVec3_Dot, METH_FASTCALL | METH_STATIC, "dot(a, b)"},
    {"cross", (PyCFunction)(void (*)(void))pymathVec3_Cross, METH_FASTCALL | METH_STATIC, "cross(a, b)"},
    PYMATH_FLOATS_EXTREMES(pymathVec3),
    {NULL},
};

static PyType_Slot pymathVec3_Slots[] = {
    {Py_tp_new,     pymathVec3_New},
    {Py_tp_repr,    pymathVec3_Repr},
    {Py_tp_members, pymathVec3_Members},
    {Py_tp_methods, pymathVec3_Methods},
    {Py_tp_getset,  pymathVec3_GetSet},
    {Py_tp_doc,     "f32vec3(x=0, y=0, z=0)"},
    PYMATH_FLOATS_SLOTS(pymathVec3),
    PYMATH_FLOATS_ARITHMETIC_SLOTS(pymathVec3),
    {0, NULL},
};

static PyType_Spec pymathVec3_Spec = {
    .name      = "jora.math.f32vec3",
    .basicsize = sizeof(pymathVec3),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathVec3_Slots,
};

int pymathVec3_Define(PyObject* module) {
    if (!pymathVec3_Type)
        pymathVec3_Type = (PyTypeObject*)PyType_FromSpec(&pymathVec3_Spec);
    if (!pymathVec3_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32vec3", (PyObject*)pymathVec3_Type);
}
