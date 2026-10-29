#ifndef JORA_PYMATH_F32MAT4_H
#define JORA_PYMATH_F32MAT4_H

#include <stdafx.h>

// A 4x4 matrix, m11 m12 m13 m14 m21 ... m44 in memory. Stored row i is the image of axis i (row 4 the
// translation): (mat @ v).c = v.x * m1c + v.y * m2c + v.z * m3c + v.w * m4c.
typedef struct {
    PyObject_HEAD

    float v[16];
} pymathF32Mat4;

extern PyTypeObject* pymathF32Mat4_Type;

int       pymathF32Mat4_Define(PyObject* module);
PyObject* pymathF32Mat4_Make(const double* m);   // 16 values, m11 m12 ... m44

#endif
