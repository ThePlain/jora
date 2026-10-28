#ifndef JORA_PYMATH_VEC2_H
#define JORA_PYMATH_VEC2_H

#include <floats.h>

// Two floats: a point or a size on a plane. (x, y)
typedef struct {
    PyObject_HEAD

    float v[2];
} pymathVec2;

extern PyTypeObject* pymathVec2_Type;

int pymathVec2_Define(PyObject* module);

#endif
