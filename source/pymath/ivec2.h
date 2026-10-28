#ifndef JORA_PYMATH_IVEC2_H
#define JORA_PYMATH_IVEC2_H

#include <ints.h>

// 2 int32: a position, a size, a grid cell. (x, y)
typedef struct {
    PyObject_HEAD

    int32_t v[2];
} pymathIVec2;

extern PyTypeObject* pymathIVec2_Type;

int pymathIVec2_Define(PyObject* module);

#endif
