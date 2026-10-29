#ifndef JORA_PYMATH_I32VEC4_H
#define JORA_PYMATH_I32VEC4_H

#include <stdafx.h>

// 4 int32: a position, a size, a grid cell. (x, y, z, w) Results that leave the int32 range
// raise OverflowError; //, % follow Python's floor rules. A float on either side, the float twin
// (f32vec4), or true division gives the float twin: f32vec4 computes it.
typedef struct {
    PyObject_HEAD

    int32_t v[4];
} pymathI32Vec4;

extern PyTypeObject* pymathI32Vec4_Type;

int       pymathI32Vec4_Define(PyObject* module);
PyObject* pymathI32Vec4_Make(int64_t x, int64_t y, int64_t z, int64_t w);

#endif
