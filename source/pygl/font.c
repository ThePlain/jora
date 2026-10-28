#include <font.h>

PyTypeObject* pyglFont_Type = NULL;

static PyMemberDef pyglFont_Members[] = {
    {"glyphs", Py_T_OBJECT_EX, offsetof(pyglTexture, entries), Py_READONLY, NULL},
    {NULL},
};

static PyMethodDef pyglFont_Methods[] = {
    {"has_glyph", pyglTexture_HasEntry, METH_O,       "has_glyph(name)"},
    {"get_glyph", pyglTexture_GetEntry, METH_O,       "get_glyph(name) -> glyph | None"},
    {"set_glyph", (PyCFunction)(void (*)(void))pyglTexture_SetEntry, METH_FASTCALL, "set_glyph(name, glyph)"},
    {"del_glyph", pyglTexture_DelEntry, METH_O,       "del_glyph(name)"},
    {NULL},
};

static PyType_Slot pyglFont_Slots[] = {
    {Py_tp_members, pyglFont_Members},
    {Py_tp_methods, pyglFont_Methods},
    {Py_tp_doc,     "Font" PYGL_TEXTURE_DOC ": a texture with named glyphs"},
    {0, NULL},
};

static PyType_Spec pyglFont_Spec = {
    .name  = "jora.gl.Font",
    .flags = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_BASETYPE,
    .slots = pyglFont_Slots,
};

int pyglFont_Define(PyObject* module) {
    if (!pyglFont_Type)
        pyglFont_Type = (PyTypeObject*)PyType_FromSpecWithBases(&pyglFont_Spec, (PyObject*)pyglTexture_Type);
    if (!pyglFont_Type)
        return -1;
    return PyModule_AddObjectRef(module, "Font", (PyObject*)pyglFont_Type);
}
