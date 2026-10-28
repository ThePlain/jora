#ifndef JORA_PYMATH_IVEC3_H
#define JORA_PYMATH_IVEC3_H

#include <ints.h>

// 3 int32: a position, a size, a grid cell. (x, y, z)
typedef struct {
    PyObject_HEAD

    int32_t v[3];
} pymathIVec3;

extern PyTypeObject* pymathIVec3_Type;

int pymathIVec3_Define(PyObject* module);

#endif
