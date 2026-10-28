#include <ivec2.h>
#include <vec2.h>

PyTypeObject* pymathIVec2_Type = NULL;

#define pymathIVec2_Twin pymathVec2_Type

static const char* const pymathIVec2_Keywords[] = {"x", "y", NULL};

PYMATH_INTS(pymathIVec2, 2)
PYMATH_INTS_ARITHMETIC(pymathIVec2, 2)

static PyMemberDef pymathIVec2_Members[] = {
    {"x", Py_T_INT, offsetof(pymathIVec2, v[0]), 0, NULL},
    {"y", Py_T_INT, offsetof(pymathIVec2, v[1]), 0, NULL},
    {NULL},
};

static PyMethodDef pymathIVec2_Methods[] = {
    {"copy", pymathIVec2_Copy, METH_NOARGS, "copy()"},
    {"dot", (PyCFunction)(void (*)(void))pymathIVec2_Dot, METH_FASTCALL | METH_STATIC, "dot(a, b) -> int"},
    {NULL},
};

static PyType_Slot pymathIVec2_Slots[] = {
    {Py_tp_members, pymathIVec2_Members},
    {Py_tp_methods, pymathIVec2_Methods},
    {Py_tp_doc,     "i32vec2(x=0, y=0)"},
    PYMATH_INTS_SLOTS(pymathIVec2),
    PYMATH_INTS_ARITHMETIC_SLOTS(pymathIVec2),
    {0, NULL},
};

static PyType_Spec pymathIVec2_Spec = {
    .name      = "jora.math.i32vec2",
    .basicsize = sizeof(pymathIVec2),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathIVec2_Slots,
};

int pymathIVec2_Define(PyObject* module) {
    if (!pymathIVec2_Type)
        pymathIVec2_Type = (PyTypeObject*)PyType_FromSpec(&pymathIVec2_Spec);
    if (!pymathIVec2_Type)
        return -1;
    return PyModule_AddObjectRef(module, "i32vec2", (PyObject*)pymathIVec2_Type);
}
