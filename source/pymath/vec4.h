#ifndef JORA_PYMATH_VEC4_H
#define JORA_PYMATH_VEC4_H

#include <floats.h>

// Four floats: a homogeneous point, a colour, a matrix column. (x, y, z, w)
typedef struct {
    PyObject_HEAD

    float v[4];
} pymathVec4;

extern PyTypeObject* pymathVec4_Type;

int pymathVec4_Define(PyObject* module);

#endif
