#include <ints.h>

static const Py_ssize_t pymath_IntsShapes[5] = {0, 1, 2, 3, 4};
static const Py_ssize_t pymath_IntsStride    = sizeof(int32_t);

int32_t* pymath_Ints(PyObject* self) {
    return (int32_t*)((char*)self + offsetof(pymathFloats, v));
}

static int pymath_InRange(int64_t value) {
    if (value < INT32_MIN || value > INT32_MAX) {
        PyErr_Format(PyExc_OverflowError, "%lld is out of the int32 range", (long long)value);
        return -1;
    }
    return 0;
}

PyObject* pymath_MakeInts(PyTypeObject* type, int n, const int64_t* values) {
    for (int i = 0; i < n; ++i)
        if (pymath_InRange(values[i]) < 0)
            return NULL;
    PyObject* self = PyType_GenericAlloc(type, 0);
    if (!self)
        return NULL;
    for (int i = 0; i < n; ++i)
        pymath_Ints(self)[i] = (int32_t)values[i];
    return self;
}

// An int (or anything with __index__) as int64.
static int pymath_Integer(PyObject* value, int64_t* out) {
    long long number = PyLong_AsLongLong(value);
    if (number == -1 && PyErr_Occurred())
        return -1;
    *out = number;
    return 0;
}

PyObject* pymath_IntsNew(PyTypeObject* type, PyObject* args, PyObject* kwgs, const char* const* keywords, int n) {
    PyObject*  given[4] = {NULL, NULL, NULL, NULL};
    Py_ssize_t count    = PyTuple_Size(args);
    if (count > n) {
        PyErr_Format(PyExc_TypeError, "takes at most %d arguments (%zd given)", n, count);
        return NULL;
    }
    for (Py_ssize_t i = 0; i < count; ++i)
        given[i] = PyTuple_GetItem(args, i);
    if (kwgs) {
        PyObject*  key   = NULL;
        PyObject*  value = NULL;
        Py_ssize_t pos   = 0;
        while (PyDict_Next(kwgs, &pos, &key, &value)) {
            int i = 0;
            while (i < n && PyUnicode_CompareWithASCIIString(key, keywords[i]) != 0)
                ++i;
            if (i == n) {
                PyErr_Format(PyExc_TypeError, "unexpected keyword argument %R", key);
                return NULL;
            }
            if (given[i]) {
                PyErr_Format(PyExc_TypeError, "multiple values for argument '%s'", keywords[i]);
                return NULL;
            }
            given[i] = value;
        }
    }
    int64_t values[4] = {0, 0, 0, 0};
    for (int i = 0; i < n; ++i)
        if (given[i] && pymath_Integer(given[i], &values[i]) < 0)
            return NULL;
    return pymath_MakeInts(type, n, values);
}

PyObject* pymath_IntsRepr(PyObject* self, int n) {
    PyObject* name = PyType_GetName(Py_TYPE(self));
    if (!name)
        return NULL;
    char text[4 * 16];
    int  length = 0;
    for (int i = 0; i < n; ++i)
        length += snprintf(text + length, sizeof(text) - (size_t)length, "%s%d", i ? ", " : "", (int)pymath_Ints(self)[i]);
    PyObject* result = PyUnicode_FromFormat("%U(%s)", name, text);
    Py_DECREF(name);
    return result;
}

PyObject* pymath_IntsItem(PyObject* self, Py_ssize_t index, int n) {
    if (index < 0 || index >= n) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return NULL;
    }
    return PyLong_FromLong(pymath_Ints(self)[index]);
}

int pymath_IntsAssignItem(PyObject* self, Py_ssize_t index, PyObject* value, int n) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "components cannot be deleted");
        return -1;
    }
    if (index < 0 || index >= n) {
        PyErr_SetString(PyExc_IndexError, "component index out of range");
        return -1;
    }
    int64_t number = 0;
    if (pymath_Integer(value, &number) < 0 || pymath_InRange(number) < 0)
        return -1;
    pymath_Ints(self)[index] = (int32_t)number;
    return 0;
}

