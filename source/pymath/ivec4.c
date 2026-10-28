#include <ivec4.h>
#include <vec4.h>

PyTypeObject* pymathIVec4_Type = NULL;

#define pymathIVec4_Twin pymathVec4_Type

static const char* const pymathIVec4_Keywords[] = {"x", "y", "z", "w", NULL};

PYMATH_INTS(pymathIVec4, 4)
PYMATH_INTS_ARITHMETIC(pymathIVec4, 4)

static PyMemberDef pymathIVec4_Members[] = {
    {"x", Py_T_INT, offsetof(pymathIVec4, v[0]), 0, NULL},
    {"y", Py_T_INT, offsetof(pymathIVec4, v[1]), 0, NULL},
    {"z", Py_T_INT, offsetof(pymathIVec4, v[2]), 0, NULL},
    {"w", Py_T_INT, offsetof(pymathIVec4, v[3]), 0, NULL},
    {NULL},
};

static PyMethodDef pymathIVec4_Methods[] = {
    {"copy", pymathIVec4_Copy, METH_NOARGS, "copy()"},
    {"dot", (PyCFunction)(void (*)(void))pymathIVec4_Dot, METH_FASTCALL | METH_STATIC, "dot(a, b) -> int"},
    {NULL},
};

static PyType_Slot pymathIVec4_Slots[] = {
    {Py_tp_members, pymathIVec4_Members},
    {Py_tp_methods, pymathIVec4_Methods},
    {Py_tp_doc,     "i32vec4(x=0, y=0, z=0, w=0)"},
    PYMATH_INTS_SLOTS(pymathIVec4),
    PYMATH_INTS_ARITHMETIC_SLOTS(pymathIVec4),
    {0, NULL},
};

static PyType_Spec pymathIVec4_Spec = {
    .name      = "jora.math.i32vec4",
    .basicsize = sizeof(pymathIVec4),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathIVec4_Slots,
};

int pymathIVec4_Define(PyObject* module) {
    if (!pymathIVec4_Type)
        pymathIVec4_Type = (PyTypeObject*)PyType_FromSpec(&pymathIVec4_Spec);
    if (!pymathIVec4_Type)
        return -1;
    return PyModule_AddObjectRef(module, "i32vec4", (PyObject*)pymathIVec4_Type);
}
