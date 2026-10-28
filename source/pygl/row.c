#include <row.h>

PyTypeObject* pyglRow_Type = NULL;

static void pyglRow_Del(PyObject* self) {
    Py_CLEAR(((pyglRow*)self)->buffer);
    pygl_Free(self);
}

// The field named `name`, NULL with no error when the record has none.
static const pyglAttribute* pyglRow_Field(pyglRow* self, PyObject* name, uint8_t** at) {
    if (!PyUnicode_Check(name))
        return NULL;
    PyObject* index = pygl_DictGet(self->buffer->fields, name);
    if (!index)
        return NULL;
    Py_ssize_t i = PyLong_AsSsize_t(index);
    Py_DECREF(index);
    *at = self->buffer->memory + self->index * self->buffer->stride + self->buffer->offsets[i];
    return (const pyglAttribute*)PyTuple_GetItem(self->buffer->format, i);
}

// A row is a capsule over one record: its attributes are the fields, nothing else.
static PyObject* pyglRow_GetAttr(PyObject* self, PyObject* name) {
    uint8_t*             at   = NULL;
    const pyglAttribute* attr = pyglRow_Field((pyglRow*)self, name, &at);
    if (attr)
        return pyglAttribute_Load(attr, at);
    if (PyErr_Occurred())
        return NULL;
    return PyObject_GenericGetAttr(self, name);
}

static int pyglRow_SetAttr(PyObject* self, PyObject* name, PyObject* value) {
    uint8_t*             at   = NULL;
    const pyglAttribute* attr = pyglRow_Field((pyglRow*)self, name, &at);
    if (!attr) {
        if (!PyErr_Occurred())
            PyErr_Format(PyExc_AttributeError, "record has no field %R", name);
        return -1;
    }
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "fields cannot be deleted");
        return -1;
    }
    return pyglAttribute_Store(attr, at, value);
}

static PyObject* pyglRow_Dir(PyObject* self, PyObject* unused) {
    PyObject*  format = ((pyglRow*)self)->buffer->format;
    Py_ssize_t count  = PyTuple_Size(format);
    PyObject*  names  = PyList_New(count);
    if (!names)
        return NULL;
    for (Py_ssize_t i = 0; i < count; ++i)
        PyList_SetItem(names, i, Py_NewRef(((pyglAttribute*)PyTuple_GetItem(format, i))->name));
    return names;
}

static int pyglRow_GetBuffer(PyObject* self, Py_buffer* view, int flags) {
    pyglBuffer* buffer = ((pyglRow*)self)->buffer;
    return PyBuffer_FillInfo(view, self, buffer->memory + ((pyglRow*)self)->index * buffer->stride, buffer->stride,
        !(buffer->flags & GL_MAP_WRITE_BIT), flags);
}

static void pyglRow_ReleaseBuffer(PyObject* self, Py_buffer* view) {
}

static PyObject* pyglRow_Repr(PyObject* self) {
    pyglRow* row = (pyglRow*)self;
    return PyUnicode_FromFormat("Row(buffer=%R, index=%zd)", row->buffer->alias, row->index);
}

static PyMethodDef pyglRow_Methods[] = {
    {"__dir__", pyglRow_Dir, METH_NOARGS, NULL},
    {NULL},
};

static PyType_Slot pyglRow_Slots[] = {
    {Py_tp_dealloc,       pyglRow_Del},
    {Py_tp_repr,          pyglRow_Repr},
    {Py_tp_methods,       pyglRow_Methods},
    {Py_tp_getattro,      pyglRow_GetAttr},
    {Py_tp_setattro,      pyglRow_SetAttr},
    {Py_bf_getbuffer,     pyglRow_GetBuffer},
    {Py_bf_releasebuffer, pyglRow_ReleaseBuffer},
    {Py_tp_doc,           "One record of a mapped Buffer: row.field reads and writes, bytes through the buffer protocol."},
    {0, NULL},
};

static PyType_Spec pyglRow_Spec = {
    .name      = "jora.gl.Row",
    .basicsize = sizeof(pyglRow),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pyglRow_Slots,
};

int pyglRow_Define(PyObject* module) {
    if (!pyglRow_Type)
        pyglRow_Type = (PyTypeObject*)PyType_FromSpec(&pyglRow_Spec);
    if (!pyglRow_Type)
        return -1;
    return PyModule_AddObjectRef(module, "Row", (PyObject*)pyglRow_Type);
}