int pymath_IntsGetBuffer(PyObject* self, Py_buffer* view, int flags, int n) {
    view->obj        = Py_NewRef(self);
    view->buf        = pymath_Ints(self);
    view->len        = (Py_ssize_t)n * (Py_ssize_t)sizeof(int32_t);
    view->readonly   = 0;
    view->itemsize   = sizeof(int32_t);
    view->format     = (flags & PyBUF_FORMAT) ? "i" : NULL;
    view->ndim       = 1;
    view->shape      = (flags & PyBUF_ND) ? (Py_ssize_t*)&pymath_IntsShapes[n] : NULL;
    view->strides    = (flags & PyBUF_STRIDES) == PyBUF_STRIDES ? (Py_ssize_t*)&pymath_IntsStride : NULL;
    view->suboffsets = NULL;
    view->internal   = NULL;
    return 0;
}

PyObject* pymath_IntsCompare(PyObject* self, PyObject* other, int op, PyTypeObject* type, PyTypeObject* twin, int n) {
    if (twin && Py_IS_TYPE(other, twin))                    // by value against the float twin
        return pymath_Compare(other, self, op, twin, type, n);
    if ((op != Py_EQ && op != Py_NE) || !Py_IS_TYPE(other, type))
        Py_RETURN_NOTIMPLEMENTED;
    bool same = memcmp(pymath_Ints(self), pymath_Ints(other), (size_t)n * sizeof(int32_t)) == 0;
    return PyBool_FromLong(op == Py_EQ ? same : !same);
}

// Python's floor division and modulo.
static int64_t pymath_FloorDiv(int64_t a, int64_t b) {
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0)))
        --q;
    return q;
}

static int64_t pymath_FloorMod(int64_t a, int64_t b) {
    int64_t r = a % b;
    if (r != 0 && ((r < 0) != (b < 0)))
        r += b;
    return r;
}

// Component-wise into `result`, in int64 (int32 operands cannot overflow it); an int32 on either
// side broadcasts. 1 computed, 0 not ours, -1 error.
static int pymath_IntsCompute(PyObject* left, PyObject* right, char op, PyTypeObject* type, int n, int64_t* result) {
    int64_t a[4], b[4], scalar = 0;
    bool    lv = Py_IS_TYPE(left, type);
    bool    rv = Py_IS_TYPE(right, type);
    if (lv && rv) {
        for (int i = 0; i < n; ++i) {
            a[i] = pymath_Ints(left)[i];
            b[i] = pymath_Ints(right)[i];
        }
    } else if (lv && PyLong_Check(right)) {
        if (pymath_Integer(right, &scalar) < 0 || pymath_InRange(scalar) < 0)
            return -1;
        for (int i = 0; i < n; ++i) {
            a[i] = pymath_Ints(left)[i];
            b[i] = scalar;
        }
    } else if (rv && PyLong_Check(left)) {
        if (pymath_Integer(left, &scalar) < 0 || pymath_InRange(scalar) < 0)
            return -1;
        for (int i = 0; i < n; ++i) {
            a[i] = scalar;
            b[i] = pymath_Ints(right)[i];
        }
    } else {
        return 0;
    }
    for (int i = 0; i < n; ++i) {
        if ((op == 'f' || op == '%') && b[i] == 0) {
            PyErr_SetString(PyExc_ZeroDivisionError, "integer division or modulo by zero");
            return -1;
        }
        switch (op) {
            case '+': result[i] = a[i] + b[i]; break;
            case '-': result[i] = a[i] - b[i]; break;
            case '*': result[i] = a[i] * b[i]; break;
            case 'f': result[i] = pymath_FloorDiv(a[i], b[i]); break;
            case '%': result[i] = pymath_FloorMod(a[i], b[i]); break;
        }
        if (pymath_InRange(result[i]) < 0)
            return -1;
    }
    return 1;
}

