#ifndef JORA_PYMATH_MAT4_H
#define JORA_PYMATH_MAT4_H

#include <floats.h>

// A 4x4 matrix, m11 m12 m13 m14 m21 ... m44 in memory. Stored row i is the image of axis i (row 4 the
// translation): (mat @ v).c = v.x * m1c + v.y * m2c + v.z * m3c + v.w * m4c.
typedef struct {
    PyObject_HEAD

    float v[16];
} pymathMat4;

extern PyTypeObject* pymathMat4_Type;

int pymathMat4_Define(PyObject* module);

#endif
