#ifndef JORA_PYMATH_I32VEC2_H
#define JORA_PYMATH_I32VEC2_H

#include <stdafx.h>

// 2 int32: a position, a size, a grid cell. (x, y) Results that leave the int32 range
// raise OverflowError; //, % follow Python's floor rules. A float on either side, the float twin
// (f32vec2), or true division gives the float twin: f32vec2 computes it.
typedef struct {
    PyObject_HEAD

    int32_t v[2];
} pymathI32Vec2;

extern PyTypeObject* pymathI32Vec2_Type;

int       pymathI32Vec2_Define(PyObject* module);
PyObject* pymathI32Vec2_Make(int64_t x, int64_t y);

#endif
