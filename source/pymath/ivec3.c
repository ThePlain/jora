#include <ivec3.h>
#include <vec3.h>

PyTypeObject* pymathIVec3_Type = NULL;

#define pymathIVec3_Twin pymathVec3_Type

static const char* const pymathIVec3_Keywords[] = {"x", "y", "z", NULL};

PYMATH_INTS(pymathIVec3, 3)
PYMATH_INTS_ARITHMETIC(pymathIVec3, 3)

static PyMemberDef pymathIVec3_Members[] = {
    {"x", Py_T_INT, offsetof(pymathIVec3, v[0]), 0, NULL},
    {"y", Py_T_INT, offsetof(pymathIVec3, v[1]), 0, NULL},
    {"z", Py_T_INT, offsetof(pymathIVec3, v[2]), 0, NULL},
    {NULL},
};

static PyMethodDef pymathIVec3_Methods[] = {
    {"copy", pymathIVec3_Copy, METH_NOARGS, "copy()"},
    {"dot", (PyCFunction)(void (*)(void))pymathIVec3_Dot, METH_FASTCALL | METH_STATIC, "dot(a, b) -> int"},
    {NULL},
};

static PyType_Slot pymathIVec3_Slots[] = {
    {Py_tp_members, pymathIVec3_Members},
    {Py_tp_methods, pymathIVec3_Methods},
    {Py_tp_doc,     "i32vec3(x=0, y=0, z=0)"},
    PYMATH_INTS_SLOTS(pymathIVec3),
    PYMATH_INTS_ARITHMETIC_SLOTS(pymathIVec3),
    {0, NULL},
};

static PyType_Spec pymathIVec3_Spec = {
    .name      = "jora.math.i32vec3",
    .basicsize = sizeof(pymathIVec3),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathIVec3_Slots,
};

int pymathIVec3_Define(PyObject* module) {
    if (!pymathIVec3_Type)
        pymathIVec3_Type = (PyTypeObject*)PyType_FromSpec(&pymathIVec3_Spec);
    if (!pymathIVec3_Type)
        return -1;
    return PyModule_AddObjectRef(module, "i32vec3", (PyObject*)pymathIVec3_Type);
}
