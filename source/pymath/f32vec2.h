#ifndef JORA_PYMATH_F32VEC2_H
#define JORA_PYMATH_F32VEC2_H

#include <stdafx.h>

// 2 float32: a point or a size on a plane. (x, y)
typedef struct {
    PyObject_HEAD

    float v[2];
} pymathF32Vec2;

extern PyTypeObject* pymathF32Vec2_Type;

int       pymathF32Vec2_Define(PyObject* module);
PyObject* pymathF32Vec2_Make(double x, double y);

// The arithmetic, for the int twin (i32vec2), which hands a float result over to it.
PyObject* pymathF32Vec2_Compare(PyObject* self, PyObject* other, int op);
PyObject* pymathF32Vec2_Add(PyObject* left, PyObject* right);
PyObject* pymathF32Vec2_Sub(PyObject* left, PyObject* right);
PyObject* pymathF32Vec2_Mul(PyObject* left, PyObject* right);
PyObject* pymathF32Vec2_Div(PyObject* left, PyObject* right);
PyObject* pymathF32Vec2_FloorDiv(PyObject* left, PyObject* right);
PyObject* pymathF32Vec2_Mod(PyObject* left, PyObject* right);

#endif
