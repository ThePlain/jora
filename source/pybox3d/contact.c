#include <gen.h>

PyTypeObject* pyb3Contact_Type = NULL;

// A contact id as a value: contacts come and go with every step, so no object is kept per id.
typedef struct {
    PyObject_HEAD

    b3ContactId id;
} pyb3Contact;

PyObject* pyb3_FromContact(b3ContactId id) {
    if (B3_IS_NULL(id))
        Py_RETURN_NONE;
    pyb3Contact* self = (pyb3Contact*)PyType_GenericAlloc(pyb3Contact_Type, 0);
    if (self)
        self->id = id;
    return (PyObject*)self;
}

int pyb3_ToContactId(PyObject* value, b3ContactId* out) {
    if (!Py_IS_TYPE(value, pyb3Contact_Type)) {
        PyErr_SetString(PyExc_TypeError, "expected a Contact");
        return -1;
    }
    *out = ((pyb3Contact*)value)->id;
    return 0;
}

static void pyb3Contact_Del(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_Free(self);
    Py_DECREF(type);
}

static PyObject* pyb3Contact_GetValid(PyObject* self, void* closure) {
    return PyBool_FromLong(b3Contact_IsValid(((pyb3Contact*)self)->id));
}

// data() -> ContactData of a contact still there
static PyObject* pyb3Contact_Data(PyObject* self, PyObject* unused) {
    b3ContactId id = ((pyb3Contact*)self)->id;
    if (!b3Contact_IsValid(id)) {
        PyErr_SetString(PyExc_RuntimeError, "the contact is gone");
        return NULL;
    }
    b3ContactData data = b3Contact_GetData(id);
    return pyb3_FromContactData(&data);
}

static PyObject* pyb3Contact_Compare(PyObject* self, PyObject* other, int op) {
    if ((op != Py_EQ && op != Py_NE) || !Py_IS_TYPE(other, pyb3Contact_Type))
        Py_RETURN_NOTIMPLEMENTED;
    b3ContactId a = ((pyb3Contact*)self)->id, b = ((pyb3Contact*)other)->id;
    bool        same = a.index1 == b.index1 && a.world0 == b.world0 && a.generation == b.generation;
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

static Py_hash_t pyb3Contact_Hash(PyObject* self) {
    b3ContactId id   = ((pyb3Contact*)self)->id;
    Py_hash_t   hash = (Py_hash_t)(((uint64_t)(uint32_t)id.index1 << 32) ^ ((uint64_t)id.generation << 16) ^ id.world0);
    return hash == -1 ? -2 : hash;
}

static PyObject* pyb3Contact_Repr(PyObject* self) {
    return PyUnicode_FromFormat("Contact(%d)", (int)((pyb3Contact*)self)->id.index1);
}

static PyGetSetDef pyb3Contact_GetSet[] = {
    {"valid", pyb3Contact_GetValid, NULL, "False once the contact is gone", NULL},
    {NULL},
};

static PyMethodDef pyb3Contact_Methods[] = {
    {"data", pyb3Contact_Data, METH_NOARGS, "data() -> ContactData"},
    {NULL},
};

static PyType_Slot pyb3Contact_Slots[] = {
    {Py_tp_dealloc,     pyb3Contact_Del},
    {Py_tp_richcompare, pyb3Contact_Compare},
    {Py_tp_hash,        pyb3Contact_Hash},
    {Py_tp_repr,        pyb3Contact_Repr},
    {Py_tp_getset,      pyb3Contact_GetSet},
    {Py_tp_methods,     pyb3Contact_Methods},
    {Py_tp_doc,         "A contact id from the contact events; equal ids compare equal."},
    {0, NULL},
};

static PyType_Spec pyb3Contact_Spec = {
    .name      = "jora.box3d.Contact",
    .basicsize = sizeof(pyb3Contact),
    .flags     = Py_TPFLAGS_DEFAULT | Py_TPFLAGS_DISALLOW_INSTANTIATION,
    .slots     = pyb3Contact_Slots,
};

int pyb3Contact_Define(PyObject* module) {
    if (!pyb3Contact_Type && !(pyb3Contact_Type = (PyTypeObject*)PyType_FromSpec(&pyb3Contact_Spec)))
        return -1;
    return PyModule_AddObjectRef(module, "Contact", (PyObject*)pyb3Contact_Type);
}
