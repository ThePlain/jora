#include <atlas.h>

PyTypeObject* pyglAtlas_Type = NULL;

static PyMemberDef pyglAtlas_Members[] = {
    {"tiles", Py_T_OBJECT_EX, offsetof(pyglTexture, entries), Py_READONLY, NULL},
    {NULL},
};

static PyMethodDef pyglAtlas_Methods[] = {
    {"has_tile", pyglTexture_HasEntry, METH_O,       "has_tile(name)"},
    {"get_tile", pyglTexture_GetEntry, METH_O,       "get_tile(name) -> tile | None"},
    {"set_tile", (PyCFunction)(void (*)(void))pyglTexture_SetEntry, METH_FASTCALL, "set_tile(name, tile)"},
    {"del_tile", pyglTexture_DelEntry, METH_O,       "del_tile(name)"},
    {NULL},
};

static PyType_Slot pyglAtlas_Slots[] = {
    {Py_tp_members, pyglAtlas_Members},
    {Py_tp_methods, pyglAtlas_Methods},
    {Py_tp_doc,     "Atlas" PYGL_TEXTURE_DOC ": a texture with named tiles"},
    {0, NULL},
};

static PyType_Spec pyglAtlas_Spec = {
    .name  = "jora.gl.Atlas",
    .flags = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE,
    .slots = pyglAtlas_Slots,
};

int pyglAtlas_Define(PyObject* module) {
    if (!pyglAtlas_Type)
        pyglAtlas_Type = (PyTypeObject*)PyType_FromSpecWithBases(&pyglAtlas_Spec, (PyObject*)pyglTexture_Type);
    if (!pyglAtlas_Type)
        return -1;
    return PyModule_AddObjectRef(module, "Atlas", (PyObject*)pyglAtlas_Type);
}
