#include <gen.h>

static PyObject* pyb3_GetVersion(PyObject* module, PyObject* unused) {
    b3Version version = b3GetVersion();
    return Py_BuildValue("(iii)", version.major, version.minor, version.revision);
}

static PyMethodDef pyb3_Functions[] = {
    {"get_version", pyb3_GetVersion, METH_NOARGS, "get_version() -> (major, minor, revision) of Box3D"},
    {NULL},
};

static int pyb3_Exec(PyObject* module) {
    if (!pyb3_Math && !(pyb3_Math = jora_ImportMath()))
        return -1;
    if (pyb3_DefineRecords(module) < 0 ||
        pyb3World_Define(module) < 0 ||
        pyb3Body_Define(module) < 0 ||
        pyb3Shape_Define(module) < 0 ||
        pyb3Joint_Define(module) < 0 ||
        pyb3Contact_Define(module) < 0 ||
        pyb3Geometry_Define(module) < 0 ||
        pyb3Tree_Define(module) < 0 ||
        pyb3Collide_Define(module) < 0 ||
        PyModule_AddFunctions(module, pyb3_GenFunctions) < 0)
        return -1;
    for (int i = 0; pyb3_Constants[i].name; ++i)
        if (PyModule_AddIntConstant(module, pyb3_Constants[i].name, (long)pyb3_Constants[i].value) < 0)
            return -1;
    PyObject* category = PyLong_FromUnsignedLongLong(B3_DEFAULT_CATEGORY_BITS);
    PyObject* mask     = PyLong_FromUnsignedLongLong(B3_DEFAULT_MASK_BITS);
    int       failed   = !category || !mask || PyModule_AddObjectRef(module, "DEFAULT_CATEGORY_BITS", category) < 0 ||
                         PyModule_AddObjectRef(module, "DEFAULT_MASK_BITS", mask) < 0;
    Py_XDECREF(category);
    Py_XDECREF(mask);
    return failed ? -1 : 0;
}

static PyModuleDef_Slot pyb3_Slots[] = {
    {Py_mod_exec, pyb3_Exec},
    {Py_mod_multiple_interpreters, Py_MOD_MULTIPLE_INTERPRETERS_NOT_SUPPORTED},
#ifdef Py_mod_gil
    {Py_mod_gil, Py_MOD_GIL_NOT_USED},
#endif
    {0, NULL},
};

static PyModuleDef pyb3_Module = {
    PyModuleDef_HEAD_INIT,
    .m_name    = "jora.box3d",
    .m_doc     = "Box3D 0.1: rigid body physics. World, Body, Shape and Joint are one object per id; factories are functions.",
    .m_size    = 0,
    .m_methods = pyb3_Functions,
    .m_slots   = pyb3_Slots,
};

PyMODINIT_FUNC PyInit_box3d(void) {
    return PyModuleDef_Init(&pyb3_Module);
}
