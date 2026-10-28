#ifndef JORA_PYBOX3D_ENTITY_H
#define JORA_PYBOX3D_ENTITY_H

#include <gen.h>

// What Body, Shape and Joint share: .data, .valid, the collector's slots, the end of the object.

int       pyb3Entity_Traverse(PyObject* self, visitproc visit, void* arg);
int       pyb3Entity_Clear(PyObject* self);
void      pyb3Entity_Del(PyObject* self);
PyObject* pyb3Entity_Repr(PyObject* self);

extern PyGetSetDef pyb3Entity_GetSet[];

// The slots every entity type starts from; a type adds its methods and getsets.
#define PYB3_ENTITY_SLOTS                          \
    {Py_tp_dealloc,  pyb3Entity_Del},              \
    {Py_tp_traverse, pyb3Entity_Traverse},         \
    {Py_tp_clear,    pyb3Entity_Clear},            \
    {Py_tp_repr,     pyb3Entity_Repr}

#define PYB3_ENTITY_FLAGS (Py_TPFLAGS_DEFAULT | Py_TPFLAGS_HAVE_GC | Py_TPFLAGS_DISALLOW_INSTANTIATION)

// A type from a spec whose methods/getset slots get the generated tables appended.
PyTypeObject* pyb3_EntityType(PyType_Spec* spec, PyObject* base, PyMethodDef* methods, PyMethodDef* generated_methods,
                              PyGetSetDef* getset, PyGetSetDef* generated_getset);

#endif
