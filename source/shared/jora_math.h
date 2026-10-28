#ifndef JORA_SHARED_MATH_H
#define JORA_SHARED_MATH_H

#include <stdafx.h>

// jora.math's C API for the other jora modules: its types and how to make and read their values.
// Exported as the capsule jora.math._C_API; jora_ImportMath() imports jora.math and returns it.
typedef struct {
    PyTypeObject* f32vec2;
    PyTypeObject* f32vec3;
    PyTypeObject* f32vec4;
    PyTypeObject* f32quat;
    PyTypeObject* f32rect;
    PyTypeObject* f32mat4;
    PyTypeObject* i32vec2;
    PyTypeObject* i32vec3;
    PyTypeObject* i32vec4;
    PyTypeObject* i32rect;

    PyObject* (*make_floats)(PyTypeObject* type, int n, const double* values);
    PyObject* (*make_ints)(PyTypeObject* type, int n, const int64_t* values);
    float*    (*floats)(PyObject* value);
    int32_t*  (*ints)(PyObject* value);
} joraMathAPI;

#define JORA_MATH_CAPSULE "jora.math._C_API"

// PyCapsule_Import walks attributes from `jora`: the submodule must be imported first.
static inline const joraMathAPI* jora_ImportMath(void) {
    PyObject* module = PyImport_ImportModule("jora.math");
    if (!module)
        return NULL;
    Py_DECREF(module);
    return (const joraMathAPI*)PyCapsule_Import(JORA_MATH_CAPSULE, 0);
}

#endif
