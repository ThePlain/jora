#include <args.h>

int jora_Positional(const char* function, Py_ssize_t nargs, Py_ssize_t low, Py_ssize_t high) {
    if (nargs >= low && nargs <= high)
        return 0;
    if (low == high)
        PyErr_Format(PyExc_TypeError, "%s() takes exactly %zd arguments (%zd given)", function, low, nargs);
    else if (nargs < low)
        PyErr_Format(PyExc_TypeError, "%s() takes at least %zd arguments (%zd given)", function, low, nargs);
    else
        PyErr_Format(PyExc_TypeError, "%s() takes at most %zd arguments (%zd given)", function, high, nargs);
    return -1;
}

int jora_Arguments(const char* function, PyObject* const* args, Py_ssize_t nargs, PyObject* kwnames,
                   const char* const* keywords, Py_ssize_t required, PyObject** out) {
    Py_ssize_t count = 0;
    while (keywords[count])
        ++count;
    if (nargs > count) {
        PyErr_Format(PyExc_TypeError, "%s() takes at most %zd arguments (%zd given)", function, count, nargs);
        return -1;
    }
    for (Py_ssize_t i = 0; i < count; ++i)
        out[i] = i < nargs ? args[i] : NULL;

    Py_ssize_t named = kwnames ? PyTuple_Size(kwnames) : 0;
    for (Py_ssize_t k = 0; k < named; ++k) {
        PyObject*  key = PyTuple_GetItem(kwnames, k);
        Py_ssize_t i   = 0;
        while (i < count && PyUnicode_CompareWithASCIIString(key, keywords[i]) != 0)
            ++i;
        if (i == count) {
            PyErr_Format(PyExc_TypeError, "%s() got an unexpected keyword argument %R", function, key);
            return -1;
        }
        if (out[i]) {
            PyErr_Format(PyExc_TypeError, "%s() got multiple values for argument '%s'", function, keywords[i]);
            return -1;
        }
        out[i] = args[nargs + k];
    }
    for (Py_ssize_t i = 0; i < required; ++i) {
        if (!out[i]) {
            PyErr_Format(PyExc_TypeError, "%s() missing required argument '%s' (pos %zd)", function, keywords[i], i + 1);
            return -1;
        }
    }
    return 0;
}

int jora_Double(PyObject* value, double* out) {
    double number = PyFloat_AsDouble(value);
    if (number == -1.0 && PyErr_Occurred())
        return -1;
    *out = number;
    return 0;
}

int jora_Float(PyObject* value, float* out) {
    double number = 0.0;
    if (jora_Double(value, &number) < 0)
        return -1;
    *out = (float)number;
    return 0;
}

int jora_Int(PyObject* value, int* out) {
    long number = PyLong_AsLong(value);
    if (number == -1 && PyErr_Occurred())
        return -1;
    if (number < INT_MIN || number > INT_MAX) {
        PyErr_SetString(PyExc_OverflowError, "signed integer is out of range");
        return -1;
    }
    *out = (int)number;
    return 0;
}

int jora_UInt(PyObject* value, unsigned int* out) {
    PyObject* index = PyNumber_Index(value);
    if (!index)
        return -1;
    unsigned long number = PyLong_AsUnsignedLong(index);
    Py_DECREF(index);
    if (number == (unsigned long)-1 && PyErr_Occurred())
        return -1;
    if (number > UINT_MAX) {
        PyErr_SetString(PyExc_OverflowError, "unsigned integer is out of range");
        return -1;
    }
    *out = (unsigned int)number;
    return 0;
}

int jora_Ssize(PyObject* value, Py_ssize_t* out) {
    PyObject* index = PyNumber_Index(value);
    if (!index)
        return -1;
    Py_ssize_t number = PyLong_AsSsize_t(index);
    Py_DECREF(index);
    if (number == -1 && PyErr_Occurred())
        return -1;
    *out = number;
    return 0;
}

int jora_Instance(const char* function, int position, PyObject* value, PyTypeObject* type) {
    if (Py_IS_TYPE(value, type) || PyObject_TypeCheck(value, type))
        return 0;
    PyObject* want = PyType_GetName(type);
    if (want) {
        PyErr_Format(PyExc_TypeError, "%s() argument %d must be %U", function, position, want);
        Py_DECREF(want);
    }
    return -1;
}
