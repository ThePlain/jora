#ifndef JORA_PYMATH_VEC3_H
#define JORA_PYMATH_VEC3_H

#include <floats.h>

// Three floats: a point or a direction. (x, y, z)
typedef struct {
    PyObject_HEAD

    float v[3];
} pymathVec3;

extern PyTypeObject* pymathVec3_Type;

int pymathVec3_Define(PyObject* module);

#endif
