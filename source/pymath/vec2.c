#include <vec2.h>
#include <ivec2.h>

PyTypeObject* pymathVec2_Type = NULL;

#define pymathVec2_Twin pymathIVec2_Type

PYMATH_FLOATS(pymathVec2, 2)
PYMATH_FLOATS_ARITHMETIC(pymathVec2, 2)

static PyObject* pymathVec2_New(PyTypeObject* type, PyObject* args, PyObject* kwgs) {
    static char* keywords[] = {"x", "y", NULL};
    double v[2] = {0.0, 0.0};
    if (!PyArg_ParseTupleAndKeywords(args, kwgs, "|dd:f32vec2", keywords, &v[0], &v[1]))
        return NULL;
    return pymath_Make(type, 2, v);
}

static PyObject* pymathVec2_Repr(PyObject* self) {
    return pymath_Repr(self, 2, 3);
}

// Measured from +y towards +x, like a bearing.
static PyObject* pymathVec2_GetAngle(PyObject* self, void* closure) {
    return PyFloat_FromDouble(atan2(pymath_Values(self)[0], pymath_Values(self)[1]));
}

static PyMemberDef pymathVec2_Members[] = {
    {"x", Py_T_FLOAT, offsetof(pymathVec2, v[0]), 0, NULL},
    {"y", Py_T_FLOAT, offsetof(pymathVec2, v[1]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathVec2_GetSet[] = {
    {"angle", pymathVec2_GetAngle, NULL, "atan2(x, y): from +y towards +x", NULL},
    {"length", pymathVec2_GetLength, NULL, "the Euclidean length", NULL},
    {NULL},
};

static PyMethodDef pymathVec2_Methods[] = {
    {"lerp", (PyCFunction)(void (*)(void))pymathVec2_Lerp, METH_FASTCALL | METH_STATIC, "lerp(a, b, t): a + (b - a) * t"},
    {"copy", pymathVec2_Copy, METH_NOARGS,  "copy()"},
    {"normalized", pymathVec2_Normalized, METH_NOARGS, "normalized(): of length 1; ValueError for zero"},
    {"dot",  (PyCFunction)(void (*)(void))pymathVec2_Dot, METH_FASTCALL | METH_STATIC, "dot(a, b)"},
    PYMATH_FLOATS_EXTREMES(pymathVec2),
    {NULL},
};

static PyType_Slot pymathVec2_Slots[] = {
    {Py_tp_new,     pymathVec2_New},
    {Py_tp_repr,    pymathVec2_Repr},
    {Py_tp_members, pymathVec2_Members},
    {Py_tp_getset,  pymathVec2_GetSet},
    {Py_tp_methods, pymathVec2_Methods},
    {Py_tp_doc,     "f32vec2(x=0, y=0)"},
    PYMATH_FLOATS_SLOTS(pymathVec2),
    PYMATH_FLOATS_ARITHMETIC_SLOTS(pymathVec2),
    {0, NULL},
};

static PyType_Spec pymathVec2_Spec = {
    .name      = "jora.math.f32vec2",
    .basicsize = sizeof(pymathVec2),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathVec2_Slots,
};

int pymathVec2_Define(PyObject* module) {
    if (!pymathVec2_Type)
        pymathVec2_Type = (PyTypeObject*)PyType_FromSpec(&pymathVec2_Spec);
    if (!pymathVec2_Type)
        return -1;
    return PyModule_AddObjectRef(module, "f32vec2", (PyObject*)pymathVec2_Type);
}
