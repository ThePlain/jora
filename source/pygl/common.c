#include <common.h>

bool pygl_Loaded = false;

int pygl_RequireContext(void) {
    if (pygl_Loaded)
        return 0;
    PyErr_SetString(PyExc_RuntimeError, "no GL context: call jora.gl.load() with a 4.5 context current");
    return -1;
}

PyObject* pygl_Alias(PyObject* alias, const void* self) {
    if (alias && alias != Py_None) {
        if (!PyUnicode_Check(alias)) {
            PyErr_SetString(PyExc_TypeError, "alias must be a str");
            return NULL;
        }
        if (PyUnicode_GetLength(alias) > 0)
            return Py_NewRef(alias);
    }
    char text[32];
    snprintf(text, sizeof(text), "%016llX", (unsigned long long)(uintptr_t)self);
    return PyUnicode_FromString(text);
}

void pygl_Label(GLenum kind, GLuint object, const char* prefix, PyObject* alias) {
    Py_ssize_t  length = 0;
    const char* text   = PyUnicode_AsUTF8AndSize(alias, &length);
    if (!text) {
        PyErr_Clear();
        return;
    }
    char label[256];
    int  size = snprintf(label, sizeof(label), "%s%.*s", prefix, (int)length, text);
    if (size < 0)
        return;
    glObjectLabel(kind, object, size < (int)sizeof(label) ? size : (int)sizeof(label) - 1, label);
}

void pygl_Free(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    freefunc      free = (freefunc)PyType_GetSlot(type, Py_tp_free);
    free(self);
    Py_DECREF(type);
}

int pygl_SetConstants(PyObject* target, const pyglConstant* constants) {
    for (const pyglConstant* c = constants; c->name; ++c) {
        PyObject* value = PyLong_FromLongLong(c->value);
        if (!value)
            return -1;
        int result = PyObject_SetAttrString(target, c->name, value);
        Py_DECREF(value);
        if (result < 0)
            return -1;
    }
    return 0;
}

// A new reference or NULL; NULL without an error set means missing. Under free threading a
// borrowed item may die under us, so take the strong one there.
PyObject* pygl_DictGet(PyObject* dict, PyObject* key) {
#ifdef Py_GIL_DISABLED
    PyObject* item = NULL;
    if (PyDict_GetItemRef(dict, key, &item) < 0)
        return NULL;
    return item;
#else
    PyObject* item = PyDict_GetItemWithError(dict, key);
    return Py_XNewRef(item);
#endif
}

PyObject* pygl_GpuName(PyObject* self, PyObject* alias) {
    PyObject* name = PyType_GetName(Py_TYPE(self));
    if (!name)
        return NULL;
    PyObject* result = PyUnicode_FromFormat("%U:%U", name, alias);
    Py_DECREF(name);
    return result;
}
