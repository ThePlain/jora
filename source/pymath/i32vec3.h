#ifndef JORA_PYMATH_I32VEC3_H
#define JORA_PYMATH_I32VEC3_H

#include <stdafx.h>

// 3 int32: a position, a size, a grid cell. (x, y, z) Results that leave the int32 range
// raise OverflowError; //, % follow Python's floor rules. A float on either side, the float twin
// (f32vec3), or true division gives the float twin: f32vec3 computes it.
typedef struct {
    PyObject_HEAD

    int32_t v[3];
} pymathI32Vec3;

extern PyTypeObject* pymathI32Vec3_Type;

int       pymathI32Vec3_Define(PyObject* module);
PyObject* pymathI32Vec3_Make(int64_t x, int64_t y, int64_t z);

#endif
