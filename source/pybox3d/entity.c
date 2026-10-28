#include <entity.h>

// The world owns the one reference that keeps an entity: it is never part of a cycle the collector
// must break through the entity, so .keep (geometry Box3D reads) is neither visited nor cleared.
int pyb3Entity_Traverse(PyObject* self, visitproc visit, void* arg) {
    Py_VISIT(Py_TYPE(self));
    Py_VISIT(((pyb3Entity*)self)->data);
    return 0;
}

int pyb3Entity_Clear(PyObject* self) {
    Py_CLEAR(((pyb3Entity*)self)->data);
    return 0;
}

// Only once the world let go: the id is gone, nothing references the geometry any more.
void pyb3Entity_Del(PyObject* self) {
    PyTypeObject* type = Py_TYPE(self);
    PyObject_GC_UnTrack(self);
    pyb3Entity_Clear(self);
    Py_CLEAR(((pyb3Entity*)self)->keep);
    PyObject_GC_Del(self);
    Py_DECREF(type);
}

PyObject* pyb3Entity_Repr(PyObject* self) {
    pyb3Entity* entity = (pyb3Entity*)self;
    PyObject*   name   = PyType_GetName(Py_TYPE(self));
    if (!name)
        return NULL;
    bool valid = entity->world && (entity->kind == PYB3_BODY    ? b3Body_IsValid(entity->id.body)
                                   : entity->kind == PYB3_SHAPE ? b3Shape_IsValid(entity->id.shape)
                                                                : b3Joint_IsValid(entity->id.joint));
    PyObject* result = PyUnicode_FromFormat(valid ? "%U(%d)" : "%U(destroyed)", name, (int)entity->id.body.index1);
    Py_DECREF(name);
    return result;
}

static PyObject* pyb3Entity_GetData(PyObject* self, void* closure) {
    PyObject* data = ((pyb3Entity*)self)->data;
    return Py_NewRef(data ? data : Py_None);
}

static int pyb3Entity_SetData(PyObject* self, PyObject* value, void* closure) {
    PyObject* old                = ((pyb3Entity*)self)->data;
    ((pyb3Entity*)self)->data    = value && value != Py_None ? Py_NewRef(value) : NULL;
    Py_XDECREF(old);
    return 0;
}

static PyObject* pyb3Entity_GetValid(PyObject* self, void* closure) {
    pyb3Entity* entity = (pyb3Entity*)self;
    if (!entity->world)
        Py_RETURN_FALSE;
    switch (entity->kind) {
        case PYB3_BODY:  return PyBool_FromLong(b3Body_IsValid(entity->id.body));
        case PYB3_SHAPE: return PyBool_FromLong(b3Shape_IsValid(entity->id.shape));
        default:         return PyBool_FromLong(b3Joint_IsValid(entity->id.joint));
    }
}

PyGetSetDef pyb3Entity_GetSet[] = {
    {"data",  pyb3Entity_GetData,  pyb3Entity_SetData, "anything of the caller's", NULL},
    {"valid", pyb3Entity_GetValid, NULL,               "False once destroyed",     NULL},
    {NULL},
};

PyTypeObject* pyb3_EntityType(PyType_Spec* spec, PyObject* base, PyMethodDef* methods, PyMethodDef* generated_methods,
                              PyGetSetDef* getset, PyGetSetDef* generated_getset) {
    PyMethodDef* all_methods = pyb3_Methods(methods, generated_methods);
    PyGetSetDef* with_entity = all_methods ? pyb3_GetSets(pyb3Entity_GetSet, getset) : NULL;
    PyGetSetDef* all_getset  = with_entity ? pyb3_GetSets(with_entity, generated_getset) : NULL;
    if (!all_getset)
        return NULL;
    PyMem_Free(with_entity);
    for (PyType_Slot* slot = spec->slots; slot->slot; ++slot) {
        if (slot->slot == Py_tp_methods)
            slot->pfunc = all_methods;
        else if (slot->slot == Py_tp_getset)
            slot->pfunc = all_getset;
    }
    return (PyTypeObject*)PyType_FromSpecWithBases(spec, base);
}
