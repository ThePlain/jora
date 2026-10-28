#include <irect.h>
#include <ivec2.h>

PyTypeObject* pymathIRect_Type = NULL;

#define pymathIRect_Twin NULL

static const char* const pymathIRect_Keywords[] = {"x", "y", "w", "h", NULL};

PYMATH_INTS(pymathIRect, 4)

// xy: the corner, wh: the size, each as an i32vec2 (closure: the first component).
static PyObject* pymathIRect_GetPair(PyObject* self, void* closure) {
    const int32_t* r    = pymath_Ints(self) + (intptr_t)closure;
    int64_t        v[2] = {r[0], r[1]};
    return pymath_MakeInts(pymathIVec2_Type, 2, v);
}

static int pymathIRect_SetPair(PyObject* self, PyObject* value, void* closure) {
    return pymath_IntsAssign(value, pymathIVec2_Type, 2, pymath_Ints(self) + (intptr_t)closure);
}

static PyMemberDef pymathIRect_Members[] = {
    {"x", Py_T_INT, offsetof(pymathIRect, v[0]), 0, NULL},
    {"y", Py_T_INT, offsetof(pymathIRect, v[1]), 0, NULL},
    {"w", Py_T_INT, offsetof(pymathIRect, v[2]), 0, NULL},
    {"h", Py_T_INT, offsetof(pymathIRect, v[3]), 0, NULL},
    {NULL},
};

static PyGetSetDef pymathIRect_GetSet[] = {
    {"xy", pymathIRect_GetPair, pymathIRect_SetPair, "the corner (x, y)", (void*)0},
    {"wh", pymathIRect_GetPair, pymathIRect_SetPair, "the size (w, h)",   (void*)2},
    {NULL},
};

static PyMethodDef pymathIRect_Methods[] = {
    {"copy", pymathIRect_Copy, METH_NOARGS, "copy()"},
    {NULL},
};

static PyType_Slot pymathIRect_Slots[] = {
    {Py_tp_members, pymathIRect_Members},
    {Py_tp_getset,  pymathIRect_GetSet},
    {Py_tp_methods, pymathIRect_Methods},
    {Py_tp_doc,     "i32rect(x=0, y=0, w=0, h=0)"},
    PYMATH_INTS_SLOTS(pymathIRect),
    {0, NULL},
};

static PyType_Spec pymathIRect_Spec = {
    .name      = "jora.math.i32rect",
    .basicsize = sizeof(pymathIRect),
    .flags     = Py_TPFLAGS_DEFAULT,
    .slots     = pymathIRect_Slots,
};

int pymathIRect_Define(PyObject* module) {
    if (!pymathIRect_Type)
        pymathIRect_Type = (PyTypeObject*)PyType_FromSpec(&pymathIRect_Spec);
    if (!pymathIRect_Type)
        return -1;
    return PyModule_AddObjectRef(module, "i32rect", (PyObject*)pymathIRect_Type);
}
