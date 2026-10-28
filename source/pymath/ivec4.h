#ifndef JORA_PYMATH_IVEC4_H
#define JORA_PYMATH_IVEC4_H

#include <ints.h>

// 4 int32: a position, a size, a grid cell. (x, y, z, w)
typedef struct {
    PyObject_HEAD

    int32_t v[4];
} pymathIVec4;

extern PyTypeObject* pymathIVec4_Type;

int pymathIVec4_Define(PyObject* module);

#endif
