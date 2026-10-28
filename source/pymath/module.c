#include <mat4.h>
#include <quat.h>
#include <rect.h>
#include <vec2.h>
#include <vec3.h>
#include <vec4.h>
#include <ivec2.h>
#include <ivec3.h>
#include <ivec4.h>
#include <irect.h>
#include <jora_math.h>

// floor(log2(v)) of an integer v >= 1, exact at any size.
static PyObject* pymath_Log2i(PyObject* module, PyObject* value) {
    PyObject* number = PyNumber_Index(value);
    if (!number)
        return NULL;
    PyObject* one = PyLong_FromLong(1);
    int       low = one ? PyObject_RichCompareBool(number, one, Py_LT) : -1;
    Py_XDECREF(one);
    if (low != 0) {
        Py_DECREF(number);
        if (low > 0)
            PyErr_SetString(PyExc_ValueError, "log2i takes an integer of at least 1");
        return NULL;
    }
    PyObject* bits = PyObject_CallMethod(number, "bit_length", NULL);
    Py_DECREF(number);
    if (!bits)
        return NULL;
    Py_ssize_t count = PyLong_AsSsize_t(bits);
    Py_DECREF(bits);
    if (count == -1 && PyErr_Occurred())
        return NULL;
    return PyLong_FromSsize_t(count - 1);
}

static double pymath_Radians(double degrees) {
    return degrees * PYMATH_PI / 180.0;
}

#define PYMATH_SCALAR(Name, expression)                              \
    static PyObject* Name(PyObject* module, PyObject* argument) {   \
        double value = PyFloat_AsDouble(argument);                   \
        if (value == -1.0 && PyErr_Occurred())                       \
            return NULL;                                             \
        return PyFloat_FromDouble(expression);                       \
    }

PYMATH_SCALAR(pymath_TanDeg,     tan(pymath_Radians(value)))
PYMATH_SCALAR(pymath_TanRad,     tan(value))
PYMATH_SCALAR(pymath_CotDeg,     1.0 / tan(pymath_Radians(value)))
PYMATH_SCALAR(pymath_CotRad,     1.0 / tan(value))
PYMATH_SCALAR(pymath_SinDeg,     sin(pymath_Radians(value)))
PYMATH_SCALAR(pymath_CosDeg,     cos(pymath_Radians(value)))
PYMATH_SCALAR(pymath_SinRad,     sin(value))
PYMATH_SCALAR(pymath_CosRad,     cos(value))
PYMATH_SCALAR(pymath_ToRadians,  pymath_Radians(value))

static PyMethodDef pymath_Methods[] = {
    {"log2i",   pymath_Log2i,     METH_O, "log2i(v): floor(log2(v)) of an integer v >= 1"},
    {"tan_deg", pymath_TanDeg,    METH_O, "tan_deg(degrees)"},
    {"tan_rad", pymath_TanRad,    METH_O, "tan_rad(radians)"},
    {"cot_deg", pymath_CotDeg,    METH_O, "cot_deg(degrees)"},
    {"cot_rad", pymath_CotRad,    METH_O, "cot_rad(radians)"},
    {"sin_deg", pymath_SinDeg,    METH_O, "sin_deg(degrees)"},
    {"cos_deg", pymath_CosDeg,    METH_O, "cos_deg(degrees)"},
    {"sin_rad", pymath_SinRad,    METH_O, "sin_rad(radians)"},
    {"cos_rad", pymath_CosRad,    METH_O, "cos_rad(radians)"},
    {"radians", pymath_ToRadians, METH_O, "radians(degrees)"},
    {NULL},
};

// Types and makers for the other jora modules (see shared/jora_math.h); filled once the types exist.
static joraMathAPI pymath_API;

static int pymath_Exec(PyObject* module) {
    if (pymathVec2_Define(module) < 0 ||
        pymathVec3_Define(module) < 0 ||
        pymathVec4_Define(module) < 0 ||
        pymathQuat_Define(module) < 0 ||
        pymathRect_Define(module) < 0 ||
        pymathMat4_Define(module) < 0 ||
        pymathIVec2_Define(module) < 0 ||
        pymathIVec3_Define(module) < 0 ||
        pymathIVec4_Define(module) < 0 ||
        pymathIRect_Define(module) < 0)
        return -1;
    pymath_API = (joraMathAPI){
        .f32vec2 = pymathVec2_Type, .f32vec3 = pymathVec3_Type, .f32vec4 = pymathVec4_Type,
        .f32quat = pymathQuat_Type, .f32rect = pymathRect_Type, .f32mat4 = pymathMat4_Type,
        .i32vec2 = pymathIVec2_Type, .i32vec3 = pymathIVec3_Type, .i32vec4 = pymathIVec4_Type,
        .i32rect = pymathIRect_Type,
        .make_floats = pymath_Make, .make_ints = pymath_MakeInts, .floats = pymath_Values, .ints = pymath_Ints,
    };
    PyObject* capsule = PyCapsule_New(&pymath_API, JORA_MATH_CAPSULE, NULL);
    if (!capsule)
        return -1;
    int result = PyModule_AddObjectRef(module, "_C_API", capsule);
    Py_DECREF(capsule);
    return result;
}

static PyModuleDef_Slot pymath_Slots[] = {
    {Py_mod_exec, pymath_Exec},
    {Py_mod_multiple_interpreters, Py_MOD_MULTIPLE_INTERPRETERS_NOT_SUPPORTED},
#ifdef Py_mod_gil
    {Py_mod_gil, Py_MOD_GIL_NOT_USED},
#endif
    {0, NULL},
};

static PyModuleDef pymath_Module = {
    PyModuleDef_HEAD_INIT,
    .m_name    = "jora.math",
    .m_doc     = "float32 vectors, quaternions, rects and 4x4 matrices, laid out as packed floats.",
    .m_size    = 0,
    .m_methods = pymath_Methods,
    .m_slots   = pymath_Slots,
};

PyMODINIT_FUNC PyInit_math(void) {
    return PyModuleDef_Init(&pymath_Module);
}