// A float on either side, or true division, makes the result float: the float twin computes it.
static bool pymath_Contagious(PyObject* left, PyObject* right, char op, PyTypeObject* twin) {
    return op == '/' || PyFloat_Check(left) || PyFloat_Check(right) ||
           (twin && (Py_IS_TYPE(left, twin) || Py_IS_TYPE(right, twin)));
}

PyObject* pymath_IntsBinary(PyObject* left, PyObject* right, char op, PyTypeObject* type, PyTypeObject* twin, int n) {
    if (twin && pymath_Contagious(left, right, op, twin))
        return pymath_Binary(left, right, op, twin, type, n);
    int64_t result[4];
    int     done = pymath_IntsCompute(left, right, op, type, n, result);
    if (done < 0)
        return NULL;
    if (!done)
        Py_RETURN_NOTIMPLEMENTED;
    return pymath_MakeInts(type, n, result);
}

// An int vector cannot hold a float result: then NotImplemented, and Python falls back to the
// binary operator, binding the name to a new float vector (as int += float does).
PyObject* pymath_IntsInPlace(PyObject* left, PyObject* right, char op, PyTypeObject* type, PyTypeObject* twin, int n) {
    if (twin && pymath_Contagious(left, right, op, twin))
        Py_RETURN_NOTIMPLEMENTED;
    int64_t result[4];
    int     done = Py_IS_TYPE(left, type) ? pymath_IntsCompute(left, right, op, type, n, result) : 0;
    if (done < 0)
        return NULL;
    if (!done)
        Py_RETURN_NOTIMPLEMENTED;
    for (int i = 0; i < n; ++i)
        pymath_Ints(left)[i] = (int32_t)result[i];
    return Py_NewRef(left);
}

PyObject* pymath_IntsUnary(PyObject* self, char op, int n) {
    int64_t result[4];
    for (int i = 0; i < n; ++i) {
        int64_t value = pymath_Ints(self)[i];
        result[i]     = op == '-' ? -value : op == 'a' ? (value < 0 ? -value : value) : value;
    }
    return pymath_MakeInts(Py_TYPE(self), n, result);
}

PyObject* pymath_IntsDot(PyObject* const* args, Py_ssize_t nargs, PyTypeObject* type, int n) {
    if (jora_Positional("dot", nargs, 2, 2) < 0 || jora_Instance("dot", 1, args[0], type) < 0 ||
        jora_Instance("dot", 2, args[1], type) < 0)
        return NULL;
    int64_t sum = 0;
    for (int i = 0; i < n; ++i)
        sum += (int64_t)pymath_Ints(args[0])[i] * pymath_Ints(args[1])[i];
    return PyLong_FromLongLong(sum);
}

// `n` int32 from a value of `type` or a sequence of `n` ints.
int pymath_IntsAssign(PyObject* value, PyTypeObject* type, int n, int32_t* out) {
    if (!value) {
        PyErr_SetString(PyExc_TypeError, "cannot delete");
        return -1;
    }
    if (Py_IS_TYPE(value, type)) {
        memmove(out, pymath_Ints(value), (size_t)n * sizeof(int32_t));
        return 0;
    }
    if (PyUnicode_Check(value) || !PySequence_Check(value) || PySequence_Size(value) != n) {
        if (!PyErr_Occurred())
            PyErr_Format(PyExc_TypeError, "expected %d ints", n);
        return -1;
    }
    int32_t values[4];
    for (int i = 0; i < n; ++i) {
        PyObject* item = PySequence_GetItem(value, i);
        if (!item)
            return -1;
        int64_t number = 0;
        int     failed = pymath_Integer(item, &number) < 0 || pymath_InRange(number) < 0;
        Py_DECREF(item);
        if (failed)
            return -1;
        values[i] = (int32_t)number;
    }
    memcpy(out, values, (size_t)n * sizeof(int32_t));
    return 0;
}
